/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: tests/test_semantic.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Tests for the first semantic pass (collecting functions, @main)
 * AI use: Written mostly using Claude Opus 5.5, prompt: "make tests for
 * semantic.c?" (semantic.c, ast.h, symtable.h and builtins.h provided as
 * context).
 */

#include <criterion/criterion.h>

#include "../src/ast.h"
#include "../src/builtins.h"
#include "../src/semantic.h"
#include "../src/symtable.h"

static SymTable st;
static Node *program; // root of the AST built by the test

static void setup(void) {
  cr_assert_eq(symtable_init(&st), ERR_OK, "symtable_init failed");
  cr_assert_eq(builtins_register(&st), ERR_OK, "builtins_register failed");
  program = NULL;
}

static void teardown(void) {
  // node_free is expected to free the node with everything it owns
  if (program != NULL) {
    node_free(program);
  }
  symtable_destroy(&st);
}

// ---------------------------------------------------------------- helpers

/** Creates an identifier node with its own copy of the name. */
static Node *make_ident(const char *name) {
  Node *n = node_new(NODE_IDENT);
  cr_assert_not_null(n);
  n->next = NULL;
  n->dataType = TYPE_UNKNOWN;
  n->as.ident.name = str_copy(name);
  cr_assert_not_null(n->as.ident.name);
  return n;
}

/** Creates a parameter `name: type`. */
static Node *make_param(const char *name, DataType type) {
  Node *n = node_new(NODE_PARAM);
  cr_assert_not_null(n);
  n->next = NULL;
  n->dataType = type;
  n->as.param.id = make_ident(name);
  return n;
}
/** Creates a body block with a single literal of the given type
 *  (`()` for Unit), so the body result matches the return type. */
static Node *make_body(DataType type) {
  Node *lit = node_new(NODE_LITERAL);
  cr_assert_not_null(lit);
  lit->next = NULL;
  lit->dataType = type;

  Node *block = node_block();
  cr_assert_not_null(block);
  node_add_to_block(block, lit);
  return block;
}
/**
 * Creates a function declaration. @p returnType is TYPE_UNKNOWN when the
 * return type is not given in the header. @p params is a list linked by next
 * (or NULL).
 *
 */
static Node *make_func(const char *name, bool isMain, DataType returnType,
                       Node *params) {
  Node *n = node_new(NODE_FUNCDECL);
  cr_assert_not_null(n);
  n->next = NULL;
  n->dataType = returnType;
  n->as.funcDecl.isMain = isMain;
  n->as.funcDecl.id = make_ident(name);
  n->as.funcDecl.params = params;
  DataType bodyType = (returnType == TYPE_UNKNOWN) ? TYPE_UNIT : returnType;
  n->as.funcDecl.body = make_body(bodyType);
  return n;
}

/** Appends a function to the program. */
static void add_func(Node *func) { program = node_list_append(program, func); }

/** Runs the analysis and checks the result. */
static void expect(ErrorCode code) {
  ErrorCode res = semantic_analyze(program, &st);
  cr_assert_eq(res, code, "expected error %d, got %d", code, res);
}

// ---------------------------------------------------------------- valid

TestSuite(semantic_funcs, .init = setup, .fini = teardown);

Test(semantic_funcs, only_main) {
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_OK);
}

Test(semantic_funcs, main_called_main) {
  // "main" is an ordinary identifier, not a keyword
  add_func(make_func("main", true, TYPE_UNIT, NULL));
  expect(ERR_OK);
}

Test(semantic_funcs, main_without_return_type) {
  // the type is inferred later, the first pass must not reject it
  add_func(make_func("run", true, TYPE_UNKNOWN, NULL));
  expect(ERR_OK);
}

Test(semantic_funcs, main_not_first) {
  // like the example in the specification: factorial before @main
  add_func(make_func("factorial", false, TYPE_INT, make_param("n", TYPE_INT)));
  add_func(make_func("runFoo", true, TYPE_UNIT, NULL));
  expect(ERR_OK);
}

Test(semantic_funcs, main_in_the_middle) {
  add_func(make_func("a", false, TYPE_INT, NULL));
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  add_func(make_func("b", false, TYPE_STRING, NULL));
  expect(ERR_OK);
}

