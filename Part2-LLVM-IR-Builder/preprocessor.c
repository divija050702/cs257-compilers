/* PREPROCESSING STAGE

The preprocessing is done after the lexical, syntactic, and semantic analysis
and before the LLVM IR building. In this stage, we rename variables 
*/

#include <stdio.h>
#include <string>
#include <cstring>
#include <vector>
#include <utility>
#include <map>
#include <algorithm>
#include <cstdlib>
#include <sys/types.h>
#include <llvm-c/Core.h>
#include "preprocessor.h"
using namespace std;

static vector<vector<pair<string, string>>> stack;
static vector<string> seen_variables;
map<string, LLVMValueRef> var_map;

void preprocess(astNode *root) {
    if(root == nullptr)
        return;
    
    switch(root->type) {
        case ast_prog : {
            stack.clear();
            seen_variables.clear();
            var_map.clear();

            preprocess(root->prog.func);
            break;
        }
        case ast_func: {
            stack.push_back(vector<pair<string, string>>());

            preprocess(root->func.param);

            for(astNode *statement : *root->func.body->stmt.block.stmt_list)
                preprocess(statement);

            stack.pop_back();
            break;
        }
        case ast_extern: {
            break;
        }
        case ast_var: {
            // Replace uses of renamed variables
            string name = root->var.name;
            bool found = false;
            for (ssize_t i = (ssize_t)stack.size()-1; i >= 0 && !found; i--) {
                for (pair<string, string> entry : stack[i]) {
                    if (entry.first == name) {
                        if (entry.second != name) {
                            free(root->var.name);
                            root->var.name = strdup(entry.second.c_str());
                        }
                        found = true;
                        break;
                    }
                }
            }
            break;
        }
        case ast_cnst: {
            break;
        }
        case ast_bexpr: {
            preprocess(root->bexpr.lhs);
            preprocess(root->bexpr.rhs);
            break;
        }
        case ast_uexpr: {
            preprocess(root->uexpr.expr);
            break;
        }
        case ast_rexpr: {
            preprocess(root->rexpr.lhs);
            preprocess(root->rexpr.rhs);
            break;
        }
        case ast_stmt: {
            switch(root->stmt.type) {
                case ast_decl: {
                    string var_name = root->stmt.decl.name;
                    string new_name = var_name;
                    int suffix = 1;
                    while (find(seen_variables.begin(), seen_variables.end(), new_name) != seen_variables.end()) {
                        new_name = var_name + to_string(suffix);
                        suffix++;
                    }
                    seen_variables.push_back(new_name);
                    stack.back().push_back({var_name, new_name});
                    // Update declaration if renaming
                    if (new_name != var_name) {
                        free(root->stmt.decl.name);
                        root->stmt.decl.name = strdup(new_name.c_str());
                    }
                    // Add variable to allocation map
                    var_map[new_name] = nullptr;
                    break;
                }
                case ast_asgn: {
                    preprocess(root->stmt.asgn.lhs);
                    preprocess(root->stmt.asgn.rhs);
                    break;
                }
                case ast_block: {
                    // Push new stack frame, 
                    // enter block, preprocess block, exit block, 
                    // pop new stack frame
                    stack.push_back(vector<pair<string, string>>());
                    for (astNode *statement : *root->stmt.block.stmt_list) {
                        preprocess(statement);
                    }
                    stack.pop_back();
                    break;
                }
                case ast_ret: {
                    preprocess(root->stmt.ret.expr);
                    break;
                }
                case ast_call: {
                    preprocess(root->stmt.call.param);
                    break;
                }
                case ast_while: {
                    preprocess(root->stmt.whilen.cond);
                    preprocess(root->stmt.whilen.body);
                    break;
                }
                case ast_if: {
                    preprocess(root->stmt.ifn.cond);
                    preprocess(root->stmt.ifn.if_body);
                    if(root->stmt.ifn.else_body != NULL)
                        preprocess(root->stmt.ifn.else_body);
                    break;
                }
                default:
                    return;
            }
            break;
        }
        default:
            return;
    }
}
