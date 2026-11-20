#include <llvm-c/Core.h>
#include "ast.h"
#include "llvm_builder.h"
#include "preprocessor.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <queue>
#include <algorithm>
#include <vector>
#include <cstring>

using namespace std;

static LLVMValueRef ret_ref;
static LLVMBasicBlockRef retBB;
static LLVMValueRef func;
static LLVMValueRef print_func;
static LLVMValueRef read_func;
static LLVMTypeRef print_type;
static LLVMTypeRef read_type;
static LLVMTypeRef func_type;

static LLVMValueRef genIRExpr(astNode *node, LLVMBuilderRef builder) {
    switch(node->type) {
        case ast_cnst: {
            return LLVMConstInt(LLVMInt32Type(), node->cnst.value, 1);
        }
        case ast_var: {
            return LLVMBuildLoad2(builder, LLVMInt32Type(), var_map[node->var.name], "");
        }
        case ast_uexpr: {
            // node->uexpr.expr can either be cnst or var
            LLVMValueRef expr_ref = genIRExpr(node->uexpr.expr, builder);
            // uminus is the only uexpr op in our MiniC so we don't check uexpr.op
            LLVMValueRef cnst = LLVMConstInt(LLVMInt32Type(), 0, 0);
            return LLVMBuildSub(builder, cnst, expr_ref, "");
        }
        case ast_bexpr: {
            LLVMValueRef lhs_expr_ref = genIRExpr(node->bexpr.lhs, builder);
            LLVMValueRef rhs_expr_ref = genIRExpr(node->bexpr.rhs, builder);
            if (node->bexpr.op == add)
                return LLVMBuildAdd(builder, lhs_expr_ref, rhs_expr_ref, "");
            if (node->bexpr.op == sub)
                return LLVMBuildSub(builder, lhs_expr_ref, rhs_expr_ref, "");
            if (node->bexpr.op == mul)
                return LLVMBuildMul(builder, lhs_expr_ref, rhs_expr_ref, "");
            // if (node->bexpr.op == divide)
                // not handling
        }
        case ast_rexpr: {
            LLVMValueRef lhs_expr_ref = genIRExpr(node->rexpr.lhs, builder);
            LLVMValueRef rhs_expr_ref = genIRExpr(node->rexpr.rhs, builder);
            if (node->rexpr.op == lt)
                return LLVMBuildICmp(builder, LLVMIntSLT, lhs_expr_ref, rhs_expr_ref, "");
            if (node->rexpr.op == gt)
                return LLVMBuildICmp(builder, LLVMIntSGT, lhs_expr_ref, rhs_expr_ref, "");
            if (node->rexpr.op == le)
                return LLVMBuildICmp(builder, LLVMIntSLE, lhs_expr_ref, rhs_expr_ref, "");
            if (node->rexpr.op == ge)
                return LLVMBuildICmp(builder, LLVMIntSGE, lhs_expr_ref, rhs_expr_ref, "");
            if (node->rexpr.op == eq)
                return LLVMBuildICmp(builder, LLVMIntEQ, lhs_expr_ref, rhs_expr_ref, "");
            if (node->rexpr.op == neq)
                return LLVMBuildICmp(builder, LLVMIntNE, lhs_expr_ref, rhs_expr_ref, "");
        }
        case ast_stmt: {
            if (node->stmt.type != ast_call) {
                return nullptr;
            }

            const astStmt &stmt = node->stmt;
            if (std::strcmp(stmt.call.name, "read") == 0) {
                return LLVMBuildCall2(builder, read_type, read_func, nullptr, 0, "");
            }

            if (!stmt.call.param) {
                return LLVMBuildCall2(builder, func_type, func, nullptr, 0, "");
            }

            LLVMValueRef arg = genIRExpr(stmt.call.param, builder);
            return LLVMBuildCall2(builder, func_type, func, &arg, 1, "");
        }
        default: {
            return nullptr;
        }
    }
}

