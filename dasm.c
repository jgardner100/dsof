#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>

#define MAXDUP	(24*1024)
#define MAXPART 128
#define MAXREF (1024*32)
#define MAXARGS 128

#define min(a,b) ((a>b)?b:a)
#define max(a,b) ((a>b)?a:b)

#define kAutoRemoveFlag 0x80000000
#define kCopyProtectFlag 0x40000000
#define kNoCompressFlag 0x10000000
#define kRelocationFlag 0x04000000
#define kUseFasterCompressionFlag 0x02000000

#define BINARY_OBJ	0x0
#define ARRAY_OBJ	0x1
#define FRAME_OBJ	0x2
#define UNKNOWN_OBJ	0x3
#define INTEGER		0x4
#define POINTER		0x5
#define CHARACTER	0x6
#define SPECIAL		0x7
#define MAGIC		0x8
#define UNKNOWN_REF	0x9

#define CLASS_SYMBOL	0x55552

typedef unsigned long ULong;
typedef unsigned int UShort;
typedef unsigned char UByte;

typedef struct {
	int offset;
	int len;
} InfoRef;

char *arg_frame[MAXARGS];

typedef struct {
	ULong reserved1;
	ULong flags;
	ULong version;
	InfoRef copyright;
	InfoRef name;
	ULong size;
	ULong date;
	ULong reserved2;
	ULong reserved3;
	ULong dir_size;
	ULong num_part;
} PACK_DIR;

typedef struct {
	ULong offset;
	ULong size;
	ULong size2;
	ULong type;
	ULong reserved1;
	ULong flags;
	InfoRef info;
	ULong reserved2;
} PART;

typedef struct {
	ULong reserved;
	ULong reloactionSize;
	ULong pageSize;
	ULong numEntries;
	ULong baseAddress;
} RELOC_HDR;

typedef struct {
	UShort pageNumber;
	UShort offsetCount;
} RELOC_SET;

typedef struct {
	ULong size;
	ULong offset;
	UByte flags;
	ULong class;
	int num_ref;

	union {
		ULong *ref;
		UByte *data;
	} u;

} OBJECT;

ULong dups[MAXDUP];
int dup_ptr = 0;

int dump_object( int file, OBJECT *object, int follow, char *parent, int base);

int insert_dup( ULong offset)
{
	int i;

	for( i = 0; i < dup_ptr; i++)
	{
		if( dups[i] == offset)
			return 1;
	}

	if( dup_ptr < (MAXDUP - 1))
		dups[dup_ptr++] = offset;
	else
		fprintf( stderr, "dup table full\n");

	return 0;
}

int check_sig( int file, unsigned char check_sig[])
{
        unsigned char sig[12];
        int count;
        int i;

        read( file, sig, 8);

        for( i = 0; i < 4; i++)
                if( sig[i] != check_sig[i])
                        return 0;

	return 1;
}

char *unicode( char *unic, int ulen)
{
	static char str[256];
	int len;
	int i;

	len = min( ulen, 127)/2;

	for( i = 0; i < len; i++)
		str[i] = unic[(i*2)+1];
	str[i] = '\0';

	return str;
}

char *do_flags( ULong flag)
{
	static char ret_str[256];

	ret_str[0] = '\0';

	if( flag & kAutoRemoveFlag)
		strcat( ret_str, " kAutoRemoveFlag");

	if( flag & kCopyProtectFlag)
		strcat( ret_str, " kCopyProtectFlag");

	if( flag & kNoCompressFlag)
		strcat( ret_str, " kNoCompressFlag");

	if( flag & kRelocationFlag)
		strcat( ret_str, " kRelocationFlag");

	if( flag & kUseFasterCompressionFlag)
		strcat( ret_str, " kUseFasterCompressionFlag");

	return ret_str;
}

int read_pack_hdr( int file)
{
        static unsigned char new[] = "package1";
        static unsigned char old[] = "package0";

	if( check_sig( file, new) != 0)
		return 2;

	if( check_sig( file, old) != 0)
		return 1;

	return 0;
}


unsigned char read_byte( int file)
{
	unsigned char c;

	read( file, &c, 1);

	return c;
}

int read_short( int file)
{
	unsigned char str[2];
	int ret;

	read( file, str, 2);

	ret = (int)(str[0] << 8) | (int)str[1];

	return ret;
}

