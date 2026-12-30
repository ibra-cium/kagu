#ifndef BNLANG_AST_H
#define BNLANG_AST_H

#include "token.h"

/* Fixed capacity for `lekha` strings: char[LEKHA_SIZE].
 * All declarations, format specifiers, and bounds derive from this single constant. */
#define LEKHA_SIZE 100
#define LEKHA_MAX_CHARS (LEKHA_SIZE - 1)

typedef enum {
    TYPE_NONE,
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_STR,
    TYPE_CHAR
} DataType;

typedef enum {
    N_PROGRAM, N_VAR_DECL, N_FUNC_DECL, N_BLOCK,
    N_IF, N_WHILE, N_FOR, N_RETURN, N_BREAK,
    N_PRINT, N_INPUT, N_EXPR_STMT,
    N_BINARY, N_UNARY, N_ASSIGN, N_CALL,
    N_INCDEC, N_LITERAL_NUM, N_LITERAL_STR, N_CHAR_LIT, N_VARIABLE,
    N_INDEX, N_ARR_INIT,
    N_LENGTH,
    N_ADDR, N_DEREF, N_NULL,
    N_PRECISION
} NodeType;

typedef struct Node Node;

struct Node {
    NodeType type;
    int line;
    DataType inferred;      /* filled by semantic analysis */
    int inferred_arr;       /* filled by semantic analysis */
    int inferred_ptr;       /* filled by semantic analysis */
    union {
        struct { Node **items; int count; }            program;
        struct { DataType t; char *name; Node *init; int array_size; int is_pointer;
                 int is_shared; /* top-level variable that a kaj also uses */ } var_decl;
        struct { DataType ret_type; char *name; Node **params; int param_count; Node *body;
                 int needs_prototype; /* called by a kaj written above it */ } func_decl;
        struct { Node **items; int count; }            block;
        struct { Node *cond, *then_b, *else_b; }       if_stmt;
        struct { Node *cond, *body; }                  while_stmt;
        struct { Node *init, *cond, *step, *body; }    for_stmt;
        struct { Node *expr; }                         return_stmt;
        struct { Node **args; int argc; }              print_stmt;
        struct { Node *target; }                       input_stmt;
        struct { Node *expr; }                         expr_stmt;
        struct { TokenType op; Node *left, *right; }   binary;
        struct { TokenType op; Node *operand; }        unary;
        struct { Node *target; TokenType op; Node *value; } assign;
        struct { Node *target; int is_inc; }           incdec;
        struct { char *name; Node **args; int argc; }  call;
        struct { double value; }                       num;
        struct { char *value; }                        str;
        union {
            struct { int value; }                      ch;
            struct { int value; }                      char_lit;
        };
        struct { char *name; }                         variable;
        struct { Node *target; Node *index; }          index_expr;
        struct { Node *target; }                       length_expr;
        struct { Node **items; int count; }            arr_init;
        struct { Node *operand; }                      addr_expr;
        struct { Node *operand; }                      deref_expr;
        struct { Node *value; int digits; }            precision;
    } as;
};

Node *node_new(NodeType type, int line);
void  node_add_child(Node ***list, int *count, int *cap, Node *child);
void  ast_arena_free_all(void);
void  ast_arena_reset(void);

char *ast_to_string(Node *root);

#endif /* BNLANG_AST_H */
