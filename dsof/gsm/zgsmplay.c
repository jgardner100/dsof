/* zgsmplay - a real-time curses interface for playing gsm files.
 * Copyright (C) 1995-1996 Russell Marks.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 *
 *
 * zgsmplay.c - main program and the actual gsm player.
 */

#define ZGSMPLAY_VER	"1.1"

/* switch to seconds-only mode for files bigger than 15 mins */
#define SEC_LIMIT	(15*60)

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <curses.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <gsm.h>

#include "filesel.h"
#include "readnbkey.h"
#include "zgsmplay.h"


/* 1024 byte buffer seems to work well enough and not tax the cpu
 * too heavily. this is for 8kHz; it's doubled for each doubling of
 * the sample rate above 8kHz.
 */
#define BASE_FRAG_POWER		10
#define BASE_ACCUM_BUFSIZ	(1<<BASE_FRAG_POWER)
#define MAX_ACCUM_BUFSIZ	16384

#define AUDIO_DEV	"/dev/dsp"


int frag_power=BASE_FRAG_POWER;
int accum_bufsiz=BASE_ACCUM_BUFSIZ;
int start_frame=0;
int usefrag=1;
int pstereo=0;
int pstereobuf[1024];
int pstereobufsiz,pstereopos;
int psgap=250;

int ttyfd;

int sgres,pic_incr;


char filename[1024];
gsm gsmhndl;
gsm_signal outbuf[160];		/* gsm_signal = signed short */
unsigned char accumbuf[MAX_ACCUM_BUFSIZ*2];	/* x2 in case we use stereo */
int lastaccum;
gsm_frame inbuf;

int freq=8000;		/* keyed from filename */

int autorepeat=0;
int bar_ypos=4;


void clearscreen()
{
wclear(stdscr);
move(0,0); refresh();
}


void screenon()
{
initscr();
cbreak(); noecho();
if((ttyfd=open("/dev/tty",O_RDONLY|O_NONBLOCK))<0)
  return;
}


void screenoff()
{
close(ttyfd);
clearscreen();
move(LINES-1,0);
refresh();
echo(); nocbreak();
endwin();
putchar('\n');
}


void stashcursor()
{
move(LINES-1,0);
}


