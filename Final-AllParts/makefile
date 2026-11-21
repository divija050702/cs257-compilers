source = minic

FRONTEND = Part1-Frontend
IR = Part2-LLVM-IR-Builder
OPT = Part3-Optimization
ASM = Part4-Assembly-Generator

INCLUDES = -I. -I$(FRONTEND) -I$(IR) -I$(OPT) -I$(ASM) -I/usr/include/llvm-c-21/ -I/usr/include/llvm-21/
LLVM_LIBS = $(shell llvm-config-21 --ldflags --libs core analysis --system-libs)
SOURCES = main.c $(FRONTEND)/ast.c $(FRONTEND)/semantic.c $(IR)/preprocessor.c $(IR)/llvm_builder.c $(OPT)/llvm_parser.c $(ASM)/register_allocation.c $(ASM)/assembly_generation.c
HEADERS = $(FRONTEND)/ast.h $(FRONTEND)/semantic.h $(IR)/preprocessor.h $(IR)/llvm_builder.h $(OPT)/llvm_parser.h $(ASM)/register_allocation.h $(ASM)/assembly_generation.h

$(source).out: $(FRONTEND)/$(source).l $(FRONTEND)/$(source).y $(SOURCES) $(HEADERS)
	yacc -d $(FRONTEND)/$(source).y
	lex $(FRONTEND)/$(source).l
	g++ -g $(INCLUDES) -o $(source).out lex.yy.c y.tab.c $(SOURCES) $(LLVM_LIBS)

clean:
	rm -f lex.yy.c y.tab.c y.tab.h $(source).out