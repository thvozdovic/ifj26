/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: semantic implementation
 */
// cppcheck-suppress-file knownConditionTrueFalse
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

static ErrorCode check_expr(Node *expr, SymTable *st) {
  switch (expr->kind) {
  case NODE_LITERAL:
    return ERR_OK;

  case NODE_IDENT: {
    Symbol *sym = symtable_lookup_var(st, expr->as.ident.name);
    if (sym == NULL) {
      return ERR_UNDEFINED;
    }
    expr->dataType = sym->type;
    return ERR_OK;
  }

  default:
    return ERR_OK;
  }
}

static ErrorCode check_decl(Node *decl, SymTable *st) {
  Node *init = decl->as.decl.init;
  ErrorCode res = check_expr(init, st);
  if (res != ERR_OK) {
    return res;
  }

  DataType varType = decl->dataType;
  if (varType == TYPE_UNKNOWN) {
    varType = init->dataType;
    if (varType == TYPE_UNKNOWN || varType == TYPE_BOOL) {
      return ERR_TYPE;
    }
  } else {
    DataType rightSideType = init->dataType;
    if (varType != rightSideType &&
        !(varType == TYPE_DOUBLE && rightSideType == TYPE_INT)) {
      return ERR_TYPE;
    }
  }
  const char *name = decl->as.decl.id->as.ident.name;
  decl->dataType = varType;
  res = symtable_define_var(st, name, varType, decl->as.decl.isMutable, NULL);
  return res;
}
static ErrorCode check_assign(Node *node, SymTable *st) {
  Node *rightSide = node->as.assign.value;
  ErrorCode res = check_expr(rightSide, st);
  if (res != ERR_OK) {
    return res;
  }
  const char *name = node->as.assign.id->as.ident.name;
  Symbol *sym = symtable_lookup_var(st, name);
  if (sym == NULL) {
    return ERR_UNDEFINED;
  }
  if (sym->isMutable == false) {
    return ERR_IMMUTABLE;
  }
  DataType varType = sym->type;
  DataType rightSideType = rightSide->dataType;
  if (varType != rightSideType &&
      !(varType == TYPE_DOUBLE && rightSideType == TYPE_INT)) {
    return ERR_TYPE;
  }
  return ERR_OK;
}

static ErrorCode check_statement(Node *node, SymTable *st) {
  switch (node->kind) {
  case NODE_DECL:
    return check_decl(node, st);
  case NODE_ASSIGN:
    return check_assign(node, st);
  case NODE_IF:
    return ERR_OK;
  case NODE_WHILE:
    return ERR_OK;
  case NODE_CALL:
    return ERR_OK;
  case NODE_RETURN:
    return ERR_OK;
  default:
    return ERR_OK;
  }
}

static ErrorCode check_block(Node *block, SymTable *st) {
  ErrorCode res = symtable_push_scope(st);
  if (res != ERR_OK) {
    return res;
  }
  Node *stat = block->as.blockStatement.first;
  while (stat != NULL) {
    ErrorCode check = check_statement(stat, st);
    if (check != ERR_OK) {
      return check;
    }
    stat = stat->next;
  }
  symtable_pop_scope(st);
  return ERR_OK;
}

static ErrorCode check_function(Node *func, SymTable *st) {
  ErrorCode res = symtable_push_scope(st);
  if (res != ERR_OK) {
    return res;
  }
  Node *param = func->as.funcDecl.params;
  while (param != NULL) {
    const char *name = param->as.param.id->as.ident.name;
    ErrorCode def = symtable_define_var(st, name, param->dataType, false, NULL);
    if (def != ERR_OK) {
      return def;
    }
    param = param->next;
  }
  Node *body = func->as.funcDecl.body;
  if (body->kind == NODE_BLOCK) {
    ErrorCode bl = check_block(body, st);
    if (bl != ERR_OK) {
      return bl;
    }
  } else {
    ErrorCode stat = check_statement(body, st);
    if (stat != ERR_OK) {
      return stat;
    }
  }
  symtable_pop_scope(st);
  return ERR_OK;
}

static ErrorCode check_functions(Node *root, SymTable *st) {
  Node *func = root;
  while (func != NULL) {
    ErrorCode res = check_function(func, st);
    if (res != ERR_OK) {
      return res;
    }
    func = func->next;
  }
  return ERR_OK;
}

ErrorCode semantic_analyze(Node *root, SymTable *st) {
  if (st == NULL) {
    return ERR_INTERNAL;
  }
  ErrorCode res = collect_functions(root, st);
  if (res != ERR_OK) {
    return res;
  }
  res = check_functions(root, st);
  return res;
}