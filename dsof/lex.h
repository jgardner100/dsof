#define L_WORD   0
#define L_STRING 1
#define L_NUMB   2

#define L_FRAME  3

#define MAX_TOK 256

char yytext[MAX_TOK];
int yytype;
