#include <stdio.h>
#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <errno.h>
#include <string.h>

#include "ast.h"
#include "semantic.h"
#include "preprocessor.h"
#include "llvm_builder.h"
#include "llvm_parser.h"
#include "assembly_generation.h"

extern astNode *root;
extern FILE *yyin;

int yyparse();
int yylex_destroy();

static void printIR(const char *heading, LLVMModuleRef mod) {
    char *ir = LLVMPrintModuleToString(mod);
    printf("%s%s\n", heading, ir);
    LLVMDisposeMessage(ir);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s input.c output.s\n", argv[0]);
        return 1;
    }

    const char *extension = strrchr(argv[2], '.');
    if (!extension || strcmp(extension, ".s") != 0) {
        fprintf(stderr, "Output filename must end in .s: %s\n", argv[2]);
        return 1;
    }

    FILE *input = fopen(argv[1], "r");
    if (!input) {
        fprintf(stderr, "Could not open %s: %s\n", argv[1], strerror(errno));
        return 1;
    }

    yyin = input;
    LLVMModuleRef mod = NULL;
    FILE *output = NULL;
    int status = 1;

    do {
        if (yyparse() != 0 || !root) {
            break;
        }

        printf("------ PARSED AST ------\n");
        printNode(root);

        if (semantic_analysis(root) != 0) {
            fprintf(stderr, "\n------ SEMANTIC ANALYSIS FAILED :( ------\n");
            printf("\n");
            break;
        }
        printf("\n------ SEMANTIC ANALYSIS PASSED :) ------\n");

        preprocess(root);
        printf("\n------ PREPROCESSED AST ------\n");
        printNode(root);

        mod = buildLLVMIR(root);
        if (!mod) {
            fprintf(stderr, "\n------ IR GENERATION FAILED :( ------\n");
            break;
        }

        printIR("\n------ LLVM IR BEFORE OPTIMIZATION ------\n", mod);

        char *error = NULL;
        LLVMBool invalid = LLVMVerifyModule(mod, LLVMReturnStatusAction, &error);
        if (invalid) {
            fprintf(stderr, "Invalid LLVM IR :(\n");
            if (error) {
                fprintf(stderr, "%s", error);
            }
        }
        if (error) {
            LLVMDisposeMessage(error);
        }
        if (invalid) {
            break;
        }

        for (LLVMValueRef func = LLVMGetFirstFunction(mod);
             func;
             func = LLVMGetNextFunction(func)) {
            if (LLVMGetFirstBasicBlock(func)) {
                createOptimizations(func);
            }
        }

        printIR("------ LLVM IR AFTER OPTIMIZATION ------\n", mod);

        output = fopen(argv[2], "w");
        if (!output) {
            perror(argv[2]);
            break;
        }

        // generateAssembly calls allocateRegisters on the optimised module
        generateAssembly(mod, output);
        status = 0;
    } while (false);

    yylex_destroy();

    if (root) {
        freeNode(root);
    }
    if (mod) {
        LLVMDisposeModule(mod);
    }

    fclose(input);
    if (output && fclose(output) != 0) {
        fprintf(stderr, "Could not close output file %s: %s\n", argv[2], strerror(errno));
        status = 1;
    }

    LLVMShutdown();

    if (status == 0) {
        printf("\n------ ASSEMBLY WRITTEN TO %s ------\n", argv[2]);
        printf("\n");
    }

    return status;
}
