/*
 * dumpsof.c
 *
 * Dumps Newton Streamed Object Format files
 *
 * as per Newton Format Spec document version 1.1
 *
 * Author: Vladimir Vukicevic <vladimir@intrepid.com>
 *
 * 04 April 1998				Version 1.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/types.h>
#include <sys/mman.h>

#include <sys/stat.h>
#include <fcntl.h>

#include <ctype.h>

/* for htons/ntohs etc. */
#include <netinet/in.h>

/* object defines */
#define kImmediate			0
#define kCharacter			1
#define kUnicodeCharacter	2
#define kBinaryObject		3
#define kArray				4
#define kPlainArray			5
#define kFrame				6
#define kSymbol				7
#define kString				8
#define kPrecedent			9
#define kNIL				10
#define kSmallRect			11
#define kLargeBinary		12


#define kCurrentVersionNumber	0x02

void DumpObjectAtPtr(int rp);
void DumpUnicodeStringAtPtr(long rl);
void DumpLargeBinaryAtPtr();
long readlong();
unsigned short readshort();
long readxlong();

unsigned char *mapbase, *curptr;

unsigned char *precedent[2048];
unsigned int nextprecedent = 0;

int main(int argc, char **argv)
{
  int fd;
  struct stat st;
  int i;
  unsigned long curOffset;

  if (argc < 2) {
    fprintf (stderr, "Usage: %s file\n", argv[0]);
    exit (1);
  }

  if (stat (argv[1], &st) < 0) {
    perror ("stat");
    exit (1);
  }

  if ((fd = open(argv[1], O_RDONLY)) <= 0) {
    perror ("open");
    exit (1);
  }

  mapbase = mmap (NULL, st.st_size, PROT_READ, MAP_SHARED, fd, 0);

  if (mapbase == NULL) {
    perror ("mmap");
    exit (1);
  }

  curptr = mapbase;

  if (*(unsigned char *)curptr != kCurrentVersionNumber) {
	  fprintf (stderr,
			   "Warning: Version number mismatch, expected %d, got %d\n",
			   kCurrentVersionNumber, *(unsigned char *)curptr);
  }

  curptr++;
  
  DumpObjectAtPtr(0);
  
  munmap (mapbase, st.st_size);
  close (fd);
}

int recursivecall = -1;

void DumpObjectAtPtr(int rp)
{
	unsigned char otype;
	long l, rl;
	long a, ra;
	unsigned char c;
	unsigned short s, rs;

	unsigned char buf[257];
	
	int i, j, ictr;
	
	otype = *curptr++;

	recursivecall++;
#define INDENT() for (ictr = 0; ictr < recursivecall; ictr++) printf (" ") 
	
	switch (otype) {
	case kImmediate:
		rl = readxlong();
			INDENT();
		if ((rl & 3) == 0) {
			printf ("kImmediate integer: 0x%08x %d\n", rl >> 2, rl >> 2);
		} else if ((rl & 0xF) == 6) {
			printf ("kImmediate character: 0x%04x '%c'\n", (rl >> 4) & 0xFFFF,
					(rl >> 4) & 0x00FF);
		} else if (rl == 0x1A) {
			printf ("kImmediate TRUE\n");
		} else if (rl == 2) {
			printf ("kImmediate NIL\n");
		} else if ((rl & 3) == 3) {
			printf ("kImmediate magicptr 0x%08x\n", rl >> 2);
		} else {
			printf ("kImmediate 0x%08x UNKNOWN!\n", rl);
		}
		
		break;
	case kCharacter:
		c = *curptr++;
		INDENT();
		printf ("kCharacter 0x%02x '%c'\n", c, c);

		break;
	case kUnicodeCharacter:
		rs = readshort();
		INDENT();
		printf ("kUnicodeCharacter 0x%04x '%c'\n'", rs, rs & 0xff);

		break;
	case kBinaryObject:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		rl = readxlong();
		
		INDENT();
		printf ("kBinaryObject class [len %d]: ", rl);
		DumpObjectAtPtr(0);	/* print class */

		INDENT();
		printf ("| data: ");
		for (i = 0; i < rl; i++) {
			printf ("%02x", *curptr++);
		}
		printf ("\n");
		break;
	case kArray:
	case kPlainArray:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		rl = readxlong();
		INDENT();
		if (otype == kArray) {
			printf ("kArray [%d objects], class: ", rl);
			DumpObjectAtPtr(0);
		} else {
			printf ("kPlainArray [%d objects]\n", rl);
		}

		for (i = 0; i < rl; i++) {
			INDENT();
			printf ("| %d: ", i);
			DumpObjectAtPtr(0);
		}

		break;
	case kFrame:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		ra = readxlong();

		INDENT();
		printf ("kFrame [%d slots]\n", ra);
		INDENT();
		printf ("| slot names:\n");
		for (i = 0; i < ra; i++) {
			INDENT();
			printf ("| %d -> ", i, buf);
			DumpObjectAtPtr(0);
		}

		INDENT();
		printf ("| slot values:\n");
		for (i = 0; i < ra; i++) {
			INDENT();
			printf ("| %d: ", i);
			DumpObjectAtPtr(0);
		}

		break;
	case kSymbol:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		rl = readxlong();
		if (rl > 0xff) {
			INDENT();
			printf ("Warning! kSymbol real length %d too long for buf\n", rl);
			strncpy (&buf[0], curptr, 0xff);
			buf[256] = 0;
		} else {
			strncpy (&buf[0], curptr, rl);
			buf[rl] = 0;
		}
		curptr += rl;
		INDENT();
		printf ("kSymbol '%s'\n", buf);
		break;
	case kString:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		rl = readxlong();
		INDENT();
		printf ("kString ");
		DumpUnicodeStringAtPtr(rl);
		break;
	case kPrecedent:
		rl = readxlong();
		if (rl >= nextprecedent) {
			INDENT();
			printf ("oops! kPrecedent referred to invalid number %d\n", rl);
		} else {
			unsigned char *optr = curptr;
			curptr = precedent[rl];
			INDENT();
			printf ("[kPrecedent %d] ", rl);
			DumpObjectAtPtr(1);
			/*			printf ("[kPrecedent %d done]\n", rl-1); */
			curptr = optr;
		}
		break;
	case kNIL:
		INDENT();
		printf ("kNIL\n");
		break;
	case kSmallRect:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		INDENT();
		printf ("kSmallRect [");
		c = *curptr++;
		printf ("%d, ", c);
		c = *curptr++;
		printf ("%d, ", c);
		c = *curptr++;
		printf ("%d, ", c);
		c = *curptr++;
		printf ("%d]\n", c);

		break;
	case kLargeBinary:
		/* precedent */
		if (!rp) precedent[nextprecedent++] = curptr-1;

		DumpLargeBinaryAtPtr();
		break;
	default:
		INDENT();
		printf ("Warning: Unknown otype: %d\n", otype);
		break;
	}

	recursivecall--;
}