ULong read_three( int file)
{
	unsigned char str[3];
	ULong ret;

	read( file, str, 3);

	ret = (ULong)(str[0] << 16) | (ULong)(str[1] << 8) | (ULong)str[2];

	return ret;
}

long read_ulong( int file)
{
	unsigned char str[4];
	long ret;

	read( file, str, 4);

	ret = (long)(str[0] << 24) | (long)(str[1] << 16) | 
			(long)(str[2] << 8) | str[3];

	return ret;
}

int write_ulong( int file, unsigned long value)
{
	unsigned char str[4];
	long ret;


	str[3] = (unsigned char)(value & 0xff);
	str[2] = (unsigned char)((value >> 8) & 0xff);
	str[1] = (unsigned char)((value >> 16) & 0xff);
	str[0] = (unsigned char)((value >> 24) & 0xff);

	return write( file, str, 4);
}

read_infor( int file, InfoRef *i)
{
	i->offset = read_short( file);
	i->len = read_short( file);
}

int get_obj_type( int type)
{
	if( (type & 0xfc) == 64)
	{
		if( (type & 0x03) == 0x0)
			return BINARY_OBJ;
	
		if( (type & 0x03) == 0x1)
			return ARRAY_OBJ;
	
		if( (type & 0x03) == 0x3)
			return FRAME_OBJ;

	}

	return UNKNOWN_OBJ;
}

int get_ref_type( int type)
{
	if( (type & 0x03) == 0x0)
		return INTEGER;

	if( (type & 0x03) == 0x1)
		return POINTER;

	if( (type & 0x04) == 0xa)
		return CHARACTER;

	if( (type & 0x03) == 0x2)
		return SPECIAL;

	if( (type & 0x03) == 0x3)
		return MAGIC;

	return UNKNOWN_REF;
}

OBJECT *free_obj( OBJECT *object)
{

	if( object == NULL)
		return;

	switch( get_obj_type( object->flags))
	{
	case BINARY_OBJ:
		free( object->u.data);
		break;
	default:
		free( object->u.ref);
	}

	free( object);

	return NULL;
}

OBJECT *read_object( int file, ULong offset)
{
	OBJECT *object;
	int num_ref, i;

	if( offset == 1 || offset == 3 || offset > (1024 * 1024))
		return NULL;

	object = (OBJECT *)malloc( sizeof( OBJECT));
	if( object == NULL)
	{
		fprintf( stderr, "Out of mem for object\n");
		exit(1);
	}

	lseek( file, offset, SEEK_SET);

	object->offset = offset;

	object->size = read_three( file);

	object->flags = read_byte( file);

	read_ulong( file);
	object->class = read_ulong( file);

	if( (object->size - 12) > (MAXREF))
	{
		fprintf( stderr, "max ref spill offset = %ld (%lx) size = %d\n", 
						(long)object->offset,
						(long)object->offset,
						object->size
		);
	}

	switch( get_obj_type( object->flags))
	{
	case BINARY_OBJ:
		object->num_ref = min( object->size - 12, MAXREF);
		object->u.data = malloc( sizeof(UByte) * (object->num_ref+1));
		for( i = 0; i < object->num_ref; i++)
			object->u.data[i] = read_byte( file);
		break;
	default:
		object->num_ref = min( (object->size - 12) / 4, MAXREF);
		object->u.ref = malloc( sizeof(ULong) * (object->num_ref+1));
		for( i = 0; i < object->num_ref; i++)
			object->u.ref[i] = read_ulong( file);
		break;
	}

	return object;
}

char *decode_class( int file, ULong class)
{
	static char ret_str[256];
	OBJECT *object;

	if( class == 2)
		return "NIL";

	if( class == CLASS_SYMBOL)
		return "symbol";

	object = read_object( file, class - 1);
	if( object == NULL)
		return "null class";

	switch( object->class)
	{
	case CLASS_SYMBOL:
		sprintf( ret_str, "'%s", &object->u.data[4]);
		break;
	default:
		sprintf( ret_str, "%lx", class);
		break;
	}
	object = free_obj( object);

	return ret_str;
}

