#include "parser.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void parser_init(Parser *p, Token *tokens, int count, ErrorList *errors) {
    p->tokens = tokens;
    p->count = count;
    p->current = 0;
    p->depth = 0;
    p->panic = false;
    p->in_function = false;
    p->errors = errors;
}

static char *duplicate_string(const char *s) {
    if (!s) return NULL;
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy) memcpy(copy, s, len + 1);
    return copy;
}

static Token peek(Parser *p) {
    if (p->current >= p->count) {
        return p->tokens[p->count - 1];
    }
    return p->tokens[p->current];
}

static Token previous(Parser *p) {
    if (p->current == 0) return p->tokens[0];
    return p->tokens[p->current - 1];
}

static bool is_at_end(Parser *p) {
    return peek(p).type == T_EOF;
}

static Token advance(Parser *p) {
    if (!is_at_end(p)) p->current++;
    return previous(p);
}

static bool check(Parser *p, TokenType type) {
    if (is_at_end(p)) return false;
    return peek(p).type == type;
}

/* A "(" starts a cast only when a type name follows it; otherwise it is an
 * ordinary grouped expression. This is the one place the expression grammar
 * needs a second token of lookahead. */
static bool check_cast(Parser *p) {
    if (!check(p, T_LPAREN) || p->current + 1 >= p->count) return false;
    TokenType next = p->tokens[p->current + 1].type;
    return next == T_TYPE_INT || next == T_TYPE_FLOAT ||
           next == T_TYPE_STR || next == T_TYPE_CHAR;
}

static bool match(Parser *p, TokenType type) {
    if (check(p, type)) {
        advance(p);
        return true;
    }
    return false;
}

static void error_at(Parser *p, Token token, const char *message) {
    if (p->panic) return;
    p->panic = true;
    err_addf(p->errors, E_SYNTAX, token.line, token.col, "Line %d: %s", token.line, message);
}

static bool is_keyword(TokenType t) {
    return (t >= T_TYPE_INT && t <= T_TYPE_CHAR) ||
           (t >= T_PRINT && t <= T_FALSE) ||
           (t >= T_ARRSIZE && t <= T_PRECISION);
}

static bool match_ident_or_keyword_error(Parser *p, const char *missing_msg) {
    if (match(p, T_IDENT)) {
        return true;
    }
    if (is_keyword(peek(p).type)) {
        Token kw = peek(p);
        char no_prefix_msg[128];
        snprintf(no_prefix_msg, sizeof(no_prefix_msg), "\"%s\" akta keyword, name hisebe kaj korbe na.", kw.lexeme);
        error_at(p, kw, no_prefix_msg);
        advance(p);
        return false;
    }
    error_at(p, peek(p), missing_msg);
    return false;
}

// Forward declarations for recursive descent
static Node *parse_declaration(Parser *p);
static Node *parse_var_decl(Parser *p, DataType type);
static Node *parse_func_decl(Parser *p);
static Node *parse_statement(Parser *p);
static Node *parse_block(Parser *p);
static Node *parse_printStmt(Parser *p);
static Node *parse_inputStmt(Parser *p);
static Node *parse_ifStmt(Parser *p);
static Node *parse_whileStmt(Parser *p);
static Node *parse_forStmt(Parser *p);
static Node *parse_returnStmt(Parser *p);
static Node *parse_breakStmt(Parser *p);
static void consume_semicolon(Parser *p);
static Node *parse_assign_stmt(Parser *p, Node *lvalue, Token op);
static Node *parse_incdec_stmt(Parser *p, Node *lvalue, Token op);

static Node *parse_logic_or(Parser *p);
static Node *parse_logic_and(Parser *p);
static Node *parse_equality(Parser *p);
static Node *parse_comparison(Parser *p);
static Node *parse_term(Parser *p);
static Node *parse_factor(Parser *p);
static Node *parse_unary(Parser *p);
static Node *parse_cast(Parser *p);
static Node *parse_postfix(Parser *p);
static Node *parse_call(Parser *p);
static Node *parse_primary(Parser *p);
static Node *parse_arguments(Parser *p, Node *callee);
static Node *parse_lvalue(Parser *p);

