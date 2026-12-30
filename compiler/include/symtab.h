#ifndef BNLANG_SYMTAB_H
#define BNLANG_SYMTAB_H

#include "ast.h"

typedef struct {
    char *name;
    DataType type;
    int is_function;
    int param_count;
    int declared_line;
    DataType *param_types;
    int *param_arrs;
    int *param_ptrs;
    int array_size;
    int is_pointer;
    Node *decl;         /* top-level variable or kaj this name belongs to, else NULL */
    int is_defined;     /* kaj only: its body has already been reached */
} Symbol;

void    st_init(void);
void    st_free(void);
void    st_push_scope(void);
void    st_pop_scope(void);
int     st_declare(const char *name, DataType t, int line, int array_size, int is_pointer);   /* 0 if already in current scope */
Symbol *st_lookup(const char *name);          /* searches inner to outer, NULL if absent */
Symbol *st_lookup_current(const char *name);  /* current scope only */
const char *st_suggest_function(const char *name);

#endif /* BNLANG_SYMTAB_H */