char *dump_obj_type( int type)
{
	int x;

	x = get_obj_type( type);

	switch( x)
	{
		case BINARY_OBJ:
			return "binary object";
		case ARRAY_OBJ:
			return "array object";
		case FRAME_OBJ:
			return "frame object";
		case UNKNOWN_OBJ:
			return "unknown object";
	}
	return "unknown type";
}

char *dump_ref_type( int type)
{
	int x;

	x = get_ref_type( type);

	switch( x)
	{
		case INTEGER:
			return "integer";
		case POINTER:
			return "pointer";
		case CHARACTER:
			return "character";
		case SPECIAL:
			return "special";
		case MAGIC:
			return "magic";
		case UNKNOWN_REF:
			return "unknown ref";
	}
	return "unknown type";
}

char *get_symbol( OBJECT *object)
{
	static char ret_str[256];
	int size;

	if( object->class != CLASS_SYMBOL)
		return "";

	size = min( object->size - 12, 255);
	strncpy( ret_str, (char *)&object->u.data[4], size);
	ret_str[size] = '\0';

	return ret_str;
}

ULong dump_ref( ULong ref)
{
	switch( get_ref_type( ref))
	{
	case POINTER:
		return ref - 1;
	case INTEGER:
		return ref >> 2;
	default:
		return ref;
	}
}

char *get_attrib( int file, ULong ref)
{
	OBJECT *o;
	static char ret_str[256];

	switch( get_ref_type( ref))
	{
	case SPECIAL:
		switch( ref)
		{
		case 2:
			return "NIL";
		default:
			sprintf( ret_str, "%d", ref >> 2);
		}
		break;
	case INTEGER:
		sprintf( ret_str, "%d", ref >> 2);
		break;
	case POINTER:
		o = read_object( file, ref - 1);
		if( o == NULL)
			return "Invalid Ptr";
		switch( get_obj_type( o->flags))
		{
		case BINARY_OBJ:
			if( o->class == CLASS_SYMBOL)
				sprintf( ret_str, "'%s", &o->u.data[4]);
			else if( strcmp( decode_class( file, o->class), "'string") == 0)
				sprintf( ret_str, "\"%s\" (%lx)", unicode( (char *)&o->u.data[0], o->size - 12), o->offset);
			else if( strcmp( decode_class( file, o->class), "'Real") == 0)
				sprintf( ret_str,"** REAL **");
			else
				sprintf( ret_str, "[type=%s] = %ld", 
				dump_ref_type( ref),
				dump_ref( ref)
			);
			break;
		default:
			sprintf( ret_str, "[type=%s] = %ld", 
				dump_ref_type( ref),
				dump_ref( ref)
			);
			break;
		}
		o = free_obj( o);
		break;
	default:
		sprintf( ret_str, "[%s] = %ld", 
			dump_ref_type( ref),
			dump_ref( ref)
		);
	}

	return ret_str;
}

dump_header( int file, OBJECT *object, char *parent)
{
	printf( "parent = %s\n", parent);
	printf( "loc = %ld\n", object->offset);
	printf( "size = %ld\n", object->size);
	printf( "flags = %s\n", dump_obj_type( object->flags));
	if( get_obj_type( object->flags) != FRAME_OBJ)
		printf( "class = %s\n", decode_class( file, object->class));
	printf( "num ref = %d\n", object->num_ref);
}

ULong search_frame( int file, OBJECT *object, char *target, int print)
{
	OBJECT *attrib, *map;
	int i;
	char *attrib_name;

	map = read_object( file, object->class - 1);
	for( i = 0; i < object->num_ref; i++)
	{
		attrib = read_object( file, map->u.ref[i+1] - 1);
		if( attrib == NULL)
			continue;

		if( attrib->class == CLASS_SYMBOL)
			attrib_name = get_symbol( attrib);
		else
			attrib_name = decode_class( file, attrib->class);

		if( print)
			fprintf( stderr, "%d:%s=%lx\n", 
						i,
						attrib_name,
						object->u.ref[i]
			);
		if( strcmp( attrib_name, target) == 0)
		{
			attrib = free_obj( attrib);
			map = free_obj( map);
			return object->u.ref[i];
		}

		attrib = free_obj( attrib);
	}

	map = free_obj( map);
	return 0;
}

