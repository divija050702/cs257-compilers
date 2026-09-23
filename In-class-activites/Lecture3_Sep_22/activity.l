%{
	#include <stdio.h>
	#include "y.tab.h"
%}
%%
[A-Z][a-zA-Z]* { return NAME; }
: { return yytext[0]; }
[ \t\n] { }
[0-9][0-9]* { return SCORE; }
%%
int yywrap(){
	return 1;
}
