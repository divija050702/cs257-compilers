%{
#include <stdio.h>
#include "ast.h"
#include "semantic.h"
#include "preprocessor.h"
#include "llvm_builder.h"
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
    char *callname;
    char *print;
    astNode *nptr;
    vector<astNode*> *slist;	
}

//You need to add types of tokens and non-terminals
%token <idname> ID
%token <ival> NUM
%token <callname> READ
%token <print> PRINT
%token INT GT LT EQ NEQ GE LE RET WHILE IF ELSE EXTERN VOID
%type <nptr> prog exprint exread func param while ifelse if cond block stmt decl asgn rhs readcall printcall recursivecall ret expr uexpr bexpr term
%type <slist> decls stmts
%nonassoc IF
%nonassoc ELSE
%start prog /* build the grammar bottom up */
%%
prog          : exprint exread func              {$$ = createProg($1, $2, $3);
	        				                      root = $$;}
              | exread exprint func              {$$ = createProg($2, $1, $3);
					                              root = $$;}
exprint       : EXTERN VOID PRINT'('INT')'';'    {$$ = createExtern($3);} 
exread        : EXTERN INT READ'('')'';'         {$$ = createExtern($3);}
func          : INT ID '(' param ')' block       {$$ = createFunc($2, $4, $6);}
param         :                                  {$$ = NULL;}
              | INT ID                           {$$ = createDecl($2);}
while         : WHILE '(' cond ')' stmt          {$$ = createWhile($3, $5);}
ifelse        : IF '(' cond ')' stmt ELSE stmt   {$$ = createIf($3, $5, $7);}
if            : IF '(' cond ')' stmt %prec IF    {$$ = createIf($3, $5, NULL);}
cond          : expr GT expr                     {$$ = createRExpr($1, $3, gt);}
              | expr LT expr                     {$$ = createRExpr($1, $3, lt);}
              | expr EQ expr                     {$$ = createRExpr($1, $3, eq);}
              | expr GE expr                     {$$ = createRExpr($1, $3, ge);}
              | expr LE expr                     {$$ = createRExpr($1, $3, le);}
              | expr NEQ expr                    {$$ = createRExpr($1, $3, neq);}
block         : '{' decls stmts '}'              {$2 -> insert($2->end(), $3-> begin(), $3 ->end());
                                                  delete $3;
                                                  $$ = createBlock($2);}
	          | '{' stmts '}'                    {$$ = createBlock($2);}
decls         : decls decl                       {$1 -> push_back($2); 
                                                  $$ = $1;} 
              | decl                             {$$ = new vector<astNode*> (); 
                                                  $$ -> push_back($1);}
stmts         : stmts stmt                       {$1 -> push_back($2); 
                                                  $$ = $1;} 
              | stmt                             {$$ = new vector<astNode*> (); 
                                                  $$ -> push_back$1;}
stmt          : asgn ';'                         {$$ = $1;}
              | ret ';'                          {$$ = $1;}
              | printcall ';'                    {$$ = $1;}
              | recursivecall ';'                {$$ = $1;}
              | while                            {$$ = $1;}
              | if                               {$$ = $1;}
              | ifelse                           {$$ = $1;}
              | block                            {$$ = $1;}
decl          : INT ID ';'                       {$$ = createDecl($2);}
asgn          : ID '=' rhs                       {$$ = createAsgn(createVar($1), $3);}
rhs           : expr                             {$$ = $1;}
              | readcall			             {$$ = $1;}
              | recursivecall                    {$$ = $1;}
readcall      : READ'('')'                       {$$ = createCall($1);}
printcall     : PRINT'('term')'                  {$$ = createCall($1, $3);}
recursivecall : ID'('')'                         {$$ = createCall($1);}
	          | ID'('term')'                     {$$ = createCall($1, $3);}     
ret           : RET term                         {$$ = createRet($2);}
              | RET '('term')'  	             {$$ = createRet($3);}
expr          : term                             {$$ = $1;}
              | uexpr                            {$$ = $1;}
              | bexpr                            {$$ = $1;}
uexpr         : '-' term                         {$$ = createUExpr($2, uminus);} 
bexpr         : term '+' term                    {$$ = createBExpr($1, $3, add);}
              | term '-' term                    {$$ = createBExpr($1, $3, sub);}
              | term '/' term                    {$$ = createBExpr($1, $3, divide);}
              | term '*' term                    {$$ = createBExpr($1, $3, mul);}     
term          : ID                               {$$ = createVar($1);}
              | NUM                              {$$ = createCnst($1);}
%%
int main(int argc, char** argv){
	if (argc == 2){
  	yyin = fopen(argv[1], "r");
	}
	yyparse(); // Will set the root
	int sem_flag = semantic_analysis(root);
	if (sem_flag == 0) {
                printNode(root);
                // Convert to LLVM IR
                preprocess(root);
		LLVMModuleRef mod = buildLLVMIR(root);
                char *ir = LLVMPrintModuleToString(mod);
                printf("%s\n", ir);
		// Code optimizer
		// Assembly code generator
	}
	else
		fprintf(stderr, "Semantic error :( \n");

	// Cleanup	
	freeNode(root);

	if (yyin != stdin)
		fclose(yyin);
	
	yylex_destroy();

	
	return sem_flag;
}

void yyerror(const char *){
	fprintf(stderr, "Syntax error :( \n");
}
