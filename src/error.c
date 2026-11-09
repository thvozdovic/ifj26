/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: error.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Error reporting
 */

#include "error.h"
#include <stdarg.h>
#include <stdio.h>

// silences errors for unit tests
bool errorQuiet = false;

// only the first error is printed, the rest is just the code propagating up
static bool reported = false;

static const char *error_kind(ErrorCode code) {
  switch (code) {
  case ERR_LEXICAL:
    return "lexical";
  case ERR_SYNTAX:
    return "syntax";
  case ERR_UNDEFINED:
    return "undefined symbol";
  case ERR_REDEFINITION:
    return "redefinition";
  case ERR_CALL:
    return "call";
  case ERR_TYPE:
    return "type";
  case ERR_IMMUTABLE:
    return "immutable assignment";
  case ERR_SEMANTIC_OTHER:
    return "semantic";
  case ERR_INTERNAL:
    return "internal";
  case ERR_OK:
    break;
  default:
    return "unknown";
  }
  return "unknown";
}

/**
 * @brief Use to report an error, only the first func call will be
 * reported
 * Example usage:
 * error_report(ERR_LEXICAL, scanner->line, "unterminated string");
 * error_report(ERR_SYNTAX, tok.line, "expected ')', found %s",
 * token_name(tok.type)); error_report(ERR_INTERNAL, 0, "internal error");
 */
void error_report(ErrorCode code, int line, const char *fmt, ...) {
  if (reported || errorQuiet)
    return;
  reported = true;

  if (line > 0)
    fprintf(stderr, "ifj26: %s error on line %d: ", error_kind(code), line);
  else
    fprintf(stderr, "ifj26: %s error: ", error_kind(code));

  // handles variable arguments
  va_list args;
  va_start(args, fmt);
  vfprintf(stderr, fmt, args);
  va_end(args);
  fputc('\n', stderr);
}