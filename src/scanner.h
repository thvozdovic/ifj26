/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: scanner.h
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Scanner declarations
 */

#ifndef SCANNER_H
#define SCANNER_H

#include "error.h"
#include "token.h"
#include <stdio.h>

typedef struct {
  FILE *input;
  int line; // current LOC being processed
} Scanner;

void scanner_init(Scanner *scanner, FILE *input);

/**
 * @brief Returns the next token, passed by reference (Token* param)
 * @return ErrorCode
 */
ErrorCode scanner_next(Scanner *scanner, Token *token);

#endif