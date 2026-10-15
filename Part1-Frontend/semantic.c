#include <stdio.h>
#include <string>
#include <cstring>
#include "semantic.h"

vector<vector<string>> stack;
char* func_name;
bool func_has_param;

int semantic_analysis(astNode *root) {
	switch(root->type) {
		case ast_prog: {
			return semantic_analysis(root->prog.func);
	        }
		case ast_func: {
		        func_name = root->func.name;
			func_has_param = (root->func.param != NULL);
			stack.push_back(vector<string>());
			int error = 0;

			if(root->func.param != NULL)
				error = semantic_analysis(root->func.param);
			
			for (astNode *statement : *root->func.body->stmt.block.stmt_list)
				if (semantic_analysis(statement) == 1)
					error = 1;
			
			stack.pop_back();
			return error;
		}
	        case ast_extern: {
			return 0;
	        }
	        case ast_var: {
			string name = root->var.name;
			for (int i = 0; i < stack.size(); i++) {
				for (string var : stack[i]) {
					if (var == name)
						return 0;
				}
			}
			
			return 1;
	        }
	        case ast_cnst: {
			return 0;
	        }
                case ast_bexpr: {
			return semantic_analysis(root->bexpr.lhs) ||
			       semantic_analysis(root->bexpr.rhs);
	        }
		case ast_uexpr: {
			return semantic_analysis(root->uexpr.expr);
	        }
	        case ast_rexpr: {
			return semantic_analysis(root->rexpr.lhs) ||
			       semantic_analysis(root->rexpr.rhs);
		}
		case ast_stmt: {
			switch(root->stmt.type) {
				case ast_decl: {
					string name = root->stmt.decl.name;
					for (string var : stack.back()) {
						if (var == name) 
							return 1;
					}
					stack.back().push_back(name);
					return 0;
				}
				case ast_asgn: {
					return semantic_analysis(root->stmt.asgn.lhs) ||
					semantic_analysis(root->stmt.asgn.rhs);
          			}
			        case ast_block: {
					stack.push_back(vector<string>());
			        	for (astNode *statement : *root->stmt.block.stmt_list) {
						if(semantic_analysis(statement) == 1)
							return 1;
					}
					stack.pop_back();
				        return 0;
				}
			        case ast_ret: {
			        	return semantic_analysis(root->stmt.ret.expr);
			        }
				case ast_call: {
				        if (strcmp(root->stmt.call.name, "read") != 0 && strcmp(root->stmt.call.name, "print") != 0 && strcmp(root->stmt.call.name, func_name) != 0)
						return 1;
					if (strcmp(root->stmt.call.name, func_name) == 0)
						if (func_has_param != (root->stmt.call.param != NULL))
								return 1;
					if(root->stmt.call.param != NULL)
			 			return semantic_analysis(root->stmt.call.param);
					return 0;
		                }
				case ast_while: {
			        	return semantic_analysis(root->stmt.whilen.cond) ||
					       semantic_analysis(root->stmt.whilen.body);
                                }
	                        case ast_if: {
	     				int cond_error = semantic_analysis(root->stmt.ifn.cond);
					int if_error = semantic_analysis(root->stmt.ifn.if_body);
					int else_error = 0;
					if(root->stmt.ifn.else_body != NULL)
						else_error = semantic_analysis(root->stmt.ifn.else_body);
					return cond_error || if_error || else_error;
                                }
     				default:
					return 0;					     
			}
		}
                default:
			return 0;
	}		       
}
