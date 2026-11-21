#pragma once
#include <llvm-c/Core.h>
#include <map>

using namespace std;

map<LLVMValueRef, int> allocateRegisters(LLVMModuleRef mod);
