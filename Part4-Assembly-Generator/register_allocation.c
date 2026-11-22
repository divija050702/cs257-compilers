#include "register_allocation.h"
#include <llvm-c/Core.h>
#include <map>
#include <set>
#include <utility>
#include <vector>
#include <algorithm>

using namespace std;

// we use integers because we need to record -1 for spill
enum Register {
    EBX = 1,
    ECX = 2,
    EDX = 3,
    SPILL = -1
};

static map<LLVMValueRef, int> reg_map;
static map<LLVMValueRef, int> inst_index;
static map<LLVMValueRef, pair<int, int>> live_range;
static vector<LLVMValueRef> sorted_list;

static void assignInstructionIndices(LLVMBasicBlockRef bb) {
    int iter = 0;
    for (LLVMValueRef instruction = LLVMGetFirstInstruction(bb);
         instruction;
         instruction = LLVMGetNextInstruction(instruction)) {
        if (LLVMIsAAllocaInst(instruction))
            continue;
        inst_index[instruction] = iter++;
    }
}

static void computeLiveness(LLVMBasicBlockRef bb) {
    for (LLVMValueRef instruction = LLVMGetFirstInstruction(bb);
         instruction;
         instruction = LLVMGetNextInstruction(instruction)) {

        if (LLVMIsAAllocaInst(instruction))
            continue;

        if (LLVMGetTypeKind(LLVMTypeOf(instruction)) == LLVMVoidTypeKind)
            continue;

        int liveness_start = inst_index[instruction];
        int liveness_end = liveness_start;

        for (LLVMUseRef use = LLVMGetFirstUse(instruction);
             use;
             use = LLVMGetNextUse(use)) {

            map<LLVMValueRef, int>::const_iterator position = inst_index.find(LLVMGetUser(use));

            if (position != inst_index.end()) {
                liveness_end = std::max(liveness_end, position->second);
            }
        }

        live_range[instruction] = {liveness_start, liveness_end};
    }
}

static void createSortedList() {
    // Spill Priority List - Sorted in descending order of liveness endpoint
    for (pair<LLVMValueRef, pair<int, int>> entry: live_range) {
        sorted_list.push_back(entry.first);
    }

    sort(sorted_list.begin(), sorted_list.end(), 
         [](LLVMValueRef a, LLVMValueRef b) {
                return live_range[a].second > live_range[b].second;
         });
}

static LLVMValueRef findSpill(LLVMValueRef instruction) {
    int current_index = inst_index[instruction];

    for (LLVMValueRef value : sorted_list) {
        if (live_range[value].first < current_index &&
            live_range[value].second >= current_index &&
            reg_map.count(value) != 0 &&
            reg_map[value] != SPILL) {

            return value;
        }
    }

    return NULL;
}

static void performLinearScan(LLVMBasicBlockRef bb) {
    set<int> available_phys_regs = {EBX, ECX, EDX};
    for (LLVMValueRef instruction = LLVMGetFirstInstruction(bb);
         instruction;
         instruction = LLVMGetNextInstruction(instruction)) {
        
        if (LLVMIsAAllocaInst(instruction))
            continue;
        
        int current_index = inst_index[instruction];

        if (LLVMGetTypeKind(LLVMTypeOf(instruction)) == LLVMVoidTypeKind) {
            for (int i = 0; i < LLVMGetNumOperands(instruction); i++) {
                LLVMValueRef operand = LLVMGetOperand(instruction, i);
                if (live_range.count(operand) != 0 &&
                    reg_map.count(operand) != 0 &&
                    live_range[operand].second == current_index &&
                    reg_map[operand] != SPILL) {
                        available_phys_regs.insert(reg_map[operand]);
                    }
            }
        }

        else {
            LLVMOpcode op = LLVMGetInstructionOpcode(instruction);

            if (op == LLVMAdd || op == LLVMSub || op == LLVMMul) {
                LLVMValueRef first_operand = LLVMGetOperand(instruction, 0);
                LLVMValueRef second_operand = LLVMGetOperand(instruction, 1);

                if (reg_map.count(first_operand) != 0 &&
                    live_range.count(first_operand) != 0 &&
                    live_range[first_operand].second == current_index &&
                    reg_map[first_operand] != SPILL) {
                    
                    reg_map[instruction] = reg_map[first_operand];

                    if (reg_map.count(second_operand) != 0 &&
                        live_range.count(second_operand) != 0 &&
                        live_range[second_operand].second == current_index &&
                        reg_map[second_operand] != SPILL &&
                        reg_map[second_operand] != reg_map[instruction]) {

                        available_phys_regs.insert(reg_map[second_operand]);
                    }

                    if (live_range[instruction].second == current_index) {
                        available_phys_regs.insert(reg_map[instruction]);
                    }

                    continue;
                }
            }

            if (!available_phys_regs.empty()) {
                int R = *available_phys_regs.begin();
                reg_map[instruction] = R;
                available_phys_regs.erase(R);

                for (int i = 0; i < LLVMGetNumOperands(instruction); i++) {
                    LLVMValueRef operand = LLVMGetOperand(instruction, i);

                    if (live_range.count(operand) != 0 &&
                        reg_map.count(operand) != 0 &&
                        live_range[operand].second == current_index &&
                        reg_map[operand] != SPILL) {
                        
                        available_phys_regs.insert(reg_map[operand]);
                    }
                }
            }

            else {
                LLVMValueRef V = findSpill(instruction);

                if (V == NULL || live_range[instruction].second > live_range[V].second) {
                    reg_map[instruction] = SPILL;
                }

                else {
                    int R = reg_map[V];
                    reg_map[instruction] = R;
                    reg_map[V] = SPILL;
                }

                for (int i = 0; i < LLVMGetNumOperands(instruction); i++) {
                    LLVMValueRef operand = LLVMGetOperand(instruction, i);

                    if (live_range.count(operand) != 0 &&
                        reg_map.count(operand) != 0 &&
                        live_range[operand].second == current_index &&
                        reg_map[operand] != SPILL &&
                        reg_map[operand] != reg_map[instruction]) {

                        available_phys_regs.insert(reg_map[operand]);
                    }
                }
            }

            if (reg_map[instruction] != SPILL && 
                live_range[instruction].second == current_index) {
                available_phys_regs.insert(reg_map[instruction]);
            }
        }
    }
}

map<LLVMValueRef, int> allocateRegisters(LLVMModuleRef mod) {
    reg_map.clear();
    
    for (LLVMValueRef function = LLVMGetFirstFunction(mod);
         function;
         function = LLVMGetNextFunction(function)) {

        for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
             basicBlock;
             basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
            
            inst_index.clear();
            live_range.clear();
            sorted_list.clear();

            assignInstructionIndices(basicBlock);
            computeLiveness(basicBlock);
            createSortedList();
            performLinearScan(basicBlock);
        }
    }

    return reg_map;
}
