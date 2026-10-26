#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <llvm-c/Core.h>
#include <llvm-c/IRReader.h>
#include <llvm-c/Types.h>
#include <vector>
#include <set>
#include <map>

#define prt(x) if(x) { printf("%s\n", x); }

/* This function reads the given llvm file and loads the LLVM IR into
	 data-structures that we can works on for optimization phase.
*/
 
LLVMModuleRef createLLVMModel(char * filename){
	char *err = 0;

	LLVMMemoryBufferRef ll_f = 0;
	LLVMModuleRef m = 0;

	LLVMCreateMemoryBufferWithContentsOfFile(filename, &ll_f, &err);

	if (err != NULL) { 
		prt(err);
		return NULL;
	}
	
	LLVMParseIRInContext(LLVMGetGlobalContext(), ll_f, &m, &err);

	if (err != NULL) {
		prt(err);
	}

	return m;
}

void walkBBInstructions(LLVMBasicBlockRef bb){
	for (LLVMValueRef instruction = LLVMGetFirstInstruction(bb); instruction;
  				instruction = LLVMGetNextInstruction(instruction)) {
	
		LLVMDumpValue(instruction);
		printf("\n");
		// LLVMGetInstructionOpcode gives you LLVMOpcode that is a enum		
		LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
    
		//if (LLVMIsABranchInst(instruction)){
				//printf("Branch inst: ");
				//fflush(stdout); // Why do we need this?
				//LLVMDumpValue(instruction);
				//printf("\n Number of operands %d\n", LLVMGetNumOperands(instruction));
				/*
				if (LLVMIsConditional(instruction)){
					LLVMValueRef b1 = LLVMGetOperand(instruction, 1); 
					LLVMValueRef b2 = LLVMGetOperand(instruction, 2);
				
					printf("\n");
					printf("First target of a conditional branch instruction \n");
					LLVMDumpValue(b1);
					printf("Second target of a conditional branch instruction \n");
					LLVMDumpValue(b2);
					printf("\n");
				} 
				*/
    //}
		
		//if (op == LLVMAdd) {
			//printf("Found add instruction\n");
			//LLVMDumpValue(instruction);		
			//printf("\n");

			/*
			//Checking if one of the operands in a constant
			if (LLVMIsConstant(LLVMGetOperand(instruction, 0)) || LLVMIsConstant(LLVMGetOperand(instruction, 1))) {
			// Walking over all uses of an instruction
				LLVMUseRef y = LLVMGetFirstUse(instruction);
				if (y == NULL) printf("No uses\n");
				else printf("\n Exploring users of add with constant operand:\n");
		  	for (LLVMUseRef u = LLVMGetFirstUse(instruction);
					u;
					u = LLVMGetNextUse(u)){
					LLVMValueRef x = LLVMGetUser(u);
					LLVMDumpValue(x);
					printf("\n");

				}
			}
			*/
		//}
 }
}


void walkBasicblocks(LLVMValueRef function){
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
 			 basicBlock;
  			 basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		
		LLVMDumpValue(LLVMBasicBlockAsValue(basicBlock));
		//walkBBInstructions(basicBlock);
	
	}
}

bool eliminateSubExpressions(LLVMBasicBlockRef basicBlock) {
	bool changed = false;

	for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
			instruction;
			instruction = LLVMGetNextInstruction(instruction)) {

		LLVMOpcode op = LLVMGetInstructionOpcode(instruction);

		if (op == LLVMLoad || op == LLVMAdd || op == LLVMSub || op == LLVMMul || op == LLVMICmp) {

			for (LLVMValueRef subinstruction = LLVMGetNextInstruction(instruction);
					subinstruction;
					subinstruction = LLVMGetNextInstruction(subinstruction)) {

				LLVMOpcode subop = LLVMGetInstructionOpcode(subinstruction);

				if (op == LLVMLoad && subop == LLVMStore)
					if (LLVMGetOperand(instruction, 0)  == LLVMGetOperand(subinstruction, 1))
						break;

				if (subop == op) {

					bool equal = true;

					if (op == LLVMICmp)
						if (LLVMGetICmpPredicate(instruction) != LLVMGetICmpPredicate(subinstruction))
							continue;

					for (int i = 0; i < LLVMGetNumOperands(instruction); i++)
						if (LLVMGetOperand(instruction, i) != LLVMGetOperand(subinstruction, i))
							equal = false;

					if (equal) {
						LLVMReplaceAllUsesWith(subinstruction, instruction);
						changed = true;
					}
					
				}
			}	
		}
	}
	
	return changed;
}