char *get_attrib_name( int file, OBJECT *attrib)
{
	char *attrib_name;

	if( attrib == NULL)
		return "null";

	if( attrib->class == CLASS_SYMBOL)
		attrib_name = get_symbol( attrib);
	else
		attrib_name = decode_class( file, attrib->class);

	return attrib_name;
}

void dump_instructions( int file, OBJECT *code, OBJECT *literals, OBJECT *args, char *parent, int base)
{
	char *arg;
	unsigned int a, b;
	int i, loc;

	dump_header( file, code, parent);

	for( i = 0; i < code->num_ref;)
	{
		loc = i;

		printf( "%x %x: ", code->offset + i + 12, i);

		a = (code->u.data[i] & ~7) >> 3;
		b = code->u.data[i] & 7;
		if( b == 7)
		{
			b = (long)(code->u.data[i+1] << 8) | code->u.data[i+2];
			i += 3;
		}
		else
			i += 1;


		if( a == 0)
		{
			switch( b)
			{
			case 0:
				printf( "pop\n");
				break;
			case 1:
				printf( "dup\n");
				break;
			case 2:
				printf( "return\n");
				break;
			case 3:
				printf( "push-self\n");
				break;
			case 4:
				printf( "set-lex-scope\n");
				break;
			case 5:
				printf( "iter-next\n");
				break;
			case 6:
				printf( "iter-done\n");
				break;
			case 7:
				printf( "pop-handlers %x\n", b);
				break;
			default:
				printf( "simple %x\n", b);
				break;
			}
		}
		else
		{
			switch( a)
			{
			case 3:
				printf( "push %s\n",
					get_attrib( file, literals->u.ref[b])
				);
				break;
			case 4:
				printf( "push-constant value=%d (%d)\n", (int)b, b>>2);
				break;
			case 5:
				printf( "call num_arg=%d\n", b);
				break;
			case 6:
				printf( "invoke num_arg=%d\n", b);
				break;
			case 7:
				printf( "send num_arg=%d\n", b);
				break;
			case 8:
				printf( "send-if-defined num_arg=%d\n", b);
				break;
			case 9:
				printf( "resend num_arg=%d\n", b);
				break;
			case 10:
				printf( "resend-if-defined num_arg=%d\n", b);
				break;
			case 11:
				printf( "branch addr=%x\n", b);
				break;
			case 12:
				printf( "branch-if-true addr=%x\n", b);
				break;
			case 13:
				printf( "branch-if-false addr=%x\n", b);
				break;
			case 14:
				printf( "find-var %s\n",
					get_attrib( file, literals->u.ref[b])
				);
				break;
			case 15:
				if( (b - 3) < base)
					printf( "get-var %s\n",arg_frame[b-3]);
				else
					printf( "get-var %d\n", b - 3);
				break;
			case 16:
				printf( "make-frame num_arg=%d\n", b);
				break;
			case 17:
				printf( "make-array num_arg=%d\n", b);
				break;
			case 18:
				printf( "get-path arg=%d\n", b);
				break;
			case 19:
				printf( "set-path arg=%d\n", b);
				break;
			case 20:
				if( (b - 3) < base)
					printf( "set-var %s\n", arg_frame[b-3]);
				else
					printf( "set-var %d\n", b-3);
				break;
			case 21:
				if( (b - 3) < base)
					printf( "find-and-set-var %s\n",
						arg_frame[b-3]
					);
				else
					printf( "find-and-set-var %d\n", b-3);
				break;
			case 22:
				if( args != NULL)
					arg = get_attrib( file, args->u.ref[b]);
				else
				{
					fprintf( stderr, "inc-var while args is null ?\n");
					arg = NULL;
				}

				if( arg == NULL)
				{
					fprintf( stderr, "inc-var bad b=%d\n", b);
					printf( "inc-var (%d)\n", b);
				}
				else
					printf( "inc-var %s\n",
						get_attrib( file, args->u.ref[b])
					);
				break;
			case 23:
				printf( "branch-if-loop-not-done addr=%x\n", b);
				break;
			case 24:
				printf( "freq-func ");
				switch(b)
				{
				case 0:
					printf( "add\n");
					break;
				case 1:
					printf( "subtract\n");
					break;
				case 2:
					printf( "aref\n");
					break;
				case 3:
					printf( "set-aref\n");
					break;
				case 4:
					printf( "equals\n");
					break;
				case 5:
					printf( "not\n");
					break;
				case 6:
					printf( "not-equals\n");
					break;
				case 7:
					printf( "multiply\n");
					break;
				case 8:
					printf( "divide\n");
					break;
				case 9:
					printf( "div\n");
					break;
				case 10:
					printf( "less-than\n");
					break;
				case 11:
					printf( "greater-than\n");
					break;
				case 12:
					printf( "greater-or-equal\n");
					break;
				case 13:
					printf( "less-or-equal\n");
					break;
				case 14:
					printf( "bit-and\n");
					break;
				case 15:
					printf( "bit-or\n");
					break;
				case 16:
					printf( "bit-not\n");
					break;
				case 17:
					printf( "new-iterator\n");
					break;
				case 18:
					printf( "length\n");
					break;
				case 19:
					printf( "clone\n");
					break;
				case 20:
					printf( "set-class\n");
					break;
				case 21:
					printf( "add-array-slot\n");
					break;
				case 22:
					printf( "stringer\n");
					break;
				case 23:
					printf( "has-path\n");
					break;
				case 24:
					printf( "class-of\n");
					break;
				default:
					printf( "func=%d\n", b);
					break;
				}
				break;
			case 25:
				printf( "new-handlers %d\n", b);
				break;
			default:
				printf( "%d %d*\n", a, b);
				break;
			}
		}
	}
}

