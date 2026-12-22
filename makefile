CC=cc
CFLAGS=-g

all:	dasm

dasm:	dasm.o
	$(CC) $(CFLAGS) -o dasm dasm.o

install: dasm
	cp dasm ${HOME}/bin
	chmod 0700 ${HOME}/bin/dasm

clean:
	rm -f *.o *% core dasm
