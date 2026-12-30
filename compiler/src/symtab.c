#include "symtab.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "keywords.h"
#include "strbuf.h"
#define MAX_SCOPES 256
#define MAX_SYMBOLS_PER_SCOPE 1024

typedef struct {
    Symbol symbols[MAX_SYMBOLS_PER_SCOPE];
    int count;
} Scope;

static Scope scopes[MAX_SCOPES];
static int scope_depth = 0;

void st_init(void) {
    scope_depth = 0;
}

void st_push_scope(void) {
    if (scope_depth >= MAX_SCOPES) {
        fprintf(stderr, "Error: Maximum scope depth exceeded\n");
        return;
    }
    scopes[scope_depth].count = 0;
    scope_depth++;
}

void st_pop_scope(void) {
    if (scope_depth <= 0) {
        return;
    }
    scope_depth--;
    Scope *s = &scopes[scope_depth];
    for (int i = 0; i < s->count; i++) {
        free(s->symbols[i].name);
        if (s->symbols[i].param_types) {
            free(s->symbols[i].param_types);
        }
        if (s->symbols[i].param_arrs) {
            free(s->symbols[i].param_arrs);
        }
        if (s->symbols[i].param_ptrs) {
            free(s->symbols[i].param_ptrs);
        }
    }
    s->count = 0;
}

void st_free(void) {
    while (scope_depth > 0) {
        st_pop_scope();
    }
}

int st_declare(const char *name, DataType t, int line, int array_size, int is_pointer) {
    if (scope_depth == 0) {
        return 0; // Should push at least one global scope
    }
    
    // Check if already in current scope
    if (st_lookup_current(name) != NULL) {
        return 0;
    }
    
    Scope *s = &scopes[scope_depth - 1];
    if (s->count >= MAX_SYMBOLS_PER_SCOPE) {
        fprintf(stderr, "Error: Maximum symbols per scope exceeded\n");
        return 0;
    }
    
    Symbol *sym = &s->symbols[s->count++];
    sym->name = dup_string(name);
    sym->type = t;
    sym->is_function = 0;
    sym->param_count = 0;
    sym->declared_line = line;
    sym->param_types = NULL;
    sym->param_arrs = NULL;
    sym->param_ptrs = NULL;
    sym->array_size = array_size;
    sym->is_pointer = is_pointer;
    sym->decl = NULL;
    sym->is_defined = 0;
    
    return 1;
}

Symbol *st_lookup_current(const char *name) {
    if (scope_depth == 0) return NULL;
    
    Scope *s = &scopes[scope_depth - 1];
    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->symbols[i].name, name) == 0) {
            return &s->symbols[i];
        }
    }
    return NULL;
}

Symbol *st_lookup(const char *name) {
    for (int i = scope_depth - 1; i >= 0; i--) {
        Scope *s = &scopes[i];
        for (int j = 0; j < s->count; j++) {
            if (strcmp(s->symbols[j].name, name) == 0) {
                return &s->symbols[j];
            }
        }
    }
    return NULL;
}

const char *st_suggest_function(const char *name) {
    if (!name || strlen(name) < 3) return NULL;
    
    const char *best_match = NULL;
    int min_dist = 3;
    
    for (int i = scope_depth - 1; i >= 0; i--) {
        Scope *s = &scopes[i];
        for (int j = 0; j < s->count; j++) {
            if (s->symbols[j].is_function) {
                int dist = levenshtein(s->symbols[j].name, name);
                if (dist < min_dist) {
                    min_dist = dist;
                    best_match = s->symbols[j].name;
                }
            }
        }
    }
    
    if (min_dist <= 2) {
        return best_match;
    }
    return NULL;
}
