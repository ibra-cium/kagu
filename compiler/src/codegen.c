#include "codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int needs_stdlib = 0;
static int needs_string = 0;
static int needs_div_int = 0;
static int needs_mod_int = 0;
static int needs_div_float = 0;

static int is_literal_nonzero(Node *node) {
    if (!node) return 0;
    if (node->type == N_LITERAL_NUM) {
        return node->as.num.value != 0.0;
    }
    if (node->type == N_CHAR_LIT) {
        return node->as.ch.value != 0;
    }
    if (node->type == N_UNARY && (node->as.unary.op == T_MINUS || node->as.unary.op == T_PLUS)) {
        return is_literal_nonzero(node->as.unary.operand);
    }
    return 0;
}

static int get_precedence(TokenType op) {
    switch (op) {
        case T_ASSIGN: return 1;
        case T_OR: return 2;
        case T_AND: return 3;
        case T_EQ: case T_NEQ: return 4;
        case T_LT: case T_LTE: case T_GT: case T_GTE: return 5;
        case T_PLUS: case T_MINUS: return 6;
        case T_STAR: case T_SLASH: case T_MOD: return 7;
        case T_BANG: return 8; /* Unary ! and - */
        default: return 0;
    }
}

static const char *op_to_str(TokenType op) {
    switch (op) {
        case T_PLUS: return "+";
        case T_MINUS: return "-";
        case T_STAR: return "*";
        case T_SLASH: return "/";
        case T_MOD: return "%";
        case T_ASSIGN: return "=";
        case T_PLUS_EQ: return "+=";
        case T_MINUS_EQ: return "-=";
        case T_STAR_EQ: return "*=";
        case T_SLASH_EQ: return "/=";
        case T_MOD_EQ: return "%=";
        case T_EQ: return "==";
        case T_NEQ: return "!=";
        case T_LT: return "<";
        case T_LTE: return "<=";
        case T_GT: return ">";
        case T_GTE: return ">=";
        case T_AND: return "&&";
        case T_OR: return "||";
        case T_BANG: return "!";
        default: return "";
    }
}

/* Emit a decoded char value as a C character literal, e.g. 'A' or '\n'.
   Reuses the same escape knowledge as the string-literal escaping path so
   the two never diverge. */
static void emit_char_literal(StrBuf *out, int ch_val) {
    sb_append_char(out, '\'');
    switch (ch_val) {
        case '\n': sb_append(out, "\\n");  break;
        case '\t': sb_append(out, "\\t");  break;
        case '\r': sb_append(out, "\\r");  break;
        case '\\': sb_append(out, "\\\\"); break;
        case '\'': sb_append(out, "\\'"); break;
        case '\0': sb_append(out, "\\0");  break;
        default:
            sb_append_char(out, (char)ch_val);
            break;
    }
    sb_append_char(out, '\'');
}

/* Emit a number so that C reads back exactly the value the student wrote.
 * Plain "%g" keeps only 6 digits and turned 1234567 into 1.23457e+06. Decimals
 * use the fewest digits that survive the round trip, so 3.14 stays 3.14. */
static void emit_number(StrBuf *out, double value) {
    char buf[64];
    if (value < 1e18 && value == (double)(long long)value) {
        snprintf(buf, sizeof(buf), "%.0f", value);
    } else {
        for (int digits = 6; digits <= 17; digits++) {
            snprintf(buf, sizeof(buf), "%.*g", digits, value);
            if (strtod(buf, NULL) == value) break;
        }
    }
    sb_append(out, buf);
}

