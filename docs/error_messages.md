# Error Messages (v2.1)



Every user-facing string in the compiler lives in `compiler/src/messages.c` and is listed here. This file is the review copy: when the wording gets tested on real students and turns out to be confusing, it is edited here and in `messages.c` in the same commit.



Rules for every message: line number always, the actual symbol in quotes, no internal token names, under about 12 words, and a suggestion whenever one exists.



---



## v1 messages (unchanged)



### 1. MSG_ERR_UNDECLARED

**Message:** `Line %d: "%s" declare kora hoy nai.`

**Condition:** A variable is used before it is declared.

```bangalish

dekhao(x); // x is not declared

```



### 2. MSG_SUGGEST_KEYWORD

**Message:** `Tumi ki "%s" bolte cheyecho?`

**Condition:** An undeclared identifier closely matches a language keyword.

```bangalish

jod (a > 5) {} // suggest "jodi"

```



### 3. MSG_ERR_REDECLARED

**Message:** `Line %d: "%s" agei declare kora hoyeche (line %d).`

**Condition:** A variable or function is declared more than once in the same scope.



### 4. MSG_ERR_ASSIGN_STR_TO_NUM

**Message:** `Line %d: "shongkha"-te "lekha" rakha jabe na.`



### 5. MSG_ERR_ASSIGN_NUM_TO_STR

**Message:** `Line %d: "lekha"-te "shongkha" rakha jabe na.`



### 6. MSG_ERR_TYPE_MIX_STR

**Message:** `Line %d: "lekha" er shathe onno data meshano jabe na.`



### 7. MSG_ERR_COMPARE_STR

**Message:** `Line %d: "lekha" diye shudhu "==" ba "!=" check kora jabe.`



### 8. MSG_WARN_COND_JODI

**Message:** `Line %d: "jodi()" er bhitore tulona (comparison) lagbe.`



### 9. MSG_WARN_COND_JOTOKKHON

**Message:** `Line %d: "jotokkhon()" er bhitore tulona (comparison) lagbe.`



### 10. MSG_WARN_COND_CHALAO

**Message:** `Line %d: "chalao()" er bhitore tulona (comparison) lagbe.`



### 11. MSG_ERR_ARG_COUNT

**Message:** `Line %d: "%s" e %d ta argument lage, tumi %d ta diyecho.`



### 12. MSG_ERR_ARG_TYPE

**Message:** `Line %d: "%s" er %d number argument e "%s" lagbe.`



### 13. MSG_ERR_UNDEF_FUNC

**Message:** `Line %d: "%s" naame kono kaj nai.`



### 14. MSG_ERR_MISSING_RETURN

**Message:** `Line %d: "%s" theke kichu ferot dewa hoy nai.`



### 15. MSG_ERR_TOP_LEVEL_RETURN

**Message:** `Line %d: "ferot" shudhu kaj (function) er bhitore dewa jabe.`



### 16. MSG_ERR_EMPTY_RETURN

**Message:** `Line %d: "ferot" er sathe kono man (value) dewa hoy nai.`



### 17. MSG_ERR_BREAK_OUTSIDE_LOOP

**Message:** `Line %d: "thamo" shudhu loop er bhitore kaj kore.`



### 17a. MSG_ERR_DIV_ZERO

**Message:** `Line %d: shunno diye bhag kora jabe na.`

**Condition:** Division or modulo by zero, caught at runtime by the interpreter.



### 17b. MSG_ERR_LOOP_LIMIT

**Message:** `Line %d: loop 1,000,000 barer beshi ghureche.`

**Condition:** The interpreter's iteration guard tripped.



### 17c. MSG_ERR_CALL_DEPTH

**Message:** `Line %d: kaj (function) onak beshi bar call hoyeche.`

**Condition:** The interpreter's call-depth guard tripped (200 frames).



### 17d. MSG_ERR_INPUT_EXHAUSTED

**Message:** `Line %d: input ses hoye geche.`

**Condition:** `nao()` was called but the supplied input stream had no tokens left. Only reachable in the interpreter; under `kagu run` the real `scanf` handles this.



*(17a to 17d already exist in `messages.h` and were missing from this document. Renumber them into the main sequence when you next touch the file — the point is that this list and `messages.h` must agree, which T-150 checks mechanically.)*



---



## v2 — reserved words and assignment



### 18. MSG_ERR_KEYWORD_AS_NAME

**Message:** `Line %d: "%s" akta keyword, name hisebe kaj korbe na.`

**Condition:** A reserved word is used as a variable or function name.

```bangalish

shongkha erman = 5;

```



### 19. MSG_ERR_NOT_LVALUE

