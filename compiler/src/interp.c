#include "interp.h"
#include "messages.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "strbuf.h"

/* =========================================================================
 * Box arena — singly-linked list of all Boxes created during a run.
 *
 * box_new() allocates a Box and links it into the arena.
 * box_arena_free_all() walks the list and frees everything.
 * Scope exit does NOT free boxes; only the arena does.
 * (T-113, TRD v2 section 8.3 box model)
 * ========================================================================= */

static Box *box_arena_head = NULL;

Box *box_new(void) {
    Box *b = (Box *)malloc(sizeof(Box));
    b->val.type = TYPE_NONE;
    b->val.is_pointer = 0;
    b->val.as.i = 0;
    b->elems = NULL;
    b->len   = 0;
    b->alive = 1;
    b->next  = box_arena_head;
    box_arena_head = b;
    return b;
}

void box_arena_free_all(void) {
    Box *b = box_arena_head;
    while (b != NULL) {
        Box *next = b->next;
        if (b->val.type == TYPE_STR && !b->val.is_pointer && b->val.as.s != NULL) {
            free(b->val.as.s);
        }
        /* Element pointers are freed individually by the arena walk;
         * just free the pointer array itself here. */
        if (b->elems != NULL) {
            free(b->elems);
        }
        free(b);
        b = next;
    }
    box_arena_head = NULL;
}

/* =========================================================================
 * Environment — linked list of scopes, each a flat array of name/Box* pairs.
 *
 * Refactored in T-113: entries store Box* instead of Value.
 * The Box is allocated from the arena and outlives the scope.
 * T-123: Scope exit sets alive = 0 on owned boxes.
 * ========================================================================= */

typedef struct {
    char *name;
    Box  *box;
    int   is_owner;
} EnvEntry;

struct Env {
    Env      *parent;
    EnvEntry *entries;
    int       count;
    int       capacity;
};

Env *env_new(Env *parent) {
    Env *e = (Env *)malloc(sizeof(Env));
    e->parent   = parent;
    e->count    = 0;
    e->capacity = 8;
    e->entries  = (EnvEntry *)malloc(sizeof(EnvEntry) * e->capacity);
    return e;
}

/* String values own their memory; clone on write to a Box. */
static Value clone_value(Value v) {
    if (v.type == TYPE_STR && !v.is_pointer && v.as.s != NULL) {
        Value cloned = v;
        cloned.as.s  = dup_string(v.as.s);
        return cloned;
    }
    if (v.type == TYPE_FLOAT && !v.is_pointer) {
        v.as.f = (float)v.as.f; /* variables are float, even when the value was not */
        v.is_double = 0;
    }
    return v;
}

static void free_value(Value v) {
    if (v.type == TYPE_STR && !v.is_pointer && v.as.s != NULL) {
        free(v.as.s);
    }
}

/* env_define — create a new variable in the current scope.
 * Allocates a Box from the arena and stores the value in it. */
void env_define(Env *e, const char *name, Value v) {
    if (e->count == e->capacity) {
        e->capacity *= 2;
        e->entries = (EnvEntry *)realloc(e->entries,
                                         sizeof(EnvEntry) * e->capacity);
    }
    Box *b = box_new();
    b->val = clone_value(v);
    e->entries[e->count].name     = dup_string(name);
    e->entries[e->count].box      = b;
    e->entries[e->count].is_owner = 1;
    e->count++;
}

/* env_define_box — bind a name to an already-allocated Box (owned by this scope).
 * Used for arrays, where the Box and its children are set up first. */
void env_define_box(Env *e, const char *name, Box *box) {
    if (e->count == e->capacity) {
        e->capacity *= 2;
        e->entries = (EnvEntry *)realloc(e->entries,
                                         sizeof(EnvEntry) * e->capacity);
    }
    e->entries[e->count].name     = dup_string(name);
    e->entries[e->count].box      = box;
    e->entries[e->count].is_owner = 1;
    e->count++;
}

/* env_define_box_alias — bind a name to a borrowed Box (not owned by this scope).
 * Used for array parameters so caller's box is not marked dead when callee returns. */
void env_define_box_alias(Env *e, const char *name, Box *box) {
    if (e->count == e->capacity) {
        e->capacity *= 2;
        e->entries = (EnvEntry *)realloc(e->entries,
                                         sizeof(EnvEntry) * e->capacity);
    }
    e->entries[e->count].name     = dup_string(name);
    e->entries[e->count].box      = box;
    e->entries[e->count].is_owner = 0;
    e->count++;
}

/* env_get — read the value of a variable.
 * Returns a clone of the value (caller owns strings). */
int env_get(Env *e, const char *name, Value *out) {
    while (e != NULL) {
        for (int i = e->count - 1; i >= 0; i--) {
            if (strcmp(e->entries[i].name, name) == 0) {
                *out = clone_value(e->entries[i].box->val);
                return 1;
            }
        }
        e = e->parent;
    }
    return 0;
}

/* env_set — update the value of an existing variable.
 * Frees the old string data before overwriting. */
int env_set(Env *e, const char *name, Value v) {
    while (e != NULL) {
        for (int i = e->count - 1; i >= 0; i--) {
            if (strcmp(e->entries[i].name, name) == 0) {
                free_value(e->entries[i].box->val);
                e->entries[i].box->val = clone_value(v);
                return 1;
            }
        }
        e = e->parent;
    }
    return 0;
}

/* env_get_box — return the Box* itself.
 * Needed for array element access and nao() targeting. */
Box *env_get_box(Env *e, const char *name) {
    while (e != NULL) {
        for (int i = e->count - 1; i >= 0; i--) {
            if (strcmp(e->entries[i].name, name) == 0) {
                return e->entries[i].box;
            }
        }
        e = e->parent;
    }
    return NULL;
}

/* env_free — mark owned boxes dead (alive = 0) and free entry names. Boxes are freed by the arena. */
void env_free(Env *e) {
    if (e == NULL) return;
    for (int i = 0; i < e->count; i++) {
        if (e->entries[i].is_owner && e->entries[i].box != NULL) {
            e->entries[i].box->alive = 0;
            if (e->entries[i].box->elems != NULL) {
                for (int j = 0; j < e->entries[i].box->len; j++) {
                    if (e->entries[i].box->elems[j] != NULL) {
                        e->entries[i].box->elems[j]->alive = 0;
                    }
                }
            }
        }
        free(e->entries[i].name);
        /* Box is NOT freed here — the arena owns it */
    }
    free(e->entries);
    free(e);
}

/* =========================================================================
 * Function table — maps function name to its N_FUNC_DECL AST node.
 *
 * Functions are declarations, not runtime values, so they live in a
 * separate flat table rather than polluting the Value union.  The table is
 * populated in a first pass before executing any top-level statement (T-051
 * style) so a function can call one declared later in the file.
 * ========================================================================= */

typedef struct {
    const char *name;  /* points into the AST node; do not free */
    Node       *node;  /* N_FUNC_DECL node owned by the arena   */
} FuncEntry;

#define FUNC_TABLE_MAX 256

static FuncEntry func_table[FUNC_TABLE_MAX];
static int       func_table_count = 0;

static void func_table_reset(void) {
    func_table_count = 0;
}

void interp_reset(void) {
    func_table_reset();
    box_arena_free_all();
}

