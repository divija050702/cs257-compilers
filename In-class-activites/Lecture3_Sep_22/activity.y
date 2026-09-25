%{
#include<stdio.h>
extern int yylex();
extern int yylex_destroy();
extern int yywrap();
int yyerror(char*);
extern FILE *yyin;
%}
%union {
    int sscore;
    char *sname;
}
%token <sname> NAME 
%token <sscore> SCORE 
%type <sscore> scores
%type <sname> entries entry   
%start entries
%%
entries : entries entry 
       | entry  
entry : NAME ':' scores { printf("%s: %d\n", $1, $3); }
scores : scores SCORE { $$ = $1 + $2; }
       | SCORE { $$ = $1; }
%%
int yyerror(char *s){
	fprintf(stderr,"%s\n", s);
	return 0;
}

int main(int argc, char* argv[]){
		if (argc == 2){
			yyin = fopen(argv[1], "r");
			if (yyin == NULL) {
				fprintf(stderr, "File open error\n");
				return 1;
			}
		}
		yyparse();
		if (argc == 2) fclose(yyin);
		yylex_destroy();
		return 0;
}