bool foldConstants(LLVMBasicBlockRef basicBlock) {
	bool changed = false;
	LLVMValueRef result;

	for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
			instruction;
			instruction = LLVMGetNextInstruction(instruction)) {
		LLVMOpcode op = LLVMGetInstructionOpcode(instruction);

		if (op == LLVMAdd || op == LLVMSub || op == LLVMMul || op == LLVMICmp) {
			LLVMValueRef lhs = LLVMGetOperand(instruction, 0);
			LLVMValueRef rhs = LLVMGetOperand(instruction, 1);
			if (LLVMIsConstant(lhs) && LLVMIsConstant(rhs)) {
				if (op == LLVMMul || op == LLVMICmp) {
					LLVMDumpValue(instruction);
					LLVMBuilderRef builder = LLVMCreateBuilder();
					LLVMPositionBuilderBefore(builder, instruction);
					result = (op == LLVMMul) 
						? LLVMBuildMul(builder, lhs, rhs, "") 
						: LLVMBuildICmp(builder, LLVMGetICmpPredicate(instruction), lhs, rhs, "");
					LLVMDisposeBuilder(builder);
				}
				else {
					result = (op == LLVMAdd) ? LLVMConstAdd(lhs, rhs) : LLVMConstSub(lhs, rhs);
				}
				
				LLVMReplaceAllUsesWith(instruction, result);
				changed = true;
			}
		}
	}

	return changed;
}

bool eliminateDeadCode(LLVMBasicBlockRef basicBlock) {
	bool changed = false;
	std::vector<LLVMValueRef> toDelete;
	int deleteCount = 0;

	for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
			instruction;
			instruction = LLVMGetNextInstruction(instruction)) {
		
		LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
		
		if (op == LLVMLoad || op == LLVMAdd || op == LLVMSub || op == LLVMMul || op == LLVMICmp) {
			LLVMUseRef use = LLVMGetFirstUse(instruction);
			if (use == NULL) {
				toDelete.push_back(instruction);
				changed = true;
			}
		}
	
	}
	

	for (int i = 0; i < toDelete.size(); i++) {
		LLVMInstructionEraseFromParent(toDelete[i]);
	}

	return changed;
}

//void createLocalOptimizations(LLVMValueRef function) {
//	int iter = 0;
//
//	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
//			basicBlock;
//			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
//		
//		bool flag1, flag2, flag3;
//		
//		do {
//			flag1 = eliminateSubExpressions(basicBlock);
//			flag2 = foldConstants(basicBlock);
//			flag3 = eliminateDeadCode(basicBlock);
//			iter += 1;
//		} while (flag1 || flag2 || flag3);
//	
//	}
//
//	printf("Local Optimization Iterations: %d\n", iter-1);
//}

