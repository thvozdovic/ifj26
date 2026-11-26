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

#define INDENT_STACK_MAX 1024

typedef struct {
  FILE *input;
  int line; // current LOC being processed

  // managed by scanner_next

  bool atLineStart; // newline was seen and no real token has followed it yet
  bool emittedAny;  // whether at least one real token was returned (EOL doesn't
                    // count)

  bool pendingEol; // returns EOL on the next call;
  int eolLine;     // line number for that pending EOL
  bool hasHeld;    // Token held is waiting to be returned
  Token held;      // real token that came behind the pending EOL
  int indentStack[INDENT_STACK_MAX]; // always contains a 0 at the first index
  int indentTop;                     // index of the last item in indentStack
  bool pendingIndent;
  int pendingDedents;
  int parenDepth;      // number of LPAREN currently open
  bool inContinuation; // newline inside parens seen, no real token since
  bool pendingDot;     // "5.toString" -> INT was returned, DOT comes next

  // written by scanner_raw, read by scanner_next
  int lineIndentation; // count of spaces before the line's first non-blank char
  bool lineHasTab;     // a tab appeared before the line's first non-blank char
} Scanner;

void scanner_init(Scanner *scanner, FILE *input);

/**
 * @brief Returns the next token according to the specification
 *
 * Wraps scanner_raw() and post-processes its EOL tokens and indentation:
 * - no EOL is emitted before the first meaningful token,
 * - consecutive EOLs (blank and comment-only lines) collapse into one,
 * - an EOL is emitted lazily, right before the next meaningful token or EOF.
 * - it also handles the correct emission of INDENT/DEDENT tokens.'
 *
 * @return ERR_OK on success, ERR_LEXICAL on a lexical error,
 *         ERR_INTERNAL on allocation failure.
 */
ErrorCode scanner_next(Scanner *scanner, Token *token);

#endif