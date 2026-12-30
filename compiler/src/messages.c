#include "messages.h"

const char *MSG_ERR_UNDECLARED = "Line %d: \"%s\" declare kora hoy nai.";
const char *MSG_SUGGEST_KEYWORD = "Tumi ki \"%s\" bolte cheyecho?";
const char *MSG_ERR_REDECLARED = "Line %d: \"%s\" agei declare kora hoyeche (line %d).";
const char *MSG_ERR_ASSIGN_STR_TO_NUM = "Line %d: \"shongkha\"-te \"lekha\" rakha jabe na.";
const char *MSG_ERR_ASSIGN_NUM_TO_STR = "Line %d: \"lekha\"-te \"shongkha\" rakha jabe na.";
const char *MSG_ERR_TYPE_MIX_STR = "Line %d: \"lekha\" er shathe onno data meshano jabe na.";
const char *MSG_ERR_COMPARE_STR = "Line %d: \"lekha\" diye shudhu \"==\" ba \"!=\" check kora jabe.";
const char *MSG_WARN_COND_JODI = "Line %d: \"jodi()\" er bhitore tulona (comparison) lagbe.";
const char *MSG_WARN_COND_JOTOKKHON = "Line %d: \"jotokkhon()\" er bhitore tulona (comparison) lagbe.";
const char *MSG_WARN_COND_CHALAO = "Line %d: \"chalao()\" er bhitore tulona (comparison) lagbe.";

const char *MSG_ERR_ARG_COUNT = "Line %d: \"%s\" e %d ta argument lage, tumi %d ta diyecho.";
const char *MSG_ERR_ARG_TYPE = "Line %d: \"%s\" er %d number argument e \"%s\" lagbe.";
const char *MSG_ERR_UNDEF_FUNC = "Line %d: \"%s\" naame kono kaj nai.";
const char *MSG_ERR_MISSING_RETURN = "Line %d: \"%s\" theke kichu ferot dewa hoy nai.";
const char *MSG_ERR_TOP_LEVEL_RETURN = "Line %d: \"ferot\" shudhu kaj (function) er bhitore dewa jabe.";
const char *MSG_ERR_EMPTY_RETURN = "Line %d: \"ferot\" er sathe kono man (value) dewa hoy nai.";
const char *MSG_ERR_BREAK_OUTSIDE_LOOP = "Line %d: \"thamo\" shudhu loop er bhitore kaj kore.";

const char *MSG_ERR_DIV_ZERO = "Line %d: shunno diye bhag kora jabe na.";
const char *MSG_ERR_LOOP_LIMIT = "Line %d: loop 1,000,000 barer beshi ghureche.";
const char *MSG_ERR_CALL_DEPTH = "Line %d: kaj (function) onak beshi bar call hoyeche.";

/* T-062: nao() tried to read but the supplied input string was exhausted */
const char *MSG_ERR_INPUT_EXHAUSTED = "Line %d: input ses hoye geche.";

const char *MSG_ERR_KEYWORD_AS_NAME = "Line %d: \"%s\" akta keyword, name hisebe kaj korbe na.";
const char *MSG_ERR_NOT_LVALUE = "Line %d: eikhane man rakha jabe na.";
const char *MSG_ERR_ASSIGN_IN_COND = "Line %d: shorto er bhitore \"=\" kaj kore na.";
const char *MSG_ERR_PREFIX_INCDEC = "Line %d: \"%s\" ta variable er pore lekho: i%s.";
const char *MSG_ERR_INC_TARGET = "Line %d: \"%s\" shudhu shongkha ba doshomik er upor kaj kore.";
const char *MSG_ERR_COMPOUND_TYPE = "Line %d: \"%s\" \"lekha\" er upor kaj kore na.";
const char *MSG_ERR_MOD_TYPE = "Line %d: \"%s\" operator shudhu shongkha type-er jonno projojjo.";

const char *MSG_ERR_ARRAY_SIZE = "Line %d: \"sorbochho()\" e 1 theke 10000 er moddhe shongkha dao.";
const char *MSG_ERR_ARRAY_STR = "Line %d: \"lekha\" er talika (array) v2 te nai.";
const char *MSG_ERR_INDEX_NOT_ARRAY = "Line %d: \"%s\" talika (array) na, tai [] kaj korbe na.";
const char *MSG_ERR_INDEX_TYPE = "Line %d: [] er bhitore shongkha lagbe.";
const char *MSG_ERR_INIT_COUNT = "Line %d: \"%s\" e %d ta man dhore, tumi %d ta diyecho.";
const char *MSG_ERR_INIT_TYPE = "Line %d: \"%s\" er talika te shudhu %s rakha jabe.";
const char *MSG_ERR_ARRAY_ASSIGN = "Line %d: puro talika ek shathe copy kora jabe na.";
const char *MSG_ERR_ARRAY_NAKED = "Line %d: \"%s\" er kon ghor ta chao? [] diye bolo.";
const char *MSG_ERR_ARRAY_PARAM_SIZE = "Line %d: parameter er \"sorbochho()\" khali rakho.";
const char *MSG_ERR_ARG_KIND = "Line %d: \"%s\" er %d number argument e talika lagbe.";
const char *MSG_ERR_LENGTH_PARAM = "Line %d: parameter er talika r \"lomba()\" jana jay na, n pathao.";
const char *MSG_ERR_LENGTH_NOT_ARRAY = "Line %d: \"lomba()\" shudhu talika (array) er upor kaj kore.";