int dump_code( int file, OBJECT *object, char *parent, int base)
{
	OBJECT *code, *args, *literals, *attrib;
	char *attrib_name;
	ULong offset;

	printf( "CODE BEGIN %s (%ld)\n\n", parent, object->offset);

	printf( "LITERALS BEGIN\n");
	literals = read_object(file,search_frame( file, object, "literals",0)-1);
	dump_object( file, literals, 0, parent, base);
	printf( "LITERALS DONE\n\n");


	printf( "ARGS BEGIN\n");

/*
	offset = search_frame( file, object, "numArgs", 0);
	if( offset != NULL)
		printf( "num args is %s\n", get_attrib( file, offset));
*/

	offset = search_frame( file, object, "argFrame",0);
	args = read_object(file, offset - 1);
	dump_object( file, args, 0, parent, base);

	if( args == NULL)
		printf( "no args\n");

	printf( "ARGS DONE\n\n");

	printf( "INSTRUCTIONS BEGIN\n");
	code = read_object(file,search_frame( file, object, "instructions",0)-1 );
	dump_instructions( file, code, literals, args, parent, base);
	printf( "INSTRUCTIONS DONE\n\n");

	literals = free_obj( literals);
	args = free_obj( args);
	code = free_obj( code);

	printf( "CODE DONE\n");

	return base;
}

int dump_frame( int file, OBJECT *object, int follow, char *parent, int base)
{
	int i, type;
	OBJECT *o, *map, *attrib;
	char *attrib_name, *attr_type;

	if( (i = search_frame( file, object, "class",0)) != 0)
	{
		if( strcmp( get_attrib( file, i), "'CodeBlock") == 0 ||
			strcmp( get_attrib( file, i), "12") == 0
		)
		{
			base = dump_code( file, object, parent, base);
			return base;
		}
		else
			printf( "CLASS=%s\n", get_attrib( file, i));
	}

	dump_header( file, object, parent);

	map = read_object( file, object->class - 1);
	printf( "map=%lx\n", map);
	for( i = 0; i < object->num_ref; i++)
	{
		/* printf( "attrib=%lx\n", map->u.ref[i+1] - 1); /**/
		attrib = read_object( file, map->u.ref[i+1] - 1);

		attrib_name = get_attrib_name( file, attrib);

		printf( "(%d) %s:%s\n",
				i,
				attrib_name,
				get_attrib( file, object->u.ref[i])
		);
		attrib = free_obj( attrib);
	}

	if( follow != 0)
		for( i = 0; i < object->num_ref; i++)
		{
			switch( get_ref_type( object->u.ref[i]))
			{
			case POINTER:
				attrib = read_object( file, map->u.ref[i+1] - 1);
				attrib_name = strdup(get_attrib_name( file, attrib));
				o = read_object( file, object->u.ref[i] - 1);
				if( o != NULL)
				{
					attr_type = decode_class( file, o->class);
					if( o->class != CLASS_SYMBOL &&
						strcmp( attr_type, "'string") != 0 &&
						strcmp( attr_type, "'Real") != 0
					)
						dump_object( file, o, 1, attrib_name, base);
					o = free_obj( o);
				}
				free( attrib_name);
			}
		}

	map = free_obj( map);

	return base;
}


