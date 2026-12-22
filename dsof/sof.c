#include <stdio.h>
#include <ctype.h>
#include "sof.h"
#include "lex.h"

PRIVATE FILE *file;
PRIVATE void parse_frame();

PUBLIC FILE *mopen( char *filename, char *mode)
{
        FILE *file;

        file = fopen( filename, mode);
        if( file == NULL)
        {
                fprintf( stderr, "can't open file %s mode %s\n",
                                filename,
                                mode
                );
                exit(1);
        }

        return file;
}

PRIVATE void parse_index()
{
	printf( "[ ");

	while( lex() != ']')
		switch( yytype)
		{
			case '[':
				parse_index();
				break;
			case L_FRAME:
				parse_frame();
				break;
			default:
				printf( "%s ", yytext);
				break;
		}

	printf( "]\n");
}

PRIVATE void parse_attribute()
{
	printf( "attribute ");

	while( lex() != ')')
		switch( yytype)
		{
			case '[':
				parse_index();
				break;
			case L_FRAME:
				parse_frame();
				break;
			default:
				printf( "%s ", yytext);
				break;
		}

	printf( "\n");

	return;
}

PRIVATE void parse_frame()
{
	if( lex() != ':')
	{
		printf( "expected : got %s\n", yytext);
		exit(1);
	}

	printf( "FRAME {\n");

	while( lex() != EOF)
		switch( yytype)
		{
			case L_FRAME:
				parse_frame();
				break;
			case '}':
				return;
			case '(':
				parse_attribute();
				break;
			default:
				printf( "%s\n", yytext);
				break;
		}

	printf( "}\n");
}

PUBLIC int main( int argc, char *argv[])
{
	if( argc != 2)
	{
		fprintf( stderr, "usage: %s <file>\n", argv[0]);
		exit(1);
	}

	file = mopen( argv[1], "r" );

	lex_file( file);

	printf( "Starting\n");

	switch( lex())
	{
		case L_FRAME:
			printf( "FRAME\n");
			parse_frame();
			break;
		default:
			printf( "expected frame got [%s] type=%d\n", 
					yytext,
					yytype
			);
			break;
	}

	printf( "Done\n");
}
