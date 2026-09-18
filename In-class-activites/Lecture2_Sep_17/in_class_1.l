%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int sum = 0, n = 0;
float avg = 0.0f;
%}
%%
[A-Z][a-zA-Z]* {
		printf("%s: ",yytext);
	       }
: {}
[ ,\t]+ {}
[1-9][0-9]* {
		sum = sum + atoi(yytext);
		n = n + 1;
	    }
\n {
	avg = sum / n;
	printf("%f\n", avg);
	sum = 0;
	n = 0;
   }
%%
int yywrap(){
 return(1);
}
int main(int argc, char* argv[]){
 if (argc == 2){
 yyin = fopen(argv[1], "r");
 if (yyin == NULL){
 printf("Error\n");
 return(1);
 }
 }

 yylex();
 return(0);
}
