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
  ST_START,                  // default state
  ST_IDENT,                  // reading an identifier/kw
  ST_IDENT_UNDERSCORE_START, // _ at the start
  ST_AT_LABEL,               // @<label>
  ST_EQUAL,                  // == or =
  ST_LESS,                   // < or <=
  ST_GREATER,                // > or >=
  ST_NOT,                    // !
  ST_INT_LIT,
  ST_INT_LIT_ZERO, // leading zero, either ends up as double or errors
  ST_INT_LIT_SEP,
  ST_DOUBLE_LIT,
} ScannerState;

void scanner_init(Scanner *scanner, FILE *input) {
  scanner->input = input;
  scanner->line = 1;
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

static bool append_or_free(DynStr *str, int c) {
  if (dynstr_append_char(str, (char)c))
    return true;
  dynstr_free(str);
  return false;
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
    {"Boolean", TOK_KW_RESERVED},
    {"case", TOK_KW_RESERVED},
    {"class", TOK_KW_RESERVED},
    {"extension", TOK_KW_RESERVED},
    {"for", TOK_KW_RESERVED},
    {"List", TOK_KW_RESERVED},
    {"match", TOK_KW_RESERVED},
    {"type", TOK_KW_RESERVED},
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

ErrorCode scanner_next(Scanner *scanner, Token *tok) {
  // only initialized when we need it
  DynStr dynstr;
  ScannerState state = ST_START;

  token_init(tok);

  while (true) {
    int c = get_char(scanner);
    switch (state) {
    case ST_START: {
      if (c == ' ')
        break;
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
        if (!dynstr_init(&dynstr)) {
          return ERR_INTERNAL;
        }
        state = ST_AT_LABEL;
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
      default: {
        if (isalpha(c) || c == '_' || isdigit(c)) {
          if (!dynstr_init(&dynstr)) {
            return ERR_INTERNAL;
          }
          if (!append_or_free(&dynstr, c)) { // the first char goes in here
            return ERR_INTERNAL;
          }
          if (c == '0') {
            state = ST_INT_LIT_ZERO;
          } else if (isdigit(c)) {
            state = ST_INT_LIT;
          } else if (c == '_') {
            state = ST_IDENT_UNDERSCORE_START;
          } else {
            state = ST_IDENT;
          }
          break;
        }
        return ERR_LEXICAL;
      }
      }
      break;
    }
    case ST_AT_LABEL: {
      if (isalnum(c) || c == '_') {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        break;
      } else {
        unget_char(scanner, c);
        tok->lexeme = dynstr.data;
        return emit(tok, TOK_AT_LABEL);
      }
      break;
    }
    case ST_EQUAL: {
      if (c == '=')
        return emit(tok, TOK_EQ);
      // is just an assignment
      unget_char(scanner, c);
      return emit(tok, TOK_ASSIGN);
    }
    case ST_LESS: {
      if (c == '=')
        // <=
        return emit(tok, TOK_LE);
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
      return ERR_LEXICAL;
    }
    case ST_IDENT: {
      if (isalnum(c) || c == '_') {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        break;
      } else {
        unget_char(scanner, c);
        TokenType type = keyword_or_ident(dynstr.data);
        if (type == TOK_ID) {
          tok->lexeme = dynstr.data;
        } else {
          dynstr_free(&dynstr);
        }
        return emit(tok, type);
      }
      break;
    }
    case ST_IDENT_UNDERSCORE_START: {
      if (isalnum(c) || c == '_') {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        state = ST_IDENT;
        break;
      } else {
        unget_char(scanner, c);
        dynstr_free(&dynstr);
        return ERR_LEXICAL;
      }
    }
    case ST_INT_LIT: {
      if (isdigit(c)) {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        break;
      } else if (c == '_') {
        state = ST_INT_LIT_SEP;
      } else {
        unget_char(scanner, c);
        tok->int_val = parse_int(dynstr.data);
        dynstr_free(&dynstr);
        return emit(tok, TOK_INT_LIT);
      }

      break;
    }
    case ST_INT_LIT_ZERO: {
      if (c == '.' || c == 'e' || c == 'E') {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        state = ST_DOUBLE_LIT;
        break;
      }
      if (isdigit(c) || c == '_') {
        dynstr_free(&dynstr);
        return ERR_LEXICAL;
      }
      dynstr_free(&dynstr);
      unget_char(scanner, c);
      return emit(tok, TOK_INT_LIT);
    }
    case ST_INT_LIT_SEP: {
      if (c == '_')
        break;
      if (isdigit(c)) {
        if (!append_or_free(&dynstr, c))
          return ERR_INTERNAL;
        state = ST_INT_LIT;
        break;
      }
      // something else follows the underscore/s
      dynstr_free(&dynstr);
      return ERR_LEXICAL;
    }
    default:
      return ERR_INTERNAL;
    }
  }
}