/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: tests/test_semantic_body.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Tests for the second semantic pass (function bodies:
 *              declarations, assignments, expressions, if/while, calls,
 *              return and return types)
 * AI use: Written mostly using Claude Opus 5.5, prompt: "make tests for second
 * part of semantic" (semantic.c, ast.h, symtable.h and the first-pass tests
 * provided as context).
 */

#include <criterion/criterion.h>
#include <stdarg.h>

#include "../src/ast.h"
#include "../src/builtins.h"
#include "../src/semantic.h"
#include "../src/symtable.h"

static SymTable st;
static Node *program;

static void setup(void) {
  cr_assert_eq(symtable_init(&st), ERR_OK, "symtable_init failed");
  cr_assert_eq(builtins_register(&st), ERR_OK, "builtins_register failed");
  program = NULL;
}

static void teardown(void) {
  if (program != NULL) {
    node_free(program);
  }
  symtable_destroy(&st);
}

// ================================================================ helpers
// Every helper builds one AST node by hand, so the tests do not need the
// parser. All of them set `next` to NULL and fill only their own fields.

static Node *new_node(NodeKind kind, DataType type) {
  Node *n = node_new(kind);
  cr_assert_not_null(n);
  n->next = NULL;
  n->dataType = type;
  return n;
}

/** Identifier `name` (variable use, or the name part of other nodes). */
static Node *id(const char *name) {
  Node *n = new_node(NODE_IDENT, TYPE_UNKNOWN);
  n->as.ident.name = str_copy(name);
  cr_assert_not_null(n->as.ident.name);
  return n;
}

/** Literals. The value does not matter for semantics, only the type. */
static Node *lit_int(void) {
  Node *n = new_node(NODE_LITERAL, TYPE_INT);
  n->as.literal.value.i = 1;
  return n;
}
static Node *lit_double(void) {
  Node *n = new_node(NODE_LITERAL, TYPE_DOUBLE);
  n->as.literal.value.d = 1.5;
  return n;
}
static Node *lit_string(void) {
  Node *n = new_node(NODE_LITERAL, TYPE_STRING);
  n->as.literal.value.s = str_copy("abc");
  return n;
}
static Node *lit_unit(void) { return new_node(NODE_LITERAL, TYPE_UNIT); }

static Node *lit_bool(void) { return new_node(NODE_LITERAL, TYPE_BOOL); }

/** `left op right` */
static Node *bin(OpType op, Node *left, Node *right) {
  Node *n = new_node(NODE_BINARY, TYPE_UNKNOWN);
  n->as.binary.op = op;
  n->as.binary.left = left;
  n->as.binary.right = right;
  return n;
}

/** `-expr` */
static Node *neg(Node *expr) {
  Node *n = new_node(NODE_UNARY, TYPE_UNKNOWN);
  n->as.unary.op = OP_MINUS;
  n->as.unary.expression = expr;
  return n;
}

static Node *not_(Node *expr) {
  Node *n = new_node(NODE_UNARY, TYPE_UNKNOWN);
  n->as.unary.op = OP_NOT;
  n->as.unary.expression = expr;
  return n;
}

/** `val/var name [: type] = init`; type TYPE_UNKNOWN = not given. */
static Node *decl(bool isMutable, const char *name, DataType type, Node *init) {
  Node *n = new_node(NODE_DECL, type);
  n->as.decl.isMutable = isMutable;
  n->as.decl.id = id(name);
  n->as.decl.init = init;
  return n;
}
#define VAL(name, init) decl(false, (name), TYPE_UNKNOWN, (init))
#define VAR(name, init) decl(true, (name), TYPE_UNKNOWN, (init))

/** `name = value` */
static Node *assign(const char *name, Node *value) {
  Node *n = new_node(NODE_ASSIGN, TYPE_UNKNOWN);
  n->as.assign.id = id(name);
  n->as.assign.value = value;
  return n;
}

/** Block from a NULL-terminated list of statements. */
static Node *block(Node *first, ...) {
  Node *b = node_block();
  cr_assert_not_null(b);
  va_list ap;
  va_start(ap, first);
  for (Node *s = first; s != NULL; s = va_arg(ap, Node *)) {
    node_add_to_block(b, s);
  }
  va_end(ap);
  return b;
}

