# makefile for zgsmplay
#
# note that you need an ANSI C compiler;
# gcc is easiest if you've got it or can get it
CC=cc

# set to where you have the GSM source (should be precompiled)
GSMROOT=./gsm-1.0-pl7

# optimisation flags for Linux/gcc, hack as required
OPTOPT=-O2

# debug options, comment out if not using gcc
#DEBUGOPT=-Wall

# any extra include dir args required (e.g. -I/usr/include/ncurses for
# older versions of ncurses)
#INCOPT=-I/usr/include/ncurses

# uncomment if you're using a curses that doesn't correctly handle
# drawing the last character on the screen (i.e. BSD curses).
#BOGUSOPT=-DBOGUS_CURSES

# if using ncurses (e.g. on Linux):
CURSESLIBS=-lncurses

# bsd-derived is usually:
#CURSESLIBS=-lcurses -ltermcap

# sysv-derived is usually:
#CURSESLIBS=-lcurses -lterminfo

# the compression ratio of gsm (for 8-bit) is 160/33, i.e. 4.848484...
# using this limits the maximum size of gsm where the position in
# the file can be accurately displayed to:
#  (2^32-1)/160 = 26843545 bytes, or  4.519 hours at 8kHz.
# however, a reasonable approximation to the ratio is 63/13, which
# gives 4.846154. this means accurate display is possible for files
# up to:
#  (2^32-1)/63  = 68174084 bytes, or 11.477 hours at 8kHz.
#
# (note that this only affects the time display - the `bar' and frame
# count are always accurate.)
#
# though most people won't need this, it's only 0.05% inaccurate,
# (that's 1.8 seconds per hour) so I enable it by default. I
# recommend you leave it enabled unless you have a good reason
# to disable it.
#
APRXOPT=-DAPPROX_RATIO

# change these if needed - they're used by 'make install'
BINDIR=/usr/bin
MANDIR=/usr/man/man1

# don't edit below this line
#--------------------------------------------------------

CFLAGS=$(OPTOPT) $(DEBUGOPT) $(INCOPT) $(BOGUSOPT) $(APRXOPT) -I$(GSMROOT)/inc

LIBS=$(CURSESLIBS) $(GSMROOT)/lib/libgsm.a

OBJS=zgsmplay.o filesel.o readnbkey.o

all: zgsmplay

zgsmplay: $(OBJS)
	$(CC) $(CFLAGS) -o zgsmplay $(OBJS) $(LIBS)

install: zgsmplay
	install -s -m 511 zgsmplay $(BINDIR)
	install -m 444 zgsmplay.1 $(MANDIR)

clean:
	$(RM) *.o *~ zgsmplay