static void codegen_expr_inner(StrBuf *out, Node *expr, int parent_prec, int is_right_child) {
    if (!expr) return;

    switch (expr->type) {
        case N_LITERAL_NUM:
            emit_number(out, expr->as.num.value);
            break;
        case N_LITERAL_STR:
            sb_append_char(out, '"');
            sb_append_escaped(out, expr->as.str.value);
            sb_append_char(out, '"');
            break;
        case N_CHAR_LIT:
            /* Emit the decoded value as a C char literal with proper escaping. */
            emit_char_literal(out, expr->as.ch.value);
            break;
        case N_VARIABLE:
            sb_append(out, expr->as.variable.name);
            break;

        case N_CALL: {
            sb_append(out, expr->as.call.name);
            sb_append_char(out, '(');
            for (int i = 0; i < expr->as.call.argc; i++) {
                if (i > 0) sb_append(out, ", ");
                codegen_expr_inner(out, expr->as.call.args[i], 0, 0);
            }
            sb_append_char(out, ')');
            break;
        }
        case N_BINARY: {
            if ((expr->as.binary.left->inferred == TYPE_STR || expr->as.binary.right->inferred == TYPE_STR) &&
                (expr->as.binary.op == T_EQ || expr->as.binary.op == T_NEQ)) {
                needs_string = 1;
                int prec = get_precedence(expr->as.binary.op);
                int need_parens = (prec < parent_prec);
                if (need_parens) sb_append_char(out, '(');
                sb_append(out, "strcmp(");
                codegen_expr_inner(out, expr->as.binary.left, 0, 0);
                sb_append(out, ", ");
                codegen_expr_inner(out, expr->as.binary.right, 0, 0);
                if (expr->as.binary.op == T_EQ) {
                    sb_append(out, ") == 0");
                } else {
                    sb_append(out, ") != 0");
                }
                if (need_parens) sb_append_char(out, ')');
                break;
            }

            if (expr->as.binary.op == T_SLASH && !is_literal_nonzero(expr->as.binary.right)) {
                if (expr->inferred == TYPE_FLOAT) {
                    needs_div_float = 1;
                    sb_append(out, "_bnl_div_float(");
                    codegen_expr_inner(out, expr->as.binary.left, 0, 0);
                    sb_append(out, ", ");
                    codegen_expr_inner(out, expr->as.binary.right, 0, 0);
                    sb_appendf(out, ", %d)", expr->line);
                    break;
                } else {
                    needs_div_int = 1;
                    sb_append(out, "_bnl_div_int(");
                    codegen_expr_inner(out, expr->as.binary.left, 0, 0);
                    sb_append(out, ", ");
                    codegen_expr_inner(out, expr->as.binary.right, 0, 0);
                    sb_appendf(out, ", %d)", expr->line);
                    break;
                }
            }
            if (expr->as.binary.op == T_MOD && !is_literal_nonzero(expr->as.binary.right)) {
                needs_mod_int = 1;
                sb_append(out, "_bnl_mod_int(");
                codegen_expr_inner(out, expr->as.binary.left, 0, 0);
                sb_append(out, ", ");
                codegen_expr_inner(out, expr->as.binary.right, 0, 0);
                sb_appendf(out, ", %d)", expr->line);
                break;
            }

            int prec = get_precedence(expr->as.binary.op);
            int need_parens = 0;
            if (prec < parent_prec) {
                need_parens = 1;
            } else if (prec == parent_prec && is_right_child) {
                need_parens = 1;
            }
            
            if (need_parens) sb_append_char(out, '(');
            codegen_expr_inner(out, expr->as.binary.left, prec, 0);
            sb_appendf(out, " %s ", op_to_str(expr->as.binary.op));
            codegen_expr_inner(out, expr->as.binary.right, prec, 1);
            if (need_parens) sb_append_char(out, ')');
            break;
        }
        case N_UNARY: {
            int prec = 8;
            int need_parens = (prec < parent_prec);
            if (need_parens) sb_append_char(out, '(');
            sb_append(out, op_to_str(expr->as.unary.op));
            codegen_expr_inner(out, expr->as.unary.operand, prec, 0);
            if (need_parens) sb_append_char(out, ')');
            break;
        }
        case N_INDEX:
            codegen_expr_inner(out, expr->as.index_expr.target, 8, 0);
            sb_append_char(out, '[');
            codegen_expr_inner(out, expr->as.index_expr.index, 0, 0);
            sb_append_char(out, ']');
            break;
        case N_ADDR:
            sb_append_char(out, '&');
            codegen_expr_inner(out, expr->as.addr_expr.operand, 8, 0);
            break;
        case N_DEREF: {
            int need_parens = (parent_prec > 0 && parent_prec <= 7);
            if (need_parens) sb_append_char(out, '(');
            sb_append_char(out, '*');
            codegen_expr_inner(out, expr->as.deref_expr.operand, 8, 0);
            if (need_parens) sb_append_char(out, ')');
            break;
        }
        case N_NULL:
            sb_append(out, "NULL");
            needs_stdlib = 1;
            break;
        case N_PRECISION:
            codegen_expr_inner(out, expr->as.precision.value, parent_prec, is_right_child);
            break;
        default:
            break;
    }
}

