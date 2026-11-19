/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: main.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Entry point and the main pipeline of the compiler
 */

#include "builtins.h"
#include "codegen.h"
#include "dynstr.h"
#include "error.h"
#include "parser.h"
#include "scanner.h"
#include "semantic.h"
#include "symtable.h"
#include <stdio.h>
#include <string.h>

// syntax analysis, builds the ast (a NODE_BLOCK of function definitions)
static ErrorCode parse(Scanner *scanner, Node **prog) {
  Parser parser;
  ErrorCode err = parser_init(&parser, scanner);
  if (err == ERR_OK)
    err = parse_program(&parser, prog);
  parser_destroy(&parser); // safe even if parse_program already destroyed it
  return err;
}

// semantic checks, semantic_analyze wants the first function, not the block
static ErrorCode check(Node *prog) {
  SymTable st;
  ErrorCode err = symtable_init(&st);
  if (err != ERR_OK)
    return err;
  err = builtins_register(&st);
  if (err == ERR_OK)
    err = semantic_analyze(prog->as.blockStatement.first, &st);
  symtable_destroy(&st);
  return err;
}

// code generation, prints the code to stdout only if everything succeeded
static ErrorCode generate(const Node *prog) {
  DynStr code;
  if (!dynstr_init(&code))
    return ERR_INTERNAL;
  ErrorCode err = codegen_program(prog, &code);
  if (err == ERR_OK)
    fputs(code.data, stdout);
  dynstr_free(&code);
  return err;
}

int main(void) {
  Scanner scanner;
  scanner_init(&scanner, stdin);

  // pipeline: parse -> semantic checks -> code generation -> print
  Node *prog = NULL;
  ErrorCode err = parse(&scanner, &prog);
  if (err == ERR_OK)
    err = check(prog);
  if (err == ERR_OK)
    err = generate(prog);

  node_free(prog);
  return (int)err;
}
