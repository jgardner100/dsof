#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include <sys/types.h>
#include <unistd.h>

#include <fcntl.h>

#define kImmediate		0
#define kCharacter		1
#define kUnicodeCharacter	2
#define kBinaryObject		3
#define kArray			4
#define kPlainArray		5
#define kFrame			6
#define kSymbol			7
#define kString			8
#define kPrecedent		9
#define kNIL			10
#define kSmallRect		11
#define kLargeBinary		12

#define kVersion		2

#define MAX_OBJ 100

#define PUBLIC
#define PRIVATE static

PRIVATE char *decode_object( int file);
PRIVATE off_t precedent[MAX_OBJ];
PRIVATE int obj_ptr;
PRIVATE int eof;
PRIVATE int tab_level;

PRIVATE unsigned char read_byte( int file)
{
        unsigned char c;

        if( read( file, &c, 1) == 0)
		eof = 1;

        return c;
}

PRIVATE int read_halfword( int file)
{
        unsigned char str[2];
        int ret;
 
        read( file, str, 2);
 
        ret = (int)(str[0] << 8) | (int)str[1];

        return ret;
}

PRIVATE long read_long( int file)
{
        unsigned char str[4];
        long ret;
 
        read( file, str, 4);
 
        ret = (long)(str[0] << 24) | (long)(str[1] << 16) |
                        (long)(str[2] << 8) | str[3];

        return ret;
}

PRIVATE long read_xlong( int file)
{
	unsigned int c;
	long retval;

	c = read_byte( file);

	if( c == 0xff)
		retval = read_long( file);
	else
		retval = c;

	return retval;
}

PRIVATE char *decode_symbol( int file)
{
	long len;
	int x;
	static char ret_str[512];

	len = read_xlong( file);

	for( x = 0; x < len; x++)
	{
		ret_str[x] = read_byte( file);
	}
	ret_str[x] = '\0';

	return ret_str;
}

PRIVATE void decode_string( int file)
{
	long len;
	int x;

	len = read_xlong( file);

	printf( "'");
	for( x = 0; x < (len/2); x++)
		printf( "%c", (char)read_halfword( file));
	printf( "'");
}

PRIVATE void decode_frame( int file)
{
	long count;
	int i, c, id, x;
	off_t curr;
	char **attrib_list, *str;

	tab_level++;

	for( x = 0; x < tab_level; x++)
		printf( "    ");
	printf( "frame: {\n");

	count = read_xlong( file);

	attrib_list = (char **)malloc( sizeof( char *) * count);

	for( i = 0; i < count; i++)
		attrib_list[i] = strdup( decode_object( file));

	for( i = 0; i < count; i++)
	{
		for( x = 0; x < (tab_level+1); x++)
			printf( "    ");
		printf( "(%s:", attrib_list[i]);
		str = decode_object( file);
		if( str[0] != '\0')
			printf( "%s", str);
		printf( ")\n");
		free( attrib_list[i]);
	}

	free( attrib_list);

	for( x = 0; x < tab_level; x++)
		printf( "    ");
	printf( "}\n");

	tab_level--;
}

PRIVATE void decode_immediate( int file)
{
	long val;

	val = read_xlong( file);

	if( (val & 3) == 0)
		printf( "%d", (int)(val >>2));
	else if( (val & 0xf) == 6)
		printf( "%d", (int)(val >> 4) & 0xffff);
	else if( val == 0x1A)
		printf( "TRUE");
	else if( val == 2)
		printf( "NIL");
	else if( (val & 3) == 3)
		printf( "Magic Ptr=%lx", val);
	else
		printf( "unknown immediate=%lx", val);
}

PRIVATE void decode_array( int file)
{
	long count;
	int i;

	count = read_xlong( file);

	decode_object( file); /* class */

	for( i = 0; i < count; i++)
		decode_object( file); /* slots */
}

