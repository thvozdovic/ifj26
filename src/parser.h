/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: parser.h
 * Author: Tomáš Balog (xbalogt00)
 * Description: Parser declarations
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "error.h"
#include "scanner.h"
#include "token.h"

typedef struct {
  Scanner *scanner;
  Token cur;
} Parser;

/* Adds scanner to parser and reads the first token into `cur`.
 * Returns the scanner's error code (e.g. a lexical error on the first token).
 */
ErrorCode parser_init(Parser *p, Scanner *scanner);

/* Frees the lexeme of the current token. */
void parser_destroy(Parser *p);

/* Frees the current token and reads the next one into `cur`.
 * Returns the scanner's error code. */
ErrorCode parser_advance(Parser *p);

/* Moves the current token into `out` together with its lexeme and advances. */
ErrorCode parser_take(Parser *p, Token *out);

/* Checks that the current token has the given type and advances over it.
 * Otherwise reports error and returns ERR_SYNTAX. */
ErrorCode parser_expect(Parser *p, TokenType type);

/* Reports a syntax error with the given message and the current token type,
 * returns ERR_SYNTAX. */
ErrorCode parser_syntax_error(const Parser *p, const char *msg);

/* Parses the whole program (prolog and all function definitions).
 * On success stores the root, a NODE_BLOCK of NODE_FUNCDECL nodes, into *out.
 * On error returns the error code. */
ErrorCode parse_program(Parser *p, Node **out);

#endif