void usage_help()
{
printf("Zgsmplay v%s - (c) 1995-1996 Russell Marks for improbabledesigns.\n",
	ZGSMPLAY_VER);
printf(
"
usage: zgsmplay [-hnrS] [-f frame] [-g gap]
			[filename.gsm|start_dir|filename1.gsm ...]

	-f	set GSM frame to start from (usually 0)
        -g	set pseudo-stereo echo length (`gap'). The units are
        	number of samples at 22kHz and are scaled accordingly.
                The default is 250, and the maximum acceptable is 1024.
	-h	this usage help.
        -n	no snd_frag. Takes much longer to respond to keypresses
        	(several seconds!) but breaks up *much* less, often not
                at all, on a heavily-loaded machine.
        -r	enable auto-repeat.
        -S	use pseudo-stereo, which often sounds great with music.
        	(However, it can make spoken-word sound rather odd.)

  start_dir	directory to start file selector in.
  filename.gsm	single file to play - skips file selector entirely.
  filename1.gsm ...
  		a number of files to play in order specified; also skips
                file selector.
");
}


/* parse cmdline and setup any specified file for reading.
 * (note that we can't do any curses stuff here; nor should we want to ;-))
 * returns number of args left after parsing opts.
 */
int init(int argc,char *argv[])
{
int done=0,tmp;

/* default to no filename */
filename[0]=0;

opterr=0;

do
  switch(getopt(argc,argv,"f:g:hnrsS"))
    {
    case 'f':	/* start frame */
      start_frame=atoi(optarg);
      if(start_frame<0) start_frame=0;
      break;
    case 'g':	/* ps gap */
      tmp=atoi(optarg);
      if(tmp==0 || tmp>1024)
        fprintf(stderr,"Strange gap length, ignoring\n");
      else
        psgap=tmp;
      break;
    case 'n':	/* no snd_frag */
      usefrag=0;
      break;
    case 'h':
      usage_help();
      exit(1);
    case 'r':	/* enable auto-repeat */
      autorepeat=1;
      break;
    case 'S':	/* pseudo-stereo */
    case 's':	/* tolerate this as alternative */
      pstereo=1;
      break;
    case '?':
      switch(optopt)
        {
        case 'f':
          fprintf(stderr,"The -f option needs a frame number as argument.\n");
          break;
        case 'g':
          fprintf(stderr,"The -g option needs a gap as argument.\n");
          break;
        default:
          fprintf(stderr,"Option '%c' not recognised.\n",optopt);
        }
      exit(1);
    case -1:
      done=1;
    }
while(!done);

return(argc-optind);	/* num of args not accounted for */
if(optind==argc-1)	/* if filename given */
  strcpy(filename,argv[optind]);
}


/* draw header/footer stuff, which doesn't change while playing */
void drawheadfoot(int filesize)
{
unsigned int f,xpos,tmp;
#ifdef APPROX_RATIO
unsigned int secsize=((filesize*63)/13)/freq;	/* expanded len in sec */
#else
unsigned int secsize=((filesize*160)/33)/freq;	/* expanded len in sec */
#endif

if(LINES>20)
  bar_ypos=LINES/2-2;
else
  bar_ypos=4;

mvaddstr(0,0,"zgsmplay - ");
if(strrchr(filename,'/'))
  addstr(strrchr(filename,'/')+1);
else
  addstr(filename);

mvaddstr(bar_ypos  ,3,
  ",---------------------------------------------------------------------.");
mvaddstr(bar_ypos+1,3,
  "|                                                                     |");
mvaddstr(bar_ypos+2,3,
  "`---------------------------------------------------------------------'");
mvaddstr(bar_ypos+3,3,
  "|         |         |         |         |         |         |         |");

/* draw times at tick marks above */
for(f=0,xpos=0;f<8;f++,xpos+=10)
  {
  /* time mark of this position */
  tmp=(f*secsize)/7;
  mvprintw(bar_ypos+4,xpos,"%1d:%02d:%02d",
    tmp/3600,(tmp%3600)/60,tmp%60);
  }

if(LINES>20)
  {
  mvaddstr(LINES-4,0,
    "Esc - exit              p - play/pause          R - toggle auto-repeat");
  mvaddstr(LINES-3,0,
    "h - back 15 sec         j - back 1%             r - rewind");
  mvaddstr(LINES-2,0,
    "l - forward 15 sec      k - forward 1%");
  }
}


/* draw place in file */
void drawplace(FILE *in,int filesize,int playing)
{
int curpos=ftell(in);
#ifdef APPROX_RATIO
unsigned int secsize=((filesize*63)/13)/freq;	/* expanded len in sec */
unsigned int secpos=((curpos*63)/13)/freq;
#else
unsigned int secsize=((filesize*160)/33)/freq;	/* expanded len in sec */
unsigned int secpos=((curpos*160)/33)/freq;
#endif
unsigned int f,tmp;

if(secsize<SEC_LIMIT)	/* if under an hour long, use 1/100-th sec */
  {
  /* no need to use the approx. ratio here, it's a 'small' file */
  unsigned int hsecsize=(((filesize*160)/33)*100)/freq;	/* in 1/100 sec */
  unsigned int hsecpos=(((curpos*160)/33)*100)/freq;
  
  mvprintw(bar_ypos-2,0,"%3d%%, %1d:%02d:%02d.%02d of %1d:%02d:%02d.%02d",
    (hsecpos*100)/hsecsize,
    hsecpos /360000,(hsecpos %360000)/6000,(hsecpos %6000)/100,hsecpos %100,
    hsecsize/360000,(hsecsize%360000)/6000,(hsecsize%6000)/100,hsecsize%100);
  
  tmp=(69*hsecpos)/hsecsize;
  }
else
  {
  /* use seconds res. only */
  mvprintw(bar_ypos-2,0,"%3d%%, %1d:%02d:%02d of %1d:%02d:%02d",
    (secpos*100)/secsize,
    secpos /3600,(secpos %3600)/60,secpos %60,
    secsize/3600,(secsize%3600)/60,secsize%60);
  
  tmp=(69*secpos)/secsize;
  }

printw(", frame %08d",curpos/33);

/* just in case... */
if(tmp<0) tmp=0;
if(tmp>69) tmp=69;
  
move(bar_ypos+1,4);

for(f=0;f<69;f++)
  addch((f<=tmp)?'#':' ');	/* should be <, but <= looks better :-) */

mvaddstr(2,53,   playing?"[ PLAYING ]":"[ STOPPED ]");
mvaddstr(3,53,autorepeat?"(repeat on)":"           ");
}


void output_pstereo(int c,unsigned char *outl,unsigned char *outr)
{
int bl=128+(c-128-pstereobuf[pstereopos])/2;
int br=128+(c-128+pstereobuf[pstereopos])/2;

if(bl<0) bl=0;
if(br<0) br=0;
if(bl>255) bl=255;
if(br>255) br=255;

*outl=(unsigned char)bl; *outr=(unsigned char)br;
  
pstereobuf[pstereopos]=c;
pstereopos++; if(pstereopos>=pstereobufsiz) pstereopos=0;
}


/* play N gsm frames
 * returns non-zero if ok, zero on eof
 */
int playframes(FILE *in,int out,int n)
{
int f,g,i;

for(f=0;f<n;f++)
  {
  if(fread(inbuf,1,sizeof(inbuf),in)==sizeof(inbuf))
    if(gsm_decode(gsmhndl,inbuf,outbuf)>=0)
      {
      /* convert signed words to unsigned bytes */
      for(g=0;g<160;g++)
        {
        i=(int)outbuf[g]+32768;
        i>>=8;
        if(pstereo)
          {
          output_pstereo(i,accumbuf+lastaccum,accumbuf+lastaccum+1);
          lastaccum+=2;
          }
        else
          accumbuf[lastaccum++]=(unsigned char)i;
        
        /* if accumbuf[] is full, write it */
        if(lastaccum>=accum_bufsiz)
          {
          write(out,accumbuf,accum_bufsiz);
          lastaccum=0;
          }
        }
      }
  }

if(feof(in)) return(0);
return(1);
}


/* XXX using fstat would probably be easier/better */
long getfilesize(FILE *in)
{
long filesz,tempptr;

tempptr=ftell(in);
fseek(in,0L,SEEK_END);
filesz=ftell(in);
fseek(in,tempptr,SEEK_SET);
return(filesz);
}


void relseek(FILE *in,int filesize,int add)
{
int delta=(add>0)?add:-add;
int curpos=ftell(in);

/* check we're not seeking back past 0 */
if(add<0 && curpos<delta) add=-curpos;

/* check for other end */
if(add>0 && filesize-curpos<delta) add=filesize-curpos;

fseek(in,curpos+add,SEEK_SET);
}


/* try to work out freq from filename
 * entirely heuristic of course :-/
 * also sets frag buf sizes etc.
 */
void checkfreq(char *filename)
{
int tmp;

/* XXX diked out, it's too nasty */

freq=8000;

#ifdef GUESS_FREQ
/* XXX this sucks suitably unpleasant thingies */
if(strstr(filename,"11.gsm")!=NULL) freq=11000;
if(strstr(filename,"12.gsm")!=NULL) freq=12000;
if(strstr(filename,"13.gsm")!=NULL) freq=13000;
if(strstr(filename,"14.gsm")!=NULL) freq=14000;
if(strstr(filename,"15.gsm")!=NULL) freq=15000;
if(strstr(filename,"16.gsm")!=NULL) freq=16000;
if(strstr(filename,"17.gsm")!=NULL) freq=17000;
if(strstr(filename,"18.gsm")!=NULL) freq=18000;
if(strstr(filename,"19.gsm")!=NULL) freq=19000;
if(strstr(filename,"20.gsm")!=NULL) freq=20000;
if(strstr(filename,"21.gsm")!=NULL) freq=21000;
if(strstr(filename,"22.gsm")!=NULL) freq=22000;
if(strstr(filename,"32.gsm")!=NULL) freq=32000;
if(strstr(filename,"44.gsm")!=NULL) freq=44000;
#endif

tmp=freq;
frag_power=BASE_FRAG_POWER;
accum_bufsiz=BASE_ACCUM_BUFSIZ;

/* frag_power++, double accum_bufsiz, and halve tmp until tmp<=8000 */
while(tmp>8000 && accum_bufsiz<=MAX_ACCUM_BUFSIZ/2)
  {
  frag_power++;
  accum_bufsiz*=2;
  tmp/=2;
  }
}



/* play/navigate gsm file
 * returns non-zero if ok, zero on error
 */
int gsmplay()
{
FILE *in;
int out;
int quit=0;
int fifthsec=freq/160/5;	/* num of gsm frames which last 1/5 sec */
int sec15,onepcnt;		/* size of 15 sec and 1% in gsm frames */
int filesize;
int frag,physfreq;
int playing=1;

sgres=pic_incr=0;

checkfreq(filename);

/* open file, open audio, setup audio, create gsm handle */
if((in=fopen(filename,"rb"))==NULL) return(0);

if((out=open(AUDIO_DEV,O_WRONLY))<0)
  return(0);
else
  {
  /* use stereo if possible and pstereo chosen */
  ioctl(out,SNDCTL_DSP_STEREO,&pstereo);
  /* if stereo, will want larger frag */
  if(pstereo==1) frag*=2,frag_power++,accum_bufsiz*=2;
  
  /* setup frag */
  if(usefrag)
    {
    frag=0x20000|frag_power;
    ioctl(out,SNDCTL_DSP_SETFRAGMENT,&frag);
    }
  }

/* setup freq */
physfreq=freq;
ioctl(out,SNDCTL_DSP_SPEED,&physfreq);

if(pstereo)
  {
  int f;
  for(f=0;f<1024;f++)
    pstereobuf[f]=0;
  pstereopos=0;
  pstereobufsiz=(physfreq*psgap)/22000;
  }

if(!(gsmhndl=gsm_create())) return(0);

lastaccum=0;

filesize=getfilesize(in);

sec15=(15*freq)/160;
onepcnt=(filesize/100)/33;
if(onepcnt==0) onepcnt++;	/* always make "1%" at least one frame */

clearscreen();
drawheadfoot(filesize);
drawplace(in,filesize,playing);
stashcursor();
refresh();

/* move to start position */
fseek(in,start_frame*33,SEEK_SET);

while(!quit && sgres==0)
  {
  if(!playing)
    {
    /* not playing, insert a delay to avoid busy looping */
    usleep(200000);
    }
  else
    {
    /* it's playing, so use the playback itself for an (approx) 1/5 sec
     * delay. if it reaches the end, we're done unless
     * auto-repeating, in which case just rewind (i.e. leave it playing).
     */
    if(!playframes(in,out,fifthsec))
      {
      if(autorepeat && !tagview_mode)
        rewind(in);
      else
        {
        playing=0;
        quit=1;
        }
      }
    }
  
  /* update place-in-file bits */
  drawplace(in,filesize,playing);
  stashcursor();
  refresh();
  
  /* now check for any keys pressed, etc. */
  switch(readnbkey())
    {
    case 'h': relseek(in,filesize,-sec15*33); break;
    case 'l': relseek(in,filesize, sec15*33); break;
    case 'j': relseek(in,filesize,-onepcnt*33); break;
    case 'k': relseek(in,filesize, onepcnt*33); break;
    case 'r': rewind(in); break;
    case 'R': autorepeat=!autorepeat; break;
    case 's': playing=0; lastaccum=0; break;
    case 'p': playing=!playing; lastaccum=0; break;
    case 'N'-0x40:
      pic_incr=1;  sgres=1; break;
    case 'P'-0x40:
      pic_incr=-1; sgres=1; break;
    case RK_ENTER:
      pic_incr=1;  sgres=2; break;
    case 127: case 8:
      pic_incr=-1; sgres=2; break;
    case ' ':
      pic_incr=1;  sgres=3; break;
    case RK_ESC: case 'x':
      if(tagview_mode) tagview_mode=0;
      quit=1; sgres=1;
      break;
    }
  }

gsm_destroy(gsmhndl);
close(out);
fclose(in);
return(1);
}



int main(int argc,char *argv[])
{
int argsleft=init(argc,argv);

if(argsleft==1)
  {
  struct stat sbuf;
  
  strcpy(filename,argv[argc-1]);
  
  /* check if it's a dir */

  if(stat(filename,&sbuf)!=-1 && S_ISDIR(sbuf.st_mode))
    chdir(filename);	/* ok, it is, just change dir and carry on */
  else
    {
    /* one file specified; play it and quit */
    screenon(); gsmplay(); screenoff();
    exit(0);
    }
  }

if(argsleft>1)
  {
  /* multiple files specified; play them as a 'slideshow' */
  /* see filesel.c for play_multi() */
  screenon();
  play_multi(argc,argv,argsleft);
  screenoff();
  exit(0);
  }

/* otherwise, normal startup */

screenon();
filesel();
screenoff();

exit(0);
}