**Message:** `Line %d: eikhane man rakha jabe na.`

**Suggestion:** `"=" er bame variable, talika ba pointer lagbe.`

**Condition:** The left side of an assignment is not a variable, an array element or a dereference.

```bangalish

5 = x;

jog(1, 2) = 4;

```



### 20. MSG_ERR_ASSIGN_IN_COND

**Message:** `Line %d: shorto er bhitore "=" kaj kore na.`

**Suggestion:** `Tulona korte "==" lekho.`

**Condition:** `=` appears inside a condition. This is the `=` versus `==` trap, caught by the grammar rather than allowed through.

```bangalish

jodi (x = 5) {}

```



### 21. MSG_ERR_PREFIX_INCDEC

**Message:** `Line %d: "%s" ta variable er pore lekho: i%s.`

**Condition:** Prefix `++i` or `--i` is used.

```bangalish

++i;

```



### 22. MSG_ERR_INC_TARGET

**Message:** `Line %d: "%s" shudhu shongkha ba doshomik er upor kaj kore.`

**Condition:** `++` or `--` applied to a `lekha`, a pointer, or a whole array.

```bangalish

lekha s = "hi";

s++;

```



### 23. MSG_ERR_COMPOUND_TYPE

**Message:** `Line %d: "%s" "lekha" er upor kaj kore na.`

**Condition:** A compound assignment operator applied to a string.

```bangalish

lekha s = "hi";

s += 1;

```



### 23b. MSG_ERR_MOD_TYPE

**Message:** `Line %d: "%s" operator shudhu shongkha type-er jonno projojjo.`

**Condition:** A modulo `%` or compound modulo `%=` operator applied to a `doshomik`.

```bangalish

doshomik f = 1.5;

f %= 2;

```



---



## v2 — arrays



### 24. MSG_ERR_ARRAY_SIZE

**Message:** `Line %d: "sorbochho()" e 1 theke 10000 er moddhe shongkha dao.`

**Condition:** The array size is not an integer literal, or is out of range.

```bangalish

shongkha t sorbochho(0);

shongkha t sorbochho(n);

```



### 25. MSG_ERR_ARRAY_STR

**Message:** `Line %d: "lekha" er talika (array) v2 te nai.`

**Condition:** A `lekha` variable is declared with `sorbochho()`.

```bangalish

lekha naam sorbochho(5);

```



### 26. MSG_ERR_INDEX_NOT_ARRAY

**Message:** `Line %d: "%s" talika (array) na, tai [] kaj korbe na.`

**Condition:** Indexing a scalar variable.

```bangalish

shongkha x = 5;

dekhao(x[0]);

```



### 27. MSG_ERR_INDEX_TYPE

**Message:** `Line %d: [] er bhitore shongkha lagbe.`

**Condition:** The index expression is not an integer.

```bangalish

dekhao(talika["a"]);

```



### 28. MSG_ERR_INIT_COUNT

**Message:** `Line %d: "%s" e %d ta man dhore, tumi %d ta diyecho.`

**Condition:** The initialiser list is longer than the declared size.

```bangalish

shongkha t sorbochho(2) = {1, 2, 3};

```



### 29. MSG_ERR_INIT_TYPE

**Message:** `Line %d: "%s" er talika te shudhu %s rakha jabe.`

**Condition:** An initialiser element has the wrong type.

```bangalish

shongkha t sorbochho(2) = {1, "hi"};

```



### 30. MSG_ERR_ARRAY_ASSIGN

**Message:** `Line %d: puro talika ek shathe copy kora jabe na.`

**Suggestion:** `Loop diye ek ek kore copy koro.`

**Condition:** Assigning one whole array to another.

```bangalish

shongkha a sorbochho(3);

shongkha b sorbochho(3);

a = b;

```



### 31. MSG_ERR_ARRAY_NAKED

**Message:** `Line %d: "%s" er kon ghor ta chao? [] diye bolo.`

**Condition:** An array name used as a value without an index, outside a function argument or `erthikana()`.

```bangalish

shongkha t sorbochho(3);

dekhao(t);

```



### 32. MSG_ERR_ARRAY_PARAM_SIZE

**Message:** `Line %d: parameter er "sorbochho()" khali rakho.`

**Condition:** A size is written inside `sorbochho()` in a function parameter.

```bangalish

kaj shongkha jog(shongkha a sorbochho(5)) { ferot 0; }

```



### 33. MSG_ERR_ARG_KIND

**Message:** `Line %d: "%s" er %d number argument e talika lagbe.`

**Condition:** A scalar is passed where an array parameter is expected, or the reverse.



