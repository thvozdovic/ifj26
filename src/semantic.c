/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Semantic analysis of the AST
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

/* Symbol of the function whose body is currently being checked
 * (used by return checks), NULL outside of a function. */
static Symbol *currentFunc = NULL;

/* First function of the program, used to find a function node by name. */
static Node *programRoot = NULL;

/* First pass: registers all user functions in the symbol table, so they can
 * be called before their definition. Also checks the @main function.
 *
 * @param root first function of the program (functions are linked by next)
 * @param st   symbol table (built-in functions are already registered)
 * @return ERR_OK, ERR_REDEFINITION (duplicate function or more @main),
 *         ERR_UNDEFINED (no @main), ERR_CALL (@main with parameters),
 *         ERR_TYPE (@main with a return type other than Unit)
 *         or ERR_INTERNAL
 */
static ErrorCode collect_functions(Node *root, SymTable *st) {
  int mainCnt = 0;
  Node *func = root;

  while (func != NULL) {
    // function name
    const char *name = func->as.funcDecl.id->as.ident.name;
    // count parameters
    int paramCount = 0;
    Node *param = func->as.funcDecl.params;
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
    // return type and whether it was given in the header
    DataType returnType = func->dataType;
    bool hasExplicitReturn = func->dataType != TYPE_UNKNOWN;
    // register the function (symtable copies paramTypes) and free the array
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
  // no @main in the whole program
  if (mainCnt == 0) {
    return ERR_UNDEFINED;
  }
  return ERR_OK;
}

/* Checks if a value of type source can be stored where type target is
 * expected (variable, parameter, return value).
 *
 * @param target expected type
 * @param source type of the value
 * @return true if the types are the same or target is Double and source is
 *         Int (the only implicit conversion), false otherwise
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

/* Returns the result type of a binary operator applied to operands of the
 * given types.
 *
 * @param op    binary operator (+, -, *, /, <, >, <=, >=, ==, !=)
 * @param left  type of the left operand
 * @param right type of the right operand
 * @return + - * / : Int if both are Int, Double if at least one is Double,
 *                   String for String + String
 *         < > <= >= : Bool for two numbers or two Strings
 *         == !=     : Bool for two numbers or two values of the same type
 *         TYPE_UNKNOWN if the operator cannot be used with these types
 */
static DataType binary_result(OpType op, DataType left, DataType right) {
  switch (op) {
  case OP_PLUS:
    // both String -> concatenation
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
    // at least one Double -> Double
    return TYPE_DOUBLE;

  case OP_MINUS:
  case OP_MUL:
  case OP_DIV:
    // one of the sides is not a number -> error
    if (!is_numeric(left) || !is_numeric(right)) {
      return TYPE_UNKNOWN;
    }
    // both Int -> Int (division is integer division)
    if (left == TYPE_INT && right == TYPE_INT) {
      return TYPE_INT;
    }
    // at least one Double -> Double
    return TYPE_DOUBLE;

  case OP_LT:
  case OP_GT:
  case OP_LE:
  case OP_GE:
    // two numbers or two Strings (lexicographic comparison)
    if (is_numeric(left) && is_numeric(right)) {
      return TYPE_BOOL;
    }
    if (left == TYPE_STRING && right == TYPE_STRING) {
      return TYPE_BOOL;
    }
    return TYPE_UNKNOWN;

  case OP_EQ:
  case OP_NE:
    // Bool cannot be compared without BOOLTHEN, unknown types never match
    if (left == TYPE_BOOL || left == TYPE_UNKNOWN || right == TYPE_BOOL ||
        right == TYPE_UNKNOWN) {
      return TYPE_UNKNOWN;
    }
    // two numbers or two values of the same type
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

/* Checks an if statement: the condition must be Bool, both branches are
 * checked as blocks with their own scope.
 *
 * @param node if statement
 * @param st   symbol table
 * @return ERR_OK, ERR_TYPE (condition is not Bool) or an error from the
 *         condition or branches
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
  // else is optional with BOOLTHEN
  if (node->as.ifStatement.elseBranch != NULL) {
    res = check_block(node->as.ifStatement.elseBranch, st);
    if (res != ERR_OK) {
      return res;
    }
  }
  return ERR_OK;
}

/* Checks a while loop: the condition must be Bool, the body is checked as a
 * block with its own scope.
 *
 * @param node while statement
 * @param st   symbol table
 * @return ERR_OK, ERR_TYPE (condition is not Bool) or an error from the
 *         condition or body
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

/* Checks a function call: the called function must exist and the arguments
 * must match its parameters. Writes the return type of the function into
 * the call node.
 *
 * AI-GENERATED (Claude Opus 5.5): the part checking a function that has no
 * explicit return type and was not checked yet.
 * Prompt (translated from Slovak): "Write the whole check_call function for
 * me, including checking a called function that has no explicit return type
 * and has not been checked yet (step 4b)."
 *
 * @param node function call
 * @param st   symbol table
 * @return ERR_OK, ERR_UNDEFINED (function does not exist),
 *         ERR_CALL (wrong number or type of arguments),
 *         ERR_TYPE (recursion without an explicit return type),
 *         ERR_INTERNAL or an error from the arguments
 */
static ErrorCode check_call(Node *node, SymTable *st) {
  const char *name = node->as.funcCall.id->as.ident.name;
  Symbol *sym = symtable_lookup_func(st, name);
  if (sym == NULL) {
    return ERR_UNDEFINED;
  }
  // arguments: count and types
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
    // Any (print, toStr) accepts every type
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

  // function without an explicit return type that was not checked yet:
  // check it now, so its return type is known
  if (!sym->hasExplicitReturn && sym->checkState != 2) {
    if (sym->checkState == 1) {
      return ERR_TYPE; // recursion without an explicit return type
    }
    Node *callee = find_func_node(name);
    if (callee == NULL) {
      return ERR_INTERNAL;
    }
    // save the state of the calling function
    Symbol *savedFunc = currentFunc;
    Scope *savedTop = st->top;
    // the called function must not see local variables of the caller
    st->top = NULL;
    ErrorCode res = check_function(callee, st);
    // on error the called function may have left its scopes open
    while (st->top != NULL) {
      symtable_pop_scope(st);
    }
    // restore the state of the calling function
    st->top = savedTop;
    currentFunc = savedFunc;

    if (res != ERR_OK) {
      return res;
    }
  }
  node->dataType = sym->returnType;
  return ERR_OK;
}

/* Checks a return statement in the current function. A return without a
 * value is allowed only in a function with explicit return type Unit.
 * A return with a value needs an explicit return type and a compatible
 * value (in a Unit function the value is discarded).
 *
 * @param node return statement
 * @param st   symbol table
 * @return ERR_OK, ERR_SEMANTIC_OTHER (return without a value not allowed),
 *         ERR_TYPE (no explicit return type or incompatible value)
 *         or an error from the value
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

/* Returns the last statement of a branch: the last statement of a block,
 * or the branch itself if it is a single statement.
 *
 * @param branch block or single statement
 * @return last statement
 */
static Node *last_statement(Node *branch) {
  if (branch->kind == NODE_BLOCK) {
    return branch->as.blockStatement.last;
  }
  return branch;
}

/* Checks if a branch ends with return. If it ends with another if, both of
 * its branches must end with return (checked recursively).
 *
 * @param branch block, single statement or NULL (missing else)
 * @return true if every path ends with return, false otherwise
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

/* Checks if the result of a branch is Unit. If it ends with another if,
 * both of its branches must be Unit (checked recursively).
 *
 * @param branch block, single statement or NULL (missing else)
 * @return true if the result of every path is Unit, false otherwise
 */
static bool results_unit(Node *branch) {
  if (branch == NULL) {
    return true; // missing else behaves like a branch with ()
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

/* Returns the type of the result of a function body (the value of its last
 * statement). Must be called after the body was checked.
 *
 * @param body block or single expression (one-line function)
 * @return type of the result, TYPE_UNIT for declaration, assignment and
 *         while, the return type of the function if the body ends with
 *         return, TYPE_UNKNOWN for an if that is not allowed at the end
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
    // if is not an expression: allowed at the end only if all branches
    // return, or all branches are Unit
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

/* Finds the declaration node of a function by its name.
 *
 * @param name name of the function
 * @return function node, NULL if not found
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

/* Checks an expression and writes its type into expr->dataType
 * (recursively for operands).
 *
 * @param expr expression (literal, variable, operator or function call)
 * @param st   symbol table
 * @return ERR_OK, ERR_UNDEFINED (undefined variable or function),
 *         ERR_TYPE (operator used with wrong types) or an error from a call
 */
static ErrorCode check_expr(Node *expr, SymTable *st) {
  switch (expr->kind) {
  case NODE_LITERAL:
    // type was already set by the parser
    return ERR_OK;

  case NODE_IDENT: {
    Symbol *sym = symtable_lookup_var(st, expr->as.ident.name);
    if (sym == NULL) {
      return ERR_UNDEFINED;
    }
    expr->dataType = sym->type;
    expr->as.ident.id = sym->id; // for unique names in codegen
    return ERR_OK;
  }
  case NODE_BINARY: {
    // operands are evaluated from left to right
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
    // unary minus: only for numbers, keeps the type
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

/* Checks a variable declaration (val/var): checks the initial value, infers
 * the type if it is not given or checks compatibility with the given type,
 * then defines the variable in the current scope.
 *
 * @param decl declaration
 * @param st   symbol table
 * @return ERR_OK, ERR_TYPE (type cannot be inferred or is incompatible),
 *         ERR_REDEFINITION (variable already defined in this block)
 *         or an error from the initial value
 */
static ErrorCode check_decl(Node *decl, SymTable *st) {
  // the initial value is checked before the new variable exists
  Node *init = decl->as.decl.init;
  ErrorCode res = check_expr(init, st);
  if (res != ERR_OK) {
    return res;
  }

  DataType varType = decl->dataType;
  if (varType == TYPE_UNKNOWN) {
    // type not given -> inferred from the initial value
    varType = init->dataType;
    if (varType == TYPE_UNKNOWN || varType == TYPE_BOOL) {
      return ERR_TYPE;
    }
  } else {
    // type given -> initial value must be compatible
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
  decl->as.decl.id->as.ident.id = sym->id; // for unique names in codegen
  return ERR_OK;
}

/* Checks an assignment: the variable must exist, be mutable (var) and the
 * value must be compatible with its type.
 *
 * @param node assignment
 * @param st   symbol table
 * @return ERR_OK, ERR_UNDEFINED (variable does not exist),
 *         ERR_IMMUTABLE (val or parameter), ERR_TYPE (incompatible value)
 *         or an error from the value
 */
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
  // type and id of the variable for codegen (e.g. INT2FLOAT, unique name)
  node->as.assign.id->dataType = sym->type;
  node->as.assign.id->as.ident.id = sym->id;
  return ERR_OK;
}

/* Checks one statement according to its kind. Anything that is not a
 * statement is checked as an expression.
 *
 * @param node statement
 * @param st   symbol table
 * @return ERR_OK or an error from the statement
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
 * @return ERR_OK, ERR_INTERNAL or an error from a statement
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

/* Checks one function: defines its parameters (immutable) in a new scope,
 * checks its body and its result. If the return type is not given, it is
 * inferred from the body. A function is checked only once.
 *
 * @param func function declaration
 * @param st   symbol table
 * @return ERR_OK, ERR_REDEFINITION (duplicate parameter),
 *         ERR_TYPE (result does not match or cannot be inferred),
 *         ERR_INTERNAL or an error from the body
 */
static ErrorCode check_function(Node *func, SymTable *st) {
  Symbol *function =
      symtable_lookup_func(st, func->as.funcDecl.id->as.ident.name);
  if (function == NULL) {
    return ERR_INTERNAL;
  }
  // checkState: 0 = not checked, 1 = being checked, 2 = done
  if (function->checkState == 2) {
    return ERR_OK;
  }
  function->checkState = 1;
  currentFunc = function;
  ErrorCode res = symtable_push_scope(st);
  if (res != ERR_OK) {
    return res;
  }
  // parameters behave like immutable local variables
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
  // body is a block or a single expression (one-line function)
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
  // result of the body vs. return type
  DataType resBody = body_result_type(body);
  if (currentFunc->hasExplicitReturn) {
    // in a Unit function the result is discarded
    if (currentFunc->returnType != TYPE_UNIT &&
        !types_compatible(currentFunc->returnType, resBody)) {
      return ERR_TYPE;
    }
  } else {
    // return type not given -> inferred from the body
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

/* Second pass: checks the bodies of all functions.
 *
 * @param root first function of the program
 * @param st   symbol table
 * @return ERR_OK or the first error found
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

/* Runs the semantic analysis of the whole program (see semantic.h). */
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