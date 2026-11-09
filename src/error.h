/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: error.h
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: ErrorCode enum
 * First version by Claude Opus, Prompt: "give me an error.h with an enum of
 * error codes"
 */

#ifndef ERROR_H
#define ERROR_H

#include <stdbool.h>

/**
 * @brief Compiler exit codes
 */
typedef enum {
  // translation ok
  ERR_OK = 0,
  // malformed lexeme, comment or indentation
  ERR_LEXICAL = 1,
  // bad syntax, missing prolog, disallowed construct, broken block structure
  ERR_SYNTAX = 2,
  // undefined function, variable or type, missing @main function
  ERR_UNDEFINED = 3,
  // redefined function, variable or type
  ERR_REDEFINITION = 4,
  // wrong argument count/type in a call, @main has parameters
  ERR_CALL = 5,
  // type mismatch or failed type inference
  ERR_TYPE = 6,
  // assignment to a val or a function parameter
  ERR_IMMUTABLE = 7,
  // other semantic errors, for example -  disallowed return
  ERR_SEMANTIC_OTHER = 10,
  // internal compiler error, for exmaple - allocation failure
  ERR_INTERNAL = 99,
} ErrorCode;

/**
 * @brief Prints an error message to stderr, only the first call prints.
 *
 * Format: "ifj26: <kind> error on line <line>: <message>"
 * Pass line <= 0 when the line is unknown (allocation failure, etc.).
 */
void error_report(ErrorCode code, int line, const char *fmt, ...);

/** When true, error_report prints nothing (for unit tests). */
extern bool errorQuiet;

#endif