static void func_table_register(Node *fn_node) {
    if (func_table_count >= FUNC_TABLE_MAX) return;
    func_table[func_table_count].name = fn_node->as.func_decl.name;
    func_table[func_table_count].node = fn_node;
    func_table_count++;
}

/* Returns NULL if not found. */
static Node *func_table_lookup(const char *name) {
    for (int i = 0; i < func_table_count; i++) {
        if (strcmp(func_table[i].name, name) == 0) {
            return func_table[i].node;
        }
    }
    return NULL;
}

/* =========================================================================
 * Helpers
 * ========================================================================= */

static Value make_int(int i) {
    Value v; v.type = TYPE_INT; v.is_pointer = 0; v.as.i = i; return v;
}
/* doshomik is a C float, so every stored value is rounded to float precision. */
static Value make_float(double f) {
    Value v; v.type = TYPE_FLOAT; v.is_pointer = 0; v.as.f = (float)f; v.is_double = 0; return v;
}
/* A decimal literal such as 3.7 is a C double, and so is any sum or product
 * that contains one. It becomes a float only when it is stored. */
static Value make_double(double f) {
    Value v; v.type = TYPE_FLOAT; v.is_pointer = 0; v.as.f = f; v.is_double = 1; return v;
}
static Value make_str(const char *s) {
    Value v; v.type = TYPE_STR; v.is_pointer = 0; v.as.s = dup_string(s); return v;
}
/* T-165: okkhor values are stored in as.i like ints, but typed TYPE_CHAR */
static Value make_char(int c) {
    Value v; v.type = TYPE_CHAR; v.is_pointer = 0; v.as.i = c; return v;
}
static Value make_ptr(DataType base, Box *target) {
    Value v; v.type = base; v.is_pointer = 1; v.as.ptr.base = base; v.as.ptr.target = target; return v;
}
static Value make_null_ptr(DataType base) {
    Value v; v.type = base; v.is_pointer = 1; v.as.ptr.base = base; v.as.ptr.target = NULL; return v;
}

/* Numeric value of a shongkha, okkhor or doshomik. Reading as.f from a value
 * that is stored in as.i gives garbage, so mixed arithmetic goes through here. */
static double to_double(Value v) {
    return (v.type == TYPE_FLOAT) ? v.as.f : (double)v.as.i;
}

/* C truth: zero and NULL are false, everything else is true. */
static int is_truthy(Value v) {
    if (v.is_pointer) return v.as.ptr.target != NULL;
    return to_double(v) != 0.0;
}

/* Convert a number to the declared type of a parameter or a return value. */
static Value convert_number(Value v, DataType to) {
    if (v.is_pointer || v.type == TYPE_STR || v.type == TYPE_NONE) return v;
    if (to == TYPE_FLOAT) return make_float(to_double(v));
    int whole = (v.type == TYPE_FLOAT) ? (int)v.as.f : v.as.i;
    if (to == TYPE_INT)  return make_int(whole);
    if (to == TYPE_CHAR) return make_char((char)whole);
    return v;
}

/* Codegen divides through a float helper unless the divisor is a literal. */
static int is_number_literal(Node *node) {
    while (node && node->type == N_UNARY && node->as.unary.op == T_MINUS) {
        node = node->as.unary.operand;
    }
    return node && (node->type == N_LITERAL_NUM || node->type == N_CHAR_LIT);
}

/* Result of x += d on a shongkha: C works in float here too, unless the right
 * side is a double. Division always goes through the float helper. */
static double round_compound(double result, Value rhs, Node *stmt) {
    if (rhs.type != TYPE_FLOAT) return result;
    int helper = stmt->as.assign.op == T_SLASH_EQ && !is_number_literal(stmt->as.assign.value);
    return (helper || !rhs.is_double) ? (float)result : result;
}

/* A lekha variable holds at most LEKHA_MAX_CHARS characters. */
static void clip_text(Value *v) {
    if (v->type == TYPE_STR && !v->is_pointer && v->as.s && strlen(v->as.s) > LEKHA_MAX_CHARS) {
        v->as.s[LEKHA_MAX_CHARS] = '\0';
    }
}

/* =========================================================================
 * nao() input — reads the next whitespace-separated token from stdin_data.
 * Returns 1 on success (token written to buf), 0 if input is exhausted.
 * ========================================================================= */

#define INPUT_TOKEN_MAX 256

static int read_next_input_token_n(InterpState *state, char *buf, int max_chars) {
    if (state->stdin_data == NULL) return 0;

    /* Skip leading whitespace */
    while (state->stdin_data[state->stdin_pos] != '\0' &&
           isspace((unsigned char)state->stdin_data[state->stdin_pos])) {
        state->stdin_pos++;
    }

    if (state->stdin_data[state->stdin_pos] == '\0') return 0; /* exhausted */

    /* Copy non-whitespace characters into buf up to max_chars */
    int len = 0;
    while (state->stdin_data[state->stdin_pos] != '\0' &&
           !isspace((unsigned char)state->stdin_data[state->stdin_pos]) &&
           len < max_chars) {
        buf[len++] = state->stdin_data[state->stdin_pos++];
    }
    buf[len] = '\0';
    return 1;
}

static int read_next_input_token(InterpState *state, char *buf) {
    return read_next_input_token_n(state, buf, INPUT_TOKEN_MAX - 1);
}

/* T-165: read_char_input — for nao(okkhor), matches scanf(" %c").
 * Skips leading whitespace, then reads exactly ONE character.
 * Does NOT consume the whole whitespace-delimited token — nao(c) on input
 * "Qx" gives 'Q' and leaves 'x' in the stream for the next read.
 * Returns 1 on success (char written to *ch_out), 0 if input is exhausted. */
static int read_char_input(InterpState *state, char *ch_out) {
    if (state->stdin_data == NULL) return 0;
    /* Skip leading whitespace — mirrors the leading space in scanf(" %c") */
    while (state->stdin_data[state->stdin_pos] != '\0' &&
           isspace((unsigned char)state->stdin_data[state->stdin_pos])) {
        state->stdin_pos++;
    }
    if (state->stdin_data[state->stdin_pos] == '\0') return 0; /* exhausted */
    *ch_out = state->stdin_data[state->stdin_pos++]; /* read one char only */
    return 1;
}

/* =========================================================================
 * Array & Pointer helpers — bounds checking and element/lvalue access (T-113, T-123)
 * ========================================================================= */

/* resolve_array_name — extract the variable name from an N_INDEX chain.
 * Walks through nested N_INDEX nodes to find the N_VARIABLE at the base. */
static const char *resolve_array_name(Node *node) {
    while (node != NULL && node->type == N_INDEX) {
        node = node->as.index_expr.target;
    }
    if (node != NULL && node->type == N_VARIABLE) {
        return node->as.variable.name;
    }
    return "?";
}

static const char *resolve_target_name(Node *node) {
    if (!node) return "pointer";
    if (node->type == N_VARIABLE) return node->as.variable.name;
    if (node->type == N_INDEX) return resolve_array_name(node);
    if (node->type == N_CALL) return node->as.call.name;
    if (node->type == N_DEREF) return resolve_target_name(node->as.deref_expr.operand);
    return "pointer";
}

