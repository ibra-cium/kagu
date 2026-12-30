#include "semantic.h"
#include "symtab.h"
#include "messages.h"
#include "keywords.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int in_function = 0;
static int loop_depth = 0;
static DataType current_ret_type = TYPE_NONE;   /* of the kaj being checked */
static Node *current_parent = NULL;

void semantic_reset(void) {
    in_function = 0;
    loop_depth = 0;
    current_ret_type = TYPE_NONE;
    current_parent = NULL;
}

static void walk_node(Node *node, ErrorList *errors);

static void report_undeclared(ErrorList *errors, int line, const char *name) {
    char msg[256];
    snprintf(msg, sizeof(msg), MSG_ERR_UNDECLARED, line, name);
    const char *hint = keyword_suggest(name);
    if (hint) {
        char hint_buf[256];
        snprintf(hint_buf, sizeof(hint_buf), MSG_SUGGEST_KEYWORD, hint);
        err_add_hint(errors, E_SEMANTIC, line, 0, msg, hint_buf);
    } else {
        err_add(errors, E_SEMANTIC, line, 0, msg);
    }
    st_declare(name, TYPE_INT, line, 0, 0);
}

static void report_redeclared(ErrorList *errors, int line, const char *name, int orig_line) {
    char msg[256];
    snprintf(msg, sizeof(msg), MSG_ERR_REDECLARED, line, name, orig_line);
    err_add(errors, E_SEMANTIC, line, 0, msg);
}

static void check_bare_array(Node *node, ErrorList *errors) {
    if (!node) return;
    if (node->inferred_arr != 0) {
        const char *name = "talika";
        if (node->type == N_VARIABLE) name = node->as.variable.name;
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_ARRAY_NAKED, node->line, name);
        err_add(errors, E_SEMANTIC, node->line, 0, msg);
    }
}

static int is_literal_zero(Node *node) {
    if (!node) return 0;
    if (node->type == N_LITERAL_NUM) {
        return node->as.num.value == 0.0;
    }
    if (node->type == N_CHAR_LIT) {
        return node->as.ch.value == 0;
    }
    if (node->type == N_UNARY && (node->as.unary.op == T_MINUS || node->as.unary.op == T_PLUS)) {
        return is_literal_zero(node->as.unary.operand);
    }
    return 0;
}

static int is_comparison(Node *node) {
    if (!node) return 0;
    if (node->type == N_UNARY && node->as.unary.op == T_BANG) {
        return 1;
    }
    if (node->type == N_BINARY) {
        TokenType op = node->as.binary.op;
        if (op == T_EQ || op == T_NEQ || op == T_LT || op == T_LTE || op == T_GT || op == T_GTE || op == T_AND || op == T_OR) {
            return 1;
        }
    }
    return 0;
}

static void check_condition(Node *cond, const char *stmt_type, ErrorList *errors) {
    if (!cond) return;
    if (!is_comparison(cond)) {
        char msg[256];
        if (strcmp(stmt_type, "jodi") == 0) {
            snprintf(msg, sizeof(msg), MSG_WARN_COND_JODI, cond->line);
        } else if (strcmp(stmt_type, "jotokkhon") == 0) {
            snprintf(msg, sizeof(msg), MSG_WARN_COND_JOTOKKHON, cond->line);
        } else if (strcmp(stmt_type, "chalao") == 0) {
            snprintf(msg, sizeof(msg), MSG_WARN_COND_CHALAO, cond->line);
        }
        err_add(errors, E_SEMANTIC, cond->line, 0, msg);
    }
}

static const char *type_to_bangalish(DataType t) {
    switch (t) {
        case TYPE_INT: return "shongkha";
        case TYPE_FLOAT: return "doshomik";
        case TYPE_STR: return "lekha";
        case TYPE_CHAR: return "okkhor";
        default: return "ojana";
    }
}

