#pragma once
#include <stdio.h>
#include <llvm-c/Core.h>

void generateAssembly(LLVMModuleRef mod, FILE *output);