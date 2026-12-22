#include <stdio.h>

#define POINTER(a) ((ntohl(a)&3)==1)
#define SIZE(a) (ntohl(a)>>8)
#define ISSLOTTED(a) (ntohl(a)&1==1)
#define SLOTNUM(a) (a/4-3)
#define RELOCATE(a,b) (a=htonl(ntohl(a)+rel))
#define ALIGN(a) (a%pad==0?0:pad-a%pad)

relocate(long rel, unsigned long *data, unsigned long size) {
	unsigned long i=0;
	unsigned long cursize;
	unsigned long slot;
	int pad=8;

	if(ntohl(data[i+1])==1)
		pad=4;
	
//	fprintf(stderr,"relocating by %ld, pad=%d\n",rel,pad);

	while(i<size/4) {
		cursize = SIZE(data[i]);
//		fprintf(stderr,"i=%d, currsize=%d\n",i,cursize);
		if(POINTER(data[i+2])) 
			RELOCATE(data[i+2],rel);
		if(ISSLOTTED(data[i])) {
			for(slot=0;slot<SLOTNUM(cursize);slot++)
				if(POINTER(data[i+3+slot]))
					RELOCATE(data[i+3+slot],rel);
		}
		cursize+=ALIGN(cursize);
		i+=cursize/4;
	}
}