void dump_array( int file, OBJECT *object, int follow, char *parent, int base)
{
	int i;
	OBJECT *o;
	char *attr_type;

	dump_header( file, object, parent);

	for( i = 0; i < object->num_ref; i++)
	{
		if( get_ref_type( object->u.ref[i]) != POINTER)
		{
			printf( "[%d] %s\n", i, get_attrib( file, object->u.ref[i]));
		}
		else
			printf( "[%d] %s\n", i, get_attrib( file, object->u.ref[i]));
	}

	if( follow)
	{
		for( i = 0; i < object->num_ref; i++)
		{
			if( get_ref_type( object->u.ref[i]) == POINTER)
			{
				o = read_object( file, object->u.ref[i] - 1);
				attr_type = decode_class( file, o->class);
				if( o->class != CLASS_SYMBOL &&
					strcmp( attr_type, "'string") != 0 &&
					strcmp( attr_type, "'Real") != 0
				)
					dump_object( file, o, follow, parent, base);
				o = free_obj( o);
			}
		}
	}
}

int dump_object( int file, OBJECT *object, int follow, char *parent, int base)
{
	int i, type;
	OBJECT *o, *map, *attrib;
	char *attrib_str;

	if( object == NULL)
	{
		printf( "null object\n");
		return;
	}

	if( insert_dup( object->offset))
		return;

	type = get_obj_type( object->flags);

/*
	if( type == BINARY_OBJ)
		return;
*/

	if( type == FRAME_OBJ)
		base = dump_frame( file, object, follow, parent, base);
	else if( type == ARRAY_OBJ)
		dump_array( file, object, follow, parent, base);
	else 
		printf( "FOUND TYPE %d\n", type);

	if( follow != 0)
		printf( "\n\n\n");

	return base;
}

RELOC_HDR *read_reloc_hdr( int file)
{
	static RELOC_HDR reloc_hdr;

	reloc_hdr.reserved = read_ulong( file);
	reloc_hdr.reloactionSize = read_ulong( file);
	reloc_hdr.pageSize = read_ulong( file);
	reloc_hdr.numEntries = read_ulong( file);
	reloc_hdr.baseAddress = read_ulong( file);

	return &reloc_hdr;
}

void dump_reloc_hdr( RELOC_HDR *reloc_hdr)
{
	printf( "reserved=%ld\n", reloc_hdr->reserved);
	printf( "reloactionSize=%ld\n", reloc_hdr->reloactionSize);
	printf( "pageSize=%ld\n", reloc_hdr->pageSize);
	printf( "numEntries=%ld\n", reloc_hdr->numEntries);
	printf( "baseAddress=%ld\n", reloc_hdr->baseAddress);
}

void read_reloc_set( int file, RELOC_SET *reloc_set)
{
}

PACK_DIR *read_pack_dir( int file)
{
	static PACK_DIR pack_dir;

	switch( read_pack_hdr( file))
	{
		case 1:
			printf( "non-relocatable package\n");
			break;
		case 2:
			printf( "relocatable package\n");
			break;
		default:
			fprintf( stderr, "Bad signature in header\n");
			exit(1);
	}

	pack_dir.reserved1 = read_ulong( file);
	printf( "flags loc =%ld\n", lseek( file, 0, SEEK_CUR));
	pack_dir.flags = read_ulong( file);
	pack_dir.version = read_ulong( file);

	read_infor( file, &pack_dir.copyright);
	read_infor( file, &pack_dir.name);

	pack_dir.size = read_ulong( file);
	pack_dir.date = read_ulong( file);
	pack_dir.reserved2 = read_ulong( file);
	pack_dir.reserved3 = read_ulong( file);
	pack_dir.dir_size = read_ulong( file);
	pack_dir.num_part = read_ulong( file);

	return &pack_dir;
}