static LLVMBasicBlockRef genIRStmt(astNode *node, LLVMBuilderRef builder, LLVMBasicBlockRef startBB) {
    astStmt *stmt = &node->stmt;
    switch(stmt->type) {
        case ast_asgn: {
            LLVMPositionBuilderAtEnd(builder, startBB);
            LLVMValueRef rhs_ref = genIRExpr(stmt->asgn.rhs, builder);
            // Store rhs_ref into the memloc (alloc instruction) corresponding to the lhs
            LLVMValueRef lhs_ref = var_map[stmt->asgn.lhs->var.name];
            LLVMBuildStore(builder, rhs_ref, lhs_ref);
            return startBB;
        }
        case ast_decl: {
            // Declarations are already handled through the var_map and allocations are
            // created at the top of the LLVM program. So, we skip the decl when we reach
            // the node in the AST
            return startBB;
        }
        case ast_call: {
            LLVMPositionBuilderAtEnd(builder, startBB);

            // A valid standalone call is either print or recursion.
            bool isPrint = std::strcmp(stmt->call.name, "print") == 0;
            LLVMValueRef callee = isPrint ? print_func : func;
            LLVMTypeRef calleeType = isPrint ? print_type : func_type;

            if (stmt->call.param) {
                LLVMValueRef arg = genIRExpr(stmt->call.param, builder);
                LLVMBuildCall2(builder, calleeType, callee, &arg, 1, "");
            } else {
                LLVMBuildCall2(builder, calleeType, callee, nullptr, 0, "");
            }

            return startBB;
        }
        case ast_while: {
            LLVMPositionBuilderAtEnd(builder, startBB);
            LLVMBasicBlockRef condBB = LLVMAppendBasicBlock(func, "");
            LLVMBuildBr(builder, condBB);
            // Create true, false BBs and add a conditional br
            LLVMPositionBuilderAtEnd(builder, condBB);
            LLVMValueRef cond = genIRExpr(stmt->whilen.cond, builder);
            LLVMBasicBlockRef trueBB = LLVMAppendBasicBlock(func, "");
            LLVMBasicBlockRef falseBB = LLVMAppendBasicBlock(func, "");
            LLVMBuildCondBr(builder, cond, trueBB, falseBB);
            // Recursively call genIRStmt on while's body to find the trueExitBB
            // This BB marks the end of the current while body at the end of which
            // we can add an unconditional br to this while's cond BB
            LLVMBasicBlockRef trueExitBB = genIRStmt(stmt->whilen.body, builder, trueBB);
            LLVMPositionBuilderAtEnd(builder, trueExitBB);
            LLVMBuildBr(builder, condBB);
            // Return falseBB as the endBB
            return falseBB;
        }
        case ast_if: {
            LLVMPositionBuilderAtEnd(builder, startBB);
            LLVMValueRef cond = genIRExpr(stmt->ifn.cond, builder);
            LLVMBasicBlockRef trueBB = LLVMAppendBasicBlock(func, "");
            LLVMBasicBlockRef falseBB = LLVMAppendBasicBlock(func, "");
            LLVMBuildCondBr(builder, cond, trueBB, falseBB);
            // Run genIRStmt recursively until ifExitBB is found
            LLVMBasicBlockRef ifExitBB = genIRStmt(stmt->ifn.if_body, builder, trueBB);
            if (stmt->ifn.else_body == NULL) {        
                LLVMPositionBuilderAtEnd(builder, ifExitBB);
                LLVMBuildBr(builder, falseBB);
                // Return falseBB as the endBB because there is no else
                return falseBB;
            }
            else {
                // If these is an else, call genIRStmt recursively until elseExitBB is found
                LLVMBasicBlockRef elseExitBB = genIRStmt(stmt->ifn.else_body, builder, falseBB);
                // Create an endBB
                LLVMBasicBlockRef endBB = LLVMAppendBasicBlock(func, "");
                // Emit unconditions branches from if and else exit BBs to endBB
                LLVMPositionBuilderAtEnd(builder, ifExitBB);
                LLVMBuildBr(builder, endBB);
                LLVMPositionBuilderAtEnd(builder, elseExitBB);
                LLVMBuildBr(builder, endBB);
                return endBB;
            }
        }
        case ast_ret: {
            LLVMPositionBuilderAtEnd(builder, startBB);
            LLVMValueRef ret_val = genIRExpr(stmt->ret.expr, builder);
            LLVMBuildStore(builder, ret_val, ret_ref);
            LLVMBuildBr(builder, retBB);
            LLVMBasicBlockRef endBB = LLVMAppendBasicBlock(func, "exit");
            return endBB;
        }
        case ast_block: {
            LLVMBasicBlockRef prevBB = startBB;
            for (astNode *statement : *stmt->block.stmt_list) {
                prevBB = genIRStmt(statement, builder, prevBB);
            }
            return prevBB;
        }
        default: {
            return nullptr;
        }
    }
}

