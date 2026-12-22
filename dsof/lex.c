#include <stdio.h>
#include <ctype.h>
#include "sof.h"
#include "lex.h"

PRIVATE FILE *g_file;
PUBLIC char yytext[MAX_TOK];
PUBLIC int yytype;

PUBLIC void lex_file( FILE *file)
{
	g_file = file;
}

PRIVATE int lookup( char *string, int type)
{
	int found;
	int i;
	struct {
		char *text;
		int value;
	} table[] = {
		{ "frame", L_FRAME },
	};

	for( i = 0; i < (sizeof( table)/sizeof( table[0])); i++)
		if( strcmp( string, table[i].text) == 0)
			return table[i].value;

	return type;
}

PUBLIC int lex( void)
{
	int c, i;

	c = fgetc( g_file);

	if( isspace( c))
	{
		while( isspace( (c = fgetc( g_file))) )
			;
	}

	if( c == '"')
	{
		i = 0;
		while( (c = fgetc( g_file)) != '"')
			yytext[i++] = c;
		yytext[i] = '\0';

		yytype = L_STRING;
		return yytype;
	}

	switch( c)
	{
		case '{':
		case '}':
			yytype = c;

			yytext[0] = c;
			yytext[1] = '\0';

			return yytype;
		default:
			break;
	}

	if( isalpha( c) || c == '-' )
	{
		i = 0;
		do {
			yytext[i++] = c;
			c = fgetc( g_file);
		} while( isalpha( c) || c == '-' );
		ungetc( c, g_file);
		yytext[i] = '\0';

		yytype = lookup( yytext, L_WORD);
		return yytype;
	}

	if( isdigit( c) )
	{
		i = 0;
		do {
			yytext[i++] = c;
			c = fgetc( g_file);
		} while( isdigit( c));
		ungetc( c, g_file);
		yytext[i] = '\0';

		yytype = L_NUMB;
		return yytype;
	}

	yytext[0] = c;
	yytext[1] = '\0';

	yytype = c;
	return yytype;
}
