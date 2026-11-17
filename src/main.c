/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: main.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Entry point and the main pipeline of the compiler
 */

#include "error.h"
#include "scanner.h"
#include "token.h"
#include <stdio.h>
#include <string.h>

// AI generated function, Claude Opus 5.5, "Make a static function that prints
// the tokens only for debugging" TEMPORARY until the parser exists: reads the
// whole input with the scanner so lexical errors already return the correct
// exit code.
static ErrorCode lex_only(Scanner *scanner, bool dump) {
  for (;;) {
    Token tok;
    ErrorCode err = scanner_next(scanner, &tok);
    if (err != ERR_OK)
      return err;
    if (dump)
      fprintf(stderr, "%d: %s%s%s\n", tok.line, token_name(tok.type),
              tok.lexeme ? " " : "", tok.lexeme ? tok.lexeme : "");
    TokenType type = tok.type;
    token_free(&tok);
    if (type == TOK_EOF)
      return ERR_OK;
  }
}

int main(int argc, char **argv) {
  bool dumpTokens = argc > 1 && strcmp(argv[1], "--tokens") == 0;

  Scanner scanner;
  scanner_init(&scanner, stdin);

  // pipeline: parse -> semantic checks -> code generation -> print
  ErrorCode err = lex_only(&scanner, dumpTokens);
  // TODO: add the rest of the pipeline

  return (int)err;
}
