#include "ast.h"
#include "strbuf.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static Node **arena = NULL;
static int arena_count = 0;
static int arena_cap = 0;

void ast_arena_reset(void) {
    if (arena) {
        free(arena);
        arena = NULL;
    }
    arena_count = 0;
    arena_cap = 0;
}

Node *node_new(NodeType type, int line) {
    if (arena_count >= arena_cap) {
        arena_cap = arena_cap == 0 ? 128 : arena_cap * 2;
        arena = realloc(arena, arena_cap * sizeof(Node *));
        if (!arena) {
            fprintf(stderr, "Out of memory in node_new\n");
            exit(1);
        }
    }
    Node *n = calloc(1, sizeof(Node));
    if (!n) {
        fprintf(stderr, "Out of memory in node_new calloc\n");
        exit(1);
    }
    n->type = type;
    n->line = line;
    n->inferred = TYPE_NONE;
    arena[arena_count++] = n;
    return n;
}

void node_add_child(Node ***list, int *count, int *cap, Node *child) {
    if (*count >= *cap) {
        *cap = *cap == 0 ? 8 : (*cap) * 2;
        *list = realloc(*list, (*cap) * sizeof(Node *));
        if (!*list) {
            fprintf(stderr, "Out of memory in node_add_child\n");
            exit(1);
        }
    }
    (*list)[(*count)++] = child;
}

void ast_arena_free_all(void) {
    for (int i = 0; i < arena_count; i++) {
        Node *n = arena[i];
        if (!n) continue;
        
        switch (n->type) {
            case N_PROGRAM:
                free(n->as.program.items);
                break;
            case N_VAR_DECL:
                free(n->as.var_decl.name);
                break;
            case N_FUNC_DECL:
                free(n->as.func_decl.name);
                free(n->as.func_decl.params);
                break;
            case N_BLOCK:
                free(n->as.block.items);
                break;
            case N_PRINT:
                free(n->as.print_stmt.args);
                break;
            case N_CALL:
                free(n->as.call.name);
                free(n->as.call.args);
                break;
            case N_INPUT:
            case N_ASSIGN:
                break;
            case N_VARIABLE:
                free(n->as.variable.name);
                break;
            case N_LITERAL_STR:
                free(n->as.str.value);
                break;
            case N_ARR_INIT:
                free(n->as.arr_init.items);
                break;
            case N_INDEX:
            case N_LENGTH:
            case N_ADDR:
            case N_DEREF:
            case N_NULL:
            case N_CHAR_LIT:
            case N_PRECISION:
            case N_CAST:
                break;
            default:
                break;
        }
        free(n);
    }
    free(arena);
    arena = NULL;
    arena_count = 0;
    arena_cap = 0;
}

static const char *type_to_str(DataType t) {
    switch(t) {
        case TYPE_INT: return "int";
        case TYPE_FLOAT: return "float";
        case TYPE_STR: return "char[]";
        case TYPE_CHAR: return "char";
        default: return "none";
    }
}

static const char *op_to_str(TokenType op) {
    switch(op) {
        case T_PLUS: return "+";
        case T_MINUS: return "-";
        case T_STAR: return "*";
        case T_SLASH: return "/";
        case T_MOD: return "%";
        case T_EQ: return "==";
        case T_NEQ: return "!=";
        case T_LT: return "<";
        case T_LTE: return "<=";
        case T_GT: return ">";
        case T_GTE: return ">=";
        case T_AND: return "&&";
        case T_OR: return "||";
        case T_BANG: return "!";
        case T_ASSIGN: return "=";
        default: return "?";
    }
}

static void my_indent(StrBuf *sb, int level) {
    for (int i = 0; i < level * 2; i++) {
        sb_append_char(sb, ' ');
    }
}