void removeNoPredBBs(LLVMBasicBlockRef entryBB, LLVMValueRef func) {
    queue<LLVMBasicBlockRef> basicBlocks;
    vector<LLVMBasicBlockRef> seen;

    basicBlocks.push(entryBB);
    while (!basicBlocks.empty()) {
        LLVMBasicBlockRef poppedBB = basicBlocks.front();
        basicBlocks.pop();

        if (find(seen.begin(), seen.end(), poppedBB) == seen.end()) {
            seen.push_back(poppedBB);
            LLVMValueRef terminator = LLVMGetBasicBlockTerminator(poppedBB);
            if (terminator != NULL) {
                unsigned numSuccs = LLVMGetNumSuccessors(terminator);
                
                for (unsigned i = 0; i < numSuccs; i++) {
                    LLVMBasicBlockRef succ = LLVMGetSuccessor(terminator, i);
                    
                    if (find(seen.begin(), seen.end(), succ) == seen.end())
                        basicBlocks.push(succ);
                }
            }
        }
    }

    vector<LLVMBasicBlockRef> blocksToDelete;
    for (LLVMBasicBlockRef basicBlock = LLVMGetFirstBasicBlock(func);
            basicBlock;
            basicBlock = LLVMGetNextBasicBlock(basicBlock)) {
            if (find(seen.begin(), seen.end(), basicBlock) == seen.end())
                blocksToDelete.push_back(basicBlock);
    }

    for (LLVMBasicBlockRef basicBlock : blocksToDelete) {
        LLVMValueRef terminator = LLVMGetBasicBlockTerminator(basicBlock);

        if (terminator != NULL)
            LLVMInstructionEraseFromParent(terminator);
    }

    for (LLVMBasicBlockRef basicBlock : blocksToDelete) {
        LLVMDeleteBasicBlock(basicBlock);
    }
}

LLVMModuleRef buildLLVMIR(astNode *root) {
    LLVMModuleRef mod = LLVMModuleCreateWithName("");
    LLVMSetTarget(mod, "x86_64-pc-linux-gnu");

    // Create LLVM functions without bodies for print and read externs
    LLVMTypeRef print_params[] = { LLVMInt32Type() };
    print_type = LLVMFunctionType(LLVMVoidType(), print_params, 1, 0);
    print_func = LLVMAddFunction(mod, root->prog.ext1->ext.name, print_type);
    read_type = LLVMFunctionType(LLVMInt32Type(), {}, 0, 0);
    read_func = LLVMAddFunction(mod, root->prog.ext2->ext.name, read_type);

    LLVMBuilderRef builder = LLVMCreateBuilder();

    bool func_has_param = (root->prog.func->func.param != NULL);
    LLVMTypeRef param_types[] = { LLVMInt32Type() };
    if (func_has_param)
        func_type = LLVMFunctionType(LLVMInt32Type(), param_types, 1, 0);
    else
        func_type = LLVMFunctionType(LLVMInt32Type(), nullptr, 0, 0);

    func = LLVMAddFunction(mod, root->prog.func->func.name, func_type);

    LLVMBasicBlockRef entryBB = LLVMAppendBasicBlock(func, "entry");
    LLVMPositionBuilderAtEnd(builder, entryBB);

    // Add Alloca statements for every variable in var_map
    for (pair<const string, LLVMValueRef>& var : var_map) {
        // I'm building the alloca instructions with the variable names as pointer to make
        // the IR clearer instead of using "" which would default to using numbers
        var.second = LLVMBuildAlloca(builder, LLVMInt32Type(), var.first.c_str()); 
        LLVMSetAlignment(var.second, 4);
    }

    ret_ref = LLVMBuildAlloca(builder, LLVMInt32Type(), "ret_var");
    LLVMSetAlignment(ret_ref, 4);
    // Parameter indexing is 0-based. Only zero/one parameter in our MINIC
    if (func_has_param) {
        string param_name = root->prog.func->func.param->stmt.decl.name;
        LLVMBuildStore(builder, LLVMGetParam(func, 0), var_map.at(param_name));
    }
    
    retBB = LLVMAppendBasicBlock(func, "return");
    LLVMPositionBuilderAtEnd(builder, retBB);
    LLVMValueRef ret_val = LLVMBuildLoad2(builder, LLVMInt32Type(), ret_ref, "");
    LLVMBuildRet(builder, ret_val);

    // Generate IR for the function body
    LLVMBasicBlockRef exitBB = genIRStmt(root->prog.func->func.body, builder, entryBB);
    LLVMValueRef terminator = LLVMGetBasicBlockTerminator(exitBB);
    if (!terminator) {
        LLVMPositionBuilderAtEnd(builder, exitBB);
        // Gen an unconditional branch to retBB
        LLVMBuildBr(builder, retBB);
    }

    LLVMClearInsertionPosition(builder);
    // Do BFS to remove BBs that don't have pred BBs (barring Entry BB)
    removeNoPredBBs(entryBB, func);

    // Memory cleanup
    var_map.clear();
    LLVMDisposeBuilder(builder);
    return mod;
}