void dump_pack_dir( PACK_DIR *pack_dir, UByte *vdata)
{
	printf( "flags=%s\n", do_flags( pack_dir->flags));
	printf( "version=%ld\n", pack_dir->version);
	printf( "size=%ld\n", pack_dir->size);
	printf( "date=%ld\n", pack_dir->date);
	printf( "dir_size=%ld\n", pack_dir->dir_size);
	printf( "num_part=%ld\n", pack_dir->num_part);

	printf( "copyright=%s\n", unicode( (char *)&vdata[ pack_dir->copyright.offset], pack_dir->copyright.len));
	printf( "name=%s\n", unicode( (char *)&vdata[ pack_dir->name.offset], pack_dir->name.len));
}

void read_part( int file, PART *part)
{
	part->offset = read_ulong( file);
	part->size = read_ulong( file);
	part->size2 = read_ulong( file);
	part->type = read_ulong( file);
	part->reserved1 = read_ulong( file);
	part->flags = read_ulong( file);
	read_infor( file, &part->info);
	part->reserved2 = read_ulong( file);
}

void dump_part( PART *part, UByte vdata[])
{
	printf( "offset=%lx\n", part->offset);
	printf( "size=%ld\n", part->size);
	printf( "size2=%ld\n", part->size2);
	printf( "type=%lx\n", part->type);
	printf( "reserved1=%ld\n", part->reserved1);
	printf( "flags=%lx\n", part->flags);
	printf( "reserved2=%ld\n", part->reserved2);

	printf( "info=%s\n", &vdata[ part->info.offset]);
}

int mopen( char *file_name)
{
        int file;
 
        file = open( file_name, O_RDWR);
        if( file < 0)
        {
                fprintf( stderr,
                        "Can't open file %s\n",
                        file_name
                );
                exit(1);
        }

        return file;
}

int patch( char *str, int file)
{
	char *tok;
	ULong addr;
	unsigned char a, b;
	int value;

	sscanf( strtok( str, " "), "%lx", &addr);
	tok = strtok( NULL, " ");
	if( strcmp( tok, "branch-if-false") == 0)
	{
		printf( "%lx found branch\n", addr);
		/* addr=%x\n"*/
	}
	else if( strcmp( tok, "freq-func") == 0)
	{
		tok = strtok( NULL, " ");

		printf( "%lx found freq-func %s\n", tok);

		a = 24 << 3;

                if( strcmp( tok, "equals") == 0)
                        b = 4; 
                else if( strcmp( tok, "not") == 0)
                        b = 5;
                else if( strcmp( tok, "not-equals") == 0) 
                        b = 6;
                else 
                {  
                        fprintf( stderr, "Unknown func [%s]\n", tok);
                        exit(1); 
                }        

                a = a | b;
 
                lseek( file, addr, SEEK_SET);
                write( file, &a, 1);
	}
	else if( strcmp( tok, "branch") == 0)
	{
		tok = strtok( NULL, " ");
		sscanf( tok, "value=%x", &value);
		printf( "%lx (%s) found branch value=%d\n", addr, tok, value);

		a = 11 << 3;
		b = value;

		if( b >= 7)
		{
			a = a | 7;

			lseek( file, addr, SEEK_SET);
			write( file, &a, 1);

			b = (value >> 8) & 0xff;
			lseek( file, addr+1, SEEK_SET);
			write( file, &b, 1);

			b = (value) & 0xff;
			lseek( file, addr+2, SEEK_SET);
			write( file, &b, 1);
		}
		else
		{
			a = a | b;

			lseek( file, addr, SEEK_SET);
			write( file, &a, 1);
		}
	}
	else if( strcmp( tok, "push-self") == 0)
	{

		a = a | b;

		lseek( file, addr, SEEK_SET);
		write( file, &a, 1);
	}
	else if( strcmp( tok, "push-constant") == 0)
	{
		tok = strtok( NULL, " ");
		sscanf( tok, "value=%d", &value);
		printf( "%lx found push-constant value=%d\n", addr, value);
		a = 4 << 3;
		a = a | 7;

		lseek( file, addr, SEEK_SET);
		write( file, &a, 1);

		b = (value >> 8) & 0xff;
		lseek( file, addr+1, SEEK_SET);
		write( file, &b, 1);

		b = (value) & 0xff;
		lseek( file, addr+2, SEEK_SET);
		write( file, &b, 1);
	}
	else if( strcmp( tok, "pop") == 0)
	{
		printf( "%lx found pop\n", addr);

		a = 0;

		lseek( file, addr, SEEK_SET);
		write( file, &a, 1);
	}
	else if( strcmp( tok, "push") == 0)
	{
		tok = strtok( NULL, " ");
		sscanf( tok, "[%d]", &value);
		printf( "%lx found push [%d]\n", addr, value);

		a = 3 << 3;
		b = value;

		if( b >= 7)
		{
			a = a | 7;

			lseek( file, addr, SEEK_SET);
			write( file, &a, 1);

			b = (value >> 8) & 0xff;
			lseek( file, addr+1, SEEK_SET);
			write( file, &b, 1);

			b = (value) & 0xff;
			lseek( file, addr+2, SEEK_SET);
			write( file, &b, 1);
		}
		else
		{
			a = a | b;

			lseek( file, addr, SEEK_SET);
			write( file, &a, 1);
		}
	}
	else if( strcmp( tok, "push-self") == 0)
	{
		printf( "%lx found push-self\n", addr);
		a = 4 << 3;
		b = 3;
		a = a | b;
		lseek( file, addr, SEEK_SET);
		write( file, &a, 1);
	}

	printf( "patch is %s\n", str);
}

