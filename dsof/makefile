CC=cc
CFLAGS=-g

all:	dsof sof

dsof:	dsof.o byte.o
	$(CC) $(CFLAGS) -o dsof dsof.o byte.o

sof:	sof.o lex.o
	$(CC) $(CFLAGS) -o sof sof.o lex.o

install: dsof
	cp dsof ${HOME}/bin
	chmod 0700 ${HOME}/bin/dsof

clean:
	rm -f *.o *% core dsof sof

sof.o:	sof.c sof.h lex.h
dsof.o:	dsof.c byte.h sof.h