void codegen_expression(StrBuf *out, Node *expr) {
    codegen_expr_inner(out, expr, 0, 0);
}

static void codegen_statement_list(StrBuf *out, Node **items, int count, int depth, int skip_funcs) {
    for (int i = 0; i < count; i++) {
        Node *stmt = items[i];
        if (skip_funcs && stmt->type == N_FUNC_DECL) continue;
        codegen_statement(out, stmt, depth);
        if (stmt->type == N_PRINT) {
            for (int j = i + 1; j < count; j++) {
                if (skip_funcs && items[j]->type == N_FUNC_DECL) continue;
                if (items[j]->type == N_INPUT) {
                    sb_indent(out, depth);
                    sb_append(out, "fflush(stdout);\n");
                }
                break;
            }
        }
    }
}

static void codegen_if(StrBuf *out, Node *stmt, int depth, int is_else_if) {
    if (!is_else_if) sb_indent(out, depth);
    sb_append(out, "if (");
    codegen_expression(out, stmt->as.if_stmt.cond);
    sb_append(out, ") {\n");
    
    Node *then_b = stmt->as.if_stmt.then_b;
    if (then_b && then_b->type == N_BLOCK) {
        codegen_statement_list(out, then_b->as.block.items, then_b->as.block.count, depth + 1, 0);
    }
    sb_indent(out, depth);
    sb_append(out, "}");

    if (stmt->as.if_stmt.else_b) {
        Node *else_b = stmt->as.if_stmt.else_b;
        if (else_b->type == N_IF) {
            sb_append(out, " else ");
            codegen_if(out, else_b, depth, 1);
        } else if (else_b->type == N_BLOCK) {
            sb_append(out, " else {\n");
            codegen_statement_list(out, else_b->as.block.items, else_b->as.block.count, depth + 1, 0);
            sb_indent(out, depth);
            sb_append(out, "}");
        }
    }
    
    if (!is_else_if) sb_append(out, "\n");
}

/* "int x", "float *p", "char naam[100]" — a declaration without its value. */
static void codegen_declarator(StrBuf *out, Node *decl) {
    if (decl->as.var_decl.t == TYPE_INT) sb_append(out, "int ");
    else if (decl->as.var_decl.t == TYPE_FLOAT) sb_append(out, "float ");
    else sb_append(out, "char ");

    if (decl->as.var_decl.is_pointer) sb_append_char(out, '*');
    sb_append(out, decl->as.var_decl.name);
    if (decl->as.var_decl.array_size > 0) {
        sb_appendf(out, "[%d]", decl->as.var_decl.array_size);
    } else if (decl->as.var_decl.t == TYPE_STR) {
        sb_appendf(out, "[%d]", LEKHA_SIZE);
    }
}

/* Copy text into a lekha buffer, cutting it at LEKHA_MAX_CHARS. */
static void codegen_text_copy(StrBuf *out, const char *name, Node *value, int depth) {
    needs_string = 1;
    sb_indent(out, depth);
    sb_appendf(out, "strncpy(%s, ", name);
    codegen_expression(out, value);
    sb_appendf(out, ", %d);\n", LEKHA_MAX_CHARS);
    sb_indent(out, depth);
    sb_appendf(out, "%s[%d] = '\\0';\n", name, LEKHA_MAX_CHARS);
}

/* A shared variable is declared at file scope, where C zeroes it. Its starting
 * value is still assigned inside main(), at the line the student wrote it. */
static void codegen_shared_init(StrBuf *out, Node *decl, int depth) {
    const char *name = decl->as.var_decl.name;
    Node *init = decl->as.var_decl.init;
    if (!init) return;

    if (init->type == N_ARR_INIT) {
        for (int i = 0; i < init->as.arr_init.count; i++) {
            sb_indent(out, depth);
            sb_appendf(out, "%s[%d] = ", name, i);
            codegen_expression(out, init->as.arr_init.items[i]);
            sb_append(out, ";\n");
        }
    } else if (decl->as.var_decl.t == TYPE_STR) {
        codegen_text_copy(out, name, init, depth);
    } else {
        sb_indent(out, depth);
        sb_appendf(out, "%s = ", name);
        codegen_expression(out, init);
        sb_append(out, ";\n");
    }
}

/* True for a text literal that would not fit in char[LEKHA_SIZE]. */
static int is_long_text(Node *node) {
    return node->type == N_LITERAL_STR && strlen(node->as.str.value) > LEKHA_MAX_CHARS;
}