std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> findReachingDefinitions(LLVMValueRef function) {
	// Step 1: Create the GEN sets for each BB
	std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> gen;
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
				instruction;
				instruction = LLVMGetNextInstruction(instruction)) {
			LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
			LLVMValueRef genInstruction = instruction; 
			if (op == LLVMStore) {
				for (LLVMValueRef subInstruction = LLVMGetNextInstruction(instruction);
						subInstruction;
						subInstruction = LLVMGetNextInstruction(subInstruction)) {
					LLVMOpcode subop = LLVMGetInstructionOpcode(subInstruction);
					if (subop == op && LLVMGetOperand(instruction, 1) == LLVMGetOperand(subInstruction, 1)) {
						genInstruction = subInstruction;
					}
				}
				gen[basicBlock].insert(genInstruction);
			}
		}
	}

	// Step 2: Collect all store instructions from the function
	std::set<LLVMValueRef> stores;
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
				instruction;
				instruction = LLVMGetNextInstruction(instruction)) {
			LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
			if (op == LLVMStore) {
				stores.insert(instruction);
			}
		}
	}

	// Step 3: Create the KILL sets for each BB
	std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> kill;
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		for (LLVMValueRef genInstruction : gen[basicBlock]) {
			for (LLVMValueRef store : stores) {
				if (store != genInstruction && LLVMGetOperand(store, 1) == LLVMGetOperand(genInstruction, 1)) {
					kill[basicBlock].insert(store);
				}
			}
		}
	}

	// Step 4: Find the predecessors of each BB
	std::map<LLVMBasicBlockRef, std::set<LLVMBasicBlockRef>> preds;
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		LLVMValueRef term = LLVMGetBasicBlockTerminator(basicBlock);
		if (term == NULL) {
			fprintf(stderr, "Terminator for BB %s is NULL\n", LLVMGetBasicBlockName(basicBlock));
			continue;
		}
		unsigned numSuccs = LLVMGetNumSuccessors(term);
		for (unsigned i = 0; i < numSuccs; i++) {
			LLVMBasicBlockRef succ = LLVMGetSuccessor(term, i);
			preds[succ].insert(basicBlock);
		}
	}
		

	// Step 5: Iteratively calculate IN and OUT for each BB until we reach a fixed point
	// IN = U (OUT (preds)) and OUT = GEN U (IN - KILL)
	std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> in;
	std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> out;
	
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		in[basicBlock] = {};
		out[basicBlock] = gen[basicBlock];
	}

	bool changed;
	do {
		changed = false;
		for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
				basicBlock;
				basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
			
			in[basicBlock].clear();
			
			for (LLVMBasicBlockRef pred : preds[basicBlock]) {
				in[basicBlock].insert(out[pred].begin(), out[pred].end());
			}

			std::set<LLVMValueRef> oldOut = out[basicBlock];
			out[basicBlock] = in[basicBlock];
			
			for (LLVMValueRef killInstruction : kill[basicBlock]) {
				out[basicBlock].erase(killInstruction);
			}

			out[basicBlock].insert(gen[basicBlock].begin(), gen[basicBlock].end());
			
			if (out[basicBlock] != oldOut)
				changed = true;
		}

	} while (changed);

	return in;

}

bool propagateConstants(LLVMValueRef function) {
	bool changed = false;
	std::map<LLVMBasicBlockRef, std::set<LLVMValueRef>> in = findReachingDefinitions(function);
	
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		
		std::set<LLVMValueRef> r = in[basicBlock];
		std::vector<LLVMValueRef> loadsToDelete;
		
		for (LLVMValueRef instruction = LLVMGetFirstInstruction(basicBlock);
				instruction;
				instruction = LLVMGetNextInstruction(instruction)) {
			
			LLVMOpcode op = LLVMGetInstructionOpcode(instruction);
			
			if (op == LLVMStore) {
				std::vector<LLVMValueRef> storesToRemove;

				for (LLVMValueRef inInstruction : r) {
					if (LLVMGetOperand(inInstruction, 1) == LLVMGetOperand(instruction, 1))
						storesToRemove.push_back(inInstruction);
				}

				for (LLVMValueRef storeInstruction : storesToRemove) {
					r.erase(storeInstruction);
				}

				r.insert(instruction);
			}

			if (op == LLVMLoad) {
				std::set<LLVMValueRef> relevantStores;
				
				for (LLVMValueRef storeInstruction : r) {
					if (LLVMGetOperand(instruction, 0) == LLVMGetOperand(storeInstruction, 1))
						relevantStores.insert(storeInstruction);
				}
				
				if (relevantStores.empty())
					continue;
				
				LLVMValueRef first = *relevantStores.begin();
				LLVMValueRef value = LLVMGetOperand(first, 0);
				bool replace = false;

				if (LLVMIsConstant(value)) {
					replace = true;

					for (LLVMValueRef storeInstruction : relevantStores) {

						if (!LLVMIsConstant(LLVMGetOperand(storeInstruction, 0)) 
								|| !(value == LLVMGetOperand(storeInstruction, 0))) {
							replace = false;
					      	    	break;      
						}
					}
				}

				if (replace) {
					LLVMReplaceAllUsesWith(instruction, value);
					loadsToDelete.push_back(instruction);
					changed = true;
				}
			}
		}

		for (LLVMValueRef load : loadsToDelete) {
			LLVMInstructionEraseFromParent(load);
		}
	}

	return changed;
}