### 33b. MSG_ERR_LENGTH_PARAM

**Message:** `Line %d: parameter er talika r "lomba()" jana jay na, n pathao.`

**Condition:** `lomba()` called on an array parameter whose size is not known.



### 33c. MSG_ERR_LENGTH_NOT_ARRAY

**Message:** `Line %d: "lomba()" shudhu talika (array) er upor kaj kore.`

**Condition:** `lomba()` called on a scalar variable.



### 34. MSG_RT_INDEX_OUT (runtime, interpreter only)

**Message:** `Line %d: "%s" er index %d nai (sorbochho %d).`

**Condition:** An index outside the array during interpretation.

**Note:** The generated C does **not** check this, because C does not. The reference page says so, and the report explains why the two backends differ here on purpose.



---



## v2 — pointers



### 35. MSG_ERR_ADDR_NOT_LVALUE

**Message:** `Line %d: "erthikana()" shudhu variable er upor kaj kore.`

**Condition:** Address-of applied to a literal or an expression.

```bangalish

shongkha pointer p = 5.erthikana();

```



### 36. MSG_ERR_DEREF_NOT_PTR

**Message:** `Line %d: "%s" pointer na, tai "erman()" kaj korbe na.`

**Condition:** Dereference applied to a non-pointer.

```bangalish

shongkha x = 5;

dekhao(x.erman());

```



### 37. MSG_ERR_PTR_TYPE_MISMATCH

**Message:** `Line %d: "%s" e shudhu "%s" er thikana rakha jabe.`

**Condition:** A pointer is given the address of a different base type.

```bangalish

doshomik pi = 3.14;

shongkha pointer p = pi.erthikana();

```



### 38. MSG_ERR_PTR_ASSIGN_NUM

**Message:** `Line %d: pointer e shongkha na, thikana rakha lage.`

**Suggestion:** `"x.erthikana()" bebohar koro.`

```bangalish

shongkha pointer p = 5;

```



### 39. MSG_ERR_PTR_ARITH

**Message:** `Line %d: pointer er upor jog-biyog v2 te nai.`

```bangalish

p = p + 1;

```



### 40. MSG_ERR_PTR_COMPARE

**Message:** `Line %d: pointer diye shudhu "==" ba "!=" kora jabe.`



### 41. MSG_ERR_PTR_STR

**Message:** `Line %d: "lekha pointer" v2 te nai.`



### 42. MSG_ERR_DOT_TARGET

**Message:** `Line %d: "." er pore erthikana(), erman(), lomba() ba ghor() lagbe.`

**Condition:** A dot followed by anything other than the four known postfix methods.

```bangalish

dekhao(x.value());

```



### 43. MSG_ERR_NULL_TO_NONPTR

**Message:** `Line %d: "faka" shudhu pointer e rakha jabe.`

```bangalish

shongkha x = faka;

```



### 44. MSG_RT_NULL_DEREF (runtime, interpreter only)

**Message:** `Line %d: pointer "%s" faka, man pawa jabe na.`



### 45. MSG_RT_DEAD_DEREF (runtime, interpreter only)

**Message:** `Line %d: pointer ta ekhon r kono variable dekhacche na.`

**Condition:** Dereferencing a pointer to a variable whose scope has ended. In real C this is undefined behaviour; the interpreter catches it and says so. Worth a paragraph in the report.



---



## v2 — character literals



### 46. MSG_ERR_CHAR_EMPTY

**Message:** `Line %d: '' er bhitore ekta okkhor dao.`

**Condition:** A character literal with nothing inside `''`.

```bangalish

okkhor c = '';

```



### 47. MSG_ERR_CHAR_TOO_LONG

**Message:** `Line %d: '' er bhitore ekta okkhor-i rakha jabe.`

**Suggestion:** `Onek okkhor holo "lekha" bebohar koro.`

**Condition:** A character literal containing more than one character.

```bangalish

okkhor c = 'ab';

```



### 48. MSG_ERR_CHAR_UNTERM

**Message:** `Line %d: okkhor er ses e ' nai.`

**Condition:** A character literal that is not closed before the end of the line.

```bangalish

okkhor c = 'a

```



### 49. MSG_ERR_BAD_ESCAPE

**Message:** `Line %d: "\\%c" chena jay na.`

**Suggestion:** `\n \t \r \\ \' \0 cholbe.`

**Condition:** An unrecognized escape sequence in a character or string literal.

```bangalish

okkhor c = '\q';

```



---



## v2.1 — `okkhor` semantic errors



### 50. MSG_ERR_ASSIGN_STR_TO_CHAR

**Message:** `Line %d: "okkhor"-e "lekha" rakha jabe na.`

