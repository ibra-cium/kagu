# AGENTS.md

Instructions for any AI coding agent working in this repository (Claude Code, Cursor, Codex, etc.).

Read this file fully before writing code. Read `docs/grammar.ebnf` and `docs/keywords.md` before touching the lexer or parser. This repository is on **v2**; if something here contradicts an older comment in the code, this file wins and the comment should be fixed.

---

## What this project is

BNLang is a source-to-source compiler. It reads a small programming language whose keywords are Bangalish (Bangla written in English letters) and emits standard C source code.

It ships in two forms, both built from the same C core:

- **`kagu`** — the native command-line toolchain. `kagu run hello.bnl` generates C, calls the system C compiler, and runs the resulting program with the real terminal attached.
- **The web IDE** — `web/`, running the compiler through Emscripten. Uses the built-in tree-walking interpreter for execution, because a browser has no gcc.

`kagu` does not ship a C compiler. The user must already have `gcc` or `clang`.

This is a **university Compiler Design course project**. That has consequences for how you write code:

- The author must be able to explain every line in an oral exam. Write plain, readable C. No clever tricks.
- Standard textbook techniques beat optimal ones. A hand-written recursive-descent parser is correct here even though a parser generator would be less work.
- Comments explain *why*, and name the technique: `/* panic-mode recovery: skip to a statement boundary */`.

---

## Hard rules

These are not style preferences. Breaking any of them breaks the build or the product.

1. **No `printf` in `compiler/src/` or `compiler/api/`.** All output goes into a `StrBuf`, all errors into an `ErrorList`. Under Emscripten, stdout is invisible. Only `compiler/cli/` may print.

2. **No file I/O in `compiler/src/` or `compiler/api/`.** The compiler takes a string and returns a string. Files, temp directories and processes exist only in `compiler/cli/`.

3. **Reset all global and static state at the top of `bnlang_compile()`.** This function runs many times per session in the web IDE. If you add a global, add its reset to `reset_all()` in the same commit. The interpreter's box arena counts as global state.

4. **Every `malloc` has a matching `free` path.** AST nodes go through the arena (`node_new`) and are freed in one loop. Interpreter values go through the box arena (`box_new`) and are freed in one loop at the end of a run. Anything outside those two arenas you free yourself.