//void createGlobalOptimizations(LLVMValueRef function) {
//	propagateConstants(function);
//	// analyseLiveVariables(function);
//}

void createOptimizations(LLVMValueRef function) {
	// Perform local optimizations (per basic block) iteratively until a fixed point
	for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
			basicBlock;
			basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
		
		bool subExprEliminated, constantsFolded, deadCodeEliminated;
		
		do {
			subExprEliminated = eliminateSubExpressions(basicBlock);
			constantsFolded = foldConstants(basicBlock);
			deadCodeEliminated = eliminateDeadCode(basicBlock);
		} while (subExprEliminated || constantsFolded || deadCodeEliminated);
	
	}

	/* Perform global optimization (constant propagation) and local optimization
	(constant folding) iteratively until a fixed point */
	bool constantsPropagated, anyConstantsFolded;
	do {
		constantsPropagated = propagateConstants(function);
		anyConstantsFolded = false;
	
		for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(function);
				basicBlock;
				basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
			
			bool constantsFolded;
			bool deadCodeEliminated;
			do {
				constantsFolded = foldConstants(basicBlock);
				deadCodeEliminated = eliminateDeadCode(basicBlock);
				
				if (constantsFolded || deadCodeEliminated)
					anyConstantsFolded = true;

			} while (constantsFolded || deadCodeEliminated);
		}

	} while(constantsPropagated || anyConstantsFolded);

}

void walkFunctions(LLVMModuleRef module){
	for (LLVMValueRef function =  LLVMGetFirstFunction(module); 
			function; 
			function = LLVMGetNextFunction(function)) {

		const char* funcName = LLVMGetValueName(function);	

		printf("Function Name: %s\n", funcName);

		//printf("Before optimization\n");
		//walkBasicblocks(function);
		//printf("\n");

		printf("After optimization\n");
		createOptimizations(function);
		walkBasicblocks(function);
		printf("\n");

		//printf("After local optimization\n");
		//createLocalOptimizations(function);
		//walkBasicblocks(function);
		//printf("\n");

		//printf("After global optimization\n");
		//createGlobalOptimizations(function);
		//walkBasicblocks(function);
		//printf("\n");
 	}
}

void walkGlobalValues(LLVMModuleRef module) {
	for (LLVMValueRef gVal = LLVMGetFirstGlobal(module);
                        gVal;
                        gVal = LLVMGetNextGlobal(gVal)) {

                const char* gName = LLVMGetValueName(gVal);
                printf("Global variable name: %s\n", gName);
        }
}

int main(int argc, char** argv) {
	LLVMModuleRef m;

	if (argc == 2){
		m = createLLVMModel(argv[1]);
	}
	else{
		m = NULL;
		return 1;
	}

	if (m != NULL){
		//LLVMDumpModule(m);
		walkGlobalValues(m);
		walkFunctions(m);
		LLVMPrintModuleToFile (m, "test_new.ll", NULL);
	}
	else {
	    fprintf(stderr, "m is NULL\n");
	}
	
	return 0;
}