Node *parse_program(Parser *p) {
    int line = is_at_end(p) ? 1 : peek(p).line;
    Node *node = node_new(N_PROGRAM, line);
    int cap = 16;
    int count = 0;
    Node **items = malloc(sizeof(Node *) * cap);
    
    while (!is_at_end(p)) {
        if (count >= cap) {
            cap *= 2;
            items = realloc(items, sizeof(Node *) * cap);
        }
        Node *decl = parse_declaration(p);
        if (decl != NULL) {
            items[count++] = decl;
        }
    }
    
    node->as.program.items = items;
    node->as.program.count = count;
    return node;
}

static void consume_semicolon(Parser *p) {

    if (!match(p, T_SEMICOLON)) {
        Token err_tok = previous(p);
        if (!p->panic) {
            p->panic = true;
            char msg[128];
            snprintf(msg, sizeof(msg), "Line %d: \";\" missing.", err_tok.line);
            err_add_hint(p->errors, E_SYNTAX, err_tok.line, err_tok.col, msg, "Line ses korte semicolon (;) dao.");
        }
    }
}

/* panic-mode recovery */
/* Synchronisation set: T_IF, T_WHILE, T_FOR, T_FUNC, T_RETURN, T_PRINT, T_INPUT, T_BREAK, T_TYPE_INT, T_TYPE_FLOAT, T_TYPE_STR */
static void synchronize(Parser *p) {
    advance(p);
    while (!is_at_end(p)) {
        if (previous(p).type == T_SEMICOLON) return;
        switch (peek(p).type) {
            case T_IF: case T_WHILE: case T_FOR:
            case T_FUNC: case T_RETURN: case T_PRINT:
            case T_INPUT: case T_BREAK:
            case T_TYPE_INT: case T_TYPE_FLOAT: case T_TYPE_STR: case T_TYPE_CHAR:
                return;
            default: advance(p);
        }
    }
}

static void synchronize_nested_function(Parser *p) {
    int braces = 0;
    while (!is_at_end(p)) {
        if (peek(p).type == T_LBRACE) braces++;
        if (peek(p).type == T_RBRACE) {
            braces--;
            if (braces == 0) {
                advance(p);
                break;
            }
        }
        advance(p);
    }
    p->panic = false;
}

static Node *parse_incdec_stmt(Parser *p, Node *lvalue, Token op) {
    Node *node = node_new(N_INCDEC, op.line);
    node->as.incdec.target = lvalue;
    node->as.incdec.is_inc = (op.type == T_INC);
    consume_semicolon(p);
    return node;
}

static Node *parse_func_decl(Parser *p) {
    Token keyword = previous(p);
    
    if (p->in_function) {
        error_at(p, keyword, "kaj er bhitore arek kaj banano jabe na.");
        synchronize_nested_function(p);
        return NULL;
    }
    
    Node *node = node_new(N_FUNC_DECL, keyword.line);
    
    if (match(p, T_TYPE_INT)) node->as.func_decl.ret_type = TYPE_INT;
    else if (match(p, T_TYPE_FLOAT)) node->as.func_decl.ret_type = TYPE_FLOAT;
    else if (match(p, T_TYPE_STR)) node->as.func_decl.ret_type = TYPE_STR;
    else if (match(p, T_TYPE_CHAR)) node->as.func_decl.ret_type = TYPE_CHAR;
    else {
        error_at(p, peek(p), "Return type missing.");
        node->as.func_decl.ret_type = TYPE_NONE;
    }
    
    if (match_ident_or_keyword_error(p, "Function name missing.")) {
        node->as.func_decl.name = duplicate_string(previous(p).lexeme);
    } else {
        node->as.func_decl.name = NULL;
    }
    
    if (!match(p, T_LPAREN)) {
        error_at(p, previous(p), "\"(\" missing.");
    }
    
    int cap = 4;
    int count = 0;
    Node **params = malloc(sizeof(Node *) * cap);
    
    if (!check(p, T_RPAREN)) {
        do {
            if (count >= cap) {
                cap *= 2;
                params = realloc(params, sizeof(Node *) * cap);
            }
            DataType param_type = TYPE_NONE;
            if (match(p, T_TYPE_INT)) param_type = TYPE_INT;
            else if (match(p, T_TYPE_FLOAT)) param_type = TYPE_FLOAT;
            else if (match(p, T_TYPE_STR)) param_type = TYPE_STR;
            else if (match(p, T_TYPE_CHAR)) param_type = TYPE_CHAR;
            else {
                error_at(p, peek(p), "Parameter type missing.");
            }
            
            int is_pointer = 0;
            if (match(p, T_POINTER)) {
                is_pointer = 1;
            }
            
            if (match_ident_or_keyword_error(p, "Parameter name missing.")) {
                Node *param = node_new(N_VAR_DECL, previous(p).line);
                param->as.var_decl.t = param_type;
                param->as.var_decl.name = duplicate_string(previous(p).lexeme);
                param->as.var_decl.init = NULL;
                param->as.var_decl.array_size = 0;
                param->as.var_decl.is_pointer = is_pointer;
                
                if (match(p, T_ARRSIZE)) {
                    if (!match(p, T_LPAREN)) error_at(p, previous(p), "\"(\" missing.");
                    if (match(p, T_NUMBER)) {
                        /* MSG_ERR_ARRAY_PARAM_SIZE has "Line %d:" prefix; strip it here
                         * since error_at() already adds "Line %d:" automatically. */
                        error_at(p, previous(p), "parameter er \"sorbochho()\" khali rakho.");
                    }
                    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
                    param->as.var_decl.array_size = -1;
                }
                
                params[count++] = param;
            }
        } while (match(p, T_COMMA));
    }
    
    if (!match(p, T_RPAREN)) {
        error_at(p, previous(p), "\")\" missing.");
    }
    
    if (match(p, T_LBRACE)) {
        p->in_function = true;
        node->as.func_decl.body = parse_block(p);
        p->in_function = false;
    } else {
        error_at(p, previous(p), "\"{\" missing.");
        node->as.func_decl.body = NULL;
    }
    
    node->as.func_decl.params = params;
    node->as.func_decl.param_count = count;
    
    return node;
}

