#ifndef BNLANG_MESSAGES_H
#define BNLANG_MESSAGES_H

extern const char *MSG_ERR_UNDECLARED;
extern const char *MSG_SUGGEST_KEYWORD;
extern const char *MSG_ERR_REDECLARED;
extern const char *MSG_ERR_ASSIGN_STR_TO_NUM;
extern const char *MSG_ERR_ASSIGN_NUM_TO_STR;
extern const char *MSG_ERR_TYPE_MIX_STR;
extern const char *MSG_ERR_COMPARE_STR;
extern const char *MSG_WARN_COND_JODI;
extern const char *MSG_WARN_COND_JOTOKKHON;
extern const char *MSG_WARN_COND_CHALAO;

extern const char *MSG_ERR_ARG_COUNT;
extern const char *MSG_ERR_ARG_TYPE;
extern const char *MSG_ERR_UNDEF_FUNC;
extern const char *MSG_ERR_MISSING_RETURN;
extern const char *MSG_ERR_TOP_LEVEL_RETURN;
extern const char *MSG_ERR_EMPTY_RETURN;
extern const char *MSG_ERR_BREAK_OUTSIDE_LOOP;

extern const char *MSG_ERR_DIV_ZERO;
extern const char *MSG_ERR_LOOP_LIMIT;
extern const char *MSG_ERR_CALL_DEPTH;

/* T-062: runtime nao() input exhausted */
extern const char *MSG_ERR_INPUT_EXHAUSTED;

extern const char *MSG_ERR_KEYWORD_AS_NAME;
extern const char *MSG_ERR_NOT_LVALUE;
extern const char *MSG_ERR_ASSIGN_IN_COND;
extern const char *MSG_ERR_PREFIX_INCDEC;
extern const char *MSG_ERR_INC_TARGET;
extern const char *MSG_ERR_COMPOUND_TYPE;
extern const char *MSG_ERR_MOD_TYPE;

extern const char *MSG_ERR_ARRAY_SIZE;
extern const char *MSG_ERR_ARRAY_STR;
extern const char *MSG_ERR_INDEX_NOT_ARRAY;
extern const char *MSG_ERR_INDEX_TYPE;
extern const char *MSG_ERR_INIT_COUNT;
extern const char *MSG_ERR_INIT_TYPE;
extern const char *MSG_ERR_ARRAY_ASSIGN;
extern const char *MSG_ERR_ARRAY_NAKED;
extern const char *MSG_ERR_ARRAY_PARAM_SIZE;
extern const char *MSG_ERR_ARG_KIND;
extern const char *MSG_ERR_LENGTH_PARAM;
extern const char *MSG_ERR_LENGTH_NOT_ARRAY;

extern const char *MSG_ERR_ADDR_NOT_LVALUE;
extern const char *MSG_ERR_DEREF_NOT_PTR;
extern const char *MSG_ERR_PTR_TYPE_MISMATCH;
extern const char *MSG_ERR_PTR_ASSIGN_NUM;
extern const char *MSG_ERR_PTR_ARITH;
extern const char *MSG_ERR_PTR_COMPARE;
extern const char *MSG_ERR_PTR_STR;
extern const char *MSG_ERR_DOT_TARGET;
extern const char *MSG_ERR_NULL_TO_NONPTR;

/* T-113: runtime array bounds check (interpreter only) */
extern const char *MSG_RT_INDEX_OUT;
extern const char *MSG_RT_NULL_DEREF;
extern const char *MSG_RT_DEAD_DEREF;

/* T-160: character literals */
extern const char *MSG_ERR_CHAR_EMPTY;
extern const char *MSG_ERR_CHAR_TOO_LONG;
extern const char *MSG_SUGGEST_CHAR_TOO_LONG;
extern const char *MSG_ERR_CHAR_UNTERM;
extern const char *MSG_ERR_BAD_ESCAPE;
extern const char *MSG_SUGGEST_BAD_ESCAPE;

/* T-163: okkhor semantic errors */
extern const char *MSG_ERR_ASSIGN_STR_TO_CHAR;
extern const char *MSG_SUGGEST_ASSIGN_STR_TO_CHAR;
extern const char *MSG_ERR_ASSIGN_CHAR_TO_STR;
extern const char *MSG_ERR_CHAR_FLOAT_MIX;

/* T-167: ghor precision errors */
extern const char *MSG_ERR_GHOR_ARG;

/* T-168: ghor semantic errors */
extern const char *MSG_ERR_GHOR_TYPE;
extern const char *MSG_ERR_GHOR_RANGE;
extern const char *MSG_ERR_GHOR_PLACE;
extern const char *MSG_ERR_GHOR_CHAIN;

/* Explicit type cast errors */
extern const char *MSG_ERR_CAST_STR;
extern const char *MSG_SUGGEST_CAST_STR;
extern const char *MSG_ERR_CAST_PTR;

#endif /* BNLANG_MESSAGES_H */