void codegen_statement(StrBuf *out, Node *stmt, int depth) {
    if (!stmt) return;

    switch (stmt->type) {
        case N_BLOCK:
            sb_indent(out, depth);
            sb_append(out, "{\n");
            codegen_statement_list(out, stmt->as.block.items, stmt->as.block.count, depth + 1, 0);
            sb_indent(out, depth);
            sb_append(out, "}\n");
            break;
            
        case N_EXPR_STMT:
            sb_indent(out, depth);
            codegen_expression(out, stmt->as.expr_stmt.expr);
            sb_append(out, ";\n");
            break;
            
        case N_ASSIGN:
            if (stmt->as.assign.target->inferred == TYPE_STR &&
                !stmt->as.assign.target->inferred_ptr &&
                stmt->as.assign.target->inferred_arr == 0 &&
                stmt->as.assign.op == T_ASSIGN) {
                needs_string = 1;
                sb_indent(out, depth);
                sb_append(out, "strncpy(");
                codegen_expression(out, stmt->as.assign.target);
                sb_append(out, ", ");
                codegen_expression(out, stmt->as.assign.value);
                sb_appendf(out, ", %d);\n", LEKHA_MAX_CHARS);
                sb_indent(out, depth);
                codegen_expression(out, stmt->as.assign.target);
                sb_appendf(out, "[%d] = '\\0';\n", LEKHA_MAX_CHARS);
                break;
            }
            if (stmt->as.assign.op == T_SLASH_EQ && !is_literal_nonzero(stmt->as.assign.value)) {
                sb_indent(out, depth);
                codegen_expression(out, stmt->as.assign.target);
                /* x /= 2.5 must divide as decimals even when x is a shongkha */
                if (stmt->as.assign.target->inferred == TYPE_FLOAT ||
                    stmt->as.assign.value->inferred == TYPE_FLOAT) {
                    needs_div_float = 1;
                    sb_append(out, " = _bnl_div_float(");
                } else {
                    needs_div_int = 1;
                    sb_append(out, " = _bnl_div_int(");
                }
                codegen_expression(out, stmt->as.assign.target);
                sb_append(out, ", ");
                codegen_expression(out, stmt->as.assign.value);
                sb_appendf(out, ", %d);\n", stmt->line);
                break;
            }
            if (stmt->as.assign.op == T_MOD_EQ && !is_literal_nonzero(stmt->as.assign.value)) {
                needs_mod_int = 1;
                sb_indent(out, depth);
                codegen_expression(out, stmt->as.assign.target);
                sb_append(out, " = _bnl_mod_int(");
                codegen_expression(out, stmt->as.assign.target);
                sb_append(out, ", ");
                codegen_expression(out, stmt->as.assign.value);
                sb_appendf(out, ", %d);\n", stmt->line);
                break;
            }
            sb_indent(out, depth);
            codegen_expression(out, stmt->as.assign.target);
            sb_appendf(out, " %s ", op_to_str(stmt->as.assign.op));
            codegen_expression(out, stmt->as.assign.value);
            sb_append(out, ";\n");
            break;
            
        case N_INCDEC:
            sb_indent(out, depth);
            codegen_expression(out, stmt->as.incdec.target);
            sb_append(out, stmt->as.incdec.is_inc ? "++;\n" : "--;\n");
            break;
            
        case N_IF:
            codegen_if(out, stmt, depth, 0);
            break;
            
        case N_WHILE:
            sb_indent(out, depth);
            sb_append(out, "while (");
            codegen_expression(out, stmt->as.while_stmt.cond);
            sb_append(out, ") {\n");
            if (stmt->as.while_stmt.body && stmt->as.while_stmt.body->type == N_BLOCK) {
                codegen_statement_list(out, stmt->as.while_stmt.body->as.block.items, stmt->as.while_stmt.body->as.block.count, depth + 1, 0);
            }
            sb_indent(out, depth);
            sb_append(out, "}\n");
            break;
            
        case N_FOR:
            sb_indent(out, depth);
            sb_append(out, "for (");
            if (stmt->as.for_stmt.init) {
                if (stmt->as.for_stmt.init->type == N_VAR_DECL) {
                    if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_INT) sb_append(out, "int ");
                    else if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_FLOAT) sb_append(out, "float ");
                    else if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_STR) sb_append(out, "char ");
                    else if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_CHAR) sb_append(out, "char ");
                    
                    if (stmt->as.for_stmt.init->as.var_decl.array_size > 0) {
                        if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_STR) {
                            sb_appendf(out, "%s[%d][%d]", stmt->as.for_stmt.init->as.var_decl.name, stmt->as.for_stmt.init->as.var_decl.array_size, LEKHA_SIZE);
                        } else {
                            sb_appendf(out, "%s[%d]", stmt->as.for_stmt.init->as.var_decl.name, stmt->as.for_stmt.init->as.var_decl.array_size);
                        }
                    } else if (stmt->as.for_stmt.init->as.var_decl.array_size == -1) {
                        if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_STR) {
                            sb_appendf(out, "%s[][%d]", stmt->as.for_stmt.init->as.var_decl.name, LEKHA_SIZE);
                        } else {
                            sb_appendf(out, "%s[]", stmt->as.for_stmt.init->as.var_decl.name);
                        }
                    } else {
                        if (stmt->as.for_stmt.init->as.var_decl.is_pointer) sb_append_char(out, '*');
                        if (stmt->as.for_stmt.init->as.var_decl.t == TYPE_STR) {
                            sb_appendf(out, "%s[%d]", stmt->as.for_stmt.init->as.var_decl.name, LEKHA_SIZE);
                        } else {
                            sb_append(out, stmt->as.for_stmt.init->as.var_decl.name);
                        }
                    }
                    
                    if (stmt->as.for_stmt.init->as.var_decl.init) {
                        sb_append(out, " = ");
                        if (stmt->as.for_stmt.init->as.var_decl.init->type == N_ARR_INIT) {
                            sb_append(out, "{");
                            for (int i = 0; i < stmt->as.for_stmt.init->as.var_decl.init->as.arr_init.count; i++) {
                                if (i > 0) sb_append(out, ", ");
                                codegen_expression(out, stmt->as.for_stmt.init->as.var_decl.init->as.arr_init.items[i]);
                            }
                            sb_append(out, "}");
                        } else {
                            codegen_expression(out, stmt->as.for_stmt.init->as.var_decl.init);
                        }
                    }
                } else if (stmt->as.for_stmt.init->type == N_ASSIGN) {
                    codegen_expression(out, stmt->as.for_stmt.init->as.assign.target);
                    sb_appendf(out, " %s ", op_to_str(stmt->as.for_stmt.init->as.assign.op));
                    codegen_expression(out, stmt->as.for_stmt.init->as.assign.value);
                } else if (stmt->as.for_stmt.init->type == N_EXPR_STMT) {
                    codegen_expression(out, stmt->as.for_stmt.init->as.expr_stmt.expr);
                }
            }
            sb_append(out, "; ");
            if (stmt->as.for_stmt.cond) codegen_expression(out, stmt->as.for_stmt.cond);
            sb_append(out, "; ");
            if (stmt->as.for_stmt.step) {
                if (stmt->as.for_stmt.step->type == N_ASSIGN) {
                    if (stmt->as.for_stmt.step->as.assign.op == T_SLASH_EQ && !is_literal_nonzero(stmt->as.for_stmt.step->as.assign.value)) {
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.target);
                        if (stmt->as.for_stmt.step->as.assign.target->inferred == TYPE_FLOAT ||
                            stmt->as.for_stmt.step->as.assign.value->inferred == TYPE_FLOAT) {
                            needs_div_float = 1;
                            sb_append(out, " = _bnl_div_float(");
                        } else {
                            needs_div_int = 1;
                            sb_append(out, " = _bnl_div_int(");
                        }
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.target);
                        sb_append(out, ", ");
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.value);
                        sb_appendf(out, ", %d)", stmt->as.for_stmt.step->line);
                    } else if (stmt->as.for_stmt.step->as.assign.op == T_MOD_EQ && !is_literal_nonzero(stmt->as.for_stmt.step->as.assign.value)) {
                        needs_mod_int = 1;
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.target);
                        sb_append(out, " = _bnl_mod_int(");
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.target);
                        sb_append(out, ", ");
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.value);
                        sb_appendf(out, ", %d)", stmt->as.for_stmt.step->line);
                    } else {
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.target);
                        sb_appendf(out, " %s ", op_to_str(stmt->as.for_stmt.step->as.assign.op));
                        codegen_expression(out, stmt->as.for_stmt.step->as.assign.value);
                    }
                } else if (stmt->as.for_stmt.step->type == N_INCDEC) {
                    codegen_expression(out, stmt->as.for_stmt.step->as.incdec.target);
                    sb_append(out, stmt->as.for_stmt.step->as.incdec.is_inc ? "++" : "--");
                } else if (stmt->as.for_stmt.step->type == N_EXPR_STMT) {
                    codegen_expression(out, stmt->as.for_stmt.step->as.expr_stmt.expr);
                } else {
                    codegen_expression(out, stmt->as.for_stmt.step);
                }
            }
            sb_append(out, ") {\n");
            if (stmt->as.for_stmt.body && stmt->as.for_stmt.body->type == N_BLOCK) {
                codegen_statement_list(out, stmt->as.for_stmt.body->as.block.items, stmt->as.for_stmt.body->as.block.count, depth + 1, 0);
            }
            sb_indent(out, depth);
            sb_append(out, "}\n");
            break;
            
        case N_VAR_DECL:
            if (stmt->as.var_decl.is_shared) {
                codegen_shared_init(out, stmt, depth);
                break;
            }
            sb_indent(out, depth);
            if (stmt->as.var_decl.t == TYPE_INT) sb_append(out, "int ");
            else if (stmt->as.var_decl.t == TYPE_FLOAT) sb_append(out, "float ");
            else if (stmt->as.var_decl.t == TYPE_STR) sb_append(out, "char ");
            else if (stmt->as.var_decl.t == TYPE_CHAR) sb_append(out, "char ");
            
            if (stmt->as.var_decl.array_size > 0) {
                if (stmt->as.var_decl.t == TYPE_STR) {
                    sb_appendf(out, "%s[%d][%d]", stmt->as.var_decl.name, stmt->as.var_decl.array_size, LEKHA_SIZE);
                } else {
                    sb_appendf(out, "%s[%d]", stmt->as.var_decl.name, stmt->as.var_decl.array_size);
                }
            } else if (stmt->as.var_decl.array_size == -1) {
                if (stmt->as.var_decl.t == TYPE_STR) {
                    sb_appendf(out, "%s[][%d]", stmt->as.var_decl.name, LEKHA_SIZE);
                } else {
                    sb_appendf(out, "%s[]", stmt->as.var_decl.name);
                }
            } else {
                if (stmt->as.var_decl.is_pointer) sb_append_char(out, '*');
                if (stmt->as.var_decl.t == TYPE_STR) {
                    sb_appendf(out, "%s[%d]", stmt->as.var_decl.name, LEKHA_SIZE);
                } else {
                    sb_append(out, stmt->as.var_decl.name);
                }
            }
            
            if (stmt->as.var_decl.init) {
                if (stmt->as.var_decl.t == TYPE_STR && !stmt->as.var_decl.is_pointer &&
                    stmt->as.var_decl.array_size == 0 &&
                    (stmt->as.var_decl.init->type != N_LITERAL_STR || is_long_text(stmt->as.var_decl.init))) {
                    sb_append(out, ";\n");
                    codegen_text_copy(out, stmt->as.var_decl.name, stmt->as.var_decl.init, depth);
                    break;
                }
                sb_append(out, " = ");
                if (stmt->as.var_decl.init->type == N_ARR_INIT) {
                    sb_append(out, "{");
                    for (int i = 0; i < stmt->as.var_decl.init->as.arr_init.count; i++) {
                        if (i > 0) sb_append(out, ", ");
                        codegen_expression(out, stmt->as.var_decl.init->as.arr_init.items[i]);
                    }
                    sb_append(out, "}");
                } else {
                    codegen_expression(out, stmt->as.var_decl.init);
                }
            }
            sb_append(out, ";\n");
            break;
            
        case N_RETURN:
            sb_indent(out, depth);
            sb_append(out, "return");
            if (stmt->as.return_stmt.expr) {
                sb_append(out, " ");
                codegen_expression(out, stmt->as.return_stmt.expr);
            }
            sb_append(out, ";\n");
            break;
            
        case N_BREAK:
            sb_indent(out, depth);
            sb_append(out, "break;\n");
            break;
            
        case N_PRINT: {
            sb_indent(out, depth);
            sb_append(out, "printf(\"");
            for (int i = 0; i < stmt->as.print_stmt.argc; i++) {
                Node *arg = stmt->as.print_stmt.args[i];
                if (arg->type == N_LITERAL_STR) {
                    const char *s = arg->as.str.value;
                    while (*s) {
                        if (*s == '%') {
                            sb_append(out, "%%");
                        } else if (*s == '\n') {
                            sb_append(out, "\\n");
                        } else if (*s == '\r') {
                            sb_append(out, "\\r");
                        } else if (*s == '"') {
                            sb_append(out, "\\\"");
                        } else if (*s == '\\') {
                            sb_append(out, "\\\\");
                        } else {
                            sb_append_char(out, *s);
                        }
                        s++;
                    }
                } else if (arg->type == N_PRECISION) {
                    sb_appendf(out, "%%.%df", arg->as.precision.digits);
                } else {
                    DataType t = arg->inferred;
                    
                    if (t == TYPE_FLOAT) {
                        sb_append(out, "%.2f");
                    } else if (t == TYPE_STR) {
                        sb_append(out, "%s");
                    } else if (t == TYPE_CHAR) {
                        sb_append(out, "%c");
                    } else {
                        sb_append(out, "%d");
                    }
                }
            }
            sb_append(out, "\"");
            for (int i = 0; i < stmt->as.print_stmt.argc; i++) {
                Node *arg = stmt->as.print_stmt.args[i];
                if (arg->type != N_LITERAL_STR) {
                    sb_append(out, ", ");
                    if (arg->type == N_PRECISION) {
                        codegen_expression(out, arg->as.precision.value);
                    } else {
                        codegen_expression(out, arg);
                    }
                }
            }
            sb_append(out, ");\n");
            break;
        }
            
        case N_INPUT: {
            sb_indent(out, depth);
            DataType t = stmt->inferred;
            
            if (stmt->as.input_stmt.target->type == N_DEREF) {
                /* nao(p.erman()) — pointer already supplies the address.
                   For okkhor: scanf(" %c", p)  with a leading space to skip
                   any whitespace (e.g. the newline from a previous nao). */
                if (t == TYPE_STR) {
                    sb_appendf(out, "scanf(\"%%%ds\", ", LEKHA_MAX_CHARS);
                } else if (t == TYPE_FLOAT) {
                    sb_append(out, "scanf(\"%f\", ");
                } else if (t == TYPE_CHAR) {
                    sb_append(out, "scanf(\" %c\", ");
                } else {
                    sb_append(out, "scanf(\"%d\", ");
                }
                codegen_expression(out, stmt->as.input_stmt.target->as.deref_expr.operand);
                sb_append(out, ");\n");
            } else {
                if (t == TYPE_STR) {
                    sb_appendf(out, "scanf(\"%%%ds\", ", LEKHA_MAX_CHARS);
                    codegen_expression(out, stmt->as.input_stmt.target);
                    sb_append(out, ");\n");
                } else if (t == TYPE_FLOAT) {
                    sb_append(out, "scanf(\"%f\", &");
                    codegen_expression(out, stmt->as.input_stmt.target);
                    sb_append(out, ");\n");
                } else if (t == TYPE_CHAR) {
                    /* The leading space before %c skips whitespace including the
                       newline left in the buffer by a previous nao(shongkha). */
                    sb_append(out, "scanf(\" %c\", &");
                    codegen_expression(out, stmt->as.input_stmt.target);
                    sb_append(out, ");\n");
                } else {
                    sb_append(out, "scanf(\"%d\", &");
                    codegen_expression(out, stmt->as.input_stmt.target);
                    sb_append(out, ");\n");
                }
            }
            break;
        }
            
        default:
            break;
    }
}