PRIVATE void decode_large_binary( int file)
{
	int i, compressed;
	long data_len, name_len, param_len, ignore;
	static int fno = 0;
	int fd;
	char fname[64];
	unsigned char byte;

	decode_object( file); /* class */

	if( (compressed = read_byte( file)) != 0)
		printf( "compressed=%d\n", compressed);
	else
		printf( "not compressed=%d\n", compressed);

	data_len = read_long( file);
	name_len = read_long( file);
	param_len = read_long( file);
	ignore = read_long( file);

	printf( "name len=%ld ", name_len);
	for( i = 0; i < name_len; i++)
		printf( "%c", read_byte( file));
	printf( "'\n");

	printf( "param len=%ld ", param_len);
	for( i = 0; i < param_len; i++)
		printf( "%x ", read_byte( file));
	printf( "'\n");

	sprintf( fname, "file%d", fno++);
	fd = open( fname, O_WRONLY|O_CREAT);
	if( fd < 0)
	{
		perror( "open");
		printf( "%s\n", fname);
	}
	for( i = 0; i < data_len; i++)
	{
		byte = (int)read_byte( file);
		write( fd, &byte, 1);
		printf( "%d ", (int)byte);
	}
	close( fd);
	printf( "'\n");
}

PRIVATE void decode_binary( int file)
{
	long count;
	int i, byte;

	count = read_xlong( file);

	decode_object( file); /* class */

	for( i = 0; i < count; i++)
	{
		byte = (int)read_byte( file);
		printf( "%x ", (int)byte);
	}
}

PRIVATE void decode_plain_array( int file)
{
	long count;
	int i;

	count = read_xlong( file);

	for( i = 0; i < count; i++)
		decode_object( file); /* slots */
}

PRIVATE char *do_object( int file, int token)
{
	char *ret_str;

	ret_str = "";
	switch( token)
	{
		case kBinaryObject:
			decode_binary( file);
			break;
		case kArray:
			printf( "[\n");
			decode_array( file);
			printf( "]\n");
			break;
		case kPlainArray:
			printf( "plain array [\n");
			decode_plain_array( file);
			printf( "]\n");
			break;
		case kImmediate:
			decode_immediate( file);
			break;
		case kNIL:
			printf( "NIL");
			break;
		case kFrame:
			decode_frame( file);
			break;
		case kSymbol:
			ret_str = decode_symbol( file);
			break;
		case kString:
			decode_string( file);
			break;
		case kLargeBinary:
			printf( "large binary: ");
			decode_large_binary( file);
			break;
		default:
			printf( "Unknown token %d\n", token);
			exit(1);
	}

	return ret_str;
}

PRIVATE char *decode_object( int file)
{
	int token;
	long id;
	off_t curr;
	char *ret_str;

	precedent[obj_ptr] = lseek( file, 0, SEEK_CUR);
	token = read_byte( file);

	if( eof)
		return;

	switch( token)
	{
		case kPrecedent:
			id = read_xlong( file);
			curr = lseek( file, 0, SEEK_CUR);
			lseek( file, precedent[id], SEEK_SET);
			if( curr < 0)
			{
				perror( "lseek");
				exit(1);
			}

			token = read_byte( file);
			ret_str = strdup( do_object( file, token));
			lseek( file, curr, SEEK_SET);
			break;
		case kImmediate:
			ret_str =  do_object( file, token);
			break;
		default:
			obj_ptr++;

			ret_str = do_object( file, token);
			break;
	}

	return ret_str;
}

PUBLIC int main( int argc, char *argv[])
{
	int fd;

	if (argc < 2)
	{
		fprintf (stderr, "Usage: %s file\n", argv[0]);
		exit (1);
	}

	if ((fd = open(argv[1], O_RDONLY)) <= 0)
	{
		perror ("open");
		exit (1);
	}

	if( read_byte( fd) != kVersion)
	{
		fprintf( stderr, "Bad version\n");
		exit(1);
	}

	eof = obj_ptr = 0;
	tab_level = -1;
	decode_object( fd);

	close (fd);
}
