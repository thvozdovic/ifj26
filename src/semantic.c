/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Semantic analysis of the AST
 *
 * AI use: Comments were written by the author; Claude Opus 5.5 corrected the
 * English.
 */

// cppcheck-suppress-file knownConditionTrueFalse
#include "semantic.h"
#include <stdlib.h>
#include <string.h>

static ErrorCode check_expr(Node *expr, SymTable *st);
static ErrorCode check_block(Node *block, SymTable *st);
static ErrorCode check_statement(Node *node, SymTable *st);
static ErrorCode check_function(Node *func, SymTable *st);
static Node *find_func_node(const char *name);

// function that is being checked right now (for return)
static Symbol *currentFunc = NULL;

// first function of the program (for find_func_node)
static Node *programRoot = NULL;

/* First pass: adds all functions to the symbol table and checks @main.
 *
 * @param root first function of the program
 * @param st   symbol table
 * @return ERR_OK or error code (3, 4, 5, 6, 99)
 */
static ErrorCode collect_functions(Node *root, SymTable *st) {
  int mainCnt = 0;
  Node *func = root;

  while (func != NULL) {
    // function name
    const char *name = func->as.funcDecl.id->as.ident.name;
    // count parameters
    int paramCount = 0;
    const Node *param = func->as.funcDecl.params;
    while (param != NULL) {
      paramCount++;
      param = param->next;
    }
    // temporary array with parameter types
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
    // return type
    DataType returnType = func->dataType;
    bool hasExplicitReturn = func->dataType != TYPE_UNKNOWN;
    // register function
    ErrorCode res =
        symtable_define_func(st, name, paramCount, paramTypes, returnType,
                             hasExplicitReturn, func->as.funcDecl.isMain, NULL);
    free(paramTypes);
    if (res != ERR_OK) {
      return res;
    }
    // checks for @main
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
  // no @main
  if (mainCnt == 0) {
    return ERR_UNDEFINED;
  }
  return ERR_OK;
}

/* Checks if source type can be stored into target type.
 *
 * @param target expected type
 * @param source type of the value
 * @return true if same types or Int to Double, false otherwise
 */
static bool types_compatible(DataType target, DataType source) {
  if (target == source || (target == TYPE_DOUBLE && source == TYPE_INT)) {
    return true;
  }
  return false;
}

/* Checks if a type is a number.
 *
 * @param t type
 * @return true if t is Int or Double, false otherwise
 */
static bool is_numeric(DataType t) {
  if (t == TYPE_INT || t == TYPE_DOUBLE) {
    return true;
  }
  return false;
}

/* Returns result type of a binary operator.
 *
 * @param op    operator (+, -, *, /, <, >, <=, >=, ==, !=)
 * @param left  type of left operand
 * @param right type of right operand
 * @return result type, TYPE_UNKNOWN if the types are wrong
 */
static DataType binary_result(OpType op, DataType left, DataType right) {
  switch (op) {
  case OP_PLUS:
    // both String -> String
    if (left == TYPE_STRING && right == TYPE_STRING) {
      return TYPE_STRING;
    }
    // one of the sides is not a number -> error
    if (!is_numeric(left) || !is_numeric(right)) {
      return TYPE_UNKNOWN;
    }
    // both Int -> Int
    if (left == TYPE_INT && right == TYPE_INT) {
      return TYPE_INT;
    }
    // else -> Double
    return TYPE_DOUBLE;

  case OP_MINUS:
  case OP_MUL:
  case OP_DIV:
    // one of the sides is not a number -> error
    if (!is_numeric(left) || !is_numeric(right)) {
      return TYPE_UNKNOWN;
    }
    // both Int -> Int
    if (left == TYPE_INT && right == TYPE_INT) {
      return TYPE_INT;
    }
    // else -> Double
    return TYPE_DOUBLE;

  case OP_LT:
  case OP_GT:
  case OP_LE:
  case OP_GE:
    // two numbers or two Strings
    if (is_numeric(left) && is_numeric(right)) {
      return TYPE_BOOL;
    }
    if (left == TYPE_STRING && right == TYPE_STRING) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;

  case OP_EQ:
  case OP_NE:
    // Bool and unknown types cannot be compared
    if (left == TYPE_UNKNOWN || right == TYPE_UNKNOWN) {
      return TYPE_UNKNOWN;
    }
    // two numbers or same types -> Bool
    if (is_numeric(left) && is_numeric(right)) {
      return TYPE_BOOL;
    }
    if (left == right) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;
  case OP_AND:
  case OP_OR:
    if (left == TYPE_BOOL && right == TYPE_BOOL) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;
  default:
    return TYPE_UNKNOWN;
  }
}

/* Checks if statement: condition must be Bool, then checks both branches.
 *
 * @param node if statement
 * @param st   symbol table
 * @return ERR_OK or error code
 */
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
  // else can be missing (BOOLTHEN)
  if (node->as.ifStatement.elseBranch != NULL) {
    res = check_block(node->as.ifStatement.elseBranch, st);
    if (res != ERR_OK) {
      return res;
    }
  }
  return ERR_OK;
}