UByte *read_vdata( int file, PACK_DIR *pack_dir)
{
	off_t loc;
	UByte *vdata;

	loc = lseek( file, 0, SEEK_CUR);

	vdata = (UByte *)malloc( (pack_dir->dir_size - loc));
	if( vdata == NULL)
	{
		fprintf( stderr, 
				"Can't alloc %d for vdata\n",
				(pack_dir->dir_size - loc)
		);
		exit(1);
	}

	read( file, vdata, (pack_dir->dir_size - loc));

	loc = lseek( file, 0, SEEK_CUR);

	return vdata;
}

int main( int argc, char *argv[])
{
	int file, i, do_patch, do_reset;
	PACK_DIR *pack_dir;
	PART part[MAXPART];
	UByte *vdata;
	off_t loc;
	RELOC_HDR *reloc_hdr;
	OBJECT *object;
	char *patch_str;


	do_patch = 0;
	do_reset = 0;

        if( argc == 1)
                file = 0;
        else
	{
		for( i = 1; i < argc; i++)
			if( argv[i][0] == '-')
			{
				if( argv[i][1] == 'r')
					do_reset = 1;
				else
				{
					do_patch = 1;
					i++;
					patch_str = argv[i];
				}
			}
			else
                		file = mopen( argv[i]);
	}

        if( file < 0)
                return 1;

	if( do_patch)
	{
		patch( patch_str, file);
		return 0;
	}

	if( do_reset)
	{
		unsigned long flags;

		lseek( file, 12, SEEK_SET);
		flags = read_ulong( file);
		lseek( file, 12, SEEK_SET);
		write_ulong( file, 0);

		return 0;
	}

	pack_dir = read_pack_dir( file);

	printf( "\n");
	for( i = 0; i < pack_dir->num_part; i++)
	{

		if( i == MAXPART)
		{
			fprintf( stderr, "Too many parts %d\n", MAXPART);
			exit(1);
		}

		read_part( file, &part[i]);
	}

	vdata = read_vdata( file, pack_dir);

	dump_pack_dir( pack_dir, vdata);

	if( pack_dir->flags & kRelocationFlag)
	{
		reloc_hdr = read_reloc_hdr( file);
		dump_reloc_hdr( reloc_hdr);
		loc = reloc_hdr->reloactionSize + pack_dir->dir_size;
	}
	else
		loc = pack_dir->dir_size;

	for( i = 0; i < pack_dir->num_part; i++)
	{
		printf( "** DUMPING PART HEADER %d\n", i);

		dump_part( &part[i], vdata);

		printf( "\n** DUMPING PART LOC %x\n\n", part[i].offset + loc);

		object = read_object( file, part[i].offset + loc);
		dump_object( file, object, 1, "root", 0);
		object = free_obj( object);

		printf( "\n** DONE PART %d\n\n", i);
	}

	free( vdata);

	exit(0);
}