void DumpLargeBinaryAtPtr()
{
	long l, rl;
	long a, ra;
	long b, rb;
	unsigned char c, d;
	char buf[257];
	long i;

	int ictr;

	INDENT();
	printf ("kLargeBinary class: ");
	DumpObjectAtPtr(0);
	if (*curptr++) {
		INDENT();
		printf ("| Object compressed\n");
	}

	rl = readlong();
	ra = readlong();
	rb = readlong();

	readlong();					/* 0 long */
	if (ra) {
		if (ra > 256) {
			strncpy(&buf[0], curptr, 256);
			buf[256] = 0;
		} else {
			strncpy(&buf[0], curptr, ra);
			buf[ra] = 0;
		}

		curptr += ra;
		INDENT();
		printf ("| Compander name: %d '%s'\n", ra, buf);
	}

	if (rb) {
		INDENT();
		printf ("| Compander params length %d\n", rb);
		curptr += rb;
	}

	INDENT();
	printf ("| Data [%d bytes]: \n", rl);
	for (i = 0; i < rl; i++) {
		if (i % 38 == 0) printf ("\n");
		printf ("%02x", *curptr++);
	}

	printf ("\n");
}


void DumpUnicodeStringAtPtr (long len)
{
	int i;
	unsigned short s, rs;

	for (i = 0; i < len; i++) {
		rs = readshort();
		if (s & 0x00ff != 0) {
			printf ("#%04x", s);
		} else if (s >> 8 == '#') {
			printf ("##", s);
		} else {
			printf ("%c", s >> 8);
		}
	}

	printf ("\n");
}

long readlong()
{
	long l;
	long a, b, c, d;

	a = *curptr++;
	b = *curptr++;
	c = *curptr++;
	d = *curptr++;

	l = (a << 24) | (b << 16) | (c << 8) | d;

	/*	return ntohl(l); */
	return l;
}

unsigned short readshort()
{
	unsigned short s;
	unsigned short a, b;

	a = *curptr++;
	b = *curptr++;

	s = (a << 8) | b;

	/*	return ntohs(s); */
	return s;
}

long readxlong()
{
	unsigned char c;
	long rl;
	
	c = *curptr++;
	if (c != 0xff) {
		rl = c;
	} else {
		rl = *((long *)curptr)++;
		/*		rl = ntohl(l); */
	}

	return rl;
}