/* Checks while loop: condition must be Bool, then checks the body.
 *
 * @param node while statement
 * @param st   symbol table
 * @return ERR_OK or error code
 */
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

/* Checks function call: function must exist, arguments must match
 * parameters. Writes return type of the function into the node.
 *
 * AI-GENERATED (Claude Opus 5.5): the part that checks a called function
 * without explicit return type.
 * Prompt (translated from Slovak): "Write the whole check_call function for
 * me, including checking a called function that has no explicit return type
 * and has not been checked yet (step 4b)."
 *
 * @param node function call
 * @param st   symbol table
 * @return ERR_OK or error code (3, 5, 6, 99)
 */
static ErrorCode check_call(Node *node, SymTable *st) {
  const char *name = node->as.funcCall.id->as.ident.name;
  Symbol *sym = symtable_lookup_func(st, name);
  if (sym == NULL) {
    return ERR_UNDEFINED;
  }
  // check arguments
  int n = 0;
  Node *arg = node->as.funcCall.args;
  while (arg != NULL) {
    if (n >= sym->paramCount) {
      return ERR_CALL; // too many arguments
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
    return ERR_CALL; // too few arguments
  }

  // function without return type that was not checked yet -> check it now
  if (!sym->hasExplicitReturn && sym->checkState != 2) {
    if (sym->checkState == 1) {
      return ERR_TYPE; // recursion without return type
    }
    Node *callee = find_func_node(name);
    if (callee == NULL) {
      return ERR_INTERNAL;
    }
    // save the state of the current function
    Symbol *savedFunc = currentFunc;
    Scope *savedTop = st->top;
    // called function must not see our variables
    st->top = NULL;
    ErrorCode res = check_function(callee, st);
    // remove scopes left after an error
    while (st->top != NULL) {
      symtable_pop_scope(st);
    }
    // restore the state of the current function
    st->top = savedTop;
    currentFunc = savedFunc;

    if (res != ERR_OK) {
      return res;
    }
  }
  node->dataType = sym->returnType;
  return ERR_OK;
}

/* Checks return statement in the current function.
 *
 * @param node return statement
 * @param st   symbol table
 * @return ERR_OK or error code (6, 10)
 */
static ErrorCode check_return(Node *node, SymTable *st) {
  Node *value = node->as.returnStatement.value;

  // return without a value
  if (value == NULL) {
    if (!currentFunc->hasExplicitReturn ||
        currentFunc->returnType != TYPE_UNIT) {
      return ERR_SEMANTIC_OTHER;
    }
    return ERR_OK;
  }

  // return with a value
  if (!currentFunc->hasExplicitReturn) {
    return ERR_TYPE;
  }
  ErrorCode res = check_expr(value, st);
  if (res != ERR_OK) {
    return res;
  }
  if (currentFunc->returnType == TYPE_UNIT) {
    return ERR_OK; // value is discarded
  }
  if (!types_compatible(currentFunc->returnType, value->dataType)) {
    return ERR_TYPE;
  }
  return ERR_OK;
}

/* Returns last statement of a block, or the node itself if it is not a
 * block.
 *
 * @param branch block or statement
 * @return last statement
 */
static Node *last_statement(Node *branch) {
  if (branch->kind == NODE_BLOCK) {
    return branch->as.blockStatement.last;
  }
  return branch;
}

/* Checks if branch ends with return (for nested if both branches).
 *
 * @param branch block, statement or NULL (no else)
 * @return true if it ends with return, false otherwise
 */
static bool ends_with_return(Node *branch) {
  if (branch == NULL) {
    return false; // missing else does not return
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

/* Checks if result of branch is Unit (for nested if both branches).
 *
 * @param branch block, statement or NULL (no else = Unit)
 * @return true if result is Unit, false otherwise
 */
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

/* Returns type of the result of function body (its last statement).
 *
 * @param body block or one expression
 * @return result type, TYPE_UNKNOWN if it cannot be found
 */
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

/* Finds function node by name.
 *
 * @param name function name
 * @return function node or NULL
 */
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

/* Checks expression and writes its type into the node.
 *
 * @param expr expression
 * @param st   symbol table
 * @return ERR_OK or error code (3, 6)
 */
static ErrorCode check_expr(Node *expr, SymTable *st) {
  switch (expr->kind) {
  case NODE_LITERAL:
    // type is set by parser
    return ERR_OK;

  case NODE_IDENT: {
    const Symbol *sym = symtable_lookup_var(st, expr->as.ident.name);
    if (sym == NULL) {
      return ERR_UNDEFINED;
    }
    expr->dataType = sym->type;
    expr->as.ident.id = sym->id; // id for codegen
    return ERR_OK;
  }
  case NODE_BINARY: {
    // left side first, then right side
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
    if (expr->as.unary.op == OP_NOT) {
      if (type != TYPE_BOOL) {
        return ERR_TYPE;
      }
    } else if (!is_numeric(type)) {
      return ERR_TYPE;
    }
    expr->dataType = type;
    return ERR_OK;
  }
  case NODE_CALL:
    return check_call(expr, st);

  case NODE_MEMBER: {
    ErrorCode res = check_expr(expr->as.member.object, st);
    if (res != ERR_OK) {
      return res;
    }
    DataType objType = expr->as.member.object->dataType;
    const char *name = expr->as.member.name;
    if (strcmp(name, "toString") == 0) {
      expr->dataType = TYPE_STRING;
    } else if (strcmp(name, "toInt") == 0 && objType == TYPE_DOUBLE) {
      expr->dataType = TYPE_INT;
    } else if (strcmp(name, "floor") == 0 && objType == TYPE_DOUBLE) {
      expr->dataType = TYPE_DOUBLE;
    } else if (strcmp(name, "length") == 0 && objType == TYPE_STRING) {
      expr->dataType = TYPE_INT;
    } else {
      return ERR_TYPE;
    }
    return ERR_OK;
  }
  default:
    return ERR_OK;
  }
}

/* Checks variable declaration (val/var) and adds the variable to the
 * current scope.
 *
 * @param decl declaration
 * @param st   symbol table
 * @return ERR_OK or error code (3, 4, 6)
 */
static ErrorCode check_decl(Node *decl, SymTable *st) {
  // check value first (variable does not exist yet)
  Node *init = decl->as.decl.init;
  ErrorCode res = check_expr(init, st);
  if (res != ERR_OK) {
    return res;
  }

  DataType varType = decl->dataType;
  if (varType == TYPE_UNKNOWN) {
    // no type -> take type of the value
    varType = init->dataType;
    if (varType == TYPE_UNKNOWN) {
      return ERR_TYPE;
    }
  } else {
    // type given -> value must match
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
  decl->as.decl.id->as.ident.id = sym->id; // id for codegen
  return ERR_OK;
}

/* Checks assignment: variable must exist, be var and value must match.
 *
 * @param node assignment
 * @param st   symbol table
 * @return ERR_OK or error code (3, 6, 7)
 */
static ErrorCode check_assign(Node *node, SymTable *st) {
  Node *rightSide = node->as.assign.value;
  ErrorCode res = check_expr(rightSide, st);
  if (res != ERR_OK) {
    return res;
  }
  const char *name = node->as.assign.id->as.ident.name;
  const Symbol *sym = symtable_lookup_var(st, name);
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
  // type and id for codegen
  node->as.assign.id->dataType = sym->type;
  node->as.assign.id->as.ident.id = sym->id;
  return ERR_OK;
}

/* Checks one statement by its kind (other nodes are expressions).
 *
 * @param node statement
 * @param st   symbol table
 * @return ERR_OK or error code
 */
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

/* Checks all statements of a block in a new scope.
 *
 * @param block block
 * @param st    symbol table
 * @return ERR_OK or error code
 */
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

/* Checks one function: parameters, body and return type.
 * If return type is not given, it is taken from the body.
 *
 * @param func function
 * @param st   symbol table
 * @return ERR_OK or error code
 */
static ErrorCode check_function(Node *func, SymTable *st) {
  Symbol *function =
      symtable_lookup_func(st, func->as.funcDecl.id->as.ident.name);
  if (function == NULL) {
    return ERR_INTERNAL;
  }
  // 0 = not checked, 1 = checking now, 2 = done
  if (function->checkState == 2) {
    return ERR_OK;
  }
  function->checkState = 1;
  currentFunc = function;
  ErrorCode res = symtable_push_scope(st);
  if (res != ERR_OK) {
    return res;
  }
  // parameters are val variables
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
  // body is a block or expression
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
  // compare result of body with return type
  DataType resBody = body_result_type(body);
  if (currentFunc->hasExplicitReturn) {
    if (currentFunc->returnType != TYPE_UNIT &&
        !types_compatible(currentFunc->returnType, resBody)) {
      return ERR_TYPE;
    }
  } else {
    // no return type -> take it from the body
    if (resBody == TYPE_UNKNOWN) {
      return ERR_TYPE;
    }
    if (currentFunc->isMain && resBody != TYPE_UNIT) {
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

/* Second pass: checks all functions.
 *
 * @param root first function of the program
 * @param st   symbol table
 * @return ERR_OK or first error code
 */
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

/* Semantic analysis of the whole program (see semantic.h). */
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