%{
	#include <stdio.h>
	#include "ast.h"
	#include "y.tab.h"
	#include <string.h>
%}
letter [a-zA-Z]
digit [0-9]
%%
int			            {return INT;}
void                    {return VOID;}
extern                  {return EXTERN;}
return                  {return RET;}
if                      {return IF;}
else                    {return ELSE;}
while                   {return WHILE;}
print                   {yylval.print = strdup(yytext); return PRINT;}
read                    {yylval.callname = strdup(yytext); return READ;}
{letter}[a-zA-Z0-9_]*	{yylval.idname = strdup(yytext); return ID;}
{digit}+		        {yylval.ival = atoi(yytext); return NUM;}
">"			            {return GT;}
"<"			            {return LT;}
"=="			        {return EQ;}
"!="                    {return NEQ;}
">="			        {return GE;}
"<="			        {return LE;}
[ \t\n]
.			            {return yytext[0];}
%%

int yywrap(){
	return 1;
}