/** `if cond then thenB else elseB` (elseB may be NULL) */
static Node *if_(Node *cond, Node *thenB, Node *elseB) {
  Node *n = new_node(NODE_IF, TYPE_UNKNOWN);
  n->as.ifStatement.cond = cond;
  n->as.ifStatement.thenBranch = thenB;
  n->as.ifStatement.elseBranch = elseB;
  return n;
}

/** `while cond do body` */
static Node *while_(Node *cond, Node *body) {
  Node *n = new_node(NODE_WHILE, TYPE_UNKNOWN);
  n->as.whileStatement.cond = cond;
  n->as.whileStatement.body = body;
  return n;
}

/** Call `name(args...)` from a NULL-terminated list of arguments. */
static Node *call(const char *name, ...) {
  Node *n = new_node(NODE_CALL, TYPE_UNKNOWN);
  n->as.funcCall.id = id(name);
  n->as.funcCall.args = NULL;
  va_list ap;
  va_start(ap, name);
  for (Node *a = va_arg(ap, Node *); a != NULL; a = va_arg(ap, Node *)) {
    n->as.funcCall.args = node_list_append(n->as.funcCall.args, a);
  }
  va_end(ap);
  return n;
}

/** `return [value]` (value may be NULL) */
static Node *ret(Node *value) {
  Node *n = new_node(NODE_RETURN, TYPE_UNKNOWN);
  n->as.returnStatement.value = value;
  return n;
}

/** Parameter `name: type` */
static Node *param(const char *name, DataType type) {
  Node *n = new_node(NODE_PARAM, type);
  n->as.param.id = id(name);
  return n;
}

/** Adds `def name(params)[: retType] = body` to the program. */
static Node *func(const char *name, bool isMain, DataType retType, Node *params,
                  Node *body) {
  Node *n = new_node(NODE_FUNCDECL, retType);
  n->as.funcDecl.isMain = isMain;
  n->as.funcDecl.id = id(name);
  n->as.funcDecl.params = params;
  n->as.funcDecl.body = body;
  program = node_list_append(program, n);
  return n;
}

/** Adds `@main def run(): Unit = body`. */
static void main_with(Node *body) { func("run", true, TYPE_UNIT, NULL, body); }

/** Adds an empty `@main def run(): Unit = ()` (when the test is elsewhere). */
static void empty_main(void) { main_with(block(lit_unit(), NULL)); }

static void expect(ErrorCode code) {
  ErrorCode res = semantic_analyze(program, &st);
  cr_assert_eq(res, code, "expected error %d, got %d", code, res);
}

/** `object.name` */
static Node *member(Node *object, const char *name) {
  Node *n = new_node(NODE_MEMBER, TYPE_UNKNOWN);
  n->as.member.object = object;
  n->as.member.name = str_copy(name);
  return n;
}

// ================================================================ val / var

TestSuite(semantic_decl, .init = setup, .fini = teardown);

Test(semantic_decl, inferred_type) {
  Node *d = VAL("x", lit_int());
  main_with(block(d, NULL));
  expect(ERR_OK);
  cr_assert_eq(d->dataType, TYPE_INT, "inferred type must be written to node");
}

Test(semantic_decl, explicit_type) {
  main_with(block(decl(false, "x", TYPE_STRING, lit_string()), NULL));
  expect(ERR_OK);
}

Test(semantic_decl, int_to_double) {
  main_with(block(decl(false, "x", TYPE_DOUBLE, lit_int()), NULL));
  expect(ERR_OK);
}

Test(semantic_decl, double_to_int) {
  main_with(block(decl(false, "x", TYPE_INT, lit_double()), NULL));
  expect(ERR_TYPE);
}

Test(semantic_decl, string_to_int) {
  main_with(block(decl(false, "x", TYPE_INT, lit_string()), NULL));
  expect(ERR_TYPE);
}

Test(semantic_decl, unit_value) {
  main_with(block(VAL("u", lit_unit()), NULL));
  expect(ERR_OK);
}

Test(semantic_decl, bool_can_be_stored) {
  Node *d = VAL("b", bin(OP_LT, lit_int(), lit_int()));
  main_with(block(d, NULL));
  expect(ERR_OK);
  cr_assert_eq(d->dataType, TYPE_BOOL);
}

