/*    
    pkgs - tool for splitting Newton packages into parts
    Copyright (C) 1998 Filip R. Zawadiak <philz@silesia.linux.org.pl>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

#include <stdio.h>
#include "package.h"

main(int argc, char *argv[]) {
	char buf[1024*256];
	FILE* f = fopen(argv[1],"r");
	FILE* p;
	int parts;
	int i;
	int flags;
	struct PackageDirectory *pd=(struct PackageDirectory*)buf;
	struct PartEntry *pe;
	struct RelocationHeader *rh;
	char *data;
	char name[32];
	char type[5]= {0,0,0,0,0};

	fread(buf,sizeof(buf),1,f);

	flags=ntohl(pd->flags);

	pe = (struct PartEntry*)(buf+sizeof(struct PackageDirectory));
	rh = (struct RelocationHeader*)(buf+ntohl(pd->directorySize));
	data = buf + ntohl(pd->directorySize);

	parts=ntohl(pd->numParts);
	printf("flags: 0x%x\n",flags);
	printf("%d parts\n",parts);
	
	if(flags&kRelocationFlag) {
		printf("%d rel entries\n",ntohl(rh->numEntries));
		printf("rel size %d\n", ntohl(rh->relocationSize));
		data += ntohl(rh->relocationSize);
	}

	for(i=0;i<parts;i++) {
		memcpy(type, &pe[i].type,4);
		sprintf(name,"p%d%s",i,type);
		p = fopen(name,"w+");
		printf("part %d, flags %x, type '%s'\n",i,ntohl(pe[i].flags),type);
		if(ntohl(pe[i].flags)&kNOSPart)
			relocate(-(data-buf+ntohl(pe[i].offset)),data+ntohl(pe[i].offset),ntohl(pe[i].size));
		fwrite(data+ntohl(pe[i].offset),ntohl(pe[i].size),1,p);
		fclose(p);
	}
}