**Suggestion:** `Ekta okkhor '...' likho.`

**Condition:** A `lekha` value assigned to an `okkhor` variable.

```bangalish

okkhor c = "hi";

```



### 51. MSG_ERR_ASSIGN_CHAR_TO_STR

**Message:** `Line %d: "lekha"-te "okkhor" rakha jabe na.`

**Condition:** An `okkhor` value assigned to a `lekha` variable.

```bangalish

lekha s = 'a';

```



### 52. MSG_ERR_CHAR_FLOAT_MIX

**Message:** `Line %d: "okkhor" ar "doshomik" mesano jabe na.`

**Condition:** An `okkhor` and a `doshomik` used together in an expression or assignment.

```bangalish

doshomik d = 'a';

okkhor c = 3.5;

```



---



## v2.1 — `.ghor(n)` print precision errors



### 53. MSG_ERR_GHOR_TYPE

**Message:** `Line %d: "ghor()" shudhu "doshomik" er upor kaj kore.`

**Condition:** `.ghor(n)` applied to a non-`doshomik` expression (`shongkha`, `okkhor`, `lekha`).

```bangalish

shongkha n = 5;

dekhao(n.ghor(2));

```



### 54. MSG_ERR_GHOR_RANGE

**Message:** `Line %d: "ghor()" e 0 theke 17 er moddhe shongkha dao.`

**Condition:** The precision argument is outside the range 0–17.

```bangalish

dekhao(pi.ghor(18));

```



### 55. MSG_ERR_GHOR_ARG

**Message:** `Line %d: "ghor()" e shudhu shongkha likho, variable na.`

**Condition:** The argument to `.ghor()` is not an integer literal (e.g. it is a variable).

```bangalish

dekhao(pi.ghor(n));

```



### 56. MSG_ERR_GHOR_PLACE

**Message:** `Line %d: "ghor()" shudhu "dekhao()" er bhitore cholbe.`

**Condition:** `.ghor(n)` used outside of a `dekhao` argument (in assignment, condition, return, etc.).

```bangalish

doshomik y = x.ghor(2);

jodi (x.ghor(2) > 1) { }

ferot x.ghor(2);

```



### 57. MSG_ERR_GHOR_CHAIN

**Message:** `Line %d: "ghor()" ekbar-i lekha jabe.`

**Condition:** `.ghor(n)` chained onto another `.ghor(n)`.

```bangalish

dekhao(x.ghor(2).ghor(3));

```



---



## Type cast errors



### 58. MSG_ERR_CAST_STR

**Message:** `Line %d: "lekha" er type bodlano (cast) jabe na.`

**Suggestion:** `Cast shudhu shongkha, doshomik ar okkhor er moddhe cholbe.`

**Condition:** Casting to `lekha`, or casting a `lekha` value to another type.

```bangalish

shongkha x = (shongkha) "12";

```



### 59. MSG_ERR_CAST_PTR

**Message:** `Line %d: pointer er type bodlano (cast) jabe na.`

**Condition:** The operand of a cast is a pointer.

```bangalish

shongkha n = (shongkha) p;

```



---



## v2 — `kagu` tool messages (bilingual)



These come from `compiler/cli/`, not from the compiler core. They describe system problems the student may need to search the web about, so they carry an English line as well.



### K1 — no C compiler

```

kagu: C compiler paoa jay nai. gcc install koro.

      (No C compiler found. Please install gcc.)

      Ubuntu : sudo apt install build-essential

      Windows: install MSYS2 or MinGW-w64

      macOS  : xcode-select --install

Ba C compiler chara cholate: kagu run --interp file.bnl

```

Exit code 3.



### K2 — file not found

```

kagu: "hello.bnl" khuje pawa jay nai. (File not found.)

```

Exit code 2.



### K3 — wrong extension

```

kagu: file ta ".bnl" hote hobe. (Expected a .bnl file.)

```

Exit code 2.



### K4 — generated C rejected by the C compiler

```

kagu: bhitorer bug — banano C code compile hoy nai.

      (Internal bug: the generated C did not compile.)

      C file rakha holo: /tmp/kagu-4821-1/prog.c

      Ei file ta niye issue report koro.

```

Exit code 4. This is never the student's fault. Keep the temp file and print the path.



### K5 — compile errors found

```

--- bhul (3) ---

Line 4:12  ";" missing.

           Line ses korte semicolon (;) dao.

Line 7:3   "total" declare kora hoy nai.

Line 9:15  "talika" er index 7 nai (sorbochho 5).

```

Exit code 1. Column is shown; colour is used unless `--no-color` or output is not a terminal.


