/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: scanner.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Scanner
 */

#include "scanner.h"
#include "dynstr.h"
#include "error.h"
#include "token.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
  ST_START,           // default state
  ST_IDENT,           // reading an identifier/kw
  ST_IDENT_SEP_START, // _ at the start
  ST_AT_LABEL,        // @<label>
  ST_EQUAL,           // == or =
  ST_LESS,            // < or <=
  ST_GREATER,         // > or >=
  ST_NOT,             // !
  ST_INT_LIT,
  ST_INT_LIT_ZERO, // leading zero, either ends up as double or errors
  ST_INT_LIT_SEP,
  ST_ZERO_LEAD,     // 0 + other digits, must end as double (007.5)
  ST_ZERO_LEAD_SEP, // ^ but inside a separator (0_1.5)
  ST_DOT,
  ST_DEC_START,
  ST_DEC,
  ST_DEC_SEP,
  ST_EXP,
  ST_EXP_SIGN,
  ST_DOUBLE_SUFFIX,
  ST_EXP_SEP,
  ST_EXP_VAL,
  ST_AT_LABEL_START, // @<ident>
  ST_SLASH,          // /
  ST_LINE,           // single-line comment
  ST_BLOCK,          // block comments
  ST_BLOCK_STAR,
  ST_BLOCK_SLASH,
  ST_BLOCK_END,
  ST_BLOCK_END_SLASH, // slash after a block comment
  ST_STRING,          // inside "..."
  ST_STRING_BACKSL,   // after '\' inside "..."
  ST_STRING_FIRSTQ,   // after the opening "
  ST_STRING_SECONDQ,  // after ""
  ST_ML_STRING,       // inside """..."""
  ST_ML_Q1,           // one " seen inside """
  ST_ML_Q2,           // two "
  ST_ML_Q3,           // three or more ",
  ST_AND,
  ST_OR,
} ScannerState;

void scanner_init(Scanner *scanner, FILE *input) {
  scanner->input = input;
  scanner->line = 1;
  scanner->atLineStart = true;
  scanner->emittedAny = false;
  scanner->pendingEol = false;
  scanner->eolLine = 0;
  scanner->hasHeld = false;

  // indentation related
  scanner->lineIndentation = 0;
  scanner->lineHasTab = false;
  scanner->indentStack[0] = 0;
  scanner->indentTop = 0;
  scanner->pendingDedents = 0;
  scanner->pendingIndent = false;
  scanner->inContinuation = false;
  scanner->lineIndentation = 0;
  scanner->parenDepth = 0;
  scanner->pendingDot = false;

  token_init(&scanner->held);
}

// returns -1 if EOF
static int get_char(Scanner *scanner) {
  int next = getc(scanner->input);
  if (next == '\n')
    scanner->line++;
  return next;
}

static void unget_char(Scanner *scanner, int c) {
  if (c == '\n')
    scanner->line--;
  ungetc(c, scanner->input);
}

static ErrorCode emit(Token *tok, TokenType type) {
  tok->type = type;
  return ERR_OK;
}

// AI: keyword table generated with Claude, prompt: "can you help me with the
// table of keywords"
static const Keyword KEYWORDS[] = {
    {"def", TOK_KW_DEF},
    {"do", TOK_KW_DO},
    {"Double", TOK_KW_DOUBLE},
    {"else", TOK_KW_ELSE},
    {"if", TOK_KW_IF},
    {"import", TOK_KW_IMPORT},
    {"Int", TOK_KW_INT},
    {"return", TOK_KW_RETURN},
    {"String", TOK_KW_STRING},
    {"then", TOK_KW_THEN},
    {"Unit", TOK_KW_UNIT},
    {"val", TOK_KW_VAL},
    {"var", TOK_KW_VAR},
    {"while", TOK_KW_WHILE},
    // extensions
    {"Boolean", TOK_KW_BOOLEAN},
    {"case", TOK_KW_RESERVED},
    {"class", TOK_KW_RESERVED},
    {"for", TOK_KW_FOR},
    {"List", TOK_KW_RESERVED},
    {"match", TOK_KW_RESERVED},
    {"type", TOK_KW_RESERVED},
    // booleans (even though they're not really keywords)
    {"true", TOK_BOOL_LIT},
    {"false", TOK_BOOL_LIT},
};