static void check_assignment_types(DataType target_type, DataType val_type, int line, ErrorList *errors) {
    if (target_type == TYPE_NONE || val_type == TYPE_NONE) return;

    if (target_type == TYPE_CHAR && val_type == TYPE_STR) {
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_ASSIGN_STR_TO_CHAR, line);
        err_add_hint(errors, E_SEMANTIC, line, 0, msg, MSG_SUGGEST_ASSIGN_STR_TO_CHAR);
    } else if (target_type == TYPE_STR && val_type == TYPE_CHAR) {
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_ASSIGN_CHAR_TO_STR, line);
        err_add(errors, E_SEMANTIC, line, 0, msg);
    } else if ((target_type == TYPE_CHAR && val_type == TYPE_FLOAT) ||
               (target_type == TYPE_FLOAT && val_type == TYPE_CHAR)) {
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_CHAR_FLOAT_MIX, line);
        err_add(errors, E_SEMANTIC, line, 0, msg);
    } else if (target_type == TYPE_STR && val_type != TYPE_STR) {
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_ASSIGN_NUM_TO_STR, line);
        err_add(errors, E_SEMANTIC, line, 0, msg);
    } else if (target_type != TYPE_STR && val_type == TYPE_STR) {
        char msg[256];
        snprintf(msg, sizeof(msg), MSG_ERR_ASSIGN_STR_TO_NUM, line);
        err_add(errors, E_SEMANTIC, line, 0, msg);
    }
}

static int has_return(Node *node) {
    if (!node) return 0;
    if (node->type == N_RETURN) return 1;
    if (node->type == N_BLOCK) {
        if (node->as.block.count == 0) return 0;
        return has_return(node->as.block.items[node->as.block.count - 1]);
    }
    if (node->type == N_IF) {
        if (!node->as.if_stmt.else_b) return 0;
        return has_return(node->as.if_stmt.then_b) && has_return(node->as.if_stmt.else_b);
    }
    return 0;
}

static void walk_block(Node **items, int count, ErrorList *errors) {
    st_push_scope();
    for (int i = 0; i < count; i++) {
        walk_node(items[i], errors);
    }
    st_pop_scope();
}