static Node *parse_var_decl(Parser *p, DataType type) {
    Token keyword = previous(p);
    Node *node = node_new(N_VAR_DECL, keyword.line);
    node->as.var_decl.t = type;
    
    int is_pointer = 0;
    if (match(p, T_POINTER)) {
        is_pointer = 1;
    }
    
    if (match_ident_or_keyword_error(p, "Variable name missing.")) {
        node->as.var_decl.name = duplicate_string(previous(p).lexeme);
    } else {
        node->as.var_decl.name = NULL;
    }
    node->as.var_decl.is_pointer = is_pointer;
    
    if (match(p, T_ARRSIZE)) {
        if (!match(p, T_LPAREN)) error_at(p, previous(p), "\"(\" missing.");
        if (match(p, T_NUMBER)) {
            int size = (int)previous(p).literal.num;
            node->as.var_decl.array_size = (size == 0) ? -2 : size;
        } else {
            error_at(p, peek(p), "\"sorbochho()\" e 1 theke 10000 er moddhe shongkha dao.");
        }
        if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
    } else {
        node->as.var_decl.array_size = 0;
    }
    
    if (match(p, T_ASSIGN)) {
        if (match(p, T_LBRACE)) {
            Node *init_node = node_new(N_ARR_INIT, previous(p).line);
            int count = 0;
            int cap = 4;
            Node **items = malloc(sizeof(Node *) * cap);
            
            if (!check(p, T_RBRACE)) {
                do {
                    if (count >= cap) {
                        cap *= 2;
                        items = realloc(items, sizeof(Node *) * cap);
                    }
                    items[count++] = parse_expression(p);
                } while (match(p, T_COMMA));
            }
            
            if (!match(p, T_RBRACE)) {
                error_at(p, previous(p), "\"}\" missing.");
            }
            
            init_node->as.arr_init.items = items;
            init_node->as.arr_init.count = count;
            node->as.var_decl.init = init_node;
        } else {
            node->as.var_decl.init = parse_expression(p);
        }
    } else {
        node->as.var_decl.init = NULL;
    }
    
    consume_semicolon(p);
    return node;
}

