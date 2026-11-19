/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: precedence.h
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Handling expressions -> ast via a precedence table
 */

#ifndef PRECEDENCE_H
#define PRECEDENCE_H

#include "assert.h"
#include "ast.h"
#include "error.h"
#include "parser.h"
#include "token.h"

// parses an expression starting at p->cur into an ast
ErrorCode parse_expression(Parser *p, Node **out);

// same as previous, but the first term was already taken by the caller
// takes ownership of first
ErrorCode parse_expression_from(Parser *p, Token *first, Node **out);

#endif