static void walk_node(Node *node, ErrorList *errors) {
    if (!node) return;

    Node *parent = current_parent;
    current_parent = node;

    switch (node->type) {
        case N_PROGRAM:
            for (int i = 0; i < node->as.program.count; i++) {
                walk_node(node->as.program.items[i], errors);
            }
            break;

        case N_VAR_DECL:
            if (node->as.var_decl.is_pointer && node->as.var_decl.t == TYPE_STR) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_PTR_STR, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            if (!st_declare(node->as.var_decl.name, node->as.var_decl.t, node->line, node->as.var_decl.array_size, node->as.var_decl.is_pointer)) {
                Symbol *orig = st_lookup_current(node->as.var_decl.name);
                int orig_line = orig ? orig->declared_line : 0;
                report_redeclared(errors, node->line, node->as.var_decl.name, orig_line);
            } else if (parent && parent->type == N_PROGRAM) {
                st_lookup_current(node->as.var_decl.name)->decl = node;
            }
            if (node->as.var_decl.array_size != 0 && node->as.var_decl.array_size != -1) {
                if (node->as.var_decl.array_size < 1 || node->as.var_decl.array_size > 10000) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_ARRAY_SIZE, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
                if (node->as.var_decl.t == TYPE_STR) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_ARRAY_STR, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
            }
            if (node->as.var_decl.init) {
                walk_node(node->as.var_decl.init, errors);
                if (node->as.var_decl.array_size != 0 && node->as.var_decl.init->type == N_ARR_INIT) {
                    int count = node->as.var_decl.init->as.arr_init.count;
                    if (node->as.var_decl.array_size != -1 && count > node->as.var_decl.array_size) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_INIT_COUNT, node->line, node->as.var_decl.name, node->as.var_decl.array_size, count);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                    for (int i = 0; i < count; i++) {
                        DataType elem_type = node->as.var_decl.init->as.arr_init.items[i]->inferred;
                        if (elem_type != TYPE_NONE && elem_type != node->as.var_decl.t) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_INIT_TYPE, node->as.var_decl.init->as.arr_init.items[i]->line, node->as.var_decl.name, type_to_bangalish(node->as.var_decl.t));
                            err_add(errors, E_SEMANTIC, node->as.var_decl.init->as.arr_init.items[i]->line, 0, msg);
                        }
                    }
                } else if (node->as.var_decl.init->type != N_ARR_INIT) {
                    check_bare_array(node->as.var_decl.init, errors);
                    DataType init_type = node->as.var_decl.init->inferred;
                    int init_ptr = node->as.var_decl.init->inferred_ptr;
                    
                    if (node->as.var_decl.is_pointer) {
                        if (node->as.var_decl.init->type == N_NULL) {
                            /* fine */
                        } else if (init_ptr) {
                            if (init_type != TYPE_NONE && init_type != node->as.var_decl.t) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), MSG_ERR_PTR_TYPE_MISMATCH, node->line, node->as.var_decl.name, type_to_bangalish(node->as.var_decl.t));
                                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                            }
                        } else {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_PTR_ASSIGN_NUM, node->line);
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        }
                    } else if (node->as.var_decl.init->type == N_NULL) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_NULL_TO_NONPTR, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    } else if (init_type != TYPE_NONE) {
                        check_assignment_types(node->as.var_decl.t, init_type, node->line, errors);
                    }
                }
            }
            break;

        case N_FUNC_DECL:
            {
                Symbol *self = st_lookup(node->as.func_decl.name);
                if (self) self->is_defined = 1;
            }
            st_push_scope();
            for (int i = 0; i < node->as.func_decl.param_count; i++) {
                Node *param = node->as.func_decl.params[i];
                if (param->as.var_decl.is_pointer && param->as.var_decl.t == TYPE_STR) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_PTR_STR, param->line);
                    err_add(errors, E_SEMANTIC, param->line, 0, msg);
                }
                if (!st_declare(param->as.var_decl.name, param->as.var_decl.t, param->line, param->as.var_decl.array_size, param->as.var_decl.is_pointer)) {
                    Symbol *orig = st_lookup_current(param->as.var_decl.name);
                    int orig_line = orig ? orig->declared_line : 0;
                    report_redeclared(errors, param->line, param->as.var_decl.name, orig_line);
                }
            }
            in_function = 1;
            current_ret_type = node->as.func_decl.ret_type;
            walk_node(node->as.func_decl.body, errors);
            current_ret_type = TYPE_NONE;
            in_function = 0;
            if (!has_return(node->as.func_decl.body)) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_MISSING_RETURN, node->line, node->as.func_decl.name);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            st_pop_scope();
            break;

        case N_BLOCK:
            walk_block(node->as.block.items, node->as.block.count, errors);
            break;

        case N_IF:
            walk_node(node->as.if_stmt.cond, errors);
            check_bare_array(node->as.if_stmt.cond, errors);
            check_condition(node->as.if_stmt.cond, "jodi", errors);
            walk_node(node->as.if_stmt.then_b, errors);
            if (node->as.if_stmt.else_b) {
                walk_node(node->as.if_stmt.else_b, errors);
            }
            break;

        case N_WHILE:
            walk_node(node->as.while_stmt.cond, errors);
            check_bare_array(node->as.while_stmt.cond, errors);
            check_condition(node->as.while_stmt.cond, "jotokkhon", errors);
            loop_depth++;
            walk_node(node->as.while_stmt.body, errors);
            loop_depth--;
            break;

        case N_FOR:
            st_push_scope();
            if (node->as.for_stmt.init) walk_node(node->as.for_stmt.init, errors);
            if (node->as.for_stmt.cond) {
                walk_node(node->as.for_stmt.cond, errors);
                check_bare_array(node->as.for_stmt.cond, errors);
                check_condition(node->as.for_stmt.cond, "chalao", errors);
            }
            if (node->as.for_stmt.step) walk_node(node->as.for_stmt.step, errors);
            loop_depth++;
            if (node->as.for_stmt.body) walk_node(node->as.for_stmt.body, errors);
            loop_depth--;
            st_pop_scope();
            break;

        case N_RETURN:
            if (!in_function) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_TOP_LEVEL_RETURN, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            } else if (!node->as.return_stmt.expr) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_EMPTY_RETURN, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            if (node->as.return_stmt.expr) {
                walk_node(node->as.return_stmt.expr, errors);
                check_bare_array(node->as.return_stmt.expr, errors);
                /* A returned value follows the same type rules as an assignment. */
                check_assignment_types(current_ret_type, node->as.return_stmt.expr->inferred, node->line, errors);
            }
            break;

        case N_BREAK:
            if (loop_depth == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_BREAK_OUTSIDE_LOOP, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            break;

        case N_PRINT:
            for (int i = 0; i < node->as.print_stmt.argc; i++) {
                walk_node(node->as.print_stmt.args[i], errors);
                check_bare_array(node->as.print_stmt.args[i], errors);
            }
            break;

        case N_INPUT:
            walk_node(node->as.input_stmt.target, errors);
            if (node->as.input_stmt.target->type == N_VARIABLE) {
                const char *name = node->as.input_stmt.target->as.variable.name;
                if (!st_lookup(name)) {
                    report_undeclared(errors, node->line, name);
                    node->inferred = TYPE_INT;
                } else {
                    Symbol *sym = st_lookup(name);
                    node->inferred = sym->type;
                }
            } else {
                node->inferred = node->as.input_stmt.target->inferred;
            }
            break;

        case N_EXPR_STMT:
            walk_node(node->as.expr_stmt.expr, errors);
            check_bare_array(node->as.expr_stmt.expr, errors);
            break;

        case N_BINARY:
            walk_node(node->as.binary.left, errors);
            check_bare_array(node->as.binary.left, errors);
            walk_node(node->as.binary.right, errors);
            check_bare_array(node->as.binary.right, errors);
            {
                DataType left = node->as.binary.left->inferred;
                DataType right = node->as.binary.right->inferred;
                TokenType op = node->as.binary.op;

                int left_ptr = node->as.binary.left->inferred_ptr;
                int right_ptr = node->as.binary.right->inferred_ptr;

                if (left_ptr || right_ptr) {
                    if (op == T_PLUS || op == T_MINUS || op == T_STAR || op == T_SLASH || op == T_MOD) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_PTR_ARITH, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        node->inferred = TYPE_INT;
                        node->inferred_ptr = 1;
                    } else if (op == T_EQ || op == T_NEQ) {
                        node->inferred = TYPE_INT;
                        node->inferred_ptr = 0;
                    } else if (op == T_LT || op == T_LTE || op == T_GT || op == T_GTE) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_PTR_COMPARE, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        node->inferred = TYPE_INT;
                        node->inferred_ptr = 0;
                    } else {
                        node->inferred = TYPE_INT;
                        node->inferred_ptr = 0;
                    }
                } else if (op == T_PLUS || op == T_MINUS || op == T_STAR || op == T_SLASH || op == T_MOD) {
                    if ((op == T_SLASH || op == T_MOD) && is_literal_zero(node->as.binary.right)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_DIV_ZERO, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                    if (left == TYPE_STR || right == TYPE_STR) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_TYPE_MIX_STR, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        node->inferred = TYPE_FLOAT;
                    } else if ((left == TYPE_CHAR && right == TYPE_FLOAT) || (left == TYPE_FLOAT && right == TYPE_CHAR)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_CHAR_FLOAT_MIX, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        node->inferred = TYPE_INT;
                    } else if (left == TYPE_FLOAT || right == TYPE_FLOAT) {
                        if (op == T_MOD) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_MOD_TYPE, node->line, "%");
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        }
                        node->inferred = TYPE_FLOAT;
                    } else {
                        node->inferred = TYPE_INT;
                    }
                } else if (op == T_EQ || op == T_NEQ || op == T_LT || op == T_LTE || op == T_GT || op == T_GTE) {
                    if ((left == TYPE_STR && right != TYPE_STR) || (left != TYPE_STR && right == TYPE_STR)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_TYPE_MIX_STR, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    } else if ((left == TYPE_CHAR && right == TYPE_FLOAT) || (left == TYPE_FLOAT && right == TYPE_CHAR)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_CHAR_FLOAT_MIX, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    } else if (left == TYPE_STR && right == TYPE_STR) {
                        if (op != T_EQ && op != T_NEQ) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_COMPARE_STR, node->line);
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        }
                    }
                    node->inferred = TYPE_INT;
                } else if (op == T_AND || op == T_OR) {
                    if (left == TYPE_STR || right == TYPE_STR) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_TYPE_MIX_STR, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    } else if ((left == TYPE_CHAR && right == TYPE_FLOAT) || (left == TYPE_FLOAT && right == TYPE_CHAR)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_CHAR_FLOAT_MIX, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                    node->inferred = TYPE_INT;
                }
            }
            break;

        case N_UNARY:
            walk_node(node->as.unary.operand, errors);
            if (node->as.unary.op != T_ADDR) {
                check_bare_array(node->as.unary.operand, errors);
            }
            if (node->as.unary.operand->inferred == TYPE_STR) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_TYPE_MIX_STR, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            if (node->as.unary.operand->inferred_ptr) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_PTR_ARITH, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            /* ulto always gives sotti/mittha, whatever it is applied to */
            node->inferred = (node->as.unary.op == T_BANG || node->as.unary.operand->inferred == TYPE_STR)
                             ? TYPE_INT : node->as.unary.operand->inferred;
            break;

        case N_ASSIGN:
            if (node->as.assign.target->type == N_VARIABLE || node->as.assign.target->type == N_INDEX || node->as.assign.target->type == N_DEREF) {
                walk_node(node->as.assign.target, errors);
                node->inferred = node->as.assign.target->inferred;
                node->inferred_ptr = node->as.assign.target->inferred_ptr;
                
                if (node->as.assign.target->type == N_VARIABLE) {
                    Symbol *sym = st_lookup(node->as.assign.target->as.variable.name);
                    if (sym && sym->array_size != 0) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_ARRAY_ASSIGN, node->line);
                        err_add_hint(errors, E_SEMANTIC, node->line, 0, msg, "Loop diye ek ek kore copy koro.");
                    }
                }
            } else {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_NOT_LVALUE, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                node->inferred = TYPE_INT;
            }
            
            if (node->as.assign.op != T_ASSIGN && node->inferred == TYPE_STR) {
                char msg[256];
                const char *op_str = "";
                switch(node->as.assign.op) {
                    case T_PLUS_EQ: op_str = "+="; break;
                    case T_MINUS_EQ: op_str = "-="; break;
                    case T_STAR_EQ: op_str = "*="; break;
                    case T_SLASH_EQ: op_str = "/="; break;
                    case T_MOD_EQ: op_str = "%="; break;
                    default: op_str = "?="; break;
                }
                snprintf(msg, sizeof(msg), MSG_ERR_COMPOUND_TYPE, node->line, op_str);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            
            walk_node(node->as.assign.value, errors);
            check_bare_array(node->as.assign.value, errors);
            
            if (node->as.assign.op == T_SLASH_EQ || node->as.assign.op == T_MOD_EQ) {
                if (is_literal_zero(node->as.assign.value)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_DIV_ZERO, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
            }

            if (node->as.assign.op == T_MOD_EQ) {
                if (node->inferred == TYPE_FLOAT || (node->as.assign.value && node->as.assign.value->inferred == TYPE_FLOAT)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_MOD_TYPE, node->line, "%=");
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
            }
            
            if (node->as.assign.value) {
                int is_ptr = node->as.assign.target->inferred_ptr;
                int init_ptr = node->as.assign.value->inferred_ptr;
                DataType val_type = node->as.assign.value->inferred;
                
                if (is_ptr) {
                    if (node->as.assign.value->type == N_NULL) {
                        /* fine */
                    } else if (init_ptr) {
                        if (val_type != TYPE_NONE && val_type != node->inferred) {
                            char msg[256];
                            const char *name = (node->as.assign.target->type == N_VARIABLE) ? node->as.assign.target->as.variable.name : "pointer";
                            snprintf(msg, sizeof(msg), MSG_ERR_PTR_TYPE_MISMATCH, node->line, name, type_to_bangalish(node->inferred));
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        }
                    } else {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_PTR_ASSIGN_NUM, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                } else if (node->as.assign.value->type == N_NULL) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_NULL_TO_NONPTR, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                } else if (val_type != TYPE_NONE) {
                    check_assignment_types(node->inferred, val_type, node->line, errors);
                }
            }
            break;
            
        case N_INCDEC:
            if (node->as.incdec.target->type == N_VARIABLE || node->as.incdec.target->type == N_INDEX || node->as.incdec.target->type == N_DEREF) {
                walk_node(node->as.incdec.target, errors);
                node->inferred = node->as.incdec.target->inferred;
            } else {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_INC_TARGET, node->line, node->as.incdec.is_inc ? "++" : "--");
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                node->inferred = TYPE_INT;
            }
            
            if (node->inferred == TYPE_STR || node->as.incdec.target->inferred_ptr || node->as.incdec.target->inferred_arr != 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_INC_TARGET, node->line, node->as.incdec.is_inc ? "++" : "--");
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            break;

        case N_CALL:
            if (!st_lookup(node->as.call.name)) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_UNDEF_FUNC, node->line, node->as.call.name);
                const char *hint = st_suggest_function(node->as.call.name);
                if (hint) {
                    char hint_buf[256];
                    snprintf(hint_buf, sizeof(hint_buf), MSG_SUGGEST_KEYWORD, hint);
                    err_add_hint(errors, E_SEMANTIC, node->line, 0, msg, hint_buf);
                } else {
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
                node->inferred = TYPE_INT;
                for (int i = 0; i < node->as.call.argc; i++) {
                    walk_node(node->as.call.args[i], errors);
                }
            } else {
                Symbol *sym = st_lookup(node->as.call.name);
                node->inferred = sym->type;
                if (sym->is_function) {
                    /* C reads top to bottom, so a kaj that is called above its
                     * own definition needs a prototype in the generated code. */
                    if (in_function && !sym->is_defined && sym->decl) {
                        sym->decl->as.func_decl.needs_prototype = 1;
                    }
                    if (sym->param_count != node->as.call.argc) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_ARG_COUNT, node->line, node->as.call.name, sym->param_count, node->as.call.argc);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                }
                for (int i = 0; i < node->as.call.argc; i++) {
                    walk_node(node->as.call.args[i], errors);
                    if (sym->is_function && sym->param_types && i < sym->param_count) {
                        DataType expected = sym->param_types[i];
                        int expected_arr = (sym->param_arrs && sym->param_arrs[i] == -1);
                        int expected_ptr = (sym->param_ptrs && sym->param_ptrs[i]);
                        DataType actual = node->as.call.args[i]->inferred;
                        int actual_arr = (node->as.call.args[i]->inferred_arr != 0);
                        int actual_ptr = node->as.call.args[i]->inferred_ptr;
                        
                        if (expected_ptr) {
                            if (node->as.call.args[i]->type == N_NULL) {
                                /* fine */
                            } else if (!actual_ptr) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), MSG_ERR_ARG_TYPE, node->line, node->as.call.name, i + 1, type_to_bangalish(expected));
                                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                            } else if (expected != TYPE_NONE && actual != TYPE_NONE && expected != actual) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), MSG_ERR_ARG_TYPE, node->line, node->as.call.name, i + 1, type_to_bangalish(expected));
                                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                            }
                        } else if (node->as.call.args[i]->type == N_NULL) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_NULL_TO_NONPTR, node->line);
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        } else if (actual_ptr) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_ARG_TYPE, node->line, node->as.call.name, i + 1, type_to_bangalish(expected));
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        } else if (expected_arr != actual_arr) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), MSG_ERR_ARG_KIND, node->line, node->as.call.name, i + 1);
                            err_add(errors, E_SEMANTIC, node->line, 0, msg);
                        } else if (expected != TYPE_NONE && actual != TYPE_NONE) {
                            int compatible = 1;
                            if (expected == TYPE_STR && actual != TYPE_STR) compatible = 0;
                            if (expected != TYPE_STR && actual == TYPE_STR) compatible = 0;
                            if ((expected == TYPE_CHAR && actual == TYPE_FLOAT) || (expected == TYPE_FLOAT && actual == TYPE_CHAR)) compatible = 0;
                            if (expected_arr && actual_arr && expected != actual) compatible = 0;
                            
                            if (!compatible) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), MSG_ERR_ARG_TYPE, node->line, node->as.call.name, i + 1, type_to_bangalish(expected));
                                err_add(errors, E_SEMANTIC, node->line, 0, msg);
                            }
                        }
                    }
                }
            }
            break;

        case N_LITERAL_NUM:
            if (node->as.num.value == (long long)node->as.num.value) {
                node->inferred = TYPE_INT;
            } else {
                node->inferred = TYPE_FLOAT;
            }
            break;

        case N_LITERAL_STR:
            node->inferred = TYPE_STR;
            break;

        case N_CHAR_LIT:
            node->inferred = TYPE_CHAR;
            break;

        case N_VARIABLE:
            if (!st_lookup(node->as.variable.name)) {
                report_undeclared(errors, node->line, node->as.variable.name);
                node->inferred = TYPE_INT;
                node->inferred_arr = 0;
                node->inferred_ptr = 0;
            } else {
                Symbol *sym = st_lookup(node->as.variable.name);
                node->inferred = sym->type;
                node->inferred_arr = sym->array_size;
                node->inferred_ptr = sym->is_pointer;
                /* A top-level variable normally lives inside C's main(). If a
                 * kaj uses it too, codegen has to move it to file scope. */
                if (in_function && !sym->is_function && sym->decl) {
                    sym->decl->as.var_decl.is_shared = 1;
                }
            }
            break;

        case N_INDEX:
            walk_node(node->as.index_expr.target, errors);
            walk_node(node->as.index_expr.index, errors);
            check_bare_array(node->as.index_expr.index, errors);
            
            if (node->as.index_expr.target->type == N_VARIABLE) {
                Symbol *sym = st_lookup(node->as.index_expr.target->as.variable.name);
                if (sym && sym->array_size == 0) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_INDEX_NOT_ARRAY, node->line, sym->name);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }
            } else if (node->as.index_expr.target->inferred_arr == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_INDEX_NOT_ARRAY, node->line, "???");
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            
            if (node->as.index_expr.index->inferred != TYPE_INT) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_INDEX_TYPE, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            node->inferred = node->as.index_expr.target->inferred;
            node->inferred_arr = 0;
            break;

        case N_LENGTH:
            walk_node(node->as.length_expr.target, errors);
            {
                int arr_size = 0;
                if (node->as.length_expr.target->type == N_VARIABLE) {
                    Symbol *sym = st_lookup(node->as.length_expr.target->as.variable.name);
                    if (sym) {
                        arr_size = sym->array_size;
                    }
                } else {
                    arr_size = node->as.length_expr.target->inferred_arr;
                }
                
                if (arr_size > 0) {
                    node->type = N_LITERAL_NUM;
                    node->as.num.value = arr_size;
                    node->inferred = TYPE_INT;
                } else if (arr_size == -1) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_LENGTH_PARAM, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    node->inferred = TYPE_INT;
                } else {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_LENGTH_NOT_ARRAY, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    node->inferred = TYPE_INT;
                }
            }
            break;

        case N_ARR_INIT:
            for (int i = 0; i < node->as.arr_init.count; i++) {
                walk_node(node->as.arr_init.items[i], errors);
            }
            if (node->as.arr_init.count > 0) {
                node->inferred = node->as.arr_init.items[0]->inferred;
            } else {
                node->inferred = TYPE_NONE;
            }
            break;

        case N_ADDR:
            walk_node(node->as.addr_expr.operand, errors);
            if (node->as.addr_expr.operand->type != N_VARIABLE && node->as.addr_expr.operand->type != N_INDEX && node->as.addr_expr.operand->type != N_DEREF) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_ADDR_NOT_LVALUE, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            node->inferred = node->as.addr_expr.operand->inferred;
            node->inferred_ptr = 1;
            break;

        case N_DEREF:
            walk_node(node->as.deref_expr.operand, errors);
            if (!node->as.deref_expr.operand->inferred_ptr) {
                const char *name = "???";
                if (node->as.deref_expr.operand->type == N_VARIABLE) {
                    name = node->as.deref_expr.operand->as.variable.name;
                }
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_DEREF_NOT_PTR, node->line, name);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }
            node->inferred = node->as.deref_expr.operand->inferred;
            node->inferred_ptr = 0;
            break;

        case N_NULL:
            node->inferred = TYPE_NONE;
            node->inferred_ptr = 1;
            break;

        case N_PRECISION:
            walk_node(node->as.precision.value, errors);
            node->inferred = TYPE_NONE;
            node->inferred_arr = 0;
            node->inferred_ptr = 0;

            if (parent != NULL && parent->type == N_PRECISION) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_GHOR_CHAIN, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            } else if (parent == NULL || parent->type != N_PRINT) {
                char msg[256];
                snprintf(msg, sizeof(msg), MSG_ERR_GHOR_PLACE, node->line);
                err_add(errors, E_SEMANTIC, node->line, 0, msg);
            }

            if (parent != NULL && parent->type == N_PRINT) {
                if (node->as.precision.digits < 0 || node->as.precision.digits > 17) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), MSG_ERR_GHOR_RANGE, node->line);
                    err_add(errors, E_SEMANTIC, node->line, 0, msg);
                }

                if (node->as.precision.value && node->as.precision.value->type != N_PRECISION) {
                    DataType val_type = node->as.precision.value->inferred;
                    int val_ptr = node->as.precision.value->inferred_ptr;
                    int val_arr = node->as.precision.value->inferred_arr;
                    if (val_type != TYPE_NONE && (val_type != TYPE_FLOAT || val_ptr || val_arr != 0)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), MSG_ERR_GHOR_TYPE, node->line);
                        err_add(errors, E_SEMANTIC, node->line, 0, msg);
                    }
                }
            }
            break;

        default:
            break;
    }

    current_parent = parent;
}

