#pragma once

#include <llvm-c/Core.h>
#include "ast.h"

LLVMModuleRef buildLLVMIR(astNode *root);