static Node *parse_declaration(Parser *p) {
    int start_token = p->current;
    Node *node = NULL;
    if (match(p, T_FUNC)) node = parse_func_decl(p);
    else if (match(p, T_TYPE_INT)) node = parse_var_decl(p, TYPE_INT);
    else if (match(p, T_TYPE_FLOAT)) node = parse_var_decl(p, TYPE_FLOAT);
    else if (match(p, T_TYPE_STR)) node = parse_var_decl(p, TYPE_STR);
    else if (match(p, T_TYPE_CHAR)) node = parse_var_decl(p, TYPE_CHAR);
    else node = parse_statement(p);
    
    if (p->panic) {
        bool at_boundary = false;
        if (p->current > start_token && previous(p).type == T_SEMICOLON) at_boundary = true;
        else {
            switch (peek(p).type) {
                case T_IF: case T_WHILE: case T_FOR:
                case T_FUNC: case T_RETURN: case T_PRINT:
                case T_INPUT: case T_BREAK:
                case T_TYPE_INT: case T_TYPE_FLOAT: case T_TYPE_STR: case T_TYPE_CHAR:
                case T_EOF:
                    at_boundary = true;
                    break;
                default: break;
            }
        }
        if (!at_boundary) {
            synchronize(p);
        }
        p->panic = false;
        return NULL;
    }
    
    return node;
}

static Node *parse_statement(Parser *p) {
    if (match(p, T_PRINT)) return parse_printStmt(p);
    if (match(p, T_INPUT)) return parse_inputStmt(p);
    if (match(p, T_IF)) return parse_ifStmt(p);
    if (match(p, T_WHILE)) return parse_whileStmt(p);
    if (match(p, T_FOR)) return parse_forStmt(p);
    if (match(p, T_RETURN)) return parse_returnStmt(p);
    if (match(p, T_BREAK)) return parse_breakStmt(p);
    if (match(p, T_LBRACE)) return parse_block(p);
    
    if (match(p, T_INC) || match(p, T_DEC)) {
        Token op = previous(p);
        char msg[128];
        snprintf(msg, sizeof(msg), "\"%s\" ta variable er pore lekho: i%s.", op.type == T_INC ? "++" : "--", op.type == T_INC ? "++" : "--");
        error_at(p, op, msg);
        if (match(p, T_IDENT)) consume_semicolon(p);
        return NULL;
    }

    Node *expr = parse_expression(p);
    if (match(p, T_ASSIGN) || match(p, T_PLUS_EQ) || match(p, T_MINUS_EQ) ||
        match(p, T_STAR_EQ) || match(p, T_SLASH_EQ) || match(p, T_MOD_EQ)) {
        return parse_assign_stmt(p, expr, previous(p));
    } else if (match(p, T_INC) || match(p, T_DEC)) {
        return parse_incdec_stmt(p, expr, previous(p));
    } else {
        consume_semicolon(p);
        Node *node = node_new(N_EXPR_STMT, expr ? expr->line : peek(p).line);
        node->as.expr_stmt.expr = expr;
        return node;
    }
}

static Node *parse_block(Parser *p) {
    Token brace = previous(p);
    Node *node = node_new(N_BLOCK, brace.line);
    int cap = 4;
    int count = 0;
    Node **items = malloc(sizeof(Node *) * cap);
    
    p->depth++;
    if (p->depth > 64) {
        bool old_panic = p->panic;
        p->panic = false;
        error_at(p, brace, "onek beshi nested block.");
        int braces = 1;
        while (!is_at_end(p) && braces > 0) {
            if (peek(p).type == T_LBRACE) braces++;
            else if (peek(p).type == T_RBRACE) braces--;
            advance(p);
        }
        p->panic = old_panic;
        p->depth--;
        node->as.block.items = items;
        node->as.block.count = count;
        return node;
    }
    
    while (!check(p, T_RBRACE) && !is_at_end(p)) {
        if (count >= cap) {
            cap *= 2;
            items = realloc(items, sizeof(Node *) * cap);
        }
        Node *decl = parse_declaration(p);
        if (decl != NULL) {
            items[count++] = decl;
        }
    }
    
    if (!match(p, T_RBRACE)) {
        error_at(p, previous(p), "\"}\" missing.");
    }
    
    p->depth--;
    node->as.block.items = items;
    node->as.block.count = count;
    return node;
}

static Node *parse_printStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_PRINT, keyword.line);
    
    if (!match(p, T_LPAREN)) {
        error_at(p, previous(p), "\"(\" missing.");
    }
    
    int argc = 0;
    int cap = 4;
    Node **args = malloc(sizeof(Node *) * cap);
    
    if (!check(p, T_RPAREN)) {
        do {
            if (argc >= cap) {
                cap *= 2;
                args = realloc(args, sizeof(Node *) * cap);
            }
            args[argc++] = parse_expression(p);
        } while (match(p, T_COMMA));
    }
    
    if (!match(p, T_RPAREN)) {
        error_at(p, previous(p), "\")\" missing.");
    }
    
    consume_semicolon(p);
    
    node->as.print_stmt.args = args;
    node->as.print_stmt.argc = argc;
    return node;
}

