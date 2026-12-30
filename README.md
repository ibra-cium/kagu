# Kagu — BNLang Compiler & Native Toolchain

[![CI](https://github.com/ibra-cium/kagu/actions/workflows/ci.yml/badge.svg)](https://github.com/ibra-cium/kagu/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/ibra-cium/kagu)](https://github.com/ibra-cium/kagu/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

**Kagu** is the open-source compiler and native CLI toolchain for **BNLang (v2.1)** — a statically typed, C-family programming language with **Bangalish** (Bangla written in Latin letters) keywords.

Kagu compiles BNLang source code into clean, readable **ANSI C11** and also ships a built-in **tree-walking interpreter** (the exact same C core compiles via Emscripten to power the browser IDE at [kagu-web-one.vercel.app](https://kagu-web-one.vercel.app/)).

It is written in **plain C11 with zero external dependencies** — hand-written lexer, recursive-descent parser, AST arena, semantic analyzer, C code generator, and interpreter — designed to be approachable both for students learning programming and for contributors interested in compilers.

---

## Highlights

- **Source-to-source C11 compiler:** Transpiles `.bnl` programs into clean, human-readable C (`kagu c file.bnl`) and compiles/runs them natively via your system C compiler (`gcc`, `clang`, or `cc`).
- **Built-in interpreter (`--interp`):** Execute BNLang without a C compiler installed, with runtime array bounds checking and pointer lifetime checks.
- **Dual-backend parity:** Compiled C and the interpreter are tested to produce byte-identical output across the test suite.
- **Beginner-friendly Bangalish diagnostics:** Clear line-numbered error messages with actionable fix suggestions and typo hints (Levenshtein distance).
- **Zero-dependency C11 codebase:** No flex, no bison, no third-party libraries — easy to read, debug, and hack on.
- **WebAssembly/JS target:** The compiler core builds cleanly with Emscripten (`-s WASM=0`) for browser execution ([ibra-cium/kagu-web](https://github.com/ibra-cium/kagu-web)).

---

## Quick Start

### Option 1: Install Prebuilt Binary

Download the latest archive for **Linux**, **macOS**, or **Windows** from [GitHub Releases](https://github.com/ibra-cium/kagu/releases).

On Linux or macOS, you can also run:

```bash
curl -fsSL https://raw.githubusercontent.com/ibra-cium/kagu/main/scripts/install.sh | bash
```

### Option 2: Build from Source

#### Prerequisites

- A C11 compiler (`gcc` or `clang`)
- A POSIX shell (`bash` — on Windows, Git Bash works out of the box)
- *(Optional)* [Emscripten](https://emscripten.org/) and Node.js if you want to build and test the browser bundle

#### Build

```bash
git clone https://github.com/ibra-cium/kagu.git
cd kagu
./scripts/build_native.sh
```

This builds `build/kagu` (plus unit test binaries) with `-std=c11 -Wall -Wextra` and fails on any compiler warning.

### Run Your First Program

Create `hello.bnl`:

```bnlang
lekha naam = "Dhaka";
shongkha bochor = 2026;
doshomik pi = 3.14159;

dekhao("Swagotom, ", naam, "! (", bochor, ")\n");
dekhao("Pi (4 ghor): ", pi.ghor(4), "\n");
```

Compile and run it:

```bash
./build/kagu run hello.bnl           # generate C, compile with system cc, and run
./build/kagu run --interp hello.bnl  # run directly in the built-in interpreter
./build/kagu c hello.bnl             # inspect the generated C source
```

Check your local toolchain setup at any time with:

```bash
./build/kagu doctor
```

---

## CLI Usage

```bash
kagu run      file.bnl          # generate C, compile with system cc, run with terminal I/O
kagu run --interp file.bnl      # run with the built-in tree-walking interpreter
kagu build    file.bnl -o app   # produce a standalone executable
kagu c        file.bnl [-o f.c] # emit generated C source to stdout (or a file)
kagu check    file.bnl          # validate syntax and semantics only
kagu tokens   file.bnl          # dump lexer tokens
kagu ast      file.bnl          # dump the abstract syntax tree
kagu json     file.bnl          # emit full compilation result as JSON
kagu doctor                     # check which C compiler is detected
kagu version                    # show compiler version
kagu help     [subcommand]      # show usage help
```

All generated artifacts go to `stdout` and all diagnostics go to `stderr`, so `kagu c file.bnl > out.c` always produces clean C. See [`docs/cli.md`](docs/cli.md) for full flag documentation and exit codes.

---

## Language Overview (BNLang v2.1)

### Data Types

| BNLang | C Equivalent | Description |
|---|---|---|
| `shongkha` | `int` | Integer values (`shongkha x = 10;`) |
| `doshomik` | `float` | Floating-point values (`doshomik pi = 3.14;`) |
| `lekha` | `char[100]` | Fixed 100-byte text buffer (`lekha naam = "Rafi";`) |
| `okkhor` | `char` | Single character (`okkhor c = 'A';`, supports `\n \t \r \\ \' \0`) |

> **When to use `lekha` vs `okkhor`:** Use `lekha` for words and text strings, and `okkhor` for single characters, character arrays (`okkhor buf sorbochho(20);`), and character arithmetic (`c++`).

### Arrays & Pointers

```bnlang
// Arrays
shongkha talika sorbochho(5);
shongkha nums sorbochho(3) = {10, 20, 30};
talika[0] = nums[1];
dekhao(nums.lomba(), "\n");

okkhor buf sorbochho(20);

// Pointers
shongkha x = 5;
shongkha pointer p = x.erthikana();   // int *p = &x;
p.erman() = 42;                       // *p = 42;
dekhao(p.erman(), "\n");              // printf("%d\n", *p);

shongkha pointer q = faka;            // int *q = NULL;
okkhor ch = 'A';
okkhor pointer cp = ch.erthikana();   // char *cp = &ch;
```

### Operators, Control Flow & Functions

```bnlang
// Operators: += -= *= /= %= and postfix ++ / --
// Logical words: ebong (&&), tasara (||), ulto (!)
jodi (x > 0 ebong y > 0) {
    dekhao("positive\n");
} nahole jodi (ulto (x == 0) tasara y == 0) {
    dekhao("mixed\n");
} nahole {
    dekhao("zero\n");
}

jotokkhon (x < 10) {
    x += 2;
    jodi (x == 8) { thamo; }
}

chalao (shongkha i = 0; i < 5; i++) {
    dekhao(i, " ");
}

// Functions (supports scalar, array, and pointer parameters)
kaj shongkha jog(shongkha a, shongkha b) {
    ferot a + b;
}

kaj shongkha bodlao(shongkha pointer a, shongkha pointer b) {
    shongkha t = a.erman();
    a.erman() = b.erman();
    b.erman() = t;
    ferot 0;
}
```

### Type Casting

Convert explicitly between `shongkha`, `doshomik`, and `okkhor` by writing the type in brackets:

```bnlang
shongkha a = 7;
shongkha b = 2;
dekhao(a / b, "\n");                 // 3    (integer division)
dekhao((doshomik) a / b, "\n");      // 3.50
dekhao((shongkha) 3.99, "\n");       // 3    (decimal part is dropped)
dekhao((okkhor) 65, "\n");           // A
```

`lekha` and pointers cannot be cast.

### I/O & Decimal Print Precision (`.ghor(n)`)

`doshomik` values print with 2 decimal places (`%.2f`) by default. Use `.ghor(n)` (`0`–`17`) inside `dekhao()` to control precision per print:

```bnlang
doshomik pi = 3.14159;
dekhao(pi, "\n");          // 3.14 (default 2 ghor)
dekhao(pi.ghor(0), "\n");  // 3
dekhao(pi.ghor(4), "\n");  // 3.1416

shongkha n = 0;
okkhor c = 'a';
nao(n);                    // scanf("%d", &n)
nao(c);                    // scanf(" %c", &c) — skips leftover whitespace
```

### Notable Language Rules

- **Statements vs. expressions:** Assignment (`=`, `+=`, …) and `++`/`--` are statements, not expressions (`jodi (x = 5)` is rejected by design), and `++`/`--` are postfix-only.
- **String comparison & copy:** `==` and `!=` on `lekha` compare contents (`strcmp`), and `lekha b = a;` copies safely with length-guarded `strncpy`.
- **Safe string input:** `nao(naam)` emits `scanf("%99s", naam)` and truncates identically in the interpreter to prevent buffer overflow.
- **Division-by-zero guards:** Literal `/ 0` and `% 0` are caught at compile time; runtime zero divisors trigger matching error messages and non-zero exit codes in both compiled C and the interpreter.

For full specifications, see:
- [`docs/grammar.ebnf`](docs/grammar.ebnf) — formal EBNF grammar
- [`docs/keywords.md`](docs/keywords.md) — keywords, aliases, operators, and differences from C
- [`docs/error_messages.md`](docs/error_messages.md) — catalog of all Bangalish error messages
- [`docs/cli.md`](docs/cli.md) — full `kagu` CLI specification

---

## Architecture & Repository Layout

```text
Source (.bnl)
   │
   ▼
Lexer (lexer.c, keywords.c)
   │  Tokens
   ▼
Recursive-Descent Parser (parser.c, ast.c)  ──► AST Arena
   │
   ▼
Semantic Analyzer (semantic.c, symtab.c)
   │
   ├──► C Code Generator (codegen.c) ──► System C Compiler ──► Native Binary
   ├──► Tree-Walking Interpreter (interp.c, box arena)
   └──► JSON / Emscripten API (json_out.c, bnlang_api.c) ──► Browser IDE
```

```text
kagu/
├── compiler/
│   ├── include/      # Public headers for compiler phases and CLI
│   ├── src/          # Core compiler (portable C11; no printf, no file I/O)
│   ├── api/          # String-in / JSON-out entry point (native & Emscripten)
│   └── cli/          # Native `kagu` CLI (main.c, cc_detect.c, run.c, report.c)
├── docs/             # Language grammar, keyword table, error catalog, CLI ref
├── scripts/          # Native/Emscripten build scripts and Unix installer
├── .github/          # CI workflows (Linux/macOS/Windows + Emscripten) & issue templates
├── tests/
│   ├── cases/        # Positive test cases (.bnl, .expected.c, .in, .expected.out)
│   ├── errors/       # Diagnostic regression cases (.bnl, .expected.txt)
│   ├── unit/         # Standalone C unit tests
│   ├── run_tests.sh  # Golden C, error, and interpreter parity suite
│   ├── run_exec.sh   # Dual-backend execution verifier (gcc vs. interpreter)
│   └── run_tests.js  # Node.js test runner for the Emscripten build
├── AGENTS.md         # Architecture invariants and coding conventions
├── LICENSE           # MIT License
└── README.md
```

---

## Running the Test Suite

```bash
# 1. Build compiler + unit tests (fails on any compiler warning)
./scripts/build_native.sh

# 2. Run C unit tests
./build/test_keywords
./build/test_char_lexer
./build/test_ghor
./build/test_cc_detect

# 3. Run golden C output, error diagnostic, and interpreter tests
./tests/run_tests.sh

# 4. Run dual-backend parity suite (compiled C vs. interpreter vs. expected output)
./tests/run_exec.sh

# 5. (Optional) Build Emscripten JS bundle and run browser-target tests
./scripts/build_wasm.sh
node tests/run_tests.js
```

---

## Contributing

Contributions are warmly welcome! Whether you want to fix a bug, improve Bangalish error messages, add test cases, port tooling across platforms, or help improve compiler diagnostics, you're invited to jump in.

### How to Contribute

1. **Fork** the repository and create a feature or fix branch from `main`.
2. **Read [`AGENTS.md`](AGENTS.md)** alongside [`docs/grammar.ebnf`](docs/grammar.ebnf) and [`docs/keywords.md`](docs/keywords.md) before modifying the lexer, parser, or semantics.
3. **Keep changes small and focused** — open an issue first before proposing new language syntax or features so scope stays aligned.
4. **Add tests** under `tests/cases/`, `tests/errors/`, or `tests/unit/` for every bug fix or change.
5. **Verify everything passes** before opening a Pull Request.

### Core Codebase Rules

To keep both the native CLI and the browser Emscripten build healthy, please follow these invariants:

- **Plain, portable C11 with zero warnings:** Everything must compile cleanly with `-std=c11 -Wall -Wextra`. Avoid POSIX-only functions like `strdup` (use `dup_string` from `strbuf.h`).
- **No external dependencies:** Keep the compiler core pure C11 + standard library.
- **No `printf` or file I/O in `compiler/src/` or `compiler/api/`:** Core phases take strings and write to `StrBuf` / `ErrorList` so they work identically in the browser. Terminal output and file I/O belong strictly in `compiler/cli/`.
- **Clean state resets & memory hygiene:** `bnlang_compile()` runs repeatedly in one process (especially in the web IDE). Reset any new global/static state in `reset_all()`, and make sure allocations are freed cleanly.
- **Dual-backend agreement:** Compiled C output and `--interp` output must remain byte-identical (`./tests/run_exec.sh` enforces this).
- **Centralized user-facing messages:** Put all Bangalish error strings in `compiler/src/messages.c` and update `docs/error_messages.md` in the same PR.
- **Keep both keyword tables in sync:** Any keyword change in `compiler/src/keywords.c` must update both `ALIASES[]` and `CANONICAL[]` (and `docs/keywords.md`).
- **Never commit regenerated golden files blindly:** Review every diff in `tests/cases/*.expected.c` and `tests/errors/*.expected.txt` line by line.

### Pull Request Checklist

- [ ] `./scripts/build_native.sh` succeeds with **0 warnings**
- [ ] All unit tests pass (`test_keywords`, `test_char_lexer`, `test_ghor`, `test_cc_detect`)
- [ ] `./tests/run_tests.sh` passes with 0 failures
- [ ] `./tests/run_exec.sh` passes — compiled C and interpreter agree
- [ ] At least one new test case added for the change
- [ ] Relevant files in `docs/` updated if grammar, keywords, CLI flags, or error messages changed

### Ideas for First Contributions

- **Message catalog sync check (`T-175`):** Renumber `docs/error_messages.md` into a single clean sequence and add an automated check in `tests/run_tests.sh` asserting that every `MSG_*` symbol in `compiler/src/messages.c` matches `docs/error_messages.md`.
- **Edge-case dual-backend verification sweep (`T-176`):** Write `.bnl` regression tests for edge cases (uninitialized variables, negative modulo, shadowing, recursion depth limits, empty `chalao` clauses, `'\0'` char handling) and verify compiled C and `--interp` agree.
- **Diagnostics polish:** Refine Bangalish error messages and fix hints in `compiler/src/messages.c` so beginners understand them on the first read.
- **Memory & sanitizer checks:** Run `valgrind` / AddressSanitizer across the test suite and fix any leaks or undefined behavior.

---

## Related Projects & Web Sync

- **[kagu-web](https://github.com/ibra-cium/kagu-web)** — Browser-based BNLang IDE, C transpiler inspector, and static online judge ([live demo](https://kagu-web-one.vercel.app/)).
- Every tagged release (`v*`) automatically builds and attaches `bnlang.js` and `keywords.md` alongside the native `kagu` binaries on [GitHub Releases](https://github.com/ibra-cium/kagu/releases), keeping `kagu` and `kagu-web` version-locked cleanly.

---

## License

Distributed under the MIT License. See [`LICENSE`](LICENSE) for details.
