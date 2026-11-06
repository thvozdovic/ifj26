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
#include <stdbool.h>
#include <stdio.h>

typedef struct {
  FILE *input;
  int line; // current LOC being processed

  // following attributes are used only by scanner_next, scanner_raw doesn't
  // touch them

  bool atLineStart; // no 'real' token was followed after a newline yet
  bool emittedAny;  // whether at least one real token was returned (EOL doesn't
                    // count)

  bool pendingEol; // returns EOL on the next call;
  int eolLine;     // line number for that pending EOL
  bool hasHeld;    // Token held is waiting to be returned
  Token held;      // real token that came behind the pending EOL
} Scanner;

void scanner_init(Scanner *scanner, FILE *input);

/**
 * @brief Returns the next token, passed by reference (Token* param)
 * @return ErrorCode
 */
ErrorCode scanner_next(Scanner *scanner, Token *token);

#endif