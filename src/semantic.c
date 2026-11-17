/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: semantic implementation
 */
// cppcheck-suppress-file knownConditionTrueFalse
#include "semantic.h"
#include <stdlib.h>
#include <string.h>
static ErrorCode check_expr(Node *expr, SymTable *st);
static ErrorCode check_block(Node *block, SymTable *st);
static ErrorCode check_statement(Node *node, SymTable *st);
static ErrorCode check_function(Node *func, SymTable *st);
static Symbol *currentFunc = NULL;
static Node *programRoot = NULL;
static Node *find_func_node(const char *name);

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

static bool types_compatible(DataType target, DataType source) {
  if (target == source || (target == TYPE_DOUBLE && source == TYPE_INT)) {
    return true;
  }
  return false;
}
static bool is_numeric(DataType t) {
  if (t == TYPE_INT || t == TYPE_DOUBLE) {
    return true;
  }
  return false;
}
static DataType binary_result(OpType op, DataType left, DataType right) {
  switch (op) {
  case OP_PLUS:
    // obe String -> TYPE_STRING
    if (left == TYPE_STRING && right == TYPE_STRING) {
      return TYPE_STRING;
    }
    // niektora strana nie je cislo -> TYPE_UNKNOWN
    if (!is_numeric(left) || !is_numeric(right)) {
      return TYPE_UNKNOWN;
    }
    // obe Int -> TYPE_INT
    if (left == TYPE_INT && right == TYPE_INT) {
      return TYPE_INT;
    }
    // inak -> TYPE_DOUBLE
    return TYPE_DOUBLE;

  case OP_MINUS:
  case OP_MUL:
  case OP_DIV:
    // niektora strana nie je cislo -> TYPE_UNKNOWN
    if (!is_numeric(left) || !is_numeric(right)) {
      return TYPE_UNKNOWN;
    }
    // obe Int -> TYPE_INT
    if (left == TYPE_INT && right == TYPE_INT) {
      return TYPE_INT;
    }
    // inak -> TYPE_DOUBLE
    return TYPE_DOUBLE;
  case OP_LT:
  case OP_GT:
  case OP_LE:
  case OP_GE:
    if (is_numeric(left) && is_numeric(right)) {
      return TYPE_BOOL;
    }
    if (left == TYPE_STRING && right == TYPE_STRING) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;
  case OP_EQ:
  case OP_NE:
    if (left == TYPE_BOOL || left == TYPE_UNKNOWN || right == TYPE_BOOL ||
        right == TYPE_UNKNOWN) {
      return TYPE_UNKNOWN;
    }
    if (is_numeric(left) && is_numeric(right)) {
      return TYPE_BOOL;
    }
    if (left == right) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;
  default:
    return TYPE_UNKNOWN;
  }
}

static ErrorCode check_if(Node *node, SymTable *st) {
  ErrorCode res = check_expr(node->as.ifStatement.cond, st);
  if (res != ERR_OK) {
    return res;
  }
  if (node->as.ifStatement.cond->dataType != TYPE_BOOL) {
    return ERR_TYPE;
  }
  res = check_block(node->as.ifStatement.thenBranch, st);
  if (res != ERR_OK) {
    return res;
  }
  if (node->as.ifStatement.elseBranch != NULL) {
    res = check_block(node->as.ifStatement.elseBranch, st);
    if (res != ERR_OK) {
      return res;
    }
  }
  return ERR_OK;
}

static ErrorCode check_while(Node *node, SymTable *st) {
  ErrorCode res = check_expr(node->as.whileStatement.cond, st);
  if (res != ERR_OK) {
    return res;
  }
  if (node->as.whileStatement.cond->dataType != TYPE_BOOL) {
    return ERR_TYPE;
  }
  res = check_block(node->as.whileStatement.body, st);
  if (res != ERR_OK) {
    return res;
  }
  return ERR_OK;
}

