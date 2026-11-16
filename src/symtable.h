/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: symtable.h
 * Author: Nina Papučíková (xpapucn00)
 * Description: Symtable header
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "error.h"
#include "hashtable.h"
#include "types.h"
#include <stdbool.h>

typedef enum { SYM_VAR, SYM_FUNC } SymbolKind;

typedef struct {
  char *name;
  SymbolKind kind;

  // variables and parameters
  DataType type;
  bool isMutable;
  int id;

  // functions
  int paramCount;
  int checkState;
  DataType *paramTypes;
  DataType returnType;
  bool hasExplicitReturn;
  bool isMain;
} Symbol;

typedef struct Scope {
  HashTable table;
  struct Scope *parent;
} Scope;

typedef struct {
  HashTable funcs;
  Scope *top;
  int nextId;
} SymTable;

// Initializes the function table and an empty scope stack

ErrorCode symtable_init(SymTable *st);

// Frees all functions, all scopes and all symbols
void symtable_destroy(SymTable *st);

// Enters a new (inner) scope
ErrorCode symtable_push_scope(SymTable *st);

// Leaves the innermost scope and frees it with its symbols
void symtable_pop_scope(SymTable *st);

/* Defines a variable or parameter in the CURRENT scope and assigns it a
 * unique id. On success stores the symbol in *out (if out != NULL).
 * Returns ERR_OK, ERR_REDEFINITION (same name in this scope)
 * or ERR_INTERNAL. */
ErrorCode symtable_define_var(SymTable *st, const char *name, DataType type,
                              bool isMutable, Symbol **out);

/* Defines a function in the function table. Copies paramTypes.
 * On success stores the symbol in *out (if out != NULL).
 * Returns ERR_OK, ERR_REDEFINITION (no overloading) or ERR_INTERNAL. */
ErrorCode symtable_define_func(SymTable *st, const char *name, int paramCount,
                               const DataType *paramTypes, DataType returnType,
                               bool hasExplicitReturn, bool isMain,
                               Symbol **out);

/* Looks up a variable from the innermost scope outwards. NULL if not found. */
Symbol *symtable_lookup_var(SymTable *st, const char *name);

/* Looks up a variable only in the innermost scope. NULL if not found.
 * Useful for detecting redefinition within a block. */
Symbol *symtable_lookup_current(SymTable *st, const char *name);

/* Looks up a function. NULL if not found. */
Symbol *symtable_lookup_func(SymTable *st, const char *name);

#endif