Test(semantic_funcs, functions_are_registered) {
  Node *params = make_param("a", TYPE_INT);
  node_list_append(params, make_param("b", TYPE_STRING));
  node_list_append(params, make_param("c", TYPE_DOUBLE));
  add_func(make_func("foo", false, TYPE_DOUBLE, params));
  add_func(make_func("bar", false, TYPE_UNKNOWN, NULL));
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_OK);

  Symbol *foo = symtable_lookup_func(&st, "foo");
  cr_assert_not_null(foo, "foo was not registered");
  cr_assert_eq(foo->paramCount, 3);
  cr_assert_eq(foo->paramTypes[0], TYPE_INT);
  cr_assert_eq(foo->paramTypes[1], TYPE_STRING);
  cr_assert_eq(foo->paramTypes[2], TYPE_DOUBLE);
  cr_assert_eq(foo->returnType, TYPE_DOUBLE);
  cr_assert_eq(foo->hasExplicitReturn, true);
  cr_assert_eq(foo->isMain, false);

  Symbol *bar = symtable_lookup_func(&st, "bar");
  cr_assert_not_null(bar, "bar was not registered");
  cr_assert_eq(bar->paramCount, 0);
  cr_assert_null(bar->paramTypes);
  cr_assert_eq(bar->hasExplicitReturn, false);

  Symbol *run = symtable_lookup_func(&st, "run");
  cr_assert_not_null(run, "run was not registered");
  cr_assert_eq(run->isMain, true);
}

Test(semantic_funcs, builtins_still_there) {
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_OK);
  cr_assert_not_null(symtable_lookup_func(&st, "print"));
  cr_assert_not_null(symtable_lookup_func(&st, "subStr"));
}

// ---------------------------------------------------------------- error 3

Test(semantic_funcs, empty_program) {
  // program = NULL: only the prolog, no functions at all
  expect(ERR_UNDEFINED);
}

Test(semantic_funcs, no_main) {
  add_func(make_func("foo", false, TYPE_INT, NULL));
  add_func(make_func("bar", false, TYPE_UNIT, NULL));
  expect(ERR_UNDEFINED);
}

// ---------------------------------------------------------------- error 4

Test(semantic_funcs, two_mains) {
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  add_func(make_func("run2", true, TYPE_UNIT, NULL));
  expect(ERR_REDEFINITION);
}

Test(semantic_funcs, duplicate_function) {
  add_func(make_func("foo", false, TYPE_INT, NULL));
  add_func(make_func("foo", false, TYPE_INT, NULL));
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_REDEFINITION);
}

Test(semantic_funcs, overloading_not_allowed) {
  add_func(make_func("foo", false, TYPE_INT, make_param("a", TYPE_INT)));
  add_func(make_func("foo", false, TYPE_INT, make_param("a", TYPE_STRING)));
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_REDEFINITION);
}

Test(semantic_funcs, redefine_builtin) {
  add_func(make_func("print", false, TYPE_UNIT, make_param("x", TYPE_INT)));
  add_func(make_func("run", true, TYPE_UNIT, NULL));
  expect(ERR_REDEFINITION);
}

Test(semantic_funcs, main_named_like_builtin) {
  add_func(make_func("readInt", true, TYPE_UNIT, NULL));
  expect(ERR_REDEFINITION);
}

// ---------------------------------------------------------------- error 5

Test(semantic_funcs, main_with_param) {
  add_func(make_func("run", true, TYPE_UNIT, make_param("x", TYPE_INT)));
  expect(ERR_CALL);
}

Test(semantic_funcs, main_with_more_params) {
  Node *params = make_param("a", TYPE_INT);
  node_list_append(params, make_param("b", TYPE_STRING));
  add_func(make_func("run", true, TYPE_UNIT, params));
  expect(ERR_CALL);
}

// ---------------------------------------------------------------- error 6

Test(semantic_funcs, main_returns_int) {
  add_func(make_func("run", true, TYPE_INT, NULL));
  expect(ERR_TYPE);
}

Test(semantic_funcs, main_returns_string) {
  add_func(make_func("run", true, TYPE_STRING, NULL));
  expect(ERR_TYPE);
}

// ---------------------------------------------------------------- internal

TestSuite(semantic_internal);

Test(semantic_internal, null_symtable) {
  cr_assert_eq(semantic_analyze(NULL, NULL), ERR_INTERNAL);
}