5. **Never use `eval`, `new Function`, or WebAssembly in the JS layer.** The Emscripten build stays `-s WASM=0 -s DYNAMIC_EXECUTION=0 -s ENVIRONMENT=web`. The original reason (React Native's Hermes engine) is gone, but plain JS still gives us a single file that runs from `file://` with no server. Do not change these flags without a written reason in the commit message.

6. **Portable C11 only, and zero warnings.** No POSIX-only calls: `strdup` is banned, use `dup_string` from `strbuf.h`. `build_native.sh` fails the build on any warning, and you do not silence one by hand. The reason is concrete: an undeclared `strdup` truncated a pointer to 32 bits and made every program segfault on Linux while building cleanly on MinGW.

7. **Errors go to stderr.** Only the requested artefact — generated C, token dump, AST dump, JSON — goes to stdout, so `kagu c file.bnl > out.c` produces a compilable file. Nothing writes progress or debug lines to stdout, ever.

8. **A new keyword goes in both tables in `keywords.c`.** `ALIASES[]` drives `keyword_lookup`; `CANONICAL[]` drives `keyword_suggest` and `keyword_to_c`. Adding to only the first is a silent half-fix.

9. **Never commit a regenerated golden file you have not read.** `--update` writes whatever the compiler currently does, including error listings. Three golden files in this repository recorded `--- errors ---` as expected output for months.

10. **No new dependencies without asking.** The compiler is plain C11 and the standard library. No lex, no yacc, no external parser library. The web IDE is plain HTML, CSS and JS — no framework, no build step, no npm install to view the page.

11. **`compiler/src/` must not include any Emscripten header.** Only `compiler/api/bnlang_api.c` may, and it must be guarded:
   ```c
   #ifdef __EMSCRIPTEN__
     #include <emscripten/emscripten.h>
   #else
     #define EMSCRIPTEN_KEEPALIVE
   #endif
   ```

12. **Keep `compiler/src/json_out.c` and `web/js/types.js` in sync.** If you change the result JSON, change both in the same commit. Both files carry a comment pointing at the other.

13. **The two backends must agree.** For every test case with a `.expected.out`, the generated C compiled by gcc and the interpreter must produce byte-identical output. `tests/run_exec.sh` checks this. A disagreement is a bug, not a rounding detail to shrug at.

14. **All user-facing strings live in `compiler/src/messages.c`.** No Bangalish text inline in `semantic.c`, `parser.c` or anywhere else. `docs/error_messages.md` is the review copy and must be updated in the same commit.

---

## Build and test commands

```bash
# native build (use this for all development)
./scripts/build_native.sh            # -> build/kagu, fails on any warning

# the toolchain
./build/kagu run     file.bnl        # generate C, compile with system cc, run it
./build/kagu run --interp file.bnl   # run the built-in interpreter (no cc needed)
./build/kagu build   file.bnl -o app # produce an executable
./build/kagu c       file.bnl        # print the generated C
./build/kagu check   file.bnl        # errors only
./build/kagu tokens  file.bnl        # token list
./build/kagu ast     file.bnl        # AST dump
./build/kagu json    file.bnl        # full JSON result
./build/kagu doctor                  # which C compiler is installed

# tests
./tests/run_tests.sh                 # golden-file C output
./tests/run_exec.sh                  # gcc output vs interpreter output vs expected
node tests/run_tests.js              # same cases through the Emscripten build

# emscripten build
./scripts/build_wasm.sh              # -> build/bnlang.js

# memory
valgrind --leak-check=full ./build/kagu c tests/cases/001_hello.bnl
valgrind --leak-check=full ./build/kagu run --interp tests/cases/120_pointer_swap.bnl
```

**Always develop against the native build.** Rebuilding the Emscripten output to test a parser change wastes time, and the native CLI gives you `gdb` and `valgrind`.

---

## Definition of done

A ticket is not finished until all of these are true:

- [ ] Code compiles with `-Wall -Wextra` and **zero warnings**
- [ ] `./tests/run_tests.sh` passes with no regressions
- [ ] `./tests/run_exec.sh` passes — both backends agree
- [ ] At least one new test case added under `tests/cases/` or `tests/errors/`
- [ ] `valgrind` reports no leaks on the new test case
- [ ] The manual test steps in the ticket were actually run, and the output matched
- [ ] `docs/` updated if the grammar, keywords, messages or JSON schema changed

Do not mark a ticket done because the code looks right. Run the manual test.

---

## Language reference for agents

Do not guess at syntax. This is the whole v2 language.

```
// types
shongkha x = 5;              // int
doshomik pi = 3.14;          // float
lekha naam = "Rafi";         // char[100]  — a fixed 100-char buffer, NOT a single char
okkhor c = 'A';              // char  — a single character  (v2.1)
okkhor nl = '\n';            // escape sequences: \n \t \r \\ \' \0

// arrays — the identifier is the name, sorbochho() is the size
shongkha talika sorbochho(5);
shongkha t sorbochho(3) = {1, 2, 3};
talika[0] = 9;
dekhao(talika[i]);
okkhor buf sorbochho(20);    // char buf[20] — array of chars, NOT a lekha

// pointers
shongkha pointer p = x.erthikana();   // int *p = &x;
dekhao(p.erman());                    // printf("%d", *p);
p.erman() = 10;                       // *p = 10;
shongkha pointer q = faka;            // int *q = NULL;
okkhor pointer cp = c.erthikana();    // char *cp = &c;  — allowed (v2.1)

// operators
x += 5;  x -= 1;  x *= 2;  x /= 2;  x %= 3;
i++;  i--;
c++;                                  // 'a' becomes 'b' — okkhor supports ++ / -- / %
jodi (a > 0 ebong b > 0) { }          // &&
jodi (a == 1 tasara b == 1) { }       // ||
jodi (ulto (a == b)) { }              // !

// control flow
jodi ( ) { } nahole jodi ( ) { } nahole { }
jotokkhon (x < 10) { }
chalao (shongkha i = 0; i < 5; i++) { }
thamo;

// functions
kaj shongkha jog(shongkha a, shongkha b) { ferot a + b; }
kaj shongkha jogfol(shongkha a sorbochho(), shongkha n) { }   // array param
kaj shongkha bodlao(shongkha pointer a, shongkha pointer b) { } // pointer param
kaj okkhor boro(okkhor a) { ferot a; }   // okkhor param and return (v2.1)

// io
dekhao("Hello", x);
dekhao(pi);                           // 3.14  — default %.2f
dekhao(pi.ghor(4));                   // 3.1416 — per-call precision override (v2.1)
dekhao(pi.ghor(0));                   // 3
nao(x);  nao(talika[i]);  nao(p.erman());
nao(c);                               // scanf(" %c", &c) — leading space, see gotchas
```

Two rules that agents get wrong constantly:

- **Assignment and `++` are statements, not expressions.** `y = (i++) + 3` and `jodi (x = 5)` are syntax errors on purpose. Do not "fix" this.
- **`++` is postfix only.** `++i` is an error with its own message.

`.ghor(n)` rules (v2.1):

- `doshomik` expressions only — not `shongkha`, not `okkhor`, not `lekha`.
- `n` is an integer **literal** 0–17, not a variable.
- Only as a direct argument of `dekhao`. `doshomik y = x.ghor(2);` and `jodi (x.ghor(2) > 1)` are errors.
- No chaining: `x.ghor(2).ghor(3)` is an error.
- `p.erman().ghor(2)` is allowed when `p` is a `doshomik pointer`.

---

## What to do when the spec is unclear

Stop and ask. Do not invent language features.

Specifically, do **not** add without being asked:

- structs, `switch`, `do-while`, `goto`
- pointer arithmetic (`p + 1`), pointers to pointers
- `lekha pointer` — **banned**; `okkhor pointer` is **allowed** and is the right way to walk text
- arrays of arrays, dynamic arrays, `malloc`
- string concatenation with `+`
- type inference / `var`-style declarations
- prefix `++i`
- standard library functions beyond `printf`, `scanf`, `strcpy` and `strcmp`
- `strcmp` is used internally by codegen for `lekha ==`; do not call it directly from `semantic.c`
- npm packages or a build step in `web/`

Scope creep is the main risk to this project's deadline. v2 scope is fixed in the PRD.

---

## Repository layout

```
compiler/include/   headers
compiler/src/       compiler phases (no printf, no file I/O, no Emscripten)
compiler/api/       bnlang_compile / bnlang_free
compiler/cli/       kagu: main.c cc_detect.c run.c report.c (the only place printf is allowed)
tests/cases/        NNN_name.bnl + NNN_name.expected.c [+ .in + .expected.out]
tests/errors/       eNN_name.bnl + eNN_name.expected.txt
scripts/            build and packaging scripts
web/                the browser IDE (plain HTML/CSS/JS, no build step)
docs/               grammar.ebnf keywords.md error_messages.md cli.md architecture.md report/
```

There is no `app/` directory. The React Native app was cancelled in v2. If you find references to it, delete them.

---

## Error message rules

Error messages are read by a first-year student with weak English. They are part of the product, not debug output.

**Format:** `Line <n>: <what is wrong, in Bangalish>.`
**Optional suggestion:** `<what to do about it, in Bangalish>.`

Good:
```
Line 4: ";" missing.
Line ses korte semicolon (;) dao.
```

Bad:
```
Parse error: expected T_SEMICOLON, got T_RBRACE at 4:18
```

Rules:

- Always include the line number.
- Name the actual symbol in quotes so the student can search for it.
- Never print internal token type names (`T_SEMICOLON`) to the user.
- Suggest a fix whenever you can.
- Keep messages under about 12 words.
- Every message gets a key (`MSG_ERR_*`) and lives in `compiler/src/messages.c`.

**Tool-level messages from `kagu`** are the one exception to Bangalish-only. A missing C compiler is a system problem the student may have to search the web about, so those messages are bilingual:

```
kagu: C compiler paoa jay nai. gcc install koro.
      (No C compiler found. Please install gcc.)
```

---

## Code style

```c
/* Types: PascalCase */
typedef struct { ... } TokenType;

/* Functions: snake_case, prefixed by module */
static Token lexer_scan_number(Lexer *l);
void         parser_init(Parser *p, Token *tokens, int count);

/* Static for anything not in the header */
static void synchronize(Parser *p);

/* Struct fields: snake_case */
int  line;
char *lexeme;
```

- 4 spaces, no tabs.
- Braces on the same line.
- One module per file. `lexer.c` does lexing only.
- Function names in `parser.c` mirror the EBNF rule names exactly (`parse_comparison`, `parse_postfix`, `parse_lvalue`). This is intentional and makes the code defensible in the viva. Do not rename them.
- Keep functions under about 60 lines. If a parser function grows past that, the grammar rule probably needs splitting.

---

## Commit messages

```
lexer: maximal munch for ++ and += 
parser: postfix chain for indexing and erman()
semantic: pointer base-type match on assignment
codegen: lower nao(p.erman()) to scanf("%d", p)
interp: box arena so erthikana() cannot dangle
cli: detect C compiler via KAGU_CC, cc, gcc, clang
test: error cases for array bounds and null deref
```

One ticket per commit where possible. Reference the ticket ID in the body.

---

## Things that will waste your time if you forget them

- `N_ASSIGN` holds a `Node *target`, not a `char *name`, and `N_INPUT` holds `Node *target` too. Anything written against v1 that reads `assign.name` or `input_stmt.name` is broken.
- The type enum is `TYPE_INT / TYPE_FLOAT / TYPE_STR / TYPE_NONE / TYPE_CHAR`, and `var_decl` names its type field `t`. Do not rename any of them; `TYPE_CHAR` was appended at the end of the enum so the JSON serialisation by number stays stable.
- Token names follow the existing file: `T_MOD`, `T_NEQ`, `T_LTE`, `T_GTE`, `T_BANG`. Not `T_PERCENT`, `T_NE`, `T_LE`, `T_GE`, `T_NOT`.
- New token names (v2.1): `T_TYPE_CHAR` (the keyword `okkhor`), `T_CHAR_LIT` (a `'A'` literal), `T_PRECISION` (the keyword `ghor`).
- `chalao` did not accept a declaration in its header before v2. If a header-declared counter fails to parse, T-102 is not finished.
- Two-character operators need maximal munch. `+` must check `++` and `+=` before falling through.
- The compiler is called repeatedly in one process. Globals must be reset, including the box arena.
- `nao(naam)` for a `lekha` variable does **not** take `&`. `scanf("%99s", naam)`, not `&naam`. The width limit prevents a stack smash on long input (T-172).
- `nao(c)` for an `okkhor` variable emits `scanf(" %c", &c)` **with a leading space**. Without it, the newline from a previous `nao(shongkha)` is consumed as the character and every mixed-input program reads garbage.
- `nao(p.erman())` emits `scanf("%d", p)`, not `&*p`. The student reads this code.
- `lekha` and an `okkhor` array are both `char[]` in generated C, but they are different `DataType`s inside the compiler. Never collapse them. `dekhao(buf)` on an `okkhor buf` must report MSG_ERR_ARRAY_NAKED (31), not print a `%s`.
- `okkhor` counts as an integer type for `++`, `--`, `%` and `%=`. MSG_ERR_INC_TARGET (22) and MSG_ERR_MOD_TYPE (23b) must accept it. `okkhor + shongkha` has type `shongkha`.
- `lekha == lekha` in codegen must emit `strcmp(a, b) == 0`, not a C pointer comparison (which is always false for two different variables). Add `#include <string.h>` only when a string comparison or copy appears.
- `N_PRECISION` sets `inferred = TYPE_NONE`. If you find yourself special-casing `N_CHAR_LIT` in codegen, `inferred` was not set in semantic.c and the fix belongs there.
- A top-level variable is a local of C's `main()` unless a `kaj` uses it. `semantic.c` then sets `var_decl.is_shared`, and codegen declares it at file scope and assigns its starting value inside `main()`. In the same way `func_decl.needs_prototype` marks a `kaj` that is called above its definition.
- In the interpreter use `make_float` for stored `doshomik` values and `make_double` for decimal literals. C does the same (`float` variables, `double` literals), and mixing them up breaks backend parity in comparisons and `.ghor(n)`.
- The parser must not stop at the first error. Panic-mode recovery is a requirement.
- Every path passed to `system()` must be quoted. Windows paths contain spaces.
- The interpreter does not bounds-check by accident — it does it on purpose, and generated C does not. Do not "fix" either one.
- Adding a message to `messages.c` without adding it to `docs/error_messages.md` breaks the review process, which is the only thing keeping these messages readable.