/* "int jog(int a, int b)" — shared by the definition and the prototype. */
static void codegen_function_header(StrBuf *out, Node *func) {
    if (func->as.func_decl.ret_type == TYPE_INT) sb_append(out, "int ");
    else if (func->as.func_decl.ret_type == TYPE_FLOAT) sb_append(out, "float ");
    else if (func->as.func_decl.ret_type == TYPE_STR) sb_append(out, "char* ");
    else if (func->as.func_decl.ret_type == TYPE_CHAR) sb_append(out, "char ");
    else sb_append(out, "void "); /* Default fallback */

    sb_append(out, func->as.func_decl.name);
    sb_append(out, "(");

    for (int i = 0; i < func->as.func_decl.param_count; i++) {
        if (i > 0) sb_append(out, ", ");
        Node *param = func->as.func_decl.params[i];
        if (param->type == N_VAR_DECL) {
            if (param->as.var_decl.t == TYPE_INT) sb_append(out, "int ");
            else if (param->as.var_decl.t == TYPE_FLOAT) sb_append(out, "float ");
            else if (param->as.var_decl.t == TYPE_STR) sb_append(out, "char ");
            else if (param->as.var_decl.t == TYPE_CHAR) sb_append(out, "char ");
            
            if (param->as.var_decl.array_size == -1) {
                if (param->as.var_decl.t == TYPE_STR) {
                    sb_appendf(out, "%s[][%d]", param->as.var_decl.name, LEKHA_SIZE);
                } else {
                    sb_appendf(out, "%s[]", param->as.var_decl.name);
                }
            } else {
                if (param->as.var_decl.is_pointer || param->as.var_decl.t == TYPE_STR) {
                    sb_append_char(out, '*');
                }
                sb_append(out, param->as.var_decl.name);
            }
        }
    }
    sb_append(out, ")");
}

