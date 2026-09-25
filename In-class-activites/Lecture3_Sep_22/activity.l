%{
	#include <stdio.h>
    #include <string.h>
    #include "y.tab.h"
%}
%%
[A-Z][a-zA-Z]* { 
		        yylval.sname = strdup(yytext);
		        return NAME; 
               }
: 	           {
		        return yytext[0]; 
	           }
[ \t\n]        { }
[0-9][0-9]*    {
		        yylval.sscore = atoi(yytext); 
		        return SCORE; 
               }  
%%
int yywrap(){
	return 1;
}
