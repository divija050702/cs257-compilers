#pragma once

#include <map>
#include <string>
#include <llvm-c/Core.h>
#include "ast.h"

extern std::map<std::string, LLVMValueRef> var_map;

void preprocess(astNode *root);
