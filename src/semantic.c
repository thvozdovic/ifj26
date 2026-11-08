/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: semantic implementation
 */

#include "semantic.h"
#include <stdlib.h>

static ErrorCode collect_functions(Node *root, SymTable *st) {
  int mainCnt = 0;
  Node *func = root;

  while (func != NULL) {

    // 1. meno funkcie
    const char *name = func->as.funcDecl.id->as.ident.name;
    // 2. spocitaj parametre
    int paramCount = 0;
    Node *param = func->as.funcDecl.params;
    while (param != NULL) {
      paramCount++;
      param = param->next;
    }
    // 3. dočasné pole s typmi parametrov
    DataType *paramTypes = NULL;
    if (paramCount > 0) {
      paramTypes = malloc(sizeof(DataType) * paramCount);
      if (paramTypes == NULL) {
        return ERR_INTERNAL;
      }
      param = func->as.funcDecl.params;
      int idx = 0;
      while (param != NULL) {
        paramTypes[idx] = param->dataType;
        param = param->next;
        idx++;
      }
    }
    // 4. navratovy typ a ci je uvedeny
    DataType returnType = func->dataType;
    bool hasExplicitReturn = func->dataType != TYPE_UNKNOWN;
    // 5. registracia do symtable + uvolnenie pola
    ErrorCode res =
        symtable_define_func(st, name, paramCount, paramTypes, returnType,
                             hasExplicitReturn, func->as.funcDecl.isMain, NULL);
    free(paramTypes);
    if (res != ERR_OK) {
      return res;
    }
    // 6. kontroly pre @main
    if (func->as.funcDecl.isMain) {
      mainCnt++;
      if (mainCnt > 1) {
        return ERR_REDEFINITION;
      }
      if (paramCount > 0) {
        return ERR_CALL;
      }
      if (hasExplicitReturn && returnType != TYPE_UNIT) {
        return ERR_TYPE;
      }
    }

    func = func->next;
  }
  if (mainCnt == 0) {
    return ERR_UNDEFINED;
  }
  return ERR_OK;
}