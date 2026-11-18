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
#include <stdbool.h>

typedef struct {
  Scanner *scanner;
  Token cur;
} Parser;

ErrorCode parser_init(Parser *p, Scanner *scanner);

void parser_destroy(Parser *p);

ErrorCode parser_advance(Parser *p);

ErrorCode parser_take(Parser *p, Token *out);

bool parser_check(const Parser *p, TokenType type);

ErrorCode parser_expect(Parser *p, TokenType type);

ErrorCode parser_syntax_error(const Parser *p, const char *msg);

ErrorCode parse_program(Parser *p, Node **out);

ErrorCode eval_expression(Parser *p, Node **out);

#endif