/* bounds_check — returns 1 if index is valid, 0 if out of range (with error). */
static int bounds_check(InterpState *state, int index, int len,
                        const char *name, int line) {
    if (index < 0 || index >= len) {
        err_addf(state->errors, E_RUNTIME, line, 0,
                MSG_RT_INDEX_OUT, line, name, index, len);
        state->halted = 1;
        return 0;
    }
    return 1;
}

/* Forward declarations */
static Value eval_expr(InterpState *state, Env *env, Node *expr);
static void  exec_stmt(InterpState *state, Env *env, Node *stmt);

/* resolve_index_box — given an N_INDEX node, evaluate the index expression,
 * look up the array Box in the environment, bounds-check, and return the
 * element Box.  Returns NULL on error (state->halted is set). */
static Box *resolve_index_box(InterpState *state, Env *env, Node *index_node) {
    const char *name = resolve_array_name(index_node);
    Box *arr_box = env_get_box(env, name);
    if (!arr_box || arr_box->elems == NULL) {
        return NULL;
    }

    Value idx_val = eval_expr(state, env, index_node->as.index_expr.index);
    if (state->halted) { free_value(idx_val); return NULL; }

    int idx = idx_val.as.i;
    free_value(idx_val);

    if (!bounds_check(state, idx, arr_box->len, name, index_node->line)) {
        return NULL;
    }

    return arr_box->elems[idx];
}

/* resolve_lvalue_box — resolves an lvalue node (N_VARIABLE, N_INDEX, N_DEREF)
 * to its target Box. Handles runtime checks for null and dead pointers. */
static Box *resolve_lvalue_box(InterpState *state, Env *env, Node *node) {
    if (state->halted || !node) return NULL;
    if (node->type == N_VARIABLE) {
        return env_get_box(env, node->as.variable.name);
    } else if (node->type == N_INDEX) {
        return resolve_index_box(state, env, node);
    } else if (node->type == N_DEREF) {
        Value ptr_val = eval_expr(state, env, node->as.deref_expr.operand);
        if (state->halted) { free_value(ptr_val); return NULL; }
        if (!ptr_val.is_pointer || ptr_val.as.ptr.target == NULL) {
            const char *name = resolve_target_name(node->as.deref_expr.operand);
            err_addf(state->errors, E_RUNTIME, node->line, 0,
                     MSG_RT_NULL_DEREF, node->line, name);
            state->halted = 1;
            free_value(ptr_val);
            return NULL;
        }
        if (ptr_val.as.ptr.target->alive == 0) {
            err_addf(state->errors, E_RUNTIME, node->line, 0,
                     MSG_RT_DEAD_DEREF, node->line);
            state->halted = 1;
            free_value(ptr_val);
            return NULL;
        }
        Box *target = ptr_val.as.ptr.target;
        free_value(ptr_val);
        return target;
    }
    return NULL;
}

/* =========================================================================
 * eval_expr — evaluates an expression node and returns its Value.
 *
 * Caller is responsible for free_value() on the returned Value when it
 * is a string and is no longer needed.
 * ========================================================================= */

