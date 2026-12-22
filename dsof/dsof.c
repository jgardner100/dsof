#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

#include <sys/types.h>
#include <unistd.h>

#include <sys/types.h>
#include <sys/stat.h>

#include <fcntl.h>

#include "sof.h"
#include "byte.h"

PUBLIC int eof;

PRIVATE char *decode_object( int file);
PRIVATE off_t precedent[MAX_OBJ];
PRIVATE int obj_ptr;
PRIVATE int tab_level;
PRIVATE int verbose;

PRIVATE char *decode_symbol( int file)
{
	long len;
	int x;
	static char ret_str[512];

	len = read_xlong( file);

	len = len >= sizeof( ret_str) ? sizeof( ret_str) - 1 : len;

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
	unsigned char c;

	len = read_xlong( file);

	if( verbose)
		printf( "'");
	for( x = 0; x < (len/2); x++)
	{
		c = read_halfword( file) & 0xff;
		if( verbose)
			printf( "%c", c);
	}
	if( verbose)
		printf( "'");
}

PRIVATE void decode_frame( int file)
{
	long count;
	int i, c, id, x;
	off_t curr;
	char **attrib_list, *str;
	unsigned long date;

	tab_level++;

	if( verbose)
	{
		for( x = 0; x < tab_level; x++)
			printf( "    ");
		printf( "frame: {\n");
	}

	count = read_xlong( file);

	attrib_list = (char **)malloc( sizeof( char *) * count);

	for( i = 0; i < count; i++)
		attrib_list[i] = strdup( decode_object( file));

	for( i = 0; i < count; i++)
	{
		if( verbose)
		{
			for( x = 0; x < (tab_level+1); x++)
				printf( "    ");
			printf( "(%s:", attrib_list[i]);
		}

		str = decode_object( file);

		if( verbose)
		{
			if( str[0] != '\0')
				if( strcmp( attrib_list[i], "_modTime") == 0)
				{
					printf( "%s", str);
					date = atoi( str);
					printf( " %d",
						((date - 47510208) / 60480)
					);
				}
				else
				{
					/* printf( "%s |%s|", str, attrib_list[i]); */
					printf( "%s", str);
				}
			printf( ")\n");
		}

		free( attrib_list[i]);
	}

	free( attrib_list);

	if( verbose)
	{
		for( x = 0; x < tab_level; x++)
			printf( "    ");
		printf( "}\n");
	}

	tab_level--;
}

PRIVATE void decode_immediate( int file)
{
	long val;

	val = read_xlong( file);

	if( verbose)
	{
		if( (val & 3) == 0)
			printf( "%ld", (long)(val >>2));
		else if( (val & 0xf) == 6)
			printf( "%d", (int)(val >> 4) & 0xffff);
		else if( val == 0x1A)
			printf( "TRUE");
		else if( val == 2)
			printf( "NIL");
		else if( (val & 3) == 3)
			printf( "Magic Ptr=%lx", val);
		else
		{
			if( eof)
				perror( "read");
			printf( "unknown immediate=%lx", val);
		}
	}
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
	int fd, ver, o_verbose;
	char fname[64];
	unsigned char byte;
	off_t loc;

	if( verbose)
		printf( "\nlarge_binary_start\n");

	decode_object( file); /* class */

	compressed = read_byte( file);
	if( verbose)
	{
		printf( "compressed=");
		if( compressed != 0)
			printf( "yes\n");
		else
			printf( "no\n");
	}

	data_len = read_long( file);
	name_len = read_long( file);
	param_len = read_long( file);
	ignore = read_long( file);

	if( verbose)
		printf( "data len=%ld\n", data_len);

	if( verbose)
		printf( "name len=%ld '", name_len);
	for( i = 0; i < name_len; i++)
	{
		byte = read_byte( file);
		if( verbose)
			printf( "%c", byte);
	}
	if( verbose)
		printf( "'\n");

	if( verbose)
		printf( "param len=%ld '", param_len);
	for( i = 0; i < param_len; i++)
	{
		byte = read_byte( file);
		if( verbose)
			printf( "%x ", byte);
	}
	if( verbose)
		printf( "'\n");

	if( data_len > 0)
	{

		if( verbose)
			printf( "flattened=");
	        /* if( (ver = read_byte( file)) != kVersion) /* not flattened */
	        if( 1)
		{
			if( verbose)
				printf( "no\n");

			sprintf( fname, "file%d", fno++);
			fd = open( fname, O_WRONLY | O_CREAT | O_TRUNC, 0666);
			if( fd < 0)
			{
				perror( "open");
				printf( "%s\n", fname);
				return;
			}

			printf( "data='\n");
			for( i = 0; i < data_len-1; i++)
			{
				byte = (int)read_byte( file);
				write( fd, &byte, 1);
				printf( "%d ", (int)byte);
			}
			printf( "'\n");

			close( fd);

		} else { /* maybe a flattened obj */

			if( verbose)
				printf( "yes\n");

			loc = lseek( file, 0, SEEK_CUR);
			o_verbose = verbose;
			verbose = 1;
	
			while( lseek(file,0,SEEK_CUR) < (loc+(data_len-1)) )
				decode_object( file);
	
			verbose = o_verbose;
		}
	}

	if( verbose)
		printf( "large_binary_end\n");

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
		if( verbose)
			printf( "%x ", (int)byte);
	}
}

