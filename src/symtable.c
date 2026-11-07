/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: symtable.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Symtable implementation
 */

#include "symtable.h"
#include <stdlib.h>
#include <string.h>
#define FUNCS_INIT_CAP 31
#define SCOPE_INIT_CAP 7

static Symbol *symbol_new(const char *name, SymbolKind kind) {
  Symbol *symbol = calloc(1, sizeof *symbol);
  if (symbol == NULL) {
    return NULL;
  }
  symbol->kind = kind;
  symbol->name = malloc(strlen(name) + 1);
  if (symbol->name == NULL) {
    free(symbol);
    return NULL;
  }
  strcpy(symbol->name, name);
  return symbol;
}

static void symbol_free(void *data) {
  if (data == NULL) {
    return;
  }
  Symbol *symbol = data;
  free(symbol->name);
  free(symbol->paramTypes);
  free(symbol);
}

void symtable_pop_scope(SymTable *st) {
  if (st == NULL || st->top == NULL) {
    return;
  }
  Scope *old = st->top;
  st->top = old->parent;
  hash_table_destroy(&old->table, symbol_free);
  free(old);
}

ErrorCode symtable_init(SymTable *st) {
  if (st == NULL) {
    return ERR_INTERNAL;
  }
  st->top = NULL;
  st->nextId = 0;
  HashTableReturn res = hash_table_init(&st->funcs, FUNCS_INIT_CAP);
  if (res != HT_OK) {
    return ERR_INTERNAL;
  }
  return ERR_OK;
}

void symtable_destroy(SymTable *st) {
  if (st == NULL) {
    return;
  }
  hash_table_destroy(&st->funcs, symbol_free);
  while (st->top != NULL) {
    symtable_pop_scope(st);
  }
}

ErrorCode symtable_push_scope(SymTable *st) {
  if (st == NULL) {
    return ERR_INTERNAL;
  }
  Scope *newScope = malloc(sizeof(Scope));
  if (newScope == NULL) {
    return ERR_INTERNAL;
  }
  HashTableReturn ret = hash_table_init(&newScope->table, SCOPE_INIT_CAP);
  if (ret != HT_OK) {
    free(newScope);
    return ERR_INTERNAL;
  }
  newScope->parent = st->top;
  st->top = newScope;
  return ERR_OK;
}

ErrorCode symtable_define_var(SymTable *st, const char *name, DataType type,
                              bool isMutable, Symbol **out) {
  if (st == NULL || name == NULL || st->top == NULL) {
    return ERR_INTERNAL;
  }

  Symbol *sym = symbol_new(name, SYM_VAR);
  if (sym == NULL) {
    return ERR_INTERNAL;
  }
  sym->type = type;
  sym->isMutable = isMutable;
  sym->id = st->nextId;
  st->nextId += 1;
  HashTableReturn res = hash_table_insert(&st->top->table, sym->name, sym);
  if (res == HT_DUPLICATE_KEY) {
    symbol_free(sym);
    return ERR_REDEFINITION;
  }
  if (res != HT_OK) {
    symbol_free(sym);
    return ERR_INTERNAL;
  }

  if (out != NULL) {
    *out = sym;
    return ERR_OK;
  }
  return ERR_OK;
}

ErrorCode symtable_define_func(SymTable *st, const char *name, int paramCount,
                               const DataType *paramTypes, DataType returnType,
                               bool hasExplicitReturn, bool isMain,
                               Symbol **out) {
  if (st == NULL || name == NULL || (paramCount > 0 && paramTypes == NULL)) {
    return ERR_INTERNAL;
  }
  Symbol *sym = symbol_new(name, SYM_FUNC);
  if (sym == NULL) {
    return ERR_INTERNAL;
  }

  sym->paramCount = paramCount;

  if (paramCount > 0) {
    DataType *types = malloc(sizeof(DataType) * paramCount);
    if (types == NULL) {
      symbol_free(sym);
      return ERR_INTERNAL;
    }
    memcpy(types, paramTypes, sizeof(DataType) * paramCount);
    sym->paramTypes = types;
  }

  sym->returnType = returnType;
  sym->hasExplicitReturn = hasExplicitReturn;
  sym->isMain = isMain;
  sym->id = st->nextId;
  st->nextId += 1;
  HashTableReturn res = hash_table_insert(&st->funcs, sym->name, sym);
  if (res == HT_DUPLICATE_KEY) {
    symbol_free(sym);
    return ERR_REDEFINITION;
  }
  if (res != HT_OK) {
    symbol_free(sym);
    return ERR_INTERNAL;
  }
  if (out != NULL) {
    *out = sym;
    return ERR_OK;
  }
  return ERR_OK;
}

Symbol *symtable_lookup_var(SymTable *st, const char *name) {
  if (st == NULL || name == NULL) {
    return NULL;
  }

  Scope *currScope = st->top;
  while (currScope != NULL) {
    Symbol *sym = hash_table_find(&currScope->table, name);
    if (sym != NULL) {
      return sym;
    }
    currScope = currScope->parent;
  }
  return NULL;
}

Symbol *symtable_lookup_current(SymTable *st, const char *name) {
  if (st == NULL || name == NULL || st->top == NULL) {
    return NULL;
  }
  Symbol *sym = hash_table_find(&st->top->table, name);
  return sym;
}

Symbol *symtable_lookup_func(SymTable *st, const char *name) {
  if (st == NULL || name == NULL) {
    return NULL;
  }
  Symbol *sym = hash_table_find(&st->funcs, name);
  return sym;
}