source = minic
$(source).out: $(source).l $(source).y semantic.c semantic.h
	yacc -d $(source).y
	lex $(source).l
	g++ -o $(source).out lex.yy.c y.tab.c ast.c semantic.c

clean:
	rm lex.yy.c y.tab.c y.tab.h $(source).out