static void first_pass_functions(Node *ast, ErrorList *errors) {
    if (!ast || ast->type != N_PROGRAM) return;

    for (int i = 0; i < ast->as.program.count; i++) {
        Node *decl = ast->as.program.items[i];
        if (decl->type == N_FUNC_DECL) {
            if (!st_declare(decl->as.func_decl.name, decl->as.func_decl.ret_type, decl->line, 0, 0)) {
                Symbol *orig = st_lookup_current(decl->as.func_decl.name);
                int orig_line = orig ? orig->declared_line : 0;
                report_redeclared(errors, decl->line, decl->as.func_decl.name, orig_line);
            } else {
                Symbol *sym = st_lookup_current(decl->as.func_decl.name);
                if (sym) {
                    sym->is_function = 1;
                    sym->decl = decl;
                    sym->param_count = decl->as.func_decl.param_count;
                    if (sym->param_count > 0) {
                        sym->param_types = malloc(sym->param_count * sizeof(DataType));
                        sym->param_arrs = malloc(sym->param_count * sizeof(int));
                        sym->param_ptrs = malloc(sym->param_count * sizeof(int));
                        for (int p = 0; p < sym->param_count; p++) {
                            sym->param_types[p] = decl->as.func_decl.params[p]->as.var_decl.t;
                            sym->param_arrs[p] = decl->as.func_decl.params[p]->as.var_decl.array_size;
                            sym->param_ptrs[p] = decl->as.func_decl.params[p]->as.var_decl.is_pointer;
                        }
                    } else {
                        sym->param_types = NULL;
                        sym->param_arrs = NULL;
                        sym->param_ptrs = NULL;
                    }
                }
            }
        }
    }
}

void semantic_analyze(Node *ast, ErrorList *errors) {
    if (!ast) return;
    
    in_function = 0;
    loop_depth = 0;
    current_ret_type = TYPE_NONE;
    current_parent = NULL;
    st_push_scope(); // Global scope
    first_pass_functions(ast, errors);
    walk_node(ast, errors);
    st_pop_scope();  // End Global scope
}