static ErrorCode check_call(Node *node, SymTable *st) {
  const char *name = node->as.funcCall.id->as.ident.name;
  Symbol *sym = symtable_lookup_func(st, name);
  if (sym == NULL) {
    return ERR_UNDEFINED;
  }
  int n = 0;
  Node *arg = node->as.funcCall.args;
  while (arg != NULL) {
    if (n >= sym->paramCount) {
      return ERR_CALL;
    }
    ErrorCode res = check_expr(arg, st);
    if (res != ERR_OK) {
      return res;
    }
    DataType expected = sym->paramTypes[n];
    if (expected != TYPE_ANY && !types_compatible(expected, arg->dataType)) {
      return ERR_CALL;
    }
    n++;
    arg = arg->next;
  }
  if (n != sym->paramCount) {
    return ERR_CALL;
  }

  if (!sym->hasExplicitReturn && sym->checkState != 2) {
    if (sym->checkState == 1) {
      return ERR_TYPE;
    }
    Node *callee = find_func_node(name);
    if (callee == NULL) {
      return ERR_INTERNAL;
    }
    Symbol *savedFunc = currentFunc;
    Scope *savedTop = st->top;
    st->top = NULL;
    ErrorCode res = check_function(callee, st);
    while (st->top != NULL) {
      symtable_pop_scope(st);
    }

    st->top = savedTop;
    currentFunc = savedFunc;

    if (res != ERR_OK) {
      return res;
    }
  }
  node->dataType = sym->returnType;
  return ERR_OK;
}

static ErrorCode check_return(Node *node, SymTable *st) {
  Node *value = node->as.returnStatement.value;

  if (value == NULL) {
    if (!currentFunc->hasExplicitReturn ||
        currentFunc->returnType != TYPE_UNIT) {
      return ERR_SEMANTIC_OTHER;
    }
    return ERR_OK;
  }

  if (!currentFunc->hasExplicitReturn) {
    return ERR_TYPE;
  }
  ErrorCode res = check_expr(value, st);
  if (res != ERR_OK) {
    return res;
  }
  if (currentFunc->returnType == TYPE_UNIT) {
    return ERR_OK;
  }
  if (!types_compatible(currentFunc->returnType, value->dataType)) {
    return ERR_TYPE;
  }
  return ERR_OK;
}
static Node *last_statement(Node *branch) {
  if (branch->kind == NODE_BLOCK) {
    return branch->as.blockStatement.last;
  }
  return branch;
}

static bool ends_with_return(Node *branch) {
  if (branch == NULL) {
    return false;
  }
  Node *last = last_statement(branch);
  if (last->kind == NODE_RETURN) {
    return true;
  }
  if (last->kind == NODE_IF) {
    return ends_with_return(last->as.ifStatement.thenBranch) &&
           ends_with_return(last->as.ifStatement.elseBranch);
  }
  return false;
}
static bool results_unit(Node *branch) {
  if (branch == NULL) {
    return true;
  }
  Node *last = last_statement(branch);
  switch (last->kind) {
  case NODE_DECL:
  case NODE_ASSIGN:
  case NODE_WHILE: {
    return true;
  }
  case NODE_IF: {
    return results_unit(last->as.ifStatement.thenBranch) &&
           results_unit(last->as.ifStatement.elseBranch);
  }
  case NODE_RETURN: {
    return false;
  }
  default: {
    return last->dataType == TYPE_UNIT;
  }
  }
}

static DataType body_result_type(Node *body) {
  if (body->kind != NODE_BLOCK) {
    return body->dataType;
  }
  Node *last = body->as.blockStatement.last;
  switch (last->kind) {
  case NODE_DECL:
  case NODE_ASSIGN:
  case NODE_WHILE: {
    return TYPE_UNIT;
  }
  case NODE_RETURN: {
    return currentFunc->returnType;
  }
  case NODE_IF: {
    if (ends_with_return(last)) {
      return currentFunc->returnType;
    }
    if (results_unit(last)) {
      return TYPE_UNIT;
    }
    return TYPE_UNKNOWN;
  }
  default: {
    return last->dataType;
  }
  }
}