PRIVATE void decode_plain_array( int file)
{
	long count;
	int i;

	count = read_xlong( file);

	for( i = 0; i < count; i++)
	{
		if( verbose && i != 0)
			printf( ", ");
		decode_object( file); /* slots */
	}
}

PRIVATE void decode_unicode( int file)
{
	int byte;

	byte = (int)read_byte( file);
	byte = (int)read_byte( file);

	if( verbose)
		printf( "%c", byte);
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
			if( verbose)
				printf( "[\n");
			decode_array( file);
			if( verbose)
				printf( "]\n");
			break;
		case kPlainArray:
			if( verbose)
				printf( "[ ");
			decode_plain_array( file);
			if( verbose)
				printf( "] ");
			break;
		case kImmediate:
			decode_immediate( file);
			break;
		case kNIL:
			if( verbose)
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
		case kUnicodeCharacter:
			decode_unicode( file);
			break;
		case kLargeBinary:
			if( verbose)
				printf( "large binary: ");
			decode_large_binary( file);
			break;
		default:
			printf( "Unknown token dec=%d hex=%x\n", token, token);
			printf( "char=[%c] oct=%o\n", (char)token, token);
			printf( "pos (hex)=%lx\n", lseek( file, 0, SEEK_CUR));
			printf( "pos (dec)=%ld\n", lseek( file, 0, SEEK_CUR));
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
	int i;
	struct stat stat_buf;
	off_t loc;

	if (argc < 2)
	{
		fprintf (stderr, "Usage: %s file\n", argv[0]);
		exit (1);
	}

	verbose = 0;
	for( i = 1; i < argc; i++)
		if( argv[i][0] == '-')
		{
			verbose = 1;
		}
		else
		{
			stat( argv[i], &stat_buf);
			if ((fd = open( argv[i], O_RDONLY)) <= 0)
			{
				perror( argv[i]);
				exit (1);
			}
		}

	if( read_byte( fd) != kVersion)
	{
		fprintf( stderr, "Bad version\n");
		exit(1);
	}

	eof = obj_ptr = 0;
	tab_level = -1;

	while( (loc = lseek( fd, 0, SEEK_CUR)) < stat_buf.st_size)
	{
		decode_object( fd);
		loc = lseek( fd, 0, SEEK_CUR);
/*
		printf( "OBJECT DONE loc = %lx %lx\n", 
					loc,
					stat_buf.st_size
		);
*/
	}

	close (fd);
}
