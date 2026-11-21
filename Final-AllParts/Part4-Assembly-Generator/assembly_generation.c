#include "assembly_generation.h"
#include "register_allocation.h"
#include <llvm-c/Core.h>
#include <map>
#include <string>

using namespace std;

static map<LLVMBasicBlockRef, string> bb_labels;
static map<LLVMValueRef, int> offset_map;
static int localMem;
static LLVMValueRef func_param;

static void createBBLabels(LLVMValueRef func) {
    int index = 0;

    for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(func);
         basicBlock;
         basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
        
        bb_labels[basicBlock] = "BB" + to_string(index++);
    }
}

static void printDirectives(LLVMValueRef func, FILE *output) {
    const char* name = LLVMGetValueName(func);
    fprintf(output, "\t.text\n");
    fprintf(output, "\t.globl %s\n", name);
    fprintf(output, "\t.type %s, @function\n", name);
    fprintf(output, "%s:\n", name);
}

static void printFunctionEnd(FILE *output) {
    fprintf(output, "\tleave\n");
    fprintf(output, "\tretl\n");
}

static void getOffsetMap(LLVMValueRef func) {
    offset_map.clear();
    localMem = 4;

    func_param = LLVMCountParams(func) > 0 ? LLVMGetParam(func, 0) : NULL;
    if (func_param) {
        offset_map[func_param] = 8; // %ebp + 8 on stack
    }
    
    for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(func);
         basicBlock;
         basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
            
        for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
                instruction;
                instruction = LLVMGetNextInstruction(instruction)) {
                
            if (LLVMIsAAllocaInst(instruction)) {
                // first alloca is at %ebp - 8
                localMem += 4;
                offset_map[instruction] = -1 * localMem;
            }

            if (LLVMIsAStoreInst(instruction)) {
                LLVMValueRef first_operand = LLVMGetOperand(instruction, 0);
                LLVMValueRef second_operand = LLVMGetOperand(instruction, 1);
                // if the first operand in the Store Inst = function param
                if (first_operand == func_param) {
                    int x = offset_map[func_param]; // will always be +8 for our MiniC but we don't hardcode this
                    offset_map[second_operand] = x;
                }

                if (first_operand != func_param && !LLVMIsConstant(first_operand)) {
                    LLVMValueRef second_operand = LLVMGetOperand(instruction, 1);
                    if (offset_map.count(first_operand) == 0) {
                        int x = offset_map[second_operand];
                        offset_map[first_operand] = x;
                    }
                }
            }

            if (LLVMIsALoadInst(instruction)) {
                LLVMValueRef first_operand = LLVMGetOperand(instruction, 0);
                int x = offset_map[first_operand];
                offset_map[instruction] = x;
            }
        }
    }
}