static Node *parse_inputStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_INPUT, keyword.line);
    
    if (!match(p, T_LPAREN)) {
        error_at(p, previous(p), "\"(\" missing.");
    }
    
    if (check(p, T_RPAREN)) {
        error_at(p, peek(p), "ekhane expression deya hoy nai.");
    } else {
        node->as.input_stmt.target = parse_lvalue(p);
    }
    
    if (!match(p, T_RPAREN)) {
        error_at(p, previous(p), "\")\" missing.");
    }
    
    consume_semicolon(p);
    return node;
}

static Node *parse_ifStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_IF, keyword.line);
    
    if (!match(p, T_LPAREN)) error_at(p, previous(p), "\"(\" missing.");
    node->as.if_stmt.cond = parse_expression(p);
    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
    
    if (match(p, T_LBRACE)) {
        node->as.if_stmt.then_b = parse_block(p);
    } else {
        error_at(p, previous(p), "\"{\" missing.");
    }
    
    if (match(p, T_ELSE)) {
        if (match(p, T_IF)) {
            node->as.if_stmt.else_b = parse_ifStmt(p);
        } else if (match(p, T_LBRACE)) {
            node->as.if_stmt.else_b = parse_block(p);
        } else {
            error_at(p, previous(p), "\"{\" missing.");
        }
    } else {
        node->as.if_stmt.else_b = NULL;
    }
    
    return node;
}

static Node *parse_whileStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_WHILE, keyword.line);
    
    if (!match(p, T_LPAREN)) error_at(p, previous(p), "\"(\" missing.");
    node->as.while_stmt.cond = parse_expression(p);
    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
    
    if (match(p, T_LBRACE)) {
        node->as.while_stmt.body = parse_block(p);
    } else {
        error_at(p, previous(p), "\"{\" missing.");
    }
    
    return node;
}

static Node *parse_forStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_FOR, keyword.line);
    
    if (!match(p, T_LPAREN)) error_at(p, previous(p), "\"(\" missing.");
    
    Node *first = NULL;
    if (match(p, T_TYPE_INT)) {
        first = parse_var_decl(p, TYPE_INT);
    } else if (match(p, T_TYPE_FLOAT)) {
        first = parse_var_decl(p, TYPE_FLOAT);
    } else if (match(p, T_TYPE_STR)) {
        first = parse_var_decl(p, TYPE_STR);
    } else if (match(p, T_TYPE_CHAR)) {
        first = parse_var_decl(p, TYPE_CHAR);
    } else if (!check(p, T_SEMICOLON)) {
        Node *expr = parse_expression(p);
        if (match(p, T_ASSIGN) || match(p, T_PLUS_EQ) || match(p, T_MINUS_EQ) ||
            match(p, T_STAR_EQ) || match(p, T_SLASH_EQ) || match(p, T_MOD_EQ)) {
            Token op = previous(p);
            Node *value = parse_expression(p);
            first = node_new(N_ASSIGN, op.line);
            first->as.assign.target = expr;
            first->as.assign.op = op.type;
            first->as.assign.value = value;
        } else if (match(p, T_INC) || match(p, T_DEC)) {
            Token op = previous(p);
            first = node_new(N_INCDEC, op.line);
            first->as.incdec.target = expr;
            first->as.incdec.is_inc = (op.type == T_INC);
        } else {
            first = node_new(N_EXPR_STMT, expr ? expr->line : keyword.line);
            first->as.expr_stmt.expr = expr;
        }
    }
    
    if (match(p, T_SEMICOLON) || (first && first->type == N_VAR_DECL)) {
        Node *second = NULL;
        if (!check(p, T_SEMICOLON)) {
            second = parse_expression(p);
        }
        
        if (match(p, T_SEMICOLON)) {
            node->as.for_stmt.init = first;
            node->as.for_stmt.cond = second;
            
            Node *step = NULL;
            if (!check(p, T_RPAREN)) {
                Node *expr = parse_expression(p);
                if (match(p, T_ASSIGN) || match(p, T_PLUS_EQ) || match(p, T_MINUS_EQ) ||
                    match(p, T_STAR_EQ) || match(p, T_SLASH_EQ) || match(p, T_MOD_EQ)) {
                    Token op = previous(p);
                    Node *value = parse_expression(p);
                    step = node_new(N_ASSIGN, op.line);
                    step->as.assign.target = expr;
                    step->as.assign.op = op.type;
                    step->as.assign.value = value;
                } else if (match(p, T_INC) || match(p, T_DEC)) {
                    Token op = previous(p);
                    step = node_new(N_INCDEC, op.line);
                    step->as.incdec.target = expr;
                    step->as.incdec.is_inc = (op.type == T_INC);
                } else {
                    error_at(p, peek(p), "for loop er step e shudhu assign ba ++/-- kora jabe.");
                }
            }
            node->as.for_stmt.step = step;
        } else {
            node->as.for_stmt.init = NULL;
            node->as.for_stmt.cond = first;
            node->as.for_stmt.step = second;
        }
    } else {
        error_at(p, previous(p), "\";\" missing.");
    }
    
    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
    
    if (match(p, T_LBRACE)) {
        node->as.for_stmt.body = parse_block(p);
    } else {
        error_at(p, previous(p), "\"{\" missing.");
    }
    return node;
}