static Value eval_expr(InterpState *state, Env *env, Node *expr) {
    Value dummy = {TYPE_NONE, 0, {0}, 0};
    if (state->halted || !expr) return dummy;

    switch (expr->type) {

        /* T-165: char literal — the decoded value is stored in as.ch.value */
        case N_CHAR_LIT:
            return make_char(expr->as.ch.value);

        /* T-169: .ghor(n) — evaluate inner value */
        case N_PRECISION:
            return eval_expr(state, env, expr->as.precision.value);

        case N_LITERAL_NUM:
            if (expr->inferred == TYPE_FLOAT)
                return make_double(expr->as.num.value);
            /* Through long long, so an oversized number wraps as it does in C. */
            return make_int((int)(long long)expr->as.num.value);

        case N_LITERAL_STR:
            return make_str(expr->as.str.value);

        case N_VARIABLE: {
            Value val;
            if (env_get(env, expr->as.variable.name, &val)) {
                return val; /* env_get already clones */
            }
            /* Semantic analysis should have caught undeclared variables;
             * returning dummy here avoids a crash if it somehow slips through. */
            return dummy;
        }

        /* T-113: array element read — talika[i] */
        case N_INDEX: {
            Box *elem = resolve_index_box(state, env, expr);
            if (!elem) return dummy;
            return clone_value(elem->val);
        }

        /* T-123: address-of — x.erthikana() / talika[i].erthikana() */
        case N_ADDR: {
            Box *target_box = resolve_lvalue_box(state, env, expr->as.addr_expr.operand);
            if (state->halted || !target_box) return dummy;
            return make_ptr(expr->inferred, target_box);
        }

        /* T-123: dereference — p.erman() */
        case N_DEREF: {
            Value ptr_val = eval_expr(state, env, expr->as.deref_expr.operand);
            if (state->halted) { free_value(ptr_val); return dummy; }
            if (!ptr_val.is_pointer || ptr_val.as.ptr.target == NULL) {
                const char *name = resolve_target_name(expr->as.deref_expr.operand);
                err_addf(state->errors, E_RUNTIME, expr->line, 0,
                         MSG_RT_NULL_DEREF, expr->line, name);
                state->halted = 1;
                free_value(ptr_val);
                return dummy;
            }
            if (ptr_val.as.ptr.target->alive == 0) {
                err_addf(state->errors, E_RUNTIME, expr->line, 0,
                         MSG_RT_DEAD_DEREF, expr->line);
                state->halted = 1;
                free_value(ptr_val);
                return dummy;
            }
            Value result = clone_value(ptr_val.as.ptr.target->val);
            free_value(ptr_val);
            return result;
        }

        /* T-123: null pointer literal — faka */
        case N_NULL: {
            return make_null_ptr(expr->inferred ? expr->inferred : TYPE_INT);
        }

        case N_BINARY: {
            Value left = eval_expr(state, env, expr->as.binary.left);
            if (state->halted) { free_value(left); return dummy; }

            /* Short-circuit: skip the right side once the left side decides.
             * jodi (x != 0 ebong 10 / x > 1) relies on this. */
            TokenType logic = expr->as.binary.op;
            if (logic == T_AND || logic == T_OR) {
                int truth = is_truthy(left);
                free_value(left);
                if (truth == (logic == T_AND)) {
                    Value rhs = eval_expr(state, env, expr->as.binary.right);
                    if (state->halted) { free_value(rhs); return dummy; }
                    truth = is_truthy(rhs);
                    free_value(rhs);
                }
                return make_int(truth);
            }

            Value right = eval_expr(state, env, expr->as.binary.right);
            if (state->halted) { free_value(left); free_value(right); return dummy; }

            Value result = dummy;
            TokenType op = expr->as.binary.op;

            /* T-121/T-123: Pointer comparison (== and != only) */
            if (left.is_pointer || right.is_pointer) {
                Box *l_target = left.is_pointer ? left.as.ptr.target : NULL;
                Box *r_target = right.is_pointer ? right.as.ptr.target : NULL;
                int eq = (l_target == r_target);
                if (op == T_EQ)       result = make_int(eq);
                else if (op == T_NEQ) result = make_int(!eq);
                free_value(left);
                free_value(right);
                return result;
            }

            /* Division-by-zero guard — checked before the arithmetic */
            if ((op == T_SLASH || op == T_MOD) && (expr->inferred == TYPE_INT || expr->inferred == TYPE_CHAR)) {
                if (right.as.i == 0) {
                    err_addf(state->errors, E_RUNTIME, expr->line, 0,
                            MSG_ERR_DIV_ZERO, expr->line);
                    state->halted = 1;
                    free_value(left); free_value(right); return dummy;
                }
            } else if (op == T_SLASH && expr->inferred == TYPE_FLOAT) {
                if (to_double(right) == 0.0) {
                    err_addf(state->errors, E_RUNTIME, expr->line, 0,
                            MSG_ERR_DIV_ZERO, expr->line);
                    state->halted = 1;
                    free_value(left); free_value(right); return dummy;
                }
            }

            /* T-171: String comparison (== and != on lekha) */
            if (left.type == TYPE_STR && right.type == TYPE_STR) {
                int cmp = strcmp(left.as.s, right.as.s);
                switch (op) {
                    case T_EQ:  result = make_int(cmp == 0); break;
                    case T_NEQ: result = make_int(cmp != 0); break;
                    default: break;
                }
                free_value(left);
                free_value(right);
                return result;
            }

            /* T-165: TYPE_CHAR uses integer arithmetic (okkhor counts as int type).
             * The result type follows expr->inferred: TYPE_CHAR ops return char,
             * TYPE_INT ops (including okkhor + shongkha) return int. */
            if (left.type == TYPE_FLOAT || right.type == TYPE_FLOAT) {
                double l = to_double(left), r = to_double(right);
                /* Same rule as C: float op float is float, but one double
                 * operand makes the whole operation double. */
                int wide = (left.type == TYPE_FLOAT && left.is_double) ||
                           (right.type == TYPE_FLOAT && right.is_double);
                if (op == T_SLASH && !is_number_literal(expr->as.binary.right)) {
                    l = (float)l; r = (float)r; wide = 0;
                }
                if (!wide) { l = (float)l; r = (float)r; }
                double answer = 0.0;
                switch (op) {
                    case T_PLUS:  answer = l + r; break;
                    case T_MINUS: answer = l - r; break;
                    case T_STAR:  answer = l * r; break;
                    case T_SLASH: answer = l / r; break;
                    case T_EQ:    result = make_int(l == r);  break;
                    case T_NEQ:   result = make_int(l != r);  break;
                    case T_LT:    result = make_int(l < r);   break;
                    case T_LTE:   result = make_int(l <= r);  break;
                    case T_GT:    result = make_int(l > r);   break;
                    case T_GTE:   result = make_int(l >= r);  break;
                    default: break;
                }
                if (expr->inferred == TYPE_FLOAT) {
                    result = wide ? make_double(answer) : make_float(answer);
                }
            } else if (expr->inferred == TYPE_INT || expr->inferred == TYPE_CHAR) {
                int l = left.as.i, r = right.as.i;
                int is_char = (expr->inferred == TYPE_CHAR);
                switch (op) {
                    case T_PLUS:  result = is_char ? make_char(l + r) : make_int(l + r);  break;
                    case T_MINUS: result = is_char ? make_char(l - r) : make_int(l - r);  break;
                    case T_STAR:  result = is_char ? make_char(l * r) : make_int(l * r);  break;
                    case T_SLASH: result = is_char ? make_char(l / r) : make_int(l / r);  break;
                    case T_MOD:   result = is_char ? make_char(l % r) : make_int(l % r);  break;
                    case T_EQ:    result = make_int(l == r); break;
                    case T_NEQ:   result = make_int(l != r); break;
                    case T_LT:    result = make_int(l < r);  break;
                    case T_LTE:   result = make_int(l <= r); break;
                    case T_GT:    result = make_int(l > r);  break;
                    case T_GTE:   result = make_int(l >= r); break;
                    default: break;
                }
            }

            free_value(left);
            free_value(right);
            return result;
        }

        case N_UNARY: {
            Value operand = eval_expr(state, env, expr->as.unary.operand);
            if (state->halted) { free_value(operand); return dummy; }
            Value result = dummy;
            if (expr->as.unary.op == T_BANG) {
                result = make_int(!is_truthy(operand));
            } else if (expr->inferred == TYPE_INT || expr->inferred == TYPE_CHAR) {
                /* T-165: TYPE_CHAR uses integer arithmetic */
                int val = operand.as.i;
                if (expr->as.unary.op == T_MINUS)
                    result = (expr->inferred == TYPE_CHAR) ? make_char(-val) : make_int(-val);
            } else if (expr->inferred == TYPE_FLOAT) {
                double val = operand.as.f;
                if (expr->as.unary.op == T_MINUS)
                    result = operand.is_double ? make_double(-val) : make_float(-val);
            }
            free_value(operand);
            return result;
        }

        case N_CALL: {
            /* Look up the function in the global function table */
            Node *fn = func_table_lookup(expr->as.call.name);
            if (!fn) {
                /* Should have been caught by semantic analysis */
                return dummy;
            }

            /* Call-depth guard — prevents infinite recursion from freezing
             * the phone app (TRD section 8, T-061 requirement). */
            if (state->call_depth >= 200) {
                err_addf(state->errors, E_RUNTIME, expr->line, 0,
                        MSG_ERR_CALL_DEPTH, expr->line);
                state->halted = 1;
                return dummy;
            }

            /* Evaluate arguments before creating the new frame so that
             * argument expressions are evaluated in the caller's scope. */
            int argc = expr->as.call.argc;
            Value *arg_vals = (Value *)malloc(sizeof(Value) * (argc > 0 ? argc : 1));
            Box **arg_boxes = (Box **)calloc(argc > 0 ? argc : 1, sizeof(Box *));
            for (int i = 0; i < argc; i++) {
                int expected_arr = 0;
                if (fn && i < fn->as.func_decl.param_count) {
                    expected_arr = (fn->as.func_decl.params[i]->as.var_decl.array_size == -1);
                }
                
                if (expected_arr) {
                    if (expr->as.call.args[i]->type == N_VARIABLE) {
                        arg_boxes[i] = env_get_box(env, expr->as.call.args[i]->as.variable.name);
                    }
                    arg_vals[i] = dummy;
                } else {
                    arg_vals[i] = eval_expr(state, env, expr->as.call.args[i]);
                    if (state->halted) {
                        for (int j = 0; j <= i; j++) free_value(arg_vals[j]);
                        free(arg_vals);
                        free(arg_boxes);
                        return dummy;
                    }
                }
            }

            /* New environment: parent is global (not the caller).
             * BNLang has no closures — TRD section 8. */
            Env *global_env = env;
            while (global_env->parent != NULL) global_env = global_env->parent;
            Env *frame = env_new(global_env);

            /* Bind parameters */
            int param_count = fn->as.func_decl.param_count;
            for (int i = 0; i < param_count && i < argc; i++) {
                /* Parameter nodes are var_decl nodes stored in params array */
                const char *pname = fn->as.func_decl.params[i]->as.var_decl.name;
                DataType ptype = fn->as.func_decl.params[i]->as.var_decl.t;
                int is_arr = (fn->as.func_decl.params[i]->as.var_decl.array_size == -1);
                if (is_arr) {
                    if (arg_boxes[i]) {
                        env_define_box_alias(frame, pname, arg_boxes[i]);
                    }
                } else {
                    env_define(frame, pname, convert_number(arg_vals[i], ptype));
                }
            }
            for (int i = 0; i < argc; i++) free_value(arg_vals[i]);
            free(arg_vals);
            free(arg_boxes);

            /* Execute the function body */
            state->call_depth++;
            exec_stmt(state, frame, fn->as.func_decl.body);
            state->call_depth--;

            env_free(frame);

            /* Collect the return value; clear the returning signal */
            Value ret = dummy;
            if (state->returning) {
                ret = state->return_val;          /* take ownership */
                state->return_val = dummy;        /* clear to avoid double-free */
                state->returning  = 0;
                ret = convert_number(ret, fn->as.func_decl.ret_type);
            }
            return ret;
        }

        default:
            break;
    }
    return dummy;
}

/* =========================================================================
 * exec_stmt — executes a statement node.
 *
 * Control flow is signalled through InterpState flags:
 *   halted    — fatal error; unwind everything immediately.
 *   returning — ferot was hit; unwind until the function boundary clears it.
 *   breaking  — thamo was hit; unwind until the enclosing loop clears it.
 * ========================================================================= */

static void exec_stmt(InterpState *state, Env *env, Node *stmt) {
    if (state->halted || !stmt) return;

    /* returning and breaking are checked at the top of loops and between
     * statements, not here, so that the flag propagates out correctly. */

    switch (stmt->type) {

        case N_BLOCK: {
            Env *local_env = env_new(env);
            for (int i = 0; i < stmt->as.block.count; i++) {
                exec_stmt(state, local_env, stmt->as.block.items[i]);
                if (state->halted || state->returning || state->breaking) break;
            }
            env_free(local_env);
            break;
        }

        case N_VAR_DECL: {
            /* Shared variables already exist (see interp_run); without a
             * starting value there is nothing left to do on this line. */
            if (stmt->as.var_decl.is_shared && !stmt->as.var_decl.init &&
                env_get_box(env, stmt->as.var_decl.name)) break;

            /* T-123: pointer declaration */
            if (stmt->as.var_decl.is_pointer) {
                Value val = {TYPE_NONE, 1, {0}, 0};
                if (stmt->as.var_decl.init) {
                    val = eval_expr(state, env, stmt->as.var_decl.init);
                    if (state->halted) { free_value(val); return; }
                } else {
                    val = make_null_ptr(stmt->as.var_decl.t);
                }
                env_define(env, stmt->as.var_decl.name, val);
                free_value(val);
                break;
            }

            /* T-113: array declaration */
            if (stmt->as.var_decl.array_size > 0) {
                int size = stmt->as.var_decl.array_size;
                Box *arr = box_new();
                arr->len   = size;
                arr->elems = (Box **)malloc(sizeof(Box *) * size);

                /* Allocate element boxes and default-initialise */
                DataType elem_type = stmt->as.var_decl.t;
                for (int i = 0; i < size; i++) {
                    Box *elem = box_new();
                    if (elem_type == TYPE_INT)        elem->val = make_int(0);
                    else if (elem_type == TYPE_FLOAT)  elem->val = make_float(0.0);
                    else if (elem_type == TYPE_STR)    elem->val = make_str("");
                    else if (elem_type == TYPE_CHAR)   elem->val = make_char(0); /* T-165 */
                    arr->elems[i] = elem;
                }

                /* Initialiser list: overwrite the first N elements */
                if (stmt->as.var_decl.init &&
                    stmt->as.var_decl.init->type == N_ARR_INIT) {
                    Node *init = stmt->as.var_decl.init;
                    for (int i = 0; i < init->as.arr_init.count && i < size; i++) {
                        Value v = eval_expr(state, env, init->as.arr_init.items[i]);
                        if (state->halted) { free_value(v); env_define_box(env, stmt->as.var_decl.name, arr); return; }

                        /* Type coercion: match element type.
                         * T-165: TYPE_CHAR elements store as.i; char literals and
                         * int values are both valid initialisers per T-163. */
                        if (elem_type == TYPE_INT && v.type == TYPE_FLOAT && !v.is_pointer) {
                            int iv = (int)v.as.f;
                            free_value(v);
                            v = make_int(iv);
                        } else if (elem_type == TYPE_INT && v.type == TYPE_CHAR && !v.is_pointer) {
                            int iv = v.as.i;
                            free_value(v);
                            v = make_int(iv);
                        } else if (elem_type == TYPE_FLOAT && v.type == TYPE_INT && !v.is_pointer) {
                            double fv = (double)v.as.i;
                            free_value(v);
                            v = make_float(fv);
                        } else if (elem_type == TYPE_CHAR &&
                                   (v.type == TYPE_INT || v.type == TYPE_CHAR) && !v.is_pointer) {
                            /* Normalise to TYPE_CHAR so the box is consistently typed */
                            int cv = v.as.i;
                            free_value(v);
                            v = make_char(cv);
                        }

                        if (v.type == TYPE_FLOAT && !v.is_pointer) v = make_float(v.as.f);
                        free_value(arr->elems[i]->val);
                        arr->elems[i]->val = v; /* transfer ownership */
                    }
                }

                env_define_box(env, stmt->as.var_decl.name, arr);
                break;
            }

            /* Scalar declaration */
            Value val = {TYPE_NONE, 0, {0}, 0};
            if (stmt->as.var_decl.init) {
                val = eval_expr(state, env, stmt->as.var_decl.init);
                if (state->halted) { free_value(val); return; }

                if (stmt->as.var_decl.t == TYPE_INT && val.type == TYPE_FLOAT && !val.is_pointer) {
                    int i_val = (int)val.as.f;
                    free_value(val);
                    val = make_int(i_val);
                } else if (stmt->as.var_decl.t == TYPE_INT && val.type == TYPE_CHAR && !val.is_pointer) {
                    int i_val = val.as.i;
                    free_value(val);
                    val = make_int(i_val);
                } else if (stmt->as.var_decl.t == TYPE_FLOAT && val.type == TYPE_INT && !val.is_pointer) {
                    double f_val = (double)val.as.i;
                    free_value(val);
                    val = make_float(f_val);
                } else if (stmt->as.var_decl.t == TYPE_CHAR &&
                           (val.type == TYPE_INT || val.type == TYPE_CHAR) && !val.is_pointer) {
                    /* T-165: normalise to TYPE_CHAR (handles okkhor c = 65;) */
                    int cv = val.as.i;
                    free_value(val);
                    val = make_char(cv);
                }
            } else {
                /* Default-initialise to zero / empty string / null char */
                if      (stmt->as.var_decl.t == TYPE_INT)   val = make_int(0);
                else if (stmt->as.var_decl.t == TYPE_FLOAT) val = make_float(0.0);
                else if (stmt->as.var_decl.t == TYPE_STR)   val = make_str("");
                else if (stmt->as.var_decl.t == TYPE_CHAR)  val = make_char(0); /* T-165 */
            }
            clip_text(&val);
            env_define(env, stmt->as.var_decl.name, val);
            free_value(val); /* env_define clones; we own our copy */
            break;
        }

        case N_EXPR_STMT: {
            Value val = eval_expr(state, env, stmt->as.expr_stmt.expr);
            free_value(val);
            break;
        }

        case N_PRINT: {
            for (int i = 0; i < stmt->as.print_stmt.argc; i++) {
                Node *arg = stmt->as.print_stmt.args[i];
                if (arg->type == N_PRECISION) {
                    Value val = eval_expr(state, env, arg->as.precision.value);
                    if (state->halted) { free_value(val); return; }
                    char fmt[32];
                    char buf[128];
                    snprintf(fmt, sizeof(fmt), "%%.%df", arg->as.precision.digits);
                    double d = (val.type == TYPE_FLOAT) ? val.as.f : (double)val.as.i;
                    snprintf(buf, sizeof(buf), fmt, d);
                    sb_append(state->out, buf);
                    free_value(val);
                } else {
                    Value val = eval_expr(state, env, arg);
                    if (state->halted) { free_value(val); return; }
                    if      (val.type == TYPE_INT)   sb_appendf(state->out, "%d",   val.as.i);
                    else if (val.type == TYPE_FLOAT) sb_appendf(state->out, "%.2f", val.as.f);
                    else if (val.type == TYPE_STR)   sb_append (state->out, val.as.s);
                    /* T-165: okkhor — print exactly one byte, byte-identical to printf("%c") */
                    else if (val.type == TYPE_CHAR)  sb_appendf(state->out, "%c",   (char)val.as.i);
                    free_value(val);
                }
            }
            break;
        }

        case N_INPUT: {
            /* nao(x) — read from the supplied input string.
             * T-165: TYPE_CHAR uses read_char_input() — skip whitespace, one char only.
             * All other types use read_next_input_token() — whole whitespace-delimited token. */
            Node *target = stmt->as.input_stmt.target;

            /* T-123: nao(p.erman()) — input into dereferenced pointer */
            if (target->type == N_DEREF) {
                Box *elem = resolve_lvalue_box(state, env, target);
                if (!elem) return;

                Value new_val = {TYPE_NONE, 0, {0}, 0};
                if (elem->val.type == TYPE_CHAR) {
                    /* T-165: char deref — single-char read, mirrors scanf(" %c", p) */
                    char ch;
                    if (!read_char_input(state, &ch)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; return;
                    }
                    new_val = make_char((unsigned char)ch);
                } else {
                    char token_buf[INPUT_TOKEN_MAX];
                    if (!read_next_input_token(state, token_buf)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; return;
                    }
                    if (elem->val.type == TYPE_INT) {
                        new_val = make_int(atoi(token_buf));
                    } else if (elem->val.type == TYPE_FLOAT) {
                        new_val = make_float(atof(token_buf));
                    } else {
                        new_val = make_str(token_buf);
                    }
                }
                free_value(elem->val);
                elem->val = new_val;
                break;
            }

            /* T-113: nao(talika[i]) — input into array element */
            if (target->type == N_INDEX) {
                Box *elem = resolve_index_box(state, env, target);
                if (!elem) return;

                Value new_val = {TYPE_NONE, 0, {0}, 0};
                if (elem->val.type == TYPE_CHAR) {
                    /* T-165: char array element — single-char read */
                    char ch;
                    if (!read_char_input(state, &ch)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; return;
                    }
                    new_val = make_char((unsigned char)ch);
                } else {
                    char token_buf[INPUT_TOKEN_MAX];
                    if (!read_next_input_token(state, token_buf)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; return;
                    }
                    if (elem->val.type == TYPE_INT) {
                        new_val = make_int(atoi(token_buf));
                    } else if (elem->val.type == TYPE_FLOAT) {
                        new_val = make_float(atof(token_buf));
                    } else {
                        new_val = make_str(token_buf);
                    }
                }
                free_value(elem->val);
                elem->val = new_val; /* transfer ownership */
                break;
            }

            /* Scalar nao(x) */
            Value current;
            Value new_val = {TYPE_NONE, 0, {0}, 0};
            const char *name = target->as.variable.name;
            if (env_get(env, name, &current)) {
                if (current.type == TYPE_CHAR) {
                    /* T-165: scalar char — single-char read, mirrors scanf(" %c", &c) */
                    char ch;
                    if (!read_char_input(state, &ch)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; free_value(current); return;
                    }
                    new_val = make_char((unsigned char)ch);
                } else if (current.type == TYPE_INT) {
                    char token_buf[INPUT_TOKEN_MAX];
                    if (!read_next_input_token(state, token_buf)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; free_value(current); return;
                    }
                    new_val = make_int(atoi(token_buf));
                } else if (current.type == TYPE_FLOAT) {
                    char token_buf[INPUT_TOKEN_MAX];
                    if (!read_next_input_token(state, token_buf)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; free_value(current); return;
                    }
                    new_val = make_float(atof(token_buf));
                } else {
                    /* TYPE_STR: store the token truncated to LEKHA_MAX_CHARS (T-172) */
                    char token_buf[LEKHA_SIZE];
                    if (!read_next_input_token_n(state, token_buf, LEKHA_MAX_CHARS)) {
                        err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                                MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                        state->halted = 1; free_value(current); return;
                    }
                    new_val = make_str(token_buf);
                }
                free_value(current); /* env_get clones strings */
            } else {
                /* Variable not found — store as int (safe fallback) */
                char token_buf[INPUT_TOKEN_MAX];
                if (!read_next_input_token(state, token_buf)) {
                    err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                            MSG_ERR_INPUT_EXHAUSTED, stmt->line);
                    state->halted = 1; return;
                }
                new_val = make_int(atoi(token_buf));
            }
            env_set(env, name, new_val);
            free_value(new_val);
            break;
        }

        case N_ASSIGN: {
            Value val = eval_expr(state, env, stmt->as.assign.value);
            if (state->halted) { free_value(val); return; }

            Node *target = stmt->as.assign.target;

            /* T-123: pointer dereference assignment — p.erman() = expr / p.erman() += expr */
            if (target->type == N_DEREF) {
                Box *elem = resolve_lvalue_box(state, env, target);
                if (!elem) { free_value(val); return; }

                if (stmt->as.assign.op == T_ASSIGN) {
                    /* Type coercion */
                    if (elem->val.type == TYPE_INT && val.type == TYPE_FLOAT && !val.is_pointer) {
                        int iv = (int)val.as.f;
                        free_value(val);
                        val = make_int(iv);
                    } else if (elem->val.type == TYPE_INT && val.type == TYPE_CHAR && !val.is_pointer) {
                        int iv = val.as.i;
                        free_value(val);
                        val = make_int(iv);
                    } else if (elem->val.type == TYPE_FLOAT && val.type == TYPE_INT && !val.is_pointer) {
                        double fv = (double)val.as.i;
                        free_value(val);
                        val = make_float(fv);
                    } else if (elem->val.type == TYPE_CHAR &&
                               (val.type == TYPE_INT || val.type == TYPE_CHAR) && !val.is_pointer) {
                        /* T-165: normalise assigned value to TYPE_CHAR */
                        int cv = val.as.i;
                        free_value(val);
                        val = make_char(cv);
                    }
                    if (val.type == TYPE_FLOAT && !val.is_pointer) val = make_float(val.as.f);
                    free_value(elem->val);
                    elem->val = val; /* transfer ownership */
                } else {
                    /* Compound assignment on dereference */
                    Value current = elem->val;
                    /* T-165: TYPE_CHAR uses integer arithmetic */
                    if (elem->val.type == TYPE_INT || elem->val.type == TYPE_CHAR) {
                        double l = (double)current.as.i;
                        double r = (val.type == TYPE_INT || val.type == TYPE_CHAR)
                                   ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l /= r; break;
                            case T_MOD_EQ:
                                if ((int)r == 0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l = (double)((int)l % (int)r); break;
                            default: break;
                        }
                        l = round_compound(l, val, stmt);
                        free_value(val);
                        elem->val = (elem->val.type == TYPE_CHAR)
                                    ? make_char((int)l) : make_int((int)l);
                    } else if (elem->val.type == TYPE_FLOAT) {
                        double l = (current.type == TYPE_INT) ? (double)current.as.i : current.as.f;
                        double r = (val.type == TYPE_INT) ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l /= r; break;
                            default: break;
                        }
                        free_value(val);
                        free_value(elem->val);
                        elem->val = make_float(l);
                    } else {
                        free_value(val);
                    }
                }
                break;
            }

            /* T-113: array element assignment — talika[i] = expr / talika[i] += expr */
            if (target->type == N_INDEX) {
                Box *elem = resolve_index_box(state, env, target);
                if (!elem) { free_value(val); return; }

                if (stmt->as.assign.op == T_ASSIGN) {
                    /* Type coercion: match element type.
                     * T-165: TYPE_CHAR handled alongside TYPE_INT. */
                    if (stmt->inferred == TYPE_INT && val.type == TYPE_FLOAT && !val.is_pointer) {
                        int iv = (int)val.as.f;
                        free_value(val);
                        val = make_int(iv);
                    } else if (stmt->inferred == TYPE_INT && val.type == TYPE_CHAR && !val.is_pointer) {
                        int iv = val.as.i;
                        free_value(val);
                        val = make_int(iv);
                    } else if (stmt->inferred == TYPE_FLOAT && val.type == TYPE_INT && !val.is_pointer) {
                        double fv = (double)val.as.i;
                        free_value(val);
                        val = make_float(fv);
                    } else if (stmt->inferred == TYPE_CHAR &&
                               (val.type == TYPE_INT || val.type == TYPE_CHAR) && !val.is_pointer) {
                        int cv = val.as.i;
                        free_value(val);
                        val = make_char(cv);
                    }
                    if (val.type == TYPE_FLOAT && !val.is_pointer) val = make_float(val.as.f);
                    free_value(elem->val);
                    elem->val = val; /* transfer ownership */
                } else {
                    /* Compound assignment on array element */
                    Value current = elem->val;
                    /* T-165: TYPE_CHAR uses integer arithmetic */
                    if (stmt->inferred == TYPE_INT || stmt->inferred == TYPE_CHAR) {
                        double l = (double)current.as.i;
                        double r = (val.type == TYPE_INT || val.type == TYPE_CHAR)
                                   ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l /= r; break;
                            case T_MOD_EQ:
                                if ((int)r == 0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l = (double)((int)l % (int)r); break;
                            default: break;
                        }
                        l = round_compound(l, val, stmt);
                        free_value(val);
                        /* T-165: preserve TYPE_CHAR for okkhor array elements */
                        elem->val = (stmt->inferred == TYPE_CHAR)
                                    ? make_char((int)l) : make_int((int)l);
                    } else if (stmt->inferred == TYPE_FLOAT) {
                        double l = (current.type == TYPE_INT) ? (double)current.as.i : current.as.f;
                        double r = (val.type == TYPE_INT) ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); return;
                                }
                                l /= r; break;
                            default: break;
                        }
                        free_value(val);
                        free_value(elem->val);
                        elem->val = make_float(l);
                    } else {
                        free_value(val);
                    }
                }
                break;
            }

            /* Scalar / pointer variable assignment */
            const char *name = target->as.variable.name;

            if (stmt->as.assign.op == T_ASSIGN) {
                if (stmt->inferred == TYPE_INT && val.type == TYPE_FLOAT && !val.is_pointer) {
                    int i_val = (int)val.as.f;
                    free_value(val);
                    val = make_int(i_val);
                } else if (stmt->inferred == TYPE_INT && val.type == TYPE_CHAR && !val.is_pointer) {
                    int i_val = val.as.i;
                    free_value(val);
                    val = make_int(i_val);
                } else if (stmt->inferred == TYPE_FLOAT && val.type == TYPE_INT && !val.is_pointer) {
                    double f_val = (double)val.as.i;
                    free_value(val);
                    val = make_float(f_val);
                } else if (stmt->inferred == TYPE_CHAR &&
                           (val.type == TYPE_INT || val.type == TYPE_CHAR) && !val.is_pointer) {
                    /* T-165: normalise to TYPE_CHAR (handles okkhor c = 65;) */
                    int cv = val.as.i;
                    free_value(val);
                    val = make_char(cv);
                }
            } else {
                Value current;
                if (env_get(env, name, &current)) {
                    if (stmt->inferred == TYPE_INT || stmt->inferred == TYPE_CHAR) {
                        /* T-165: TYPE_CHAR compound ops use integer arithmetic;
                         * result type preserves the lvalue's type. */
                        double l = (double)current.as.i;
                        double r = (val.type == TYPE_INT || val.type == TYPE_CHAR)
                                   ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); free_value(current); return;
                                }
                                l /= r; break;
                            case T_MOD_EQ:
                                if ((int)r == 0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); free_value(current); return;
                                }
                                l = (double)((int)l % (int)r); break;
                            default: break;
                        }
                        l = round_compound(l, val, stmt);
                        free_value(val);
                        val = (stmt->inferred == TYPE_CHAR)
                              ? make_char((int)l) : make_int((int)l);
                    } else if (stmt->inferred == TYPE_FLOAT) {
                        double l = (current.type == TYPE_INT || current.type == TYPE_CHAR)
                                   ? (double)current.as.i : current.as.f;
                        double r = (val.type == TYPE_INT || val.type == TYPE_CHAR)
                                   ? (double)val.as.i : val.as.f;
                        switch (stmt->as.assign.op) {
                            case T_PLUS_EQ:  l += r; break;
                            case T_MINUS_EQ: l -= r; break;
                            case T_STAR_EQ:  l *= r; break;
                            case T_SLASH_EQ:
                                if (r == 0.0) {
                                    err_addf(state->errors, E_RUNTIME, stmt->line, 0, MSG_ERR_DIV_ZERO, stmt->line);
                                    state->halted = 1; free_value(val); free_value(current); return;
                                }
                                l /= r; break;
                            default: break;
                        }
                        free_value(val);
                        val = make_float(l);
                    }
                    free_value(current);
                }
            }
            
            clip_text(&val);
            env_set(env, name, val);
            free_value(val);
            break;
        }

        case N_INCDEC: {
            Node *target = stmt->as.incdec.target;

            /* T-123: pointer dereference inc/dec — p.erman()++ */
            if (target->type == N_DEREF) {
                Box *elem = resolve_lvalue_box(state, env, target);
                if (!elem) return;

                /* T-165: TYPE_CHAR also uses as.i — 'a'++ gives 'b' */
                if (elem->val.type == TYPE_INT || elem->val.type == TYPE_CHAR) {
                    elem->val.as.i += (stmt->as.incdec.is_inc ? 1 : -1);
                } else if (elem->val.type == TYPE_FLOAT) {
                    double v = elem->val.as.f;
                    v += (stmt->as.incdec.is_inc ? 1.0 : -1.0);
                    free_value(elem->val);
                    elem->val = make_float(v);
                }
                break;
            }

            /* T-113: array element inc/dec — talika[i]++ */
            if (target->type == N_INDEX) {
                Box *elem = resolve_index_box(state, env, target);
                if (!elem) return;

                /* T-165: TYPE_CHAR also uses as.i */
                if (stmt->inferred == TYPE_INT || stmt->inferred == TYPE_CHAR) {
                    elem->val.as.i += (stmt->as.incdec.is_inc ? 1 : -1);
                } else if (stmt->inferred == TYPE_FLOAT) {
                    double v = (elem->val.type == TYPE_INT) ? (double)elem->val.as.i : elem->val.as.f;
                    v += (stmt->as.incdec.is_inc ? 1.0 : -1.0);
                    free_value(elem->val);
                    elem->val = make_float(v);
                }
                break;
            }

            /* Scalar inc/dec */
            Value current;
            const char *name = target->as.variable.name;
            if (env_get(env, name, &current)) {
                Value new_val = {TYPE_NONE, 0, {0}, 0};
                /* T-165: TYPE_CHAR also uses as.i; preserve the TYPE_CHAR type */
                if (stmt->inferred == TYPE_INT) {
                    new_val = make_int(current.as.i + (stmt->as.incdec.is_inc ? 1 : -1));
                } else if (stmt->inferred == TYPE_CHAR) {
                    new_val = make_char(current.as.i + (stmt->as.incdec.is_inc ? 1 : -1));
                } else if (stmt->inferred == TYPE_FLOAT) {
                    double val = (current.type == TYPE_INT) ? (double)current.as.i : current.as.f;
                    new_val = make_float(val + (stmt->as.incdec.is_inc ? 1.0 : -1.0));
                }
                if (new_val.type != TYPE_NONE) {
                    env_set(env, name, new_val);
                    free_value(new_val);
                }
                free_value(current);
            }
            break;
        }

        case N_IF: {
            Value cond = eval_expr(state, env, stmt->as.if_stmt.cond);
            if (state->halted) { free_value(cond); return; }
            int is_true = (cond.type == TYPE_INT && cond.as.i != 0);
            free_value(cond);

            if (is_true) {
                exec_stmt(state, env, stmt->as.if_stmt.then_b);
            } else if (stmt->as.if_stmt.else_b) {
                exec_stmt(state, env, stmt->as.if_stmt.else_b);
            }
            break;
        }

        case N_WHILE: {
            while (1) {
                /* Loop-iteration guard (TRD section 8) */
                if (state->loop_count >= 1000000) {
                    err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                            MSG_ERR_LOOP_LIMIT, stmt->line);
                    state->halted = 1;
                    return;
                }
                Value cond = eval_expr(state, env, stmt->as.while_stmt.cond);
                if (state->halted) { free_value(cond); return; }
                int is_true = (cond.type == TYPE_INT && cond.as.i != 0);
                free_value(cond);
                if (!is_true) break;

                state->loop_count++;
                exec_stmt(state, env, stmt->as.while_stmt.body);
                if (state->halted || state->returning) return;
                if (state->breaking) {
                    state->breaking = 0; /* thamo exits only the innermost loop */
                    break;
                }
            }
            break;
        }

        case N_FOR: {
            if (stmt->as.for_stmt.init) {
                exec_stmt(state, env, stmt->as.for_stmt.init);
                if (state->halted) return;
            }
            while (1) {
                if (state->loop_count >= 1000000) {
                    err_addf(state->errors, E_RUNTIME, stmt->line, 0,
                            MSG_ERR_LOOP_LIMIT, stmt->line);
                    state->halted = 1;
                    return;
                }
                if (stmt->as.for_stmt.cond) {
                    Value cond = eval_expr(state, env, stmt->as.for_stmt.cond);
                    if (state->halted) { free_value(cond); return; }
                    int is_true = (cond.type == TYPE_INT && cond.as.i != 0);
                    free_value(cond);
                    if (!is_true) break;
                }

                state->loop_count++;
                exec_stmt(state, env, stmt->as.for_stmt.body);
                if (state->halted || state->returning) return;
                if (state->breaking) {
                    state->breaking = 0; /* thamo exits only the innermost loop */
                    break;
                }

                if (stmt->as.for_stmt.step) {
                    exec_stmt(state, env, stmt->as.for_stmt.step);
                    if (state->halted) return;
                }
            }
            break;
        }

        case N_RETURN: {
            /* ferot — evaluate the optional expression and signal the caller */
            Value ret = {TYPE_NONE, 0, {0}, 0};
            if (stmt->as.return_stmt.expr) {
                ret = eval_expr(state, env, stmt->as.return_stmt.expr);
                if (state->halted) { free_value(ret); return; }
            }
            state->return_val = ret;  /* transfer ownership to state */
            state->returning  = 1;
            break;
        }

        case N_BREAK: {
            /* thamo — signal the enclosing while/for to exit */
            state->breaking = 1;
            break;
        }

        case N_FUNC_DECL: {
            /* Function declarations are registered in the first pass;
             * nothing to execute here at runtime. */
            break;
        }

        default:
            break;
    }
}

