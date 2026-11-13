source = minic
INCLUDES = -I/usr/include/llvm-c-21/ -I/usr/include/llvm-21/
LLVM_LIBS = $(shell llvm-config-21 --ldflags --libs core --system-libs)

$(source).out: $(source).l $(source).y semantic.c semantic.h preprocessor.c preprocessor.h llvm_builder.c llvm_builder.h
	yacc -d $(source).y
	lex $(source).l
	g++ $(INCLUDES) -o $(source).out lex.yy.c y.tab.c ast.c semantic.c preprocessor.c llvm_builder.c $(LLVM_LIBS)

clean:
	rm lex.yy.c y.tab.c y.tab.h $(source).out