static Node *parse_returnStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_RETURN, keyword.line);
    
    if (check(p, T_SEMICOLON)) {
        node->as.return_stmt.expr = NULL;
    } else {
        node->as.return_stmt.expr = parse_expression(p);
    }
    consume_semicolon(p);
    return node;
}

static Node *parse_breakStmt(Parser *p) {
    Token keyword = previous(p);
    Node *node = node_new(N_BREAK, keyword.line);
    consume_semicolon(p);
    return node;
}

Node *parse_expression(Parser *p) {
    return parse_logic_or(p);
}

static Node *parse_logic_or(Parser *p) {
    Node *expr = parse_logic_and(p);

    while (match(p, T_OR)) {
        Token op = previous(p);
        Node *right = parse_logic_and(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_logic_and(Parser *p) {
    Node *expr = parse_equality(p);

    while (match(p, T_AND)) {
        Token op = previous(p);
        Node *right = parse_equality(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_equality(Parser *p) {
    Node *expr = parse_comparison(p);

    while (match(p, T_EQ) || match(p, T_NEQ)) {
        Token op = previous(p);
        Node *right = parse_comparison(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_comparison(Parser *p) {
    Node *expr = parse_term(p);

    while (match(p, T_GT) || match(p, T_GTE) || match(p, T_LT) || match(p, T_LTE)) {
        Token op = previous(p);
        Node *right = parse_term(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_term(Parser *p) {
    Node *expr = parse_factor(p);

    while (match(p, T_PLUS) || match(p, T_MINUS)) {
        Token op = previous(p);
        Node *right = parse_factor(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_factor(Parser *p) {
    Node *expr = parse_unary(p);

    while (match(p, T_STAR) || match(p, T_SLASH) || match(p, T_MOD)) {
        Token op = previous(p);
        Node *right = parse_unary(p);
        Node *binary = node_new(N_BINARY, op.line);
        binary->as.binary.op = op.type;
        binary->as.binary.left = expr;
        binary->as.binary.right = right;
        expr = binary;
    }

    return expr;
}

static Node *parse_unary(Parser *p) {
    if (match(p, T_BANG) || match(p, T_MINUS)) {
        Token op = previous(p);
        Node *right = parse_unary(p);
        Node *unary = node_new(N_UNARY, op.line);
        unary->as.unary.op = op.type;
        unary->as.unary.operand = right;
        return unary;
    }

    if (check_cast(p)) return parse_cast(p);

    return parse_postfix(p);
}

/* cast = "(" type ")" unary — the operand is a unary, so a cast binds tighter
 * than * and /: (doshomik) a / b converts a first and then divides. */
static Node *parse_cast(Parser *p) {
    Token paren = advance(p); /* "(" — already checked by check_cast */
    Node *node = node_new(N_CAST, paren.line);

    if (match(p, T_TYPE_INT)) node->as.cast.to = TYPE_INT;
    else if (match(p, T_TYPE_FLOAT)) node->as.cast.to = TYPE_FLOAT;
    else if (match(p, T_TYPE_CHAR)) node->as.cast.to = TYPE_CHAR;
    else if (match(p, T_TYPE_STR)) node->as.cast.to = TYPE_STR; /* rejected in semantic.c */

    if (!match(p, T_RPAREN)) {
        error_at(p, previous(p), "\")\" missing.");
    }

    node->as.cast.operand = parse_unary(p);
    return node;
}

static Node *parse_postfix(Parser *p) {
    Node *expr = parse_call(p);
    int links = 0;
    
    while (check(p, T_LBRACKET) || check(p, T_DOT)) {
        if (match(p, T_LBRACKET)) {
            links++;
            if (links == 9) {
                error_at(p, previous(p), "array ba pointer er depth onek beshi.");
            }
            Node *index = parse_expression(p);
            if (!match(p, T_RBRACKET)) {
                error_at(p, previous(p), "\"]\" missing.");
            }
            Node *node = node_new(N_INDEX, previous(p).line);
            node->as.index_expr.target = expr;
            node->as.index_expr.index = index;
            expr = node;
        } else if (match(p, T_DOT)) {
            links++;
            if (links == 9) {
                error_at(p, previous(p), "array ba pointer er depth onek beshi.");
            }
            if (check(p, T_ADDR) || check(p, T_DEREF) || check(p, T_LENGTH) || check(p, T_PRECISION)) {
                Token kw = peek(p);
                advance(p);
                if (kw.type == T_PRECISION) {
                    if (match(p, T_LPAREN)) {
                        int digits = 0;
                        int sign = 1;
                        if (match(p, T_MINUS)) {
                            sign = -1;
                        }
                        if (match(p, T_NUMBER)) {
                            digits = sign * (int)previous(p).literal.num;
                        } else {
                            error_at(p, peek(p), "\"ghor()\" e shudhu shongkha likho, variable na.");
                            if (!check(p, T_RPAREN) && !is_at_end(p)) {
                                advance(p);
                            }
                        }
                        if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
                        Node *node = node_new(N_PRECISION, kw.line);
                        node->as.precision.value = expr;
                        node->as.precision.digits = digits;
                        expr = node;
                    } else {
                        error_at(p, previous(p), "\"(\" missing.");
                    }
                } else if (match(p, T_LPAREN)) {
                    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
                    if (kw.type == T_ADDR) {
                        Node *node = node_new(N_ADDR, kw.line);
                        node->as.addr_expr.operand = expr;
                        expr = node;
                    } else if (kw.type == T_DEREF) {
                        Node *node = node_new(N_DEREF, kw.line);
                        node->as.deref_expr.operand = expr;
                        expr = node;
                    } else {
                        Node *node = node_new(N_LENGTH, kw.line);
                        node->as.length_expr.target = expr;
                        expr = node;
                    }
                } else {
                    error_at(p, previous(p), "\".\" er pore erthikana(), erman(), lomba() ba ghor() lagbe.");
                }
            } else {
                error_at(p, previous(p), "\".\" er pore erthikana(), erman(), lomba() ba ghor() lagbe.");
                advance(p);
            }
        }
    }
    
    return expr;
}

static Node *parse_call(Parser *p) {
    Node *expr = parse_primary(p);

    if (match(p, T_LPAREN)) {
        expr = parse_arguments(p, expr);
    }

    return expr;
}

static Node *parse_arguments(Parser *p, Node *callee) {
    Token paren_token = previous(p);
    Node *call_node = node_new(N_CALL, paren_token.line);
    
    if (callee && callee->type == N_VARIABLE) {
        call_node->as.call.name = duplicate_string(callee->as.variable.name);
    } else {
        call_node->as.call.name = NULL; 
    }

    int argc = 0;
    int cap = 4;
    Node **args = malloc(sizeof(Node *) * cap);

    if (!check(p, T_RPAREN)) {
        do {
            if (argc >= cap) {
                cap *= 2;
                args = realloc(args, sizeof(Node *) * cap);
            }
            args[argc++] = parse_expression(p);
        } while (match(p, T_COMMA));
    }

    if (!match(p, T_RPAREN)) {
        error_at(p, previous(p), "\")\" missing.");
    }

    call_node->as.call.args = args;
    call_node->as.call.argc = argc;

    return call_node;
}

static Node *parse_primary(Parser *p) {
    if (match(p, T_NULL)) {
        Node *n = node_new(N_NULL, previous(p).line);
        return n;
    }
    if (match(p, T_FALSE)) {
        Node *n = node_new(N_LITERAL_NUM, previous(p).line);
        n->as.num.value = 0.0;
        return n;
    }
    if (match(p, T_TRUE)) {
        Node *n = node_new(N_LITERAL_NUM, previous(p).line);
        n->as.num.value = 1.0;
        return n;
    }
    if (match(p, T_NUMBER)) {
        Node *n = node_new(N_LITERAL_NUM, previous(p).line);
        n->as.num.value = previous(p).literal.num;
        return n;
    }
    if (match(p, T_STRING)) {
        Node *n = node_new(N_LITERAL_STR, previous(p).line);
        n->as.str.value = duplicate_string(previous(p).literal.str);
        return n;
    }
    if (match(p, T_CHAR_LIT)) {
        Node *n = node_new(N_CHAR_LIT, previous(p).line);
        n->as.ch.value = previous(p).literal.ch;
        return n;
    }
    if (match(p, T_IDENT)) {
        Node *n = node_new(N_VARIABLE, previous(p).line);
        n->as.variable.name = duplicate_string(previous(p).lexeme);
        return n;
    }
    if (match(p, T_LPAREN)) {
        Node *expr = parse_expression(p);
        if (!match(p, T_RPAREN)) {
            error_at(p, previous(p), "\")\" missing.");
        }
        return expr;
    }

    error_at(p, peek(p), "ekhane expression deya hoy nai.");
    return NULL;
}

static Node *parse_lvalue(Parser *p) {
    if (!match_ident_or_keyword_error(p, "Variable er nam missing.")) {
        return NULL;
    }
    
    Node *expr = node_new(N_VARIABLE, previous(p).line);
    expr->as.variable.name = duplicate_string(previous(p).lexeme);
    
    while (check(p, T_LBRACKET) || check(p, T_DOT)) {
        if (match(p, T_LBRACKET)) {
            Node *index = parse_expression(p);
            if (!match(p, T_RBRACKET)) {
                error_at(p, previous(p), "\"]\" missing.");
            }
            Node *node = node_new(N_INDEX, previous(p).line);
            node->as.index_expr.target = expr;
            node->as.index_expr.index = index;
            expr = node;
        } else if (match(p, T_DOT)) {
            if (check(p, T_DEREF) || check(p, T_ADDR) || check(p, T_LENGTH) || check(p, T_PRECISION)) {
                Token kw = peek(p);
                advance(p);
                if (kw.type == T_PRECISION) {
                    if (match(p, T_LPAREN)) {
                        int digits = 0;
                        int sign = 1;
                        if (match(p, T_MINUS)) {
                            sign = -1;
                        }
                        if (match(p, T_NUMBER)) {
                            digits = sign * (int)previous(p).literal.num;
                        } else {
                            error_at(p, peek(p), "\"ghor()\" e shudhu shongkha likho, variable na.");
                            if (!check(p, T_RPAREN) && !is_at_end(p)) advance(p);
                        }
                        if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
                        Node *node = node_new(N_PRECISION, kw.line);
                        node->as.precision.value = expr;
                        node->as.precision.digits = digits;
                        expr = node;
                    } else {
                        error_at(p, previous(p), "\"(\" missing.");
                    }
                } else if (match(p, T_LPAREN)) {
                    if (!match(p, T_RPAREN)) error_at(p, previous(p), "\")\" missing.");
                    if (kw.type == T_DEREF) {
                        Node *node = node_new(N_DEREF, kw.line);
                        node->as.deref_expr.operand = expr;
                        expr = node;
                    } else if (kw.type == T_ADDR) {
                        Node *node = node_new(N_ADDR, kw.line);
                        node->as.addr_expr.operand = expr;
                        expr = node;
                    } else {
                        Node *node = node_new(N_LENGTH, kw.line);
                        node->as.length_expr.target = expr;
                        expr = node;
                    }
                } else {
                    error_at(p, previous(p), "\".\" er pore erthikana(), erman(), lomba() ba ghor() lagbe.");
                }
            } else {
                error_at(p, previous(p), "\".\" er pore erthikana(), erman(), lomba() ba ghor() lagbe.");
                advance(p);
            }
        }
    }
    
    return expr;
}

static Node *parse_assign_stmt(Parser *p, Node *lvalue, Token op) {
    Node *value = parse_expression(p);
    Node *node = node_new(N_ASSIGN, op.line);
    node->as.assign.target = lvalue;
    node->as.assign.op = op.type;
    node->as.assign.value = value;
    consume_semicolon(p);
    return node;
}