static void ast_print(Node *n, int level, StrBuf *sb) {
    if (!n) return;
    
    my_indent(sb, level);
    
    switch (n->type) {
        case N_PROGRAM:
            sb_append(sb, "Program\n");
            for (int i = 0; i < n->as.program.count; i++) {
                ast_print(n->as.program.items[i], level + 1, sb);
            }
            break;
        case N_VAR_DECL: {
            const char *ptr_str = n->as.var_decl.is_pointer ? "*" : "";
            if (n->as.var_decl.array_size > 0) {
                sb_appendf(sb, "VarDecl %s %s%s[%d]\n", type_to_str(n->as.var_decl.t), ptr_str, n->as.var_decl.name, n->as.var_decl.array_size);
            } else if (n->as.var_decl.array_size == -1) {
                sb_appendf(sb, "VarDecl %s %s%s[]\n", type_to_str(n->as.var_decl.t), ptr_str, n->as.var_decl.name);
            } else {
                sb_appendf(sb, "VarDecl %s %s%s\n", type_to_str(n->as.var_decl.t), ptr_str, n->as.var_decl.name);
            }
            if (n->as.var_decl.init) {
                ast_print(n->as.var_decl.init, level + 1, sb);
            }
            break;
        }
        case N_FUNC_DECL:
            sb_appendf(sb, "FuncDecl %s %s\n", type_to_str(n->as.func_decl.ret_type), n->as.func_decl.name);
            for (int i = 0; i < n->as.func_decl.param_count; i++) {
                ast_print(n->as.func_decl.params[i], level + 1, sb);
            }
            if (n->as.func_decl.body) {
                ast_print(n->as.func_decl.body, level + 1, sb);
            }
            break;
        case N_BLOCK:
            sb_append(sb, "Block\n");
            for (int i = 0; i < n->as.block.count; i++) {
                ast_print(n->as.block.items[i], level + 1, sb);
            }
            break;
        case N_IF:
            sb_append(sb, "If\n");
            ast_print(n->as.if_stmt.cond, level + 1, sb);
            ast_print(n->as.if_stmt.then_b, level + 1, sb);
            if (n->as.if_stmt.else_b) {
                ast_print(n->as.if_stmt.else_b, level + 1, sb);
            }
            break;
        case N_WHILE:
            sb_append(sb, "While\n");
            ast_print(n->as.while_stmt.cond, level + 1, sb);
            ast_print(n->as.while_stmt.body, level + 1, sb);
            break;
        case N_FOR:
            sb_append(sb, "For\n");
            if (n->as.for_stmt.init) ast_print(n->as.for_stmt.init, level + 1, sb);
            if (n->as.for_stmt.cond) ast_print(n->as.for_stmt.cond, level + 1, sb);
            if (n->as.for_stmt.step) ast_print(n->as.for_stmt.step, level + 1, sb);
            if (n->as.for_stmt.body) ast_print(n->as.for_stmt.body, level + 1, sb);
            break;
        case N_RETURN:
            sb_append(sb, "Return\n");
            if (n->as.return_stmt.expr) {
                ast_print(n->as.return_stmt.expr, level + 1, sb);
            }
            break;
        case N_BREAK:
            sb_append(sb, "Break\n");
            break;
        case N_PRINT:
            sb_append(sb, "Print\n");
            for (int i = 0; i < n->as.print_stmt.argc; i++) {
                ast_print(n->as.print_stmt.args[i], level + 1, sb);
            }
            break;
        case N_INPUT:
            sb_append(sb, "Input\n");
            ast_print(n->as.input_stmt.target, level + 1, sb);
            break;
        case N_EXPR_STMT:
            sb_append(sb, "ExprStmt\n");
            ast_print(n->as.expr_stmt.expr, level + 1, sb);
            break;
        case N_BINARY:
            sb_appendf(sb, "Binary %s\n", op_to_str(n->as.binary.op));
            ast_print(n->as.binary.left, level + 1, sb);
            ast_print(n->as.binary.right, level + 1, sb);
            break;
        case N_UNARY:
            sb_appendf(sb, "Unary %s\n", op_to_str(n->as.unary.op));
            ast_print(n->as.unary.operand, level + 1, sb);
            break;
        case N_ASSIGN:
            sb_appendf(sb, "Assign %s\n", op_to_str(n->as.assign.op));
            ast_print(n->as.assign.target, level + 1, sb);
            ast_print(n->as.assign.value, level + 1, sb);
            break;
        case N_INCDEC:
            sb_appendf(sb, "IncDec %s\n", n->as.incdec.is_inc ? "++" : "--");
            ast_print(n->as.incdec.target, level + 1, sb);
            break;
        case N_CALL:
            sb_appendf(sb, "Call %s\n", n->as.call.name);
            for (int i = 0; i < n->as.call.argc; i++) {
                ast_print(n->as.call.args[i], level + 1, sb);
            }
            break;
        case N_LITERAL_NUM:
            sb_appendf(sb, "Literal (%f)\n", n->as.num.value);
            break;
        case N_LITERAL_STR:
            sb_appendf(sb, "Literal (\"%s\")\n", n->as.str.value);
            break;
        case N_CHAR_LIT: {
            int c = n->as.ch.value;
            switch (c) {
                case '\n': sb_append(sb, "Literal ('\\n')\n"); break;
                case '\t': sb_append(sb, "Literal ('\\t')\n"); break;
                case '\r': sb_append(sb, "Literal ('\\r')\n"); break;
                case '\\': sb_append(sb, "Literal ('\\\\')\n"); break;
                case '\'': sb_append(sb, "Literal ('\\'')\n"); break;
                case '\0': sb_append(sb, "Literal ('\\0')\n"); break;
                default:
                    if (c >= 32 && c <= 126) {
                        sb_appendf(sb, "Literal ('%c')\n", (char)c);
                    } else {
                        sb_appendf(sb, "Literal ('\\x%02x')\n", c);
                    }
                    break;
            }
            break;
        }
        case N_VARIABLE:
            sb_appendf(sb, "Variable %s\n", n->as.variable.name);
            break;
        case N_INDEX:
            sb_append(sb, "Index\n");
            ast_print(n->as.index_expr.target, level + 1, sb);
            ast_print(n->as.index_expr.index, level + 1, sb);
            break;
        case N_LENGTH:
            sb_append(sb, "Length\n");
            ast_print(n->as.length_expr.target, level + 1, sb);
            break;
        case N_ARR_INIT:
            sb_append(sb, "ArrInit\n");
            for (int i = 0; i < n->as.arr_init.count; i++) {
                ast_print(n->as.arr_init.items[i], level + 1, sb);
            }
            break;
        case N_ADDR:
            sb_append(sb, "Addr\n");
            ast_print(n->as.addr_expr.operand, level + 1, sb);
            break;
        case N_DEREF:
            sb_append(sb, "Deref\n");
            ast_print(n->as.deref_expr.operand, level + 1, sb);
            break;
        case N_NULL:
            sb_append(sb, "Null\n");
            break;
        case N_PRECISION:
            sb_appendf(sb, "Precision (%d)\n", n->as.precision.digits);
            ast_print(n->as.precision.value, level + 1, sb);
            break;
        case N_CAST:
            sb_appendf(sb, "Cast %s\n", type_to_str(n->as.cast.to));
            ast_print(n->as.cast.operand, level + 1, sb);
            break;
    }
}

char *ast_to_string(Node *root) {
    StrBuf sb;
    sb_init(&sb);
    ast_print(root, 0, &sb);
    return sb_take(&sb);
}