void generateAssembly(LLVMModuleRef mod, FILE *output) {
    map<LLVMValueRef, int> reg_map = allocateRegisters(mod);
    const char* reg_names[] = {"", "%ebx", "%ecx", "%edx"};
    LLVMValueRef func = LLVMGetFirstFunction(mod);
    while (func && !LLVMGetFirstBasicBlock(func)) {
        func = LLVMGetNextFunction(func);
    }
    if (!func) {
        return;
    }

    createBBLabels(func);
    printDirectives(func, output);
    getOffsetMap(func);
    fprintf(output, "\tpushl %%ebp\n");
    fprintf(output, "\tmovl %%esp, %%ebp\n"); // ebp = esp
    fprintf(output, "\tsubl $%d, %%esp\n", localMem); // esp -= localMem
    fprintf(output, "\tpushl %%ebx\n");

    for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(func);
         basicBlock;
         basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
    
        fprintf(output, "%s:\n", bb_labels[basicBlock].c_str());
        for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
             instruction;
             instruction = LLVMGetNextInstruction(instruction)) {

            LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
            
            if (op == LLVMRet) {
                LLVMValueRef return_val = LLVMGetOperand(instruction, 0);
                
                if (LLVMIsAConstantInt(return_val)) {
                    int value = (int)LLVMConstIntGetSExtValue(return_val);
                    fprintf(output, "\tmovl $%d, %%eax\n", value);
                }

                else {
                    int reg = -1;
                    if (reg_map.count(return_val) != 0) {
                        reg = reg_map[return_val];
                    }
                    if (reg == -1) {
                        int offset = offset_map[return_val];
                        fprintf(output, "\tmovl %d(%%ebp), %%eax\n", offset);
                    }
                    else {
                        fprintf(output, "\tmovl %s, %%eax\n", reg_names[reg]);
                    }
                }

                fprintf(output, "\tpopl %%ebx\n");
                printFunctionEnd(output);
            }

            if (op == LLVMLoad && reg_map.count(instruction)) {
                int reg = reg_map[instruction];

                if (reg != -1) {
                    LLVMValueRef ptr = LLVMGetOperand(instruction, 0);
                    fprintf(output, "\tmovl %d(%%ebp), %s\n", offset_map[ptr], reg_names[reg]);
                }
            }

            if (op == LLVMStore) {
                LLVMValueRef store_val = LLVMGetOperand(instruction, 0);
                LLVMValueRef store_ptr = LLVMGetOperand(instruction, 1);

                if (store_val == func_param) {
                    continue;
                }

                int dest_offset = offset_map[store_ptr];

                if (LLVMIsAConstantInt(store_val)) {
                    int value = (int)LLVMConstIntGetSExtValue(store_val);
                    fprintf(output, "\tmovl $%d, %d(%%ebp)\n", value, dest_offset);
                }
                else {
                    int reg = -1;
                    if (reg_map.count(store_val) != 0) {
                        reg = reg_map[store_val];
                    }
                    if (reg == -1) {
                        int src_offset = offset_map[store_val];
                        fprintf(output, "\tmovl %d(%%ebp), %%eax\n", src_offset);
                        fprintf(output, "\tmovl %%eax, %d(%%ebp)\n", dest_offset);
                    }
                    else {
                        fprintf(output, "\tmovl %s, %d(%%ebp)\n", reg_names[reg], dest_offset);
                    }
                }
            }

            if (op == LLVMCall) {
                LLVMValueRef callee = LLVMGetCalledValue(instruction);
                bool has_arg = LLVMGetNumArgOperands(instruction) != 0;

                fprintf(output, "\tpushl %%ecx\n");
                fprintf(output, "\tpushl %%edx\n");

                if (has_arg) {
                    LLVMValueRef arg = LLVMGetOperand(instruction, 0);

                    if (LLVMIsAConstantInt(arg)) {
                        int value = (int)LLVMConstIntGetSExtValue(arg);
                        fprintf(output, "\tpushl $%d\n", value);
                    }
                    else {
                        int reg = -1;
                        if (reg_map.count(arg) != 0) {
                            reg = reg_map[arg];
                        }
                        if (reg == -1) {
                            fprintf(output, "\tpushl %d(%%ebp)\n", offset_map[arg]);
                        }
                        else {
                            fprintf(output, "\tpushl %s\n", reg_names[reg]);
                        }
                    }
                }

                fprintf(output, "\tcall %s\n", LLVMGetValueName(callee));

                if (has_arg) {
                    fprintf(output, "\taddl $4, %%esp\n");
                }

                fprintf(output, "\tpopl %%edx\n");
                fprintf(output, "\tpopl %%ecx\n");

                if (LLVMGetTypeKind(LLVMTypeOf(instruction)) != LLVMVoidTypeKind && LLVMGetFirstUse(instruction)) {
                    int reg = -1;
                    if (reg_map.count(instruction) != 0) {
                        reg = reg_map[instruction];
                    }
                    if (reg == -1) {
                        fprintf(output, "\tmovl %%eax, %d(%%ebp)\n",
                                offset_map[instruction]);
                    } else {
                        fprintf(output, "\tmovl %%eax, %s\n", reg_names[reg]);
                    }
                }
            }

            if (op == LLVMBr) {
                if (!LLVMIsConditional(instruction)) {
                    LLVMBasicBlockRef target =
                        LLVMValueAsBasicBlock(LLVMGetOperand(instruction, 0));

                    fprintf(output, "\tjmp %s\n", bb_labels[target].c_str());
                    continue;
                }

                LLVMValueRef condition = LLVMGetOperand(instruction, 0);
                LLVMBasicBlockRef true_bb = LLVMValueAsBasicBlock(LLVMGetOperand(instruction, 2));
                LLVMBasicBlockRef false_bb = LLVMValueAsBasicBlock(LLVMGetOperand(instruction, 1));

                if (LLVMIsAConstantInt(condition)) {
                    LLVMBasicBlockRef target = LLVMConstIntGetZExtValue(condition) ? true_bb : false_bb;

                    fprintf(output, "\tjmp %s\n", bb_labels[target].c_str());
                    continue;
                }

                LLVMIntPredicate predicate = LLVMGetICmpPredicate(condition);
                const char *jump;

                if (predicate == LLVMIntSLT) jump = "jl";
                if (predicate == LLVMIntSGT) jump = "jg";
                if (predicate == LLVMIntSLE) jump = "jle";
                if (predicate == LLVMIntSGE) jump = "jge";
                if (predicate == LLVMIntEQ)  jump = "je";
                if (predicate == LLVMIntNE) jump = "jne";

                fprintf(output, "\t%s %s\n", jump, bb_labels[true_bb].c_str());
                fprintf(output, "\tjmp %s\n", bb_labels[false_bb].c_str());
            }

            if (op == LLVMAdd || op == LLVMSub || op == LLVMMul) {
                const char *mnemonic = "addl";
                if (op == LLVMSub) mnemonic = "subl";
                if (op == LLVMMul) mnemonic = "imull";

                LLVMValueRef a = LLVMGetOperand(instruction, 0);
                LLVMValueRef b = LLVMGetOperand(instruction, 1);

                int result_reg = reg_map.count(instruction) ? reg_map[instruction] : -1;
                int a_reg = reg_map.count(a) ? reg_map[a] : -1;
                int b_reg = reg_map.count(b) ? reg_map[b] : -1;

                const char *work_reg = "%eax";
                if (result_reg != -1) {
                    work_reg = reg_names[result_reg];
                }

                bool use_scratch = result_reg != -1 && result_reg == b_reg && result_reg != a_reg;
                if (use_scratch) {
                    work_reg = "%eax";
                }

                if (LLVMIsAConstantInt(a)) {
                    int value = (int)LLVMConstIntGetSExtValue(a);
                    fprintf(output, "\tmovl $%d, %s\n", value, work_reg);
                } 
                else if (a_reg == -1) {
                    fprintf(output, "\tmovl %d(%%ebp), %s\n",
                    offset_map[a], work_reg);
                } 
                else if (use_scratch || a_reg != result_reg) {
                    fprintf(output, "\tmovl %s, %s\n", reg_names[a_reg], work_reg);
                }

                if (LLVMIsAConstantInt(b)) {
                    int value = (int)LLVMConstIntGetSExtValue(b);
                    fprintf(output, "\t%s $%d, %s\n", mnemonic, value, work_reg);
                } 
                else if (b_reg == -1) {
                    fprintf(output, "\t%s %d(%%ebp), %s\n",
                    mnemonic, offset_map[b], work_reg);
                } 
                else {
                    fprintf(output, "\t%s %s, %s\n", mnemonic, reg_names[b_reg], work_reg);
                }

                if (result_reg == -1) {
                    fprintf(output, "\tmovl %%eax, %d(%%ebp)\n",
                    offset_map[instruction]);
                } 
                else if (use_scratch) {
                    fprintf(output, "\tmovl %%eax, %s\n", reg_names[result_reg]);
                }
            }

            if (op == LLVMICmp) {
                LLVMValueRef a = LLVMGetOperand(instruction, 0);
                LLVMValueRef b = LLVMGetOperand(instruction, 1);

                int result_reg = reg_map.count(instruction) ? reg_map[instruction] : -1;
                int a_reg = reg_map.count(a) ? reg_map[a] : -1;
                int b_reg = reg_map.count(b) ? reg_map[b] : -1;

                int work_reg = result_reg;
                if (work_reg == b_reg && work_reg != a_reg) {
                    work_reg = -1;
                }
                const char *r = work_reg == -1 ? "%eax" : reg_names[work_reg];

                if (LLVMIsAConstantInt(a)) {
                    int value = (int)LLVMConstIntGetSExtValue(a);
                    fprintf(output, "\tmovl $%d, %s\n", value, r);
                } 
                else if (a_reg == -1) {
                    fprintf(output, "\tmovl %d(%%ebp), %s\n", offset_map[a], r);
                } 
                else if (a_reg != work_reg) {
                    fprintf(output, "\tmovl %s, %s\n", reg_names[a_reg], r);
                }

                if (LLVMIsAConstantInt(b)) {
                    int value = (int)LLVMConstIntGetSExtValue(b);
                    fprintf(output, "\tcmpl $%d, %s\n", value, r);
                } 
                else if (b_reg == -1) {
                    fprintf(output, "\tcmpl %d(%%ebp), %s\n", offset_map[b], r);
                } 
                else {
                    fprintf(output, "\tcmpl %s, %s\n", reg_names[b_reg], r);
                }
            }
        }

        fprintf(output, "\n");
    }

    fprintf(output, ".func_end:\n");
}