static TokenType keyword_or_ident(const char *word) {
  for (size_t i = 0; i < sizeof KEYWORDS / sizeof KEYWORDS[0]; i++) {
    if (strcmp(word, KEYWORDS[i].word) == 0)
      return KEYWORDS[i].type;
  }
  return TOK_ID;
}

static int64_t parse_int(const char *lexeme) {
  return strtoll(lexeme, NULL, 10);
}

static double parse_double(const char *lexeme) { return strtod(lexeme, NULL); }

// prints "'$'" for printable characters, hex code format for the rest
static const char *describe_char(int c) {
  static char buf[16];
  if (isprint(c))
    snprintf(buf, sizeof buf, "'%c'", c);
  else
    snprintf(buf, sizeof buf, "0x%02X", (unsigned)c);
  return buf;
}

// AI generated macros: Claude Opus 5.5, prompt: "adjust scanner.c macros to use
// error.c"
#define FAIL(code, ...)                                                        \
  do {                                                                         \
    error_report((code), tok->line, __VA_ARGS__);                              \
    dynstr_free(&dynstr);                                                      \
    return (code);                                                             \
  } while (0)

// Appends or fails with error
#define APPEND(c)                                                              \
  do {                                                                         \
    if (!dynstr_append_char(&dynstr, (char)(c)))                               \
      FAIL(ERR_INTERNAL, "memory allocation failed internally");               \
  } while (0)

// Initializes dynstr or fails with error
#define START_LEXEME()                                                         \
  do {                                                                         \
    if (!dynstr_init(&dynstr))                                                 \
      FAIL(ERR_INTERNAL, "out of memory");                                     \
  } while (0)

/* !! Memory outside the state variable (deviations from a pure FSM) !!
 * - commentDepth: nesting depth of block comments (a finite automaton
 *   can't count "infinite" nesting)
 * - sawNewLine: whether the current block comment spans lines (would
 *   otherwise double the block-comment states and make it less readable)
 * - indent / sawTab: leading spaces of the line and whether it contained a
 *   tab; only counted when scanner->atLineStart (set by scanner_next)
 * The INDENT/DEDENT logic itself lives in scanner_next, not in this FSM.
 */