static Node *find_func_node(const char *name) {
  Node *func = programRoot;
  while (func != NULL) {
    const char *funcName = func->as.funcDecl.id->as.ident.name;
    if (strcmp(funcName, name) == 0) {
      return func;
    }
    func = func->next;
  }
  return NULL;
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
    expr->as.ident.id = sym->id;
    return ERR_OK;
  }
  case NODE_BINARY: {
    ErrorCode res = check_expr(expr->as.binary.left, st);
    if (res != ERR_OK) {
      return res;
    }
    res = check_expr(expr->as.binary.right, st);
    if (res != ERR_OK) {
      return res;
    }
    DataType leftType = expr->as.binary.left->dataType;
    DataType rightType = expr->as.binary.right->dataType;
    DataType binaryRes = binary_result(expr->as.binary.op, leftType, rightType);
    if (binaryRes == TYPE_UNKNOWN) {
      return ERR_TYPE;
    }
    expr->dataType = binaryRes;
    return ERR_OK;
  }
  case NODE_UNARY: {
    ErrorCode res = check_expr(expr->as.unary.expression, st);
    if (res != ERR_OK) {
      return res;
    }
    DataType type = expr->as.unary.expression->dataType;
    if (!is_numeric(type)) {
      return ERR_TYPE;
    }
    expr->dataType = type;
    return ERR_OK;
  }
  case NODE_CALL:
    return check_call(expr, st);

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
    if (!types_compatible(varType, rightSideType)) {
      return ERR_TYPE;
    }
  }
  const char *name = decl->as.decl.id->as.ident.name;
  decl->dataType = varType;
  Symbol *sym = NULL;
  res = symtable_define_var(st, name, varType, decl->as.decl.isMutable, &sym);
  if (res != ERR_OK) {
    return res;
  }
  decl->as.decl.id->as.ident.id = sym->id;
  return ERR_OK;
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
  if (!types_compatible(varType, rightSideType)) {
    return ERR_TYPE;
  }
  node->as.assign.id->dataType = sym->type;
  node->as.assign.id->as.ident.id = sym->id;
  return ERR_OK;
}

static ErrorCode check_statement(Node *node, SymTable *st) {
  switch (node->kind) {
  case NODE_DECL:
    return check_decl(node, st);
  case NODE_ASSIGN:
    return check_assign(node, st);
  case NODE_IF:
    return check_if(node, st);
  case NODE_WHILE:
    return check_while(node, st);
  case NODE_CALL:
    return check_call(node, st);
  case NODE_RETURN:
    return check_return(node, st);
  default:
    return check_expr(node, st);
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
  Symbol *function =
      symtable_lookup_func(st, func->as.funcDecl.id->as.ident.name);
  if (function == NULL) {
    return ERR_INTERNAL;
  }
  if (function->checkState == 2) {
    return ERR_OK;
  }
  function->checkState = 1;
  currentFunc = function;
  ErrorCode res = symtable_push_scope(st);
  if (res != ERR_OK) {
    return res;
  }
  Node *param = func->as.funcDecl.params;
  while (param != NULL) {
    const char *name = param->as.param.id->as.ident.name;
    Symbol *sym = NULL;
    ErrorCode def = symtable_define_var(st, name, param->dataType, false, &sym);
    if (def != ERR_OK) {
      return def;
    }
    param->as.param.id->as.ident.id = sym->id;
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
  DataType resBody = body_result_type(body);
  if (currentFunc->hasExplicitReturn) {
    if (currentFunc->returnType != TYPE_UNIT &&
        !types_compatible(currentFunc->returnType, resBody)) {
      return ERR_TYPE;
    }
  } else {
    if (resBody == TYPE_UNKNOWN || resBody == TYPE_BOOL) {
      return ERR_TYPE;
    }
    currentFunc->returnType = resBody;
    func->dataType = resBody;
  }
  function->checkState = 2;
  currentFunc = NULL;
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
  programRoot = root;
  res = check_functions(root, st);
  return res;
}