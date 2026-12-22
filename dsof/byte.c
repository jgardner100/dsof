#include <stdio.h>
#include <fcntl.h>

#include "sof.h"
#include "byte.h"

PUBLIC unsigned char read_byte( int file)
{
        unsigned char c;

        if( read( file, &c, 1) == 0)
	{
		perror( "READ");
		eof = 1;
		return kUnknown;
	}

        return c;
}

PUBLIC int read_halfword( int file)
{
        unsigned char str[2];
        int ret;
 
        if( read( file, str, 2) == 0)
	{
		perror( "READ");
		eof = 1;
		return kUnknown;
	}
 
        ret = (int)(str[0] << 8) | (int)str[1];

        return ret;
}

PUBLIC long read_long( int file)
{
        unsigned char str[4];
        long ret;
 
        if( read( file, str, 4) == 0)
	{
		perror( "READ");
		eof = 1;
		return kUnknown;
	}
 
        ret = (long)(str[0] << 24) | (long)(str[1] << 16) |
                        (long)(str[2] << 8) | str[3];

        return ret;
}

PUBLIC long read_xlong( int file)
{
	unsigned int c;
	long retval;

	c = read_byte( file);
	if( eof)
		return kUnknown;

	if( c == 0xff)
		retval = read_long( file);
	else
		retval = c;

	return retval;
}
