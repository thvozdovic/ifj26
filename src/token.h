/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: token.h
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Token-related declarations
 */

#ifndef TOKEN_H
#define TOKEN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  /* default to make it easier to spot errors, shouldn't be ever produced */
  TOK_NONE,
  // input //
  TOK_EOL, // end of line
  TOK_EOF, // end of file

  // indentation
  TOK_INDENT, // up
  TOK_DEDENT, // down

  // keywords //
  TOK_KW_DEF,
  TOK_KW_DO,
  TOK_KW_DOUBLE,
  TOK_KW_ELSE,
  TOK_KW_IF,
  TOK_KW_IMPORT,
  TOK_KW_INT,
  TOK_KW_RETURN,
  TOK_KW_STRING,
  TOK_KW_THEN,
  TOK_KW_UNIT,
  TOK_KW_VAL,
  TOK_KW_VAR,
  TOK_KW_WHILE,
  TOK_KW_FOR,
  /**
   * to treat keywords from extensions as actual keywords even though none are
   * implemented yet
   * `Boolean, case, class, extension, for, List, match, type`
   */
  TOK_KW_RESERVED,

  // parentheses //
  TOK_LPAREN,
  TOK_RPAREN,

  // only used for @main, but scanner can produce other @<idef> tokens as well
  TOK_AT_LABEL,

  TOK_COLON,      // :
  TOK_ASSIGN,     // =
  TOK_DOT,        // .
  TOK_STAR,       // *
  TOK_COMMA,      // ,
  TOK_PLUS,       // +
  TOK_MINUS,      // -
  TOK_SLASH,      // /
  TOK_LT,         // <
  TOK_GT,         // >
  TOK_EQ,         // ==
  TOK_LE,         // <=
  TOK_GE,         // >=
  TOK_NE,         // !=
  TOK_SEMI,       // ;
  TOK_UNDERSCORE, // _
  TOK_ARROW,      // =>
  TOK_LARROW,     // <-

  TOK_ID, // identifier
  TOK_INT_LIT,
  TOK_DOUBLE_LIT,
  TOK_STRING_LIT,

} TokenType;

/***
 * Returns a readable name for token types
 */
const char *token_name(TokenType type);

typedef struct {
  TokenType type;
  char *lexeme;   // TOK_ID, TOK_STRING_LIT; NULL otherwise
  int64_t intVal; // TOK_INT_LIT
  double dblVal;  // TOK_DOUBLE_LIT
  int line;       // for errors

  /*
   * True if a newline inside parentheses came right before this token,
   * the parser uses it to allow a trailing comma only before a ')' on a new
   *line
   */
  bool afterNewline;
} Token;

void token_init(Token *token);

/**
 * Frees the token's lexeme. The token owns it, copy it (str_copy) if you
 * need the text after freeing the token.
 */
void token_free(Token *token);

typedef struct {
  const char *word;
  TokenType type;
} Keyword;

#endif