static ErrorCode scanner_raw(Scanner *scanner, Token *tok) {
  DynStr dynstr = {0};
  ScannerState state = ST_START;

  int commentDepth = 0;
  bool sawNewLine = false;
  int indent = 0;
  bool sawTab = false;
  // whether to count whitespace
  bool counting = scanner->atLineStart || scanner->inContinuation;
  token_init(tok);

  // the DOT owed after an INT in "5.toString" (see ST_DEC_START)
  if (scanner->pendingDot) {
    scanner->pendingDot = false;
    tok->line = scanner->line;
    return emit(tok, TOK_DOT);
  }

  while (true) {
    int c = get_char(scanner);
    switch (state) {
    case ST_START: {
      if (c == ' ') {
        if (counting)
          indent++;
        break;
      }
      if (c == '\t') {
        if (counting)
          sawTab = true;
        break;
      }
      // here a char cannot be a space or tab anymore
      // stop counting indentation and store vals
      if (counting) {
        counting = false;
        scanner->lineIndentation = indent;
        scanner->lineHasTab = sawTab;
      }
      tok->line = scanner->line;
      switch (c) {
      case EOF:
        return emit(tok, TOK_EOF);
      case '\n':
        tok->line -= 1;
        return emit(tok, TOK_EOL);
      case '(':
        return emit(tok, TOK_LPAREN);
      case ')':
        return emit(tok, TOK_RPAREN);
      case ':':
        return emit(tok, TOK_COLON);
      case ',':
        return emit(tok, TOK_COMMA);
      case ';':
        return emit(tok, TOK_SEMI);
      case '+':
        return emit(tok, TOK_PLUS);
      case '-':
        return emit(tok, TOK_MINUS);
      case '*':
        return emit(tok, TOK_STAR);
      case '@': {
        // so that it's ready to use once we hop into ST_AT_LABEL
        START_LEXEME();
        state = ST_AT_LABEL_START;
        break;
      }
      case '=':
        state = ST_EQUAL;
        break;
      case '<':
        state = ST_LESS;
        break;
      case '>':
        state = ST_GREATER;
        break;
      case '!':
        state = ST_NOT;
        break;
      case '0':
        START_LEXEME();
        APPEND(c);
        state = ST_INT_LIT_ZERO;
        break;
      case '.':
        state = ST_DOT;
        break;
      case '_':
        START_LEXEME();
        APPEND(c);
        state = ST_IDENT_SEP_START;
        break;
      case '/':
        state = ST_SLASH;
        break;
      case '"':
        START_LEXEME();
        state = ST_STRING_FIRSTQ;
        break;
      case '&':
        state = ST_AND;
        break;
      case '|':
        state = ST_OR;
        break;
      default: {
        START_LEXEME();
        APPEND(c);
        if (isdigit(c)) {
          // [1-9]
          state = ST_INT_LIT;
          break;
        }
        if (isalpha(c)) {
          state = ST_IDENT;
          break;
        }
        FAIL(ERR_LEXICAL, "unexpected character %s", describe_char(c));
      }
      }
      break;
    }
    case ST_AT_LABEL: {
      if (isalnum(c) || c == '_') {
        APPEND(c);
        break;
      } else {
        unget_char(scanner, c);
        tok->lexeme = dynstr.data;
        return emit(tok, TOK_AT_LABEL);
      }
      break;
    }
    case ST_AT_LABEL_START: {
      if (isalpha(c) || c == '_') {
        APPEND(c);
        state = ST_AT_LABEL;
        break;
      } else {
        FAIL(ERR_LEXICAL,
             "'@' must be directly followed by an identifier, e.g. @main");
      }
      break;
    }
    case ST_EQUAL: {
      if (c == '=')
        return emit(tok, TOK_EQ);
      if (c == '>') {
        return emit(tok, TOK_ARROW);
      }
      // is just an assignment
      unget_char(scanner, c);
      return emit(tok, TOK_ASSIGN);
    }
    case ST_LESS: {
      if (c == '=')
        // <=
        return emit(tok, TOK_LE);
      if (c == '-')
        return emit(tok, TOK_LARROW);
      unget_char(scanner, c);
      return emit(tok, TOK_LT);
    }
    case ST_GREATER: {
      if (c == '=') {
        // >=
        return emit(tok, TOK_GE);
      }
      unget_char(scanner, c);
      return emit(tok, TOK_GT);
    }
    case ST_NOT: {
      if (c == '=') {
        // !=
        return emit(tok, TOK_NE);
      }
      unget_char(scanner, c);
      return emit(tok, TOK_NOT);
    }
    case ST_IDENT: {
      if (isalnum(c) || c == '_') {
        APPEND(c);
        break;
      } else {
        unget_char(scanner, c);
        TokenType type = keyword_or_ident(dynstr.data);
        // read the value before the lexeme is freed
        if (type == TOK_BOOL_LIT)
          tok->boolVal = strcmp(dynstr.data, "true") == 0;
        if (type == TOK_ID)
          tok->lexeme = dynstr.data;
        else
          dynstr_free(&dynstr);
        return emit(tok, type);
      }
    }
    case ST_IDENT_SEP_START: {
      if (isalnum(c) || c == '_') {
        APPEND(c);
        state = ST_IDENT;
        break;
      }
      // underscore alone
      unget_char(scanner, c);
      dynstr_free(&dynstr);
      return emit(tok, TOK_UNDERSCORE);
    }
    case ST_INT_LIT: {
      if (isdigit(c)) {
        APPEND(c);
      } else if (c == '_') {
        state = ST_INT_LIT_SEP;
      } else if (c == 'e' || c == 'E') {
        APPEND(c);
        state = ST_EXP;
      } else if (c == 'd' || c == 'D') {
        state = ST_DOUBLE_SUFFIX;
      } else if (c == '.') {
        APPEND(c);
        state = ST_DEC_START;
      } else {
        unget_char(scanner, c);
        tok->intVal = parse_int(dynstr.data);
        dynstr_free(&dynstr);
        return emit(tok, TOK_INT_LIT);
      }
      break;
    }
    case ST_INT_LIT_ZERO: {
      if (c == '.') {
        APPEND(c);
        state = ST_DEC_START;
        break;
      }
      if (c == 'e' || c == 'E') {
        APPEND(c);
        state = ST_EXP;
        break;
      }
      if (isdigit(c)) {
        APPEND(c);
        state = ST_ZERO_LEAD;
        break;
      }
      if (c == '_') {
        state = ST_ZERO_LEAD_SEP;
        break;
      }
      if (c == 'D' || c == 'd') {
        state = ST_DOUBLE_SUFFIX;
        break;
      }
      dynstr_free(&dynstr);
      unget_char(scanner, c);
      return emit(tok, TOK_INT_LIT);
    }
    case ST_ZERO_LEAD: {
      if (isdigit(c)) {
        APPEND(c);
        break;
      }
      if (c == '_') {
        state = ST_ZERO_LEAD_SEP;
        break;
      }
      if (c == '.') {
        APPEND(c);
        state = ST_DEC_START;
        break;
      }
      if (c == 'e' || c == 'E') {
        APPEND(c);
        state = ST_EXP;
        break;
      }
      if (c == 'd' || c == 'D') {
        state = ST_DOUBLE_SUFFIX;
        break;
      }
      // ended without becoming a double; int with a leading zero
      FAIL(ERR_LEXICAL, "integer cannot start with '0'");
    }
    case ST_ZERO_LEAD_SEP: {
      if (c == '_')
        break;
      if (isdigit(c)) {
        APPEND(c);
        state = ST_ZERO_LEAD;
        break;
      }
      FAIL(ERR_LEXICAL, "'_' in a number must be between digits");
    }
    case ST_INT_LIT_SEP: {
      if (c == '_')
        break;
      if (isdigit(c)) {
        APPEND(c);
        state = ST_INT_LIT;
        break;
      }
      // something else follows the underscore/s
      FAIL(ERR_LEXICAL, "'_' in a number must be between digits");
    }
    case ST_DOT: {
      if (isdigit(c)) {
        if (!dynstr_init(&dynstr)) {
          return ERR_INTERNAL;
        }
        APPEND('.');
        APPEND(c);
        state = ST_DEC;
        break;
      }
      unget_char(scanner, c);
      return emit(tok, TOK_DOT);
    }
    case ST_DEC_START: {
      if (isdigit(c)) {
        APPEND(c);
        state = ST_DEC;
        break;
      }
      // VALMEM: "5.toString" is INT DOT ID, not a broken double
      if (isalpha(c)) {
        // lexeme is "<digits>.", "007." is still an int with a leading zero
        if (dynstr.data[0] == '0' && dynstr.data[1] != '.')
          FAIL(ERR_LEXICAL, "integer cannot start with '0'");
        unget_char(scanner, c);
        tok->intVal = parse_int(dynstr.data); // strtoll stops at the dot
        dynstr_free(&dynstr);
        scanner->pendingDot = true;
        return emit(tok, TOK_INT_LIT);
      }
      FAIL(ERR_LEXICAL, "expected a digit after '.'");
    }
    case ST_DEC: {
      if (isdigit(c)) {
        APPEND(c);
        break;
      }
      if (c == '_') {
        state = ST_DEC_SEP;
        break;
      }
      if (c == 'e' || c == 'E') {
        APPEND(c);
        state = ST_EXP;
        break;
      }
      if (c == 'd' || c == 'D') {
        state = ST_DOUBLE_SUFFIX;
        break;
      }
      unget_char(scanner, c);
      tok->dblVal = parse_double(dynstr.data);
      dynstr_free(&dynstr);
      return emit(tok, TOK_DOUBLE_LIT);
    }
    case ST_DEC_SEP: {
      if (c == '_')
        break;
      if (isdigit(c)) {
        APPEND(c);
        state = ST_DEC;
        break;
      }
      FAIL(ERR_LEXICAL, "invalid character in a number literal");
    }
    case ST_EXP: {
      if (c == '+' || c == '-') {
        APPEND(c);
        state = ST_EXP_SIGN;
        break;
      }
      if (isdigit(c)) {
        APPEND(c);
        state = ST_EXP_VAL;
        break;
      }
      FAIL(ERR_LEXICAL, "expected a digit in the exponent");
    }
    case ST_EXP_SIGN: {
      if (isdigit(c)) {
        APPEND(c);
        state = ST_EXP_VAL;
        break;
      }
      FAIL(ERR_LEXICAL, "expected a digit in the exponent");
    }
    case ST_EXP_VAL: {
      if (isdigit(c)) {
        APPEND(c);
        break;
      }
      if (c == '_') {
        state = ST_EXP_SEP;
        break;
      }
      if (c == 'd' || c == 'D') {
        state = ST_DOUBLE_SUFFIX;
        break;
      }
      unget_char(scanner, c);
      tok->dblVal = parse_double(dynstr.data);
      dynstr_free(&dynstr);
      return emit(tok, TOK_DOUBLE_LIT);
    }
    case ST_EXP_SEP: {
      if (c == '_')
        break;
      if (isdigit(c)) {
        APPEND(c);
        state = ST_EXP_VAL;
        break;
      }
      FAIL(ERR_LEXICAL, "'_' in a number must be between digits");
    }
    case ST_DOUBLE_SUFFIX: {
      if (isalnum(c) || c == '_') {
        FAIL(ERR_LEXICAL, "invalid character after the 'd' suffix");
      }
      unget_char(scanner, c);
      tok->dblVal = parse_double(dynstr.data);
      dynstr_free(&dynstr);
      return emit(tok, TOK_DOUBLE_LIT);
    }
    case ST_SLASH: {
      switch (c) {
      case '/': {
        state = ST_LINE;
        break;
      }
      case '*': {
        commentDepth = 1;
        sawNewLine = false; // reset vars
        state = ST_BLOCK;
        break;
      }
      default: {
        unget_char(scanner, c);
        return emit(tok, TOK_SLASH);
      }
      }
      break;
    }
    case ST_LINE: {
      if (c == '\n' || c == EOF) {
        unget_char(scanner, c);
        state = ST_START;
        break;
      }
      // accepts anything else, stays in ST_LINE
      break;
    }
    case ST_BLOCK: {
      if (c == '*') {
        state = ST_BLOCK_STAR;
        break;
      }
      if (c == '/') {
        state = ST_BLOCK_SLASH;
        break;
      }
      if (c == '\n') {
        sawNewLine = true;
        break;
      }
      if (c == EOF) {
        FAIL(ERR_LEXICAL, "unterminated block comment");
      }
      break;
    }
    case ST_BLOCK_STAR: {
      if (c == '/') {
        commentDepth--;
        if (commentDepth != 0) {
          state = ST_BLOCK;
          break;
        }
        if (sawNewLine) {
          state = ST_BLOCK_END;
        } else {
          state = ST_START;
        }
        break;
      }
      if (c == '*') {
        break;
      }
      if (c == '\n') {
        sawNewLine = true;
        state = ST_BLOCK;
        break;
      }
      if (c == EOF) {
        FAIL(ERR_LEXICAL, "unterminated block comment");
      }
      state = ST_BLOCK;
      break;
    }
    case ST_BLOCK_END: {
      if (c == ' ')
        break;
      if (c == '\n') {
        return emit(tok, TOK_EOL);
      }
      if (c == '/') {
        state = ST_BLOCK_END_SLASH;
        break;
      }
      if (c == '\t') {
        break; // keep state, whitespace is allowed
      }
      if (c == EOF) {
        unget_char(scanner, c);
        return emit(tok, TOK_EOL);
      }
      FAIL(ERR_LEXICAL,
           "only whitespace or a comment may follow a multi-line comment");
    }
    case ST_BLOCK_SLASH: {
      switch (c) {
      case '*': {
        commentDepth++;
        state = ST_BLOCK;
        break;
      }
      case '/': {
        break; // accept
      }
      case '\n': {
        sawNewLine = true;
        state = ST_BLOCK;
        break;
      }
      case EOF: {
        FAIL(ERR_LEXICAL, "unterminated block comment");
      }
      default: {
        state = ST_BLOCK;
        break;
      }
      }
      break;
    }
    case ST_BLOCK_END_SLASH: {
      if (c == '/') {
        state = ST_LINE; // line comm
        break;
      }
      // it's a /, so it has to be error, since only
      // whitespace is allowed after a block comment
      FAIL(ERR_LEXICAL,
           "only whitespace or a comment may follow a multi-line comment");
    }
    case ST_STRING: {
      switch (c) {
      case '"': {
        tok->lexeme = dynstr.data;
        return emit(tok, TOK_STRING_LIT);
      }
      case '\\': {
        state = ST_STRING_BACKSL;
        break;
      }
      case '\n': {
        // a real newline, not allowed
        FAIL(ERR_LEXICAL, "newline in string literal (use \\n or \"\"\")");
      }
      case EOF: {
        FAIL(ERR_LEXICAL, "unterminated string");
      }
      default: {
        // stay
        APPEND(c);
        break;
      }
      }
      break;
    }
    case ST_STRING_BACKSL: {
      switch (c) {
      case '\\': {
        APPEND('\\');
        state = ST_STRING;
        break;
      }
      case '"': {
        APPEND('"');
        state = ST_STRING;
        break;
      }
      case 'n': {
        APPEND('\n');
        state = ST_STRING;
        break;
      }
      case 'r': {
        APPEND('\r');
        state = ST_STRING;
        break;
      }
      case 't': {
        APPEND('\t');
        state = ST_STRING;
        break;
      }
      case EOF: {
        FAIL(ERR_LEXICAL, "unterminated string");
      }
      default: {
        FAIL(ERR_LEXICAL, "unknown escape sequence '\\%c'", c);
      }
      }
      break;
    }
    case ST_STRING_FIRSTQ: {
      if (c == '"') {
        state = ST_STRING_SECONDQ;
        break;
      }
      // not a second quote: a normal string
      unget_char(scanner, c);
      state = ST_STRING;
      break;
    }
    case ST_STRING_SECONDQ: {
      if (c == '"') {
        state = ST_ML_STRING;
        break;
      }
      // just "", empty string
      unget_char(scanner, c);
      tok->lexeme = dynstr.data;
      return emit(tok, TOK_STRING_LIT);
    }
    case ST_ML_STRING: {
      if (c == EOF)
        FAIL(ERR_LEXICAL, "unterminated string");
      if (c == '"') {
        state = ST_ML_Q1;
        break;
      }
      APPEND(c);
      break;
    }
    case ST_ML_Q1: {
      if (c == EOF)
        FAIL(ERR_LEXICAL, "unterminated string");
      if (c == '"') {
        state = ST_ML_Q2;
        break;
      }
      APPEND('"');
      APPEND(c);
      state = ST_ML_STRING;
      break;
    }
    case ST_ML_Q2: {
      if (c == EOF)
        FAIL(ERR_LEXICAL, "unterminated string");
      if (c == '"') {
        state = ST_ML_Q3;
        break;
      }
      APPEND('"');
      APPEND('"');
      APPEND(c);
      state = ST_ML_STRING;
      break;
    }
    case ST_ML_Q3: {
      if (c == '"') {
        APPEND('"'); // run longer than 3, the "oldest" quote is content
        break;
      }
      // the last three quotes closed the string, c (even EOF) belongs to the
      // next token
      unget_char(scanner, c);
      tok->lexeme = dynstr.data;
      return emit(tok, TOK_STRING_LIT);
    }
    case ST_AND: {
      if (c == '&') {
        return emit(tok, TOK_AND);
      }
      error_report(ERR_LEXICAL, tok->line, "expected &&, got &");
      return ERR_LEXICAL;
    }
    case ST_OR: {
      if (c == '|') {
        return emit(tok, TOK_OR);
      }
      error_report(ERR_LEXICAL, tok->line, "expected ||, got |");
      return ERR_LEXICAL;
    }
    default:
      FAIL(ERR_INTERNAL, "scanner reached an unknown state");
    }
  }
}
#undef APPEND
#undef FAIL
#undef START_LEXEME

ErrorCode scanner_next(Scanner *scanner, Token *tok) {
  token_init(tok);
  if (scanner->pendingEol) {
    // eol pending, emit it
    scanner->pendingEol = false;
    tok->line = scanner->eolLine;
    emit(tok, TOK_EOL);
    return ERR_OK;
  }
  if (scanner->pendingDedents > 0) {
    scanner->pendingDedents--;
    token_init(tok);
    tok->type = TOK_DEDENT;
    tok->line = scanner->held.line;
    return ERR_OK;
  }
  if (scanner->pendingIndent) {
    scanner->pendingIndent = false;
    token_init(tok);
    tok->type = TOK_INDENT;
    tok->line = scanner->held.line;
    return ERR_OK;
  }
  if (scanner->hasHeld) {
    // emits the 'held' token
    scanner->hasHeld = false;
    *tok = scanner->held;
    return ERR_OK;
  }

  while (true) {
    ErrorCode err = scanner_raw(scanner, tok);
    if (err != ERR_OK)
      return err;

    if (tok->type == TOK_EOL) {
      if (scanner->parenDepth > 0) {
        // newline inside parens is whitespace, no EOL
        scanner->inContinuation = true;
        continue;
      }
      if (!scanner->atLineStart) { // first newline of a run, remember its line
        scanner->atLineStart = true;
        scanner->eolLine = tok->line;
      }
      continue; // swallow it for now
    }

    // first token of a continuation line (inside parens), must be indented
    // deeper than the logical line it belongs to
    if (scanner->inContinuation) {
      scanner->inContinuation = false;
      if (tok->type != TOK_EOF && scanner->lineHasTab) {
        error_report(ERR_SYNTAX, tok->line, "tab used for indentation");
        token_free(tok);
        return ERR_SYNTAX;
      }
      if (tok->type != TOK_EOF &&
          scanner->lineIndentation <=
              scanner->indentStack[scanner->indentTop]) {
        error_report(
            ERR_SYNTAX, tok->line,
            "line inside parentheses must be indented more than its statement");
        token_free(tok);
        return ERR_SYNTAX;
      }
      tok->afterNewline = true; // first token after a newline inside parens
    }

    // track paren depth
    if (tok->type == TOK_LPAREN) {
      scanner->parenDepth++;
      // cap it at 0
    } else if (tok->type == TOK_RPAREN && scanner->parenDepth > 0) {
      scanner->parenDepth--;
    }

    // a real token (or EOF)
    bool isLineStart = scanner->atLineStart;
    bool needEol = scanner->atLineStart && scanner->emittedAny;
    scanner->atLineStart = false;
    scanner->emittedAny = true;

    // handles indentation, either at EOF or a newline
    if (tok->type == TOK_EOF) {
      scanner->pendingDedents = scanner->indentTop; // one DEDENT per open block
      scanner->indentTop = 0;
    } else if (isLineStart) {
      // first real token of a line, check indentation
      // first, a line cannot begin with a leading tab
      if (scanner->lineHasTab) {
        error_report(ERR_LEXICAL, tok->line, "tab used for indentation");
        token_free(tok);
        return ERR_LEXICAL;
      }
      int cur = scanner->lineIndentation;
      int top = scanner->indentStack[scanner->indentTop];
      if (cur > top) {
        // deeper than before, new block
        if (scanner->indentTop + 1 >= INDENT_STACK_MAX) {
          error_report(ERR_LEXICAL, tok->line, "too many nested blocks");
          token_free(tok);
          return ERR_LEXICAL;
        }
        scanner->indentTop++;
        scanner->indentStack[scanner->indentTop] = cur; // store the indent
        scanner->pendingIndent = true;
      } else if (cur < top) {
        // shallower, close blocks until we reach this line's level
        while (scanner->indentTop > 0 &&
               scanner->indentStack[scanner->indentTop] > cur) {
          scanner->indentTop--;      // shift the "pointer" to the top index
          scanner->pendingDedents++; // and mark as pending dedent to be emitted
        }
        if (scanner->indentStack[scanner->indentTop] != cur) {
          error_report(ERR_LEXICAL, tok->line,
                       "dedent does not match any outer indentation level");
          token_free(tok);
          return ERR_LEXICAL; // dedent to a level that was never opened
        }
      }
    }
    if (needEol || scanner->pendingIndent || scanner->pendingDedents > 0) {
      // something must come out before this token, store it
      scanner->held = *tok;
      scanner->hasHeld = true;
      scanner->pendingEol = needEol;
      return scanner_next(scanner, tok); // returns the first owed item
    }
    return ERR_OK;
  }
}