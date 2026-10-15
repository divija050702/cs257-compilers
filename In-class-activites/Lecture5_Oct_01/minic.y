%{
#include <stdio.h>
#include "ast.h"
extern int yylex();
extern int yylex_destroy();
extern int yywrap();
void yyerror(const char *);
extern FILE *yyin;
astNode *root;
%}

%union{
    int ival;
    char *idname;
    astNode *nptr;
    vector<astNode*> *slist;	
}

//You need to add types of tokens and non-terminals
%token <idname> ID 
%token <ival> NUM
%token INT GT LT EQ GE LE
%type <nptr> block decl asgn expr uexpr bexpr term
%type <slist> decls stmts
%start block /* build the grammar bottom up */
%%
block : '{' decls stmts '}' {$2 -> insert($2->end(), $3-> begin(), $3 ->end());
                             delete $3;
                             $$ = createBlock($2); 
                             root = $$;}
decls : decls decl {$1 -> push_back($2); 
                    $$ = $1;} 
      | decl {$$ = new vector<astNode*> (); 
              $$ -> push_back($1);}
stmts : stmts asgn {$1 -> push_back($2); 
                    $$ = $1;} 
      | asgn {$$ = new vector<astNode*> (); 
              $$ -> push_back($1);} 
decl : INT ID ';' {$$ = createDecl($2);}
asgn : ID '=' expr ';' {$$ = createAsgn(createVar($1), $3);}
expr : term {$$ = $1;}
     | uexpr {$$ = $1;}
     | bexpr {$$ = $1;}
uexpr : '-' term {$$ = createUExpr($2, uminus);} 
bexpr : term '+' term {$$ = createBExpr($1, $3, add);}
      | term '-' term {$$ = createBExpr($1, $3, sub);}
      | term '/' term {$$ = createBExpr($1, $3, divide);}
      | term '*' term {$$ = createBExpr($1, $3, mul);}     
term : ID {$$ = createVar($1);}
     | NUM {$$ = createCnst($1);}
%%
int main(int argc, char** argv){
	if (argc == 2){
  	yyin = fopen(argv[1], "r");
	}
	yyparse(); // Will set the root
	printNode(root);
	// sem_flag = semantic_analysis(root)
 	// Convert to LLVM IR
	// Code optimizer
	// Assembly code generator


	// Cleanup	
	freeNode(root);

	if (yyin != stdin)
		fclose(yyin);
	
	yylex_destroy();

	
	return 0;
}

void yyerror(const char *){
	fprintf(stderr, "Syntax error\n");
}