static void codegen_function(StrBuf *out, Node *func) {
    codegen_function_header(out, func);
    sb_append(out, " ");
    codegen_statement(out, func->as.func_decl.body, 0);
    sb_append(out, "\n");
}

void codegen_program(StrBuf *out, Node *program) {
    if (!program || program->type != N_PROGRAM) return;

    needs_stdlib = 0;
    needs_string = 0;
    needs_div_int = 0;
    needs_mod_int = 0;
    needs_div_float = 0;
    StrBuf inner_out;
    sb_init(&inner_out);

    /* Shared variables and prototypes come first: functions below use them. */
    int has_top_lines = 0;
    for (int i = 0; i < program->as.program.count; i++) {
        Node *stmt = program->as.program.items[i];
        if (stmt->type == N_VAR_DECL && stmt->as.var_decl.is_shared) {
            codegen_declarator(&inner_out, stmt);
        } else if (stmt->type == N_FUNC_DECL && stmt->as.func_decl.needs_prototype) {
            codegen_function_header(&inner_out, stmt);
        } else {
            continue;
        }
        sb_append(&inner_out, ";\n");
        has_top_lines = 1;
    }
    if (has_top_lines) sb_append(&inner_out, "\n");

    for (int i = 0; i < program->as.program.count; i++) {
        Node *stmt = program->as.program.items[i];
        if (stmt->type == N_FUNC_DECL) {
            codegen_function(&inner_out, stmt);
        }
    }

    sb_append(&inner_out, "int main(void) {\n");
    codegen_statement_list(&inner_out, program->as.program.items, program->as.program.count, 1, 1);
    sb_append(&inner_out, "    return 0;\n");
    sb_append(&inner_out, "}\n");

    sb_append(out, "#include <stdio.h>\n");
    if (needs_string) {
        sb_append(out, "#include <string.h>\n");
    }
    if (needs_stdlib || needs_div_int || needs_mod_int || needs_div_float) {
        sb_append(out, "#include <stdlib.h>\n");
    }
    sb_append(out, "\n");

    if (needs_div_int || needs_mod_int || needs_div_float) {
        sb_append(out, "static void _bnl_div_zero(int line) {\n");
        sb_append(out, "    fprintf(stderr, \"--- bhul (1) ---\\nLine %d:1    shunno diye bhag kora jabe na.\\n\", line);\n");
        sb_append(out, "    exit(1);\n");
        sb_append(out, "}\n\n");
    }
    if (needs_div_int) {
        sb_append(out, "static int _bnl_div_int(int a, int b, int line) {\n");
        sb_append(out, "    if (b == 0) _bnl_div_zero(line);\n");
        sb_append(out, "    return a / b;\n");
        sb_append(out, "}\n\n");
    }
    if (needs_mod_int) {
        sb_append(out, "static int _bnl_mod_int(int a, int b, int line) {\n");
        sb_append(out, "    if (b == 0) _bnl_div_zero(line);\n");
        sb_append(out, "    return a % b;\n");
        sb_append(out, "}\n\n");
    }
    if (needs_div_float) {
        sb_append(out, "static float _bnl_div_float(float a, float b, int line) {\n");
        sb_append(out, "    if (b == 0.0f) _bnl_div_zero(line);\n");
        sb_append(out, "    return a / b;\n");
        sb_append(out, "}\n\n");
    }
    
    sb_append(out, inner_out.data);
    sb_free(&inner_out);
}