Test(semantic_decl, undefined_in_init) {
  main_with(block(VAL("x", id("y")), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_decl, self_reference) {
  // val x = x  (the new x does not exist yet)
  main_with(block(VAL("x", id("x")), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_decl, uses_earlier_variable) {
  main_with(block(VAL("a", lit_int()), VAL("b", id("a")), NULL));
  expect(ERR_OK);
}

Test(semantic_decl, redefinition_same_block) {
  main_with(block(VAL("x", lit_int()), VAR("x", lit_int()), NULL));
  expect(ERR_REDEFINITION);
}

Test(semantic_decl, shadowing_in_inner_block) {
  // val x = 1; if 1 < 2 then { val x = "s" } else { () }
  main_with(
      block(VAL("x", lit_int()),
            if_(bin(OP_LT, lit_int(), lit_int()),
                block(VAL("x", lit_string()), NULL), block(lit_unit(), NULL)),
            NULL));
  expect(ERR_OK);
}

Test(semantic_decl, not_visible_after_block) {
  // if ... then { val y = 1 } else { () }; val z = y
  main_with(
      block(if_(bin(OP_LT, lit_int(), lit_int()),
                block(VAL("y", lit_int()), NULL), block(lit_unit(), NULL)),
            VAL("z", id("y")), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_decl, sibling_branches_independent) {
  main_with(block(if_(bin(OP_LT, lit_int(), lit_int()),
                      block(VAL("y", lit_int()), NULL),
                      block(VAL("y", lit_string()), NULL)),
                  NULL));
  expect(ERR_OK);
}

// ================================================================ assignment

TestSuite(semantic_assign, .init = setup, .fini = teardown);

Test(semantic_assign, var_ok) {
  main_with(block(VAR("x", lit_int()), assign("x", lit_int()), NULL));
  expect(ERR_OK);
}

Test(semantic_assign, to_val) {
  main_with(block(VAL("x", lit_int()), assign("x", lit_int()), NULL));
  expect(ERR_IMMUTABLE);
}

Test(semantic_assign, to_parameter) {
  func("f", false, TYPE_UNIT, param("a", TYPE_INT),
       block(assign("a", lit_int()), NULL));
  empty_main();
  expect(ERR_IMMUTABLE);
}

Test(semantic_assign, undefined) {
  main_with(block(assign("x", lit_int()), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_assign, wrong_type) {
  main_with(block(VAR("x", lit_int()), assign("x", lit_string()), NULL));
  expect(ERR_TYPE);
}

Test(semantic_assign, int_to_double_var) {
  Node *a = assign("d", lit_int());
  main_with(block(VAR("d", lit_double()), a, NULL));
  expect(ERR_OK);
  cr_assert_eq(a->as.assign.id->dataType, TYPE_DOUBLE,
               "left side must carry the variable type (for INT2FLOAT)");
}

Test(semantic_assign, type_not_lost_after_assign) {
  // var x = 1; x = 2; val y: Int = x
  main_with(block(VAR("x", lit_int()), assign("x", lit_int()),
                  decl(false, "y", TYPE_INT, id("x")), NULL));
  expect(ERR_OK);
}

// ================================================================ expressions

TestSuite(semantic_expr, .init = setup, .fini = teardown);

/** Puts `val r = expr` into main, checks the result and the type of r. */
static void expect_expr(Node *expr, ErrorCode code, DataType type) {
  Node *d = VAL("r", expr);
  main_with(block(d, NULL));
  expect(code);
  if (code == ERR_OK) {
    cr_assert_eq(expr->dataType, type, "expected type %d, got %d", type,
                 expr->dataType);
  }
}

Test(semantic_expr, int_plus_int) {
  expect_expr(bin(OP_PLUS, lit_int(), lit_int()), ERR_OK, TYPE_INT);
}
Test(semantic_expr, int_plus_double) {
  expect_expr(bin(OP_PLUS, lit_int(), lit_double()), ERR_OK, TYPE_DOUBLE);
}
Test(semantic_expr, double_mul_int) {
  expect_expr(bin(OP_MUL, lit_double(), lit_int()), ERR_OK, TYPE_DOUBLE);
}
Test(semantic_expr, int_div_int) {
  expect_expr(bin(OP_DIV, lit_int(), lit_int()), ERR_OK, TYPE_INT);
}
Test(semantic_expr, string_concat) {
  expect_expr(bin(OP_PLUS, lit_string(), lit_string()), ERR_OK, TYPE_STRING);
}
Test(semantic_expr, string_plus_int) {
  expect_expr(bin(OP_PLUS, lit_string(), lit_int()), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_expr, string_minus_string) {
  expect_expr(bin(OP_MINUS, lit_string(), lit_string()), ERR_TYPE,
              TYPE_UNKNOWN);
}
Test(semantic_expr, unit_plus_unit) {
  expect_expr(bin(OP_PLUS, lit_unit(), lit_unit()), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_expr, nested) {
  // (1 + 2.5) * 3
  expect_expr(bin(OP_MUL, bin(OP_PLUS, lit_int(), lit_double()), lit_int()),
              ERR_OK, TYPE_DOUBLE);
}
Test(semantic_expr, unary_minus_int) {
  expect_expr(neg(lit_int()), ERR_OK, TYPE_INT);
}
Test(semantic_expr, unary_minus_double) {
  expect_expr(neg(lit_double()), ERR_OK, TYPE_DOUBLE);
}
Test(semantic_expr, unary_minus_string) {
  expect_expr(neg(lit_string()), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_expr, undefined_in_expression) {
  expect_expr(bin(OP_PLUS, lit_int(), id("nope")), ERR_UNDEFINED, TYPE_UNKNOWN);
}
Test(semantic_expr, variable_type_is_used) {
  // val a = 1.5; val r = a + 1
  Node *e = bin(OP_PLUS, id("a"), lit_int());
  main_with(block(VAL("a", lit_double()), VAL("r", e), NULL));
  expect(ERR_OK);
  cr_assert_eq(e->dataType, TYPE_DOUBLE);
}

Test(semantic_expr, expression_statement_checked) {
  // a lone expression as a statement must be checked too
  main_with(block(bin(OP_PLUS, lit_int(), id("nope")), lit_unit(), NULL));
  expect(ERR_UNDEFINED);
}

// ---- relational operators (tested in conditions, Bool cannot be stored)

/** Puts `if cond then () else ()` into main. */
static void expect_cond(Node *cond, ErrorCode code) {
  main_with(
      block(if_(cond, block(lit_unit(), NULL), block(lit_unit(), NULL)), NULL));
  expect(code);
}

Test(semantic_expr, lt_numbers) {
  expect_cond(bin(OP_LT, lit_int(), lit_double()), ERR_OK);
}
Test(semantic_expr, ge_strings) {
  expect_cond(bin(OP_GE, lit_string(), lit_string()), ERR_OK);
}
Test(semantic_expr, lt_string_int) {
  expect_cond(bin(OP_LT, lit_string(), lit_int()), ERR_TYPE);
}
Test(semantic_expr, eq_same_types) {
  expect_cond(bin(OP_EQ, lit_string(), lit_string()), ERR_OK);
}
Test(semantic_expr, eq_int_double) {
  expect_cond(bin(OP_EQ, lit_int(), lit_double()), ERR_OK);
}
Test(semantic_expr, ne_string_int) {
  expect_cond(bin(OP_NE, lit_string(), lit_int()), ERR_TYPE);
}
Test(semantic_expr, eq_units) {
  expect_cond(bin(OP_EQ, lit_unit(), lit_unit()), ERR_OK);
}
Test(semantic_expr, eq_of_bools) {
  // (1 < 2) == (3 < 4) is not allowed without BOOLTHEN
  expect_cond(bin(OP_EQ, bin(OP_LT, lit_int(), lit_int()),
                  bin(OP_LT, lit_int(), lit_int())),
              ERR_OK);
}

// ================================================================ if / while

TestSuite(semantic_control, .init = setup, .fini = teardown);

Test(semantic_control, if_int_condition) {
  main_with(block(
      if_(lit_int(), block(lit_unit(), NULL), block(lit_unit(), NULL)), NULL));
  expect(ERR_TYPE);
}

Test(semantic_control, while_ok) {
  main_with(
      block(VAR("i", lit_int()),
            while_(bin(OP_LT, id("i"), lit_int()),
                   block(assign("i", bin(OP_PLUS, id("i"), lit_int())), NULL)),
            NULL));
  expect(ERR_OK);
}

Test(semantic_control, while_string_condition) {
  main_with(block(while_(lit_string(), block(lit_unit(), NULL)), NULL));
  expect(ERR_TYPE);
}

Test(semantic_control, error_inside_while_body) {
  main_with(block(while_(bin(OP_LT, lit_int(), lit_int()),
                         block(assign("nope", lit_int()), NULL)),
                  NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_control, error_inside_else) {
  main_with(block(if_(bin(OP_LT, lit_int(), lit_int()), block(lit_unit(), NULL),
                      // val x = "abc"; val z: Int = x  -> 6
                      block(VAL("x", lit_string()),
                            decl(false, "z", TYPE_INT, id("x")), NULL)),
                  NULL));
  expect(ERR_TYPE);
}

// ================================================================ calls

TestSuite(semantic_call, .init = setup, .fini = teardown);

Test(semantic_call, print_any) {
  main_with(block(call("print", lit_int(), NULL),
                  call("print", lit_string(), NULL),
                  call("print", lit_unit(), NULL), NULL));
  expect(ERR_OK);
}

Test(semantic_call, builtin_result_type) {
  Node *c = call("readInt", NULL);
  main_with(block(decl(false, "n", TYPE_INT, c), NULL));
  expect(ERR_OK);
  cr_assert_eq(c->dataType, TYPE_INT);
}

Test(semantic_call, builtin_result_wrong_type) {
  main_with(block(decl(false, "s", TYPE_STRING, call("readInt", NULL)), NULL));
  expect(ERR_TYPE);
}

Test(semantic_call, wrong_arg_type) {
  main_with(block(call("strLength", lit_int(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, too_few_args) {
  main_with(block(call("subStr", lit_string(), lit_int(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, too_many_args) {
  main_with(block(call("chr", lit_int(), lit_int(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, args_to_no_param_function) {
  main_with(block(call("readLine", lit_int(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, int_arg_to_double_param) {
  main_with(block(call("toInt", lit_int(), NULL), NULL));
  expect(ERR_OK);
}

Test(semantic_call, double_arg_to_int_param) {
  main_with(block(call("chr", lit_double(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, undefined_function) {
  main_with(block(call("nope", NULL), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_call, undefined_variable_as_arg) {
  main_with(block(call("print", id("nope"), NULL), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_call, user_function_defined_later) {
  // @main first, then def foo(a: Int, b: String): Int = 1
  main_with(block(
      decl(false, "x", TYPE_INT, call("foo", lit_int(), lit_string(), NULL)),
      NULL));
  Node *params = param("a", TYPE_INT);
  node_list_append(params, param("b", TYPE_STRING));
  func("foo", false, TYPE_INT, params, block(lit_int(), NULL));
  expect(ERR_OK);
}

Test(semantic_call, user_function_wrong_arg) {
  func("foo", false, TYPE_INT, param("a", TYPE_INT), block(lit_int(), NULL));
  main_with(block(call("foo", lit_string(), NULL), NULL));
  expect(ERR_CALL);
}

Test(semantic_call, variable_is_not_a_function) {
  main_with(block(VAL("f", lit_int()), call("f", NULL), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_call, inferred_function_defined_later) {
  main_with(block(decl(false, "x", TYPE_INT, call("foo", NULL)), NULL));
  func("foo", false, TYPE_UNKNOWN, NULL, block(lit_int(), NULL));
  expect(ERR_OK);
}

// ================================================================ return

TestSuite(semantic_return, .init = setup, .fini = teardown);

Test(semantic_return, value_ok) {
  func("f", false, TYPE_INT, NULL, block(ret(lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_return, value_int_to_double) {
  func("f", false, TYPE_DOUBLE, NULL, block(ret(lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_return, value_wrong_type) {
  func("f", false, TYPE_INT, NULL, block(ret(lit_string()), NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_return, needs_explicit_type) {
  func("f", false, TYPE_UNKNOWN, NULL, block(ret(lit_int()), NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_return, bare_in_unit) {
  main_with(block(ret(NULL), NULL));
  expect(ERR_OK);
}

Test(semantic_return, bare_in_int) {
  func("f", false, TYPE_INT, NULL, block(ret(NULL), NULL));
  empty_main();
  expect(ERR_SEMANTIC_OTHER);
}

Test(semantic_return, bare_without_type) {
  func("f", false, TYPE_UNKNOWN, NULL, block(ret(NULL), NULL));
  empty_main();
  expect(ERR_SEMANTIC_OTHER);
}

Test(semantic_return, value_in_unit_is_discarded) {
  main_with(block(ret(lit_string()), NULL));
  expect(ERR_OK);
}

Test(semantic_return, nested_in_if) {
  func("f", false, TYPE_INT, NULL,
       block(if_(bin(OP_LT, lit_int(), lit_int()), block(ret(lit_int()), NULL),
                 block(ret(lit_string()), NULL)),
             lit_int(), NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_return, undefined_in_value) {
  func("f", false, TYPE_INT, NULL, block(ret(id("nope")), NULL));
  empty_main();
  expect(ERR_UNDEFINED);
}

// ================================================================ body result

TestSuite(semantic_body, .init = setup, .fini = teardown);

Test(semantic_body, last_expression) {
  func("f", false, TYPE_INT, NULL,
       block(VAL("a", lit_int()), bin(OP_PLUS, id("a"), lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_body, one_line_body) {
  // def add(a: Int, b: Int): Int = a + b   (body is not a block)
  Node *params = param("a", TYPE_INT);
  node_list_append(params, param("b", TYPE_INT));
  func("add", false, TYPE_INT, params, bin(OP_PLUS, id("a"), id("b")));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_body, one_line_wrong_type) {
  func("f", false, TYPE_INT, NULL, lit_string());
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_body, ends_with_decl) {
  func("f", false, TYPE_INT, NULL, block(VAL("a", lit_int()), NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_body, ends_with_while) {
  func("f", false, TYPE_INT, NULL,
       block(while_(bin(OP_LT, lit_int(), lit_int()), block(lit_unit(), NULL)),
             NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_body, unit_discards_result) {
  func("f", false, TYPE_UNIT, NULL, block(lit_string(), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_body, double_from_int) {
  func("f", false, TYPE_DOUBLE, NULL, block(lit_int(), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_body, inferred_int) {
  Node *f = func("f", false, TYPE_UNKNOWN, NULL, block(lit_int(), NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_INT, "inferred type must be written to node");
  cr_assert_eq(symtable_lookup_func(&st, "f")->returnType, TYPE_INT);
}

Test(semantic_body, inferred_unit) {
  Node *f =
      func("f", false, TYPE_UNKNOWN, NULL, block(VAL("a", lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_UNIT);
}

Test(semantic_body, inferred_bool) {
  Node *f = func("f", false, TYPE_UNKNOWN, NULL,
                 block(bin(OP_LT, lit_int(), lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_BOOL);
}

Test(semantic_body, inferred_used_later) {

  // def f() = 5 ; @main: val x: Int = f()   (f is checked first)
  func("f", false, TYPE_UNKNOWN, NULL, block(lit_int(), NULL));
  main_with(block(decl(false, "x", TYPE_INT, call("f", NULL)), NULL));
  expect(ERR_OK);
}
Test(semantic_body, main_inferred_not_unit) {
  // @main def run() = 5   -> inferred Int, @main must be Unit
  func("run", true, TYPE_UNKNOWN, NULL, block(lit_int(), NULL));
  expect(ERR_TYPE);
}

Test(semantic_body, main_inferred_unit) {
  // @main def run() = print(1)   -> inferred Unit, OK
  func("run", true, TYPE_UNKNOWN, NULL,
       block(call("print", lit_int(), NULL), NULL));
  expect(ERR_OK);
}
// ================================================================ if at end
// Without CONTROL, `if` is not an expression. A function body may end with
// `if` only if the return type is explicitly Unit, or all branches end with
// return, or the return type is not given and all branches are Unit.

TestSuite(semantic_if_end, .init = setup, .fini = teardown);

/** Condition used in all tests below: 1 < 2 */
static Node *cond(void) { return bin(OP_LT, lit_int(), lit_int()); }

Test(semantic_if_end, all_branches_return) {
  // def f(): Int = if .. then return 1 else return 2
  func("f", false, TYPE_INT, NULL,
       block(if_(cond(), block(ret(lit_int()), NULL),
                 block(ret(lit_int()), NULL)),
             NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_if_end, nested_if_all_return) {
  // def sign(x: Int): Int =
  //   if x < 0 then return -1
  //   else if x == 0 then return 0 else return 1
  func("sign", false, TYPE_INT, param("x", TYPE_INT),
       block(if_(bin(OP_LT, id("x"), lit_int()),
                 block(ret(neg(lit_int())), NULL),
                 block(if_(bin(OP_EQ, id("x"), lit_int()),
                           block(ret(lit_int()), NULL),
                           block(ret(lit_int()), NULL)),
                       NULL)),
             NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_if_end, one_branch_without_return) {
  // then ends with return, else ends with an expression
  func("f", false, TYPE_INT, NULL,
       block(if_(cond(), block(ret(lit_int()), NULL), block(lit_int(), NULL)),
             NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_if_end, nested_branch_without_return) {
  // the inner if has one branch without return
  func("f", false, TYPE_INT, NULL,
       block(if_(cond(), block(ret(lit_int()), NULL),
                 block(if_(cond(), block(ret(lit_int()), NULL),
                           block(call("print", lit_int(), NULL), NULL)),
                       NULL)),
             NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_if_end, branch_values_are_not_a_result) {
  // def f(): Int = if .. then 1 else 2   (needs CONTROL, error in base)
  func(
      "f", false, TYPE_INT, NULL,
      block(if_(cond(), block(lit_int(), NULL), block(lit_int(), NULL)), NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_if_end, explicit_unit_anything) {
  // def f(): Unit = if .. then 1 else "abc"   (result is discarded)
  func("f", false, TYPE_UNIT, NULL,
       block(if_(cond(), block(lit_int(), NULL), block(lit_string(), NULL)),
             NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_if_end, inferred_unit) {
  // def f() = if .. then print(1) else print("a")   -> Unit
  Node *f = func("f", false, TYPE_UNKNOWN, NULL,
                 block(if_(cond(), block(call("print", lit_int(), NULL), NULL),
                           block(call("print", lit_string(), NULL), NULL)),
                       NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_UNIT, "inferred type must be Unit");
}

Test(semantic_if_end, inferred_unit_with_decl_and_while) {
  // branches end with a declaration and with a while loop -> Unit
  Node *f =
      func("f", false, TYPE_UNKNOWN, NULL,
           block(if_(cond(), block(VAL("a", lit_int()), NULL),
                     block(while_(cond(), block(lit_unit(), NULL)), NULL)),
                 NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_UNIT);
}

Test(semantic_if_end, inferred_mixed_branches) {
  // one branch is Unit, the other Int -> cannot infer
  func("f", false, TYPE_UNKNOWN, NULL,
       block(if_(cond(), block(call("print", lit_int(), NULL), NULL),
                 block(lit_int(), NULL)),
             NULL));
  empty_main();
  expect(ERR_TYPE);
}

Test(semantic_if_end, missing_else_counts_as_unit) {
  // (BOOLTHEN) def f() = if .. then print(1)   -> Unit
  Node *f =
      func("f", false, TYPE_UNKNOWN, NULL,
           block(if_(cond(), block(call("print", lit_int(), NULL), NULL), NULL),
                 NULL));
  empty_main();
  expect(ERR_OK);
  cr_assert_eq(f->dataType, TYPE_UNIT);
}

Test(semantic_if_end, missing_else_is_not_return) {
  // (BOOLTHEN) def f(): Int = if .. then return 1   -> missing branch
  func("f", false, TYPE_INT, NULL,
       block(if_(cond(), block(ret(lit_int()), NULL), NULL), NULL));
  empty_main();
  expect(ERR_TYPE);
}

// ================================================================ parameters

TestSuite(semantic_params, .init = setup, .fini = teardown);

Test(semantic_params, used_in_body) {
  func("f", false, TYPE_INT, param("n", TYPE_INT),
       block(bin(OP_MUL, id("n"), lit_int()), NULL));
  empty_main();
  expect(ERR_OK);
}

Test(semantic_params, duplicate) {
  Node *params = param("a", TYPE_INT);
  node_list_append(params, param("a", TYPE_STRING));
  func("f", false, TYPE_UNIT, params, block(lit_unit(), NULL));
  empty_main();
  expect(ERR_REDEFINITION);
}

Test(semantic_params, not_visible_in_other_function) {
  func("f", false, TYPE_UNIT, param("a", TYPE_INT), block(lit_unit(), NULL));
  main_with(block(VAL("x", id("a")), NULL));
  expect(ERR_UNDEFINED);
}

Test(semantic_params, shadowed_in_body) {
  // def f(a: Int): String = { val a = "s"; a }
  func("f", false, TYPE_STRING, param("a", TYPE_INT),
       block(VAL("a", lit_string()), id("a"), NULL));
  empty_main();
  expect(ERR_OK);
}

// ================================================================ BOOLTHEN

TestSuite(semantic_boolthen, .init = setup, .fini = teardown);

Test(semantic_boolthen, and_or) {
  // val b = (1 < 2) && true || false
  Node *e =
      bin(OP_OR, bin(OP_AND, bin(OP_LT, lit_int(), lit_int()), lit_bool()),
          lit_bool());
  main_with(block(VAL("b", e), NULL));
  expect(ERR_OK);
  cr_assert_eq(e->dataType, TYPE_BOOL);
}

Test(semantic_boolthen, and_with_int) {
  main_with(block(VAL("b", bin(OP_AND, lit_bool(), lit_int())), NULL));
  expect(ERR_TYPE);
}

Test(semantic_boolthen, not_bool) {
  Node *e = not_(lit_bool());
  main_with(block(VAL("b", e), NULL));
  expect(ERR_OK);
  cr_assert_eq(e->dataType, TYPE_BOOL);
}

Test(semantic_boolthen, not_int) {
  main_with(block(VAL("b", not_(lit_int())), NULL));
  expect(ERR_TYPE);
}

Test(semantic_boolthen, minus_bool) {
  main_with(block(VAL("b", neg(lit_bool())), NULL));
  expect(ERR_TYPE);
}

Test(semantic_boolthen, bool_variable_as_condition) {
  // val ok = true; if ok then () else ()
  main_with(block(
      VAL("ok", lit_bool()),
      if_(id("ok"), block(lit_unit(), NULL), block(lit_unit(), NULL)), NULL));
  expect(ERR_OK);
}

Test(semantic_boolthen, bool_to_int_variable) {
  main_with(block(decl(false, "x", TYPE_INT, lit_bool()), NULL));
  expect(ERR_TYPE);
}

Test(semantic_boolthen, if_without_else) {
  main_with(block(if_(lit_bool(), block(lit_unit(), NULL), NULL), NULL));
  expect(ERR_OK);
}

Test(semantic_boolthen, read_boolean) {
  Node *c = call("readBoolean", NULL);
  main_with(block(VAL("b", c), NULL));
  expect(ERR_OK);
  cr_assert_eq(c->dataType, TYPE_BOOL);
}

Test(semantic_boolthen, print_bool) {
  main_with(block(call("print", lit_bool(), NULL), NULL));
  expect(ERR_OK);
}

Test(semantic_boolthen, bool_param_and_return) {
  // def neg(b: Bool): Bool = !b ; @main: val x = neg(true)
  func("neg", false, TYPE_BOOL, param("b", TYPE_BOOL),
       block(not_(id("b")), NULL));
  main_with(block(VAL("x", call("neg", lit_bool(), NULL)), NULL));
  expect(ERR_OK);
}
// ================================================================ VALMEM

TestSuite(semantic_valmem, .init = setup, .fini = teardown);

/** val r = expr; checks the result and the type */
static void expect_member(Node *expr, ErrorCode code, DataType type) {
  main_with(block(VAL("r", expr), NULL));
  expect(code);
  if (code == ERR_OK) {
    cr_assert_eq(expr->dataType, type);
  }
}

Test(semantic_valmem, to_string_int) {
  expect_member(member(lit_int(), "toString"), ERR_OK, TYPE_STRING);
}
Test(semantic_valmem, to_string_bool) {
  expect_member(member(lit_bool(), "toString"), ERR_OK, TYPE_STRING);
}
Test(semantic_valmem, to_int_double) {
  expect_member(member(lit_double(), "toInt"), ERR_OK, TYPE_INT);
}
Test(semantic_valmem, to_int_on_int) {
  expect_member(member(lit_int(), "toInt"), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_valmem, floor_double) {
  expect_member(member(lit_double(), "floor"), ERR_OK, TYPE_DOUBLE);
}
Test(semantic_valmem, length_string) {
  expect_member(member(lit_string(), "length"), ERR_OK, TYPE_INT);
}
Test(semantic_valmem, length_on_int) {
  expect_member(member(lit_int(), "length"), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_valmem, chained) {
  // 1.5.floor.toInt
  expect_member(member(member(lit_double(), "floor"), "toInt"), ERR_OK,
                TYPE_INT);
}
Test(semantic_valmem, unknown_member) {
  expect_member(member(lit_string(), "size"), ERR_TYPE, TYPE_UNKNOWN);
}
Test(semantic_valmem, undefined_object) {
  expect_member(member(id("nope"), "length"), ERR_UNDEFINED, TYPE_UNKNOWN);
}