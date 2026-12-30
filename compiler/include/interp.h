#ifndef BNLANG_INTERP_H
#define BNLANG_INTERP_H

#include "ast.h"
#include "error.h"
#include "strbuf.h"

typedef struct Box Box;

typedef struct {
    DataType type;
    int      is_pointer;
    union {
        int    i;
        double f;
        char  *s;
        struct {
            DataType base;
            Box     *target;
        } ptr;
    } as;
    int      is_double; /* TYPE_FLOAT only: C computes this value as double, not float */
} Value;

/* -------------------------------------------------------------------------
 * Box — the interpreter's runtime storage unit (T-113, T-123).
 *
 * Every variable (scalar or array) is a Box allocated once and never moved.
 * The environment stores { name, Box* }.
 *
 * Scalar box:  val holds the value; elems is NULL, len is 0.
 * Array box:   elems[0..len-1] each point to a child Box (also in the arena).
 *              val is unused.
 *
 * All boxes are linked into a singly-linked arena (box_arena_head) and freed
 * in one loop at the end of the run.  Scope exit sets alive = 0 on local boxes
 * and does NOT free them (T-123).
 * ------------------------------------------------------------------------- */
struct Box {
    Value   val;
    Box   **elems;      /* non-NULL for arrays; each elem is its own Box */
    int     len;        /* array length; 0 for scalars                   */
    int     alive;      /* 1 while in scope, 0 when scope ends (T-123)   */
    Box    *next;       /* arena linked list                             */
};

typedef struct Env Env;

typedef struct {
    StrBuf    *out;
    ErrorList *errors;
    int        halted;       /* fatal error or runtime guard tripped        */
    int        loop_count;   /* total iterations across all loops           */
    int        call_depth;   /* current function call nesting depth         */

    /* T-062: nao() input stream ------------------------------------------ */
    const char *stdin_data;  /* whitespace-separated token stream, may be NULL */
    int         stdin_pos;   /* byte offset into stdin_data for next read   */

    /* T-062: ferot (return) signal --------------------------------------- */
    int   returning;         /* 1 while unwinding back to the call site     */
    Value return_val;        /* value carried by the most recent ferot      */

    /* T-062: thamo (break) signal ---------------------------------------- */
    int   breaking;          /* 1 while unwinding back to the enclosing loop */
} InterpState;

Env  *env_new(Env *parent);
void  env_define(Env *e, const char *name, Value v);
int   env_get(Env *e, const char *name, Value *out);
int   env_set(Env *e, const char *name, Value v);
Box  *env_get_box(Env *e, const char *name);
void  env_define_box(Env *e, const char *name, Box *box);
void  env_define_box_alias(Env *e, const char *name, Box *box);
void  env_free(Env *e);

Box  *box_new(void);
void  box_arena_free_all(void);

/* stdin_data: whitespace-separated input consumed by nao(); pass NULL for none */
void interp_run(Node *program, StrBuf *out, ErrorList *errors,
                const char *stdin_data);

void interp_reset(void);

#endif /* BNLANG_INTERP_H */