const char *MSG_ERR_ADDR_NOT_LVALUE = "Line %d: \"erthikana()\" shudhu variable er upor kaj kore.";
const char *MSG_ERR_DEREF_NOT_PTR = "Line %d: \"%s\" pointer na, tai \"erman()\" kaj korbe na.";
const char *MSG_ERR_PTR_TYPE_MISMATCH = "Line %d: \"%s\" e shudhu \"%s\" er thikana rakha jabe.";
const char *MSG_ERR_PTR_ASSIGN_NUM = "Line %d: pointer e shongkha na, thikana rakha lage.";
const char *MSG_ERR_PTR_ARITH = "Line %d: pointer er upor jog-biyog v2 te nai.";
const char *MSG_ERR_PTR_COMPARE = "Line %d: pointer diye shudhu \"==\" ba \"!=\" kora jabe.";
const char *MSG_ERR_PTR_STR = "Line %d: \"lekha pointer\" v2 te nai.";
const char *MSG_ERR_DOT_TARGET = "Line %d: \".\" er pore erthikana(), erman(), lomba() ba ghor() lagbe.";
const char *MSG_ERR_NULL_TO_NONPTR = "Line %d: \"faka\" shudhu pointer e rakha jabe.";

/* T-113: runtime array bounds check (interpreter only) */
const char *MSG_RT_INDEX_OUT = "Line %d: \"%s\" er index %d nai (sorbochho %d).";
const char *MSG_RT_NULL_DEREF = "Line %d: pointer \"%s\" faka, man pawa jabe na.";
const char *MSG_RT_DEAD_DEREF = "Line %d: pointer ta ekhon r kono variable dekhacche na.";

/* T-160: character literals */
const char *MSG_ERR_CHAR_EMPTY = "Line %d: '' er bhitore ekta okkhor dao.";
const char *MSG_ERR_CHAR_TOO_LONG = "Line %d: '' er bhitore ekta okkhor-i rakha jabe.";
const char *MSG_SUGGEST_CHAR_TOO_LONG = "Onek okkhor holo \"lekha\" bebohar koro.";
const char *MSG_ERR_CHAR_UNTERM = "Line %d: okkhor er ses e ' nai.";
const char *MSG_ERR_BAD_ESCAPE = "Line %d: \"\\%c\" chena jay na.";
const char *MSG_SUGGEST_BAD_ESCAPE = "\\n \\t \\r \\\\ \\' \\0 cholbe.";

/* T-163: okkhor semantic errors */
const char *MSG_ERR_ASSIGN_STR_TO_CHAR = "Line %d: \"okkhor\"-e \"lekha\" rakha jabe na.";
const char *MSG_SUGGEST_ASSIGN_STR_TO_CHAR = "Ekta okkhor '...' likho.";
const char *MSG_ERR_ASSIGN_CHAR_TO_STR = "Line %d: \"lekha\"-te \"okkhor\" rakha jabe na.";
const char *MSG_ERR_CHAR_FLOAT_MIX = "Line %d: \"okkhor\" ar \"doshomik\" mesano jabe na.";

/* T-167: ghor precision errors */
const char *MSG_ERR_GHOR_ARG = "Line %d: \"ghor()\" e shudhu shongkha likho, variable na.";

/* T-168: ghor semantic errors */
const char *MSG_ERR_GHOR_TYPE = "Line %d: \"ghor()\" shudhu \"doshomik\" er upor kaj kore.";
const char *MSG_ERR_GHOR_RANGE = "Line %d: \"ghor()\" e 0 theke 17 er moddhe shongkha dao.";
const char *MSG_ERR_GHOR_PLACE = "Line %d: \"ghor()\" shudhu \"dekhao()\" er bhitore cholbe.";
const char *MSG_ERR_GHOR_CHAIN = "Line %d: \"ghor()\" ekbar-i lekha jabe.";

/* Explicit type cast errors */
const char *MSG_ERR_CAST_STR = "Line %d: \"lekha\" er type bodlano (cast) jabe na.";
const char *MSG_SUGGEST_CAST_STR = "Cast shudhu shongkha, doshomik ar okkhor er moddhe cholbe.";
const char *MSG_ERR_CAST_PTR = "Line %d: pointer er type bodlano (cast) jabe na.";