/* =========================================================================
 * interp_run — entry point called by the CLI (--run) and the API (T-071).
 *
 * stdin_data: whitespace-separated token stream for nao() calls.
 *             Pass NULL or "" when the program reads no input.
 * ========================================================================= */

void interp_run(Node *program, StrBuf *out, ErrorList *errors,
                const char *stdin_data) {
    if (!program || program->type != N_PROGRAM) return;

    /* First pass: register all function declarations so that calls to
     * functions declared later in the file work correctly (forward calls). */
    func_table_reset();
    for (int i = 0; i < program->as.program.count; i++) {
        Node *n = program->as.program.items[i];
        if (n && n->type == N_FUNC_DECL) {
            func_table_register(n);
        }
    }

    InterpState state;
    state.out        = out;
    state.errors     = errors;
    state.halted     = 0;
    state.loop_count = 0;
    state.call_depth = 0;
    state.stdin_data = (stdin_data != NULL) ? stdin_data : "";
    state.stdin_pos  = 0;
    state.returning  = 0;
    state.return_val = (Value){TYPE_NONE, 0, {0}, 0};
    state.breaking   = 0;

    Env *global_env = env_new(NULL);

    /* A variable that functions use exists, zeroed, before the first statement
     * runs. This matches the generated C, which keeps it at file scope. */
    for (int i = 0; i < program->as.program.count; i++) {
        Node *n = program->as.program.items[i];
        if (n && n->type == N_VAR_DECL && n->as.var_decl.is_shared) {
            Node zeroed = *n;
            zeroed.as.var_decl.init = NULL;
            exec_stmt(&state, global_env, &zeroed);
        }
    }

    /* Second pass: execute top-level declarations and statements */
    for (int i = 0; i < program->as.program.count; i++) {
        exec_stmt(&state, global_env, program->as.program.items[i]);
        if (state.halted) break;
        /* A stray 'ferot' at top level is rejected by semantic analysis;
         * clear it defensively to avoid hanging the interpreter. */
        if (state.returning) {
            free_value(state.return_val);
            state.return_val = (Value){TYPE_NONE, 0, {0}, 0};
            state.returning  = 0;
        }
    }

    env_free(global_env);

    /* Free all boxes allocated during this run.
     * Must happen after env_free (which only frees names, not boxes). */
    box_arena_free_all();
}
