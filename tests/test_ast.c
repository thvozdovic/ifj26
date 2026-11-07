/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: tests/ast.c
 * Author: Tomáš Balog (xbalogt00)
 * Description: AST tests
 * AI use: Written using Claude Sonnet 5.5, prompts: "write a test file in form
 * of criterion for ast", "rewrite the tests for the changed ast".
 */
#define _POSIX_C_SOURCE 200809L

#include <criterion/criterion.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/ast.h"
#include "../src/token.h"

// ---------------------------------------------------------------- helpers

/** Builds a token with the given type and (optional) lexeme. */
static Token make_tok(TokenType type, const char *lexeme) {
  Token t;
  token_init(&t);
  t.type = type;
  t.lexeme = (char *)lexeme;
  return t;
}

/** Builds an int literal node with the given value. */
static Node *int_node(long long value) {
  Token t = make_tok(TOK_INT_LIT, NULL);
  t.int_val = value;
  Node *n = node_literal(&t);
  cr_assert_not_null(n);
  return n;
}

/** Builds an identifier node with the given name. */
static Node *id_node(const char *name) {
  Token t = make_tok(TOK_ID, name);
  Node *n = node_ident(&t);
  cr_assert_not_null(n);
  return n;
}

/** Checks that @p n is a node of kind @p k. */
#define ASSERT_KIND(n, k)                                                      \
  do {                                                                         \
    cr_assert_not_null((n), "expected node of kind %d, got NULL", (k));        \
    cr_assert_eq((n)->kind, (k), "expected node kind %d, got %d", (k),         \
                 (n)->kind);                                                   \
  } while (0)

/** Checks that @p n is an identifier node with the given name. */
static void assert_ident(const Node *n, const char *name) {
  cr_assert_not_null(n);
  cr_assert_eq(n->kind, NODE_IDENT);
  cr_assert_not_null(n->as.ident.name);
  cr_assert_str_eq(n->as.ident.name, name,
                   "expected identifier \"%s\", got \"%s\"", name,
                   n->as.ident.name);
}

/** Counts the nodes in a list linked through next. */
static size_t list_length(const Node *n) {
  size_t count = 0;
  for (; n != NULL; n = n->next)
    count++;
  return count;
}

// ---------------------------------------------------------------- str_copy

Test(str_copy, simple) {
  char *c = str_copy("hello");
  cr_assert_not_null(c);
  cr_assert_str_eq(c, "hello");
  free(c);
}

Test(str_copy, empty) {
  char *c = str_copy("");
  cr_assert_not_null(c);
  cr_assert_str_eq(c, "");
  free(c);
}

Test(str_copy, is_a_real_copy) {
  const char *src = "abc";
  char *c = str_copy(src);
  cr_assert_not_null(c);
  cr_assert_neq(c, src, "str_copy must allocate a new string");
  free(c);
}

// ---------------------------------------------------------------- node_new

Test(node_new, sets_kind) {
  Node *n = node_new(NODE_IF);
  ASSERT_KIND(n, NODE_IF);
  node_free(n);
}

Test(node_new, is_zero_initialised) {
  Node *n = node_new(NODE_IF);
  cr_assert_not_null(n);
  cr_assert_null(n->next);
  cr_assert_eq(n->dataType, TYPE_UNKNOWN);
  cr_assert_null(n->as.ifStatement.cond);
  cr_assert_null(n->as.ifStatement.thenBranch);
  cr_assert_null(n->as.ifStatement.elseBranch);
  node_free(n);
}

Test(node_new, type_unknown_is_zero) {
  // node_new relies on calloc, so "no type yet" must be the zero value
  cr_assert_eq((int)TYPE_UNKNOWN, 0);
}

Test(node_new, every_kind) {
  const NodeKind kinds[] = {NODE_DECL,   NODE_FUNCDECL, NODE_IDENT,
                            NODE_PARAM,  NODE_LITERAL,  NODE_IF,
                            NODE_WHILE,  NODE_ASSIGN,   NODE_BINARY,
                            NODE_UNARY,  NODE_BLOCK,    NODE_CALL,
                            NODE_RETURN};
  for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
    Node *n = node_new(kinds[i]);
    cr_assert_not_null(n, "node_new failed for kind %d", kinds[i]);
    cr_assert_eq(n->kind, kinds[i]);
    node_free(n);
  }
}

// ---------------------------------------------------------------- node_free

Test(node_free, null_is_safe) { node_free(NULL); }

Test(node_free, empty_nodes_of_every_kind) {
  // Children are NULL, so freeing must not touch them.
  const NodeKind kinds[] = {NODE_DECL,   NODE_FUNCDECL, NODE_IDENT,
                            NODE_PARAM,  NODE_LITERAL,  NODE_IF,
                            NODE_WHILE,  NODE_ASSIGN,   NODE_BINARY,
                            NODE_UNARY,  NODE_BLOCK,    NODE_CALL,
                            NODE_RETURN};
  for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++)
    node_free(node_new(kinds[i]));
}

Test(node_free, frees_whole_next_chain) {
  Node *head = NULL;
  for (int i = 0; i < 100; i++)
    head = node_list_append(head, id_node("x"));
  cr_assert_eq(list_length(head), 100);
  node_free(head); // run under valgrind to see leaks
}

Test(node_free, string_literal_is_freed_by_data_type) {
  Token t = make_tok(TOK_STRING_LIT, "text");
  Node *n = node_literal(&t);
  cr_assert_eq(n->dataType, TYPE_STRING);
  node_free(n); // valgrind: the copied string must be released
}

// ---------------------------------------------------------------- ident

Test(ident, name_is_copied) {
  Token t = make_tok(TOK_ID, "abc");
  Node *n = node_ident(&t);
  ASSERT_KIND(n, NODE_IDENT);
  assert_ident(n, "abc");
  cr_assert_neq(n->as.ident.name, t.lexeme, "name must be a copy");
  node_free(n);
}

Test(ident, has_no_type_yet) {
  Node *n = id_node("a");
  cr_assert_eq(n->dataType, TYPE_UNKNOWN);
  node_free(n);
}

Test(ident, add_name_token_ignores_other_kinds) {
  Token t = make_tok(TOK_ID, "abc");
  Node *n = node_new(NODE_BLOCK);
  node_add_name_token(n, &t); // must not crash or write anything
  cr_assert_null(n->as.blockStatement.first);
  node_free(n);
}

Test(ident, add_name_token_null_node) {
  Token t = make_tok(TOK_ID, "abc");
  node_add_name_token(NULL, &t);
}

Test(ident, add_name_token_null_lexeme) {
  Token t = make_tok(TOK_ID, NULL);
  Node *n = node_new(NODE_IDENT);
  node_add_name_token(n, &t);
  cr_assert_null(n->as.ident.name);
  node_free(n);
}

// ---------------------------------------------------------------- literals

Test(literal, int_value) {
  Node *n = int_node(42);
  ASSERT_KIND(n, NODE_LITERAL);
  cr_assert_eq(n->dataType, TYPE_INT);
  cr_assert_eq(n->as.literal.value.i, 42);
  node_free(n);
}

Test(literal, int_zero_and_large) {
  Node *a = int_node(0);
  Node *b = int_node(9000000000LL);
  cr_assert_eq(a->as.literal.value.i, 0);
  cr_assert_eq(b->as.literal.value.i, 9000000000LL);
  node_free(a);
  node_free(b);
}

Test(literal, double_value) {
  Token t = make_tok(TOK_DOUBLE_LIT, NULL);
  t.dbl_val = 3.5;
  Node *n = node_literal(&t);
  ASSERT_KIND(n, NODE_LITERAL);
  cr_assert_eq(n->dataType, TYPE_DOUBLE);
  cr_assert_float_eq(n->as.literal.value.d, 3.5, 1e-12);
  node_free(n);
}

Test(literal, string_value_is_copied) {
  Token t = make_tok(TOK_STRING_LIT, "text");
  Node *n = node_literal(&t);
  ASSERT_KIND(n, NODE_LITERAL);
  cr_assert_eq(n->dataType, TYPE_STRING);
  cr_assert_str_eq(n->as.literal.value.s, "text");
  cr_assert_neq(n->as.literal.value.s, t.lexeme, "string must be a copy");
  node_free(n);
}

Test(literal, empty_string) {
  Token t = make_tok(TOK_STRING_LIT, "");
  Node *n = node_literal(&t);
  cr_assert_not_null(n);
  cr_assert_eq(n->dataType, TYPE_STRING);
  cr_assert_str_eq(n->as.literal.value.s, "");
  node_free(n);
}

Test(literal, null_token) { cr_assert_null(node_literal(NULL)); }

Test(literal, non_literal_token_stays_unknown) {
  Token t = make_tok(TOK_PLUS, NULL);
  Node *n = node_literal(&t);
  cr_assert_not_null(n);
  cr_assert_eq(n->dataType, TYPE_UNKNOWN);
  node_free(n);
}

Test(literal, add_value_token_ignores_other_kinds) {
  Token t = make_tok(TOK_INT_LIT, NULL);
  t.int_val = 1;
  Node *n = node_new(NODE_IDENT);
  node_add_value_token(n, &t); // must not crash or write anything
  cr_assert_null(n->as.ident.name);
  cr_assert_eq(n->dataType, TYPE_UNKNOWN);
  node_free(n);
}

Test(literal, add_value_token_null_arguments) {
  Token t = make_tok(TOK_INT_LIT, NULL);
  Node *n = node_new(NODE_LITERAL);
  node_add_value_token(NULL, &t);
  node_add_value_token(n, NULL);
  cr_assert_eq(n->dataType, TYPE_UNKNOWN);
  node_free(n);
}

// ---------------------------------------------------------------- decl

Test(decl, var_is_mutable) {
  Token id = make_tok(TOK_ID, "w");
  Node *d = node_decl(&id, int_node(1), true);
  ASSERT_KIND(d, NODE_DECL);
  cr_assert(d->as.decl.isMutable);
  assert_ident(d->as.decl.id, "w");
  ASSERT_KIND(d->as.decl.init, NODE_LITERAL);
  node_free(d);
}

Test(decl, val_is_not_mutable) {
  Token id = make_tok(TOK_ID, "n");
  Node *d = node_decl(&id, int_node(1), false);
  ASSERT_KIND(d, NODE_DECL);
  cr_assert_not(d->as.decl.isMutable);
  node_free(d);
}

Test(decl, type_is_unknown_until_semantic_analysis) {
  Token id = make_tok(TOK_ID, "w");
  Node *d = node_decl(&id, int_node(1), true);
  cr_assert_eq(d->dataType, TYPE_UNKNOWN);
  node_free(d);
}

Test(decl, init_is_any_expression) {
  Token id = make_tok(TOK_ID, "w");
  Node *init = node_binary(OP_PLUS, id_node("x"), id_node("z"));
  Node *d = node_decl(&id, init, true);
  cr_assert_eq(d->as.decl.init, init);
  ASSERT_KIND(d->as.decl.init, NODE_BINARY);
  node_free(d);
}

Test(decl, init_is_function_call) {
  Token id = make_tok(TOK_ID, "r");
  Token f = make_tok(TOK_ID, "f");
  Node *d = node_decl(&id, node_funccall(&f, NULL), true);
  ASSERT_KIND(d->as.decl.init, NODE_CALL);
  node_free(d);
}

Test(decl, name_is_copied) {
  Token id = make_tok(TOK_ID, "w");
  Node *d = node_decl(&id, int_node(1), true);
  cr_assert_neq(d->as.decl.id->as.ident.name, id.lexeme);
  node_free(d);
}

// ---------------------------------------------------------------- assign

Test(assign, simple) {
  Node *a = node_assign(id_node("a"), int_node(5));
  ASSERT_KIND(a, NODE_ASSIGN);
  assert_ident(a->as.assign.id, "a");
  ASSERT_KIND(a->as.assign.value, NODE_LITERAL);
  node_free(a);
}

Test(assign, value_is_expression) {
  Node *bin = node_binary(OP_PLUS, id_node("b"), int_node(1));
  Node *a = node_assign(id_node("a"), bin);
  cr_assert_eq(a->as.assign.value, bin);
  ASSERT_KIND(a->as.assign.value, NODE_BINARY);
  node_free(a);
}

// ---------------------------------------------------------------- binary

Test(binary, children_and_operator) {
  Node *l = id_node("a");
  Node *r = int_node(1);
  Node *b = node_binary(OP_PLUS, l, r);
  ASSERT_KIND(b, NODE_BINARY);
  cr_assert_eq(b->as.binary.op, OP_PLUS);
  cr_assert_eq(b->as.binary.left, l);
  cr_assert_eq(b->as.binary.right, r);
  node_free(b);
}

Test(binary, every_operator_is_stored) {
  const OpType ops[] = {OP_PLUS, OP_MINUS, OP_DIV, OP_MUL, OP_LT,
                        OP_GT,   OP_EQ,    OP_NE,  OP_LE,  OP_GE};
  for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) {
    Node *b = node_binary(ops[i], id_node("a"), int_node(1));
    cr_assert_not_null(b);
    cr_assert_eq(b->as.binary.op, ops[i], "operator %zu was not stored", i);
    node_free(b);
  }
}

Test(binary, has_no_type_yet) {
  Node *b = node_binary(OP_LT, id_node("a"), int_node(2));
  cr_assert_eq(b->dataType, TYPE_UNKNOWN);
  node_free(b);
}

Test(binary, left_associative_chain) {
  // a + b + c  =>  (a + b) + c
  Node *b = node_binary(OP_PLUS, id_node("a"), id_node("b"));
  b = node_binary(OP_PLUS, b, id_node("c"));
  ASSERT_KIND(b->as.binary.left, NODE_BINARY);
  ASSERT_KIND(b->as.binary.right, NODE_IDENT);
  assert_ident(b->as.binary.left->as.binary.left, "a");
  assert_ident(b->as.binary.left->as.binary.right, "b");
  assert_ident(b->as.binary.right, "c");
  node_free(b);
}

Test(binary, nested_on_right) {
  // a + (b * c)
  Node *inner = node_binary(OP_MUL, id_node("b"), id_node("c"));
  Node *b = node_binary(OP_PLUS, id_node("a"), inner);
  ASSERT_KIND(b->as.binary.right, NODE_BINARY);
  cr_assert_eq(b->as.binary.right->as.binary.op, OP_MUL);
  node_free(b);
}

// ---------------------------------------------------------------- unary

Test(unary, operator_and_operand) {
  Node *operand = id_node("a");
  Node *u = node_unary(OP_MINUS, operand);
  ASSERT_KIND(u, NODE_UNARY);
  cr_assert_eq(u->as.unary.op, OP_MINUS);
  cr_assert_eq(u->as.unary.expression, operand);
  node_free(u);
}

Test(unary, has_no_type_yet) {
  Node *u = node_unary(OP_MINUS, int_node(5));
  cr_assert_eq(u->dataType, TYPE_UNKNOWN);
  node_free(u);
}

Test(unary, operand_is_literal) {
  Node *u = node_unary(OP_MINUS, int_node(5));
  ASSERT_KIND(u->as.unary.expression, NODE_LITERAL);
  cr_assert_eq(u->as.unary.expression->as.literal.value.i, 5);
  node_free(u);
}

Test(unary, operand_is_expression) {
  // -(a + b)
  Node *bin = node_binary(OP_PLUS, id_node("a"), id_node("b"));
  Node *u = node_unary(OP_MINUS, bin);
  ASSERT_KIND(u->as.unary.expression, NODE_BINARY);
  cr_assert_eq(u->as.unary.expression, bin);
  node_free(u);
}

Test(unary, operand_is_call) {
  Token f = make_tok(TOK_ID, "f");
  Node *u = node_unary(OP_MINUS, node_funccall(&f, int_node(1)));
  ASSERT_KIND(u->as.unary.expression, NODE_CALL);
  node_free(u);
}

Test(unary, double_negation) {
  // - -a
  Node *u = node_unary(OP_MINUS, node_unary(OP_MINUS, id_node("a")));
  ASSERT_KIND(u->as.unary.expression, NODE_UNARY);
  assert_ident(u->as.unary.expression->as.unary.expression, "a");
  node_free(u);
}

Test(unary, inside_binary) {
  // a * -b
  Node *b = node_binary(OP_MUL, id_node("a"), node_unary(OP_MINUS, id_node("b")));
  ASSERT_KIND(b->as.binary.right, NODE_UNARY);
  assert_ident(b->as.binary.right->as.unary.expression, "b");
  node_free(b);
}

Test(unary, can_be_chained_in_a_list) {
  // the node itself may be an element of a list (e.g. call arguments)
  Node *args = NULL;
  args = node_list_append(args, node_unary(OP_MINUS, id_node("a")));
  args = node_list_append(args, int_node(1));
  cr_assert_eq(list_length(args), 2);
  ASSERT_KIND(args, NODE_UNARY);
  node_free(args);
}

Test(unary, operand_is_freed) {
  // run under valgrind: the operand subtree must be released by node_free
  Node *u = node_unary(OP_MINUS, node_binary(OP_PLUS, id_node("a"), int_node(1)));
  node_free(u);
}

// ---------------------------------------------------------------- block

Test(block, new_block_is_empty) {
  Node *blk = node_block();
  ASSERT_KIND(blk, NODE_BLOCK);
  cr_assert_null(blk->as.blockStatement.first);
  cr_assert_null(blk->as.blockStatement.last);
  node_free(blk);
}

Test(block, add_first_statement) {
  Node *blk = node_block();
  Node *s = node_assign(id_node("a"), int_node(1));
  node_add_to_block(blk, s);
  cr_assert_eq(blk->as.blockStatement.first, s);
  cr_assert_eq(blk->as.blockStatement.last, s);
  node_free(blk);
}

Test(block, add_keeps_order) {
  Node *blk = node_block();
  Node *s1 = node_assign(id_node("a"), int_node(1));
  Node *s2 = node_assign(id_node("b"), int_node(2));
  Node *s3 = node_assign(id_node("c"), int_node(3));
  node_add_to_block(blk, s1);
  node_add_to_block(blk, s2);
  node_add_to_block(blk, s3);
  cr_assert_eq(blk->as.blockStatement.first, s1);
  cr_assert_eq(s1->next, s2);
  cr_assert_eq(s2->next, s3);
  cr_assert_null(s3->next);
  cr_assert_eq(blk->as.blockStatement.last, s3);
  cr_assert_eq(list_length(blk->as.blockStatement.first), 3);
  node_free(blk);
}

Test(block, add_many) {
  Node *blk = node_block();
  for (int i = 0; i < 1000; i++)
    node_add_to_block(blk, id_node("x"));
  cr_assert_eq(list_length(blk->as.blockStatement.first), 1000);
  node_free(blk);
}

Test(block, add_null_node_is_ignored) {
  Node *blk = node_block();
  Node *s = id_node("a");
  node_add_to_block(blk, s);
  node_add_to_block(blk, NULL);
  cr_assert_eq(blk->as.blockStatement.first, s);
  cr_assert_eq(blk->as.blockStatement.last, s);
  node_free(blk);
}

Test(block, add_to_null_block_is_ignored) {
  Node *s = id_node("a");
  node_add_to_block(NULL, s);
  node_free(s);
}

Test(block, add_to_non_block_is_ignored) {
  Node *notBlock = id_node("a");
  Node *s = id_node("b");
  node_add_to_block(notBlock, s);
  cr_assert_null(notBlock->next);
  node_free(notBlock);
  node_free(s);
}

Test(block, nested_blocks) {
  Node *outer = node_block();
  Node *inner = node_block();
  node_add_to_block(inner, id_node("a"));
  node_add_to_block(outer, inner);
  node_add_to_block(outer, id_node("b"));
  ASSERT_KIND(outer->as.blockStatement.first, NODE_BLOCK);
  cr_assert_eq(outer->as.blockStatement.first, inner);
  cr_assert_eq(list_length(outer->as.blockStatement.first), 2);
  cr_assert_eq(list_length(inner->as.blockStatement.first), 1);
  node_free(outer);
}

// ---------------------------------------------------------------- list_append

Test(list_append, null_head_returns_node) {
  Node *n = id_node("a");
  cr_assert_eq(node_list_append(NULL, n), n);
  node_free(n);
}

Test(list_append, null_node_returns_head) {
  Node *head = id_node("a");
  cr_assert_eq(node_list_append(head, NULL), head);
  node_free(head);
}

Test(list_append, both_null) { cr_assert_null(node_list_append(NULL, NULL)); }

Test(list_append, appends_in_order) {
  Node *a = id_node("a");
  Node *b = id_node("b");
  Node *c = id_node("c");
  Node *head = NULL;
  head = node_list_append(head, a);
  head = node_list_append(head, b);
  head = node_list_append(head, c);
  cr_assert_eq(head, a);
  cr_assert_eq(a->next, b);
  cr_assert_eq(b->next, c);
  cr_assert_null(c->next);
  node_free(head);
}

// ---------------------------------------------------------------- if / while

Test(if_stmt, children) {
  Node *cond = node_binary(OP_LT, id_node("a"), int_node(2));
  Node *thenB = node_block();
  Node *elseB = node_block();
  Node *n = node_if(cond, thenB, elseB);
  ASSERT_KIND(n, NODE_IF);
  cr_assert_eq(n->as.ifStatement.cond, cond);
  cr_assert_eq(n->as.ifStatement.thenBranch, thenB);
  cr_assert_eq(n->as.ifStatement.elseBranch, elseB);
  node_free(n);
}

Test(if_stmt, branches_with_statements) {
  Node *thenB = node_block();
  node_add_to_block(thenB, node_assign(id_node("a"), int_node(1)));
  Node *elseB = node_block();
  node_add_to_block(elseB, node_assign(id_node("a"), int_node(2)));
  node_add_to_block(elseB, node_assign(id_node("b"), int_node(3)));
  Node *n =
      node_if(node_binary(OP_LT, id_node("a"), int_node(2)), thenB, elseB);
  cr_assert_eq(
      list_length(n->as.ifStatement.thenBranch->as.blockStatement.first), 1);
  cr_assert_eq(
      list_length(n->as.ifStatement.elseBranch->as.blockStatement.first), 2);
  node_free(n);
}

Test(if_stmt, nested_if) {
  Node *innerIf = node_if(node_binary(OP_LT, id_node("a"), int_node(1)),
                          node_block(), node_block());
  Node *thenB = node_block();
  node_add_to_block(thenB, innerIf);
  Node *n = node_if(node_binary(OP_LT, id_node("b"), int_node(1)), thenB,
                    node_block());
  ASSERT_KIND(n->as.ifStatement.thenBranch->as.blockStatement.first, NODE_IF);
  node_free(n);
}

Test(while_stmt, children) {
  Node *cond = node_binary(OP_LT, id_node("a"), int_node(2));
  Node *body = node_block();
  Node *n = node_while(cond, body);
  ASSERT_KIND(n, NODE_WHILE);
  cr_assert_eq(n->as.whileStatement.cond, cond);
  cr_assert_eq(n->as.whileStatement.body, body);
  node_free(n);
}

Test(while_stmt, body_with_statements) {
  Node *body = node_block();
  node_add_to_block(body, node_assign(id_node("a"), int_node(1)));
  node_add_to_block(body, node_assign(id_node("b"), int_node(2)));
  Node *n = node_while(node_binary(OP_LT, id_node("a"), int_node(2)), body);
  cr_assert_eq(list_length(n->as.whileStatement.body->as.blockStatement.first),
               2);
  node_free(n);
}

// ---------------------------------------------------------------- params

Test(param, name_and_type) {
  Token id = make_tok(TOK_ID, "x");
  Node *p = node_param(&id, TOK_KW_INT);
  ASSERT_KIND(p, NODE_PARAM);
  assert_ident(p->as.param.id, "x");
  cr_assert_eq(p->dataType, TYPE_INT);
  node_free(p);
}

Test(param, type_keywords_map_to_data_types) {
  Token id = make_tok(TOK_ID, "x");
  const struct {
    TokenType tok;
    DataType type;
  } cases[] = {{TOK_KW_INT, TYPE_INT},
               {TOK_KW_DOUBLE, TYPE_DOUBLE},
               {TOK_KW_STRING, TYPE_STRING}};
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    Node *p = node_param(&id, cases[i].tok);
    cr_assert_not_null(p);
    cr_assert_eq(p->dataType, cases[i].type, "case %zu: expected %d, got %d", i,
                 cases[i].type, p->dataType);
    node_free(p);
  }
}

Test(param, not_a_type_token_is_unknown) {
  Token id = make_tok(TOK_ID, "x");
  Node *p = node_param(&id, TOK_PLUS);
  cr_assert_eq(p->dataType, TYPE_UNKNOWN);
  node_free(p);
}

Test(param, name_is_copied) {
  Token id = make_tok(TOK_ID, "x");
  Node *p = node_param(&id, TOK_KW_INT);
  cr_assert_neq(p->as.param.id->as.ident.name, id.lexeme);
  node_free(p);
}

Test(param, list_of_params) {
  Token x = make_tok(TOK_ID, "x");
  Token z = make_tok(TOK_ID, "z");
  Node *params = NULL;
  params = node_list_append(params, node_param(&x, TOK_KW_INT));
  params = node_list_append(params, node_param(&z, TOK_KW_STRING));
  cr_assert_eq(list_length(params), 2);
  assert_ident(params->as.param.id, "x");
  cr_assert_eq(params->dataType, TYPE_INT);
  ASSERT_KIND(params->next, NODE_PARAM);
  assert_ident(params->next->as.param.id, "z");
  cr_assert_eq(params->next->dataType, TYPE_STRING);
  node_free(params);
}

// ---------------------------------------------------------------- funcdecl

Test(funcdecl, with_params_and_body) {
  // def y(x: Int, z: Int): Int = { var w = x + z; w }
  Token name = make_tok(TOK_ID, "y");
  Token x = make_tok(TOK_ID, "x");
  Token z = make_tok(TOK_ID, "z");
  Token w = make_tok(TOK_ID, "w");

  Node *params = NULL;
  params = node_list_append(params, node_param(&x, TOK_KW_INT));
  params = node_list_append(params, node_param(&z, TOK_KW_INT));

  Node *body = node_block();
  Node *init = node_binary(OP_PLUS, id_node("x"), id_node("z"));
  node_add_to_block(body, node_decl(&w, init, true));
  node_add_to_block(body, id_node("w"));

  Node *fn = node_funcdecl(&name, params, body, TOK_KW_INT, false);
  ASSERT_KIND(fn, NODE_FUNCDECL);
  assert_ident(fn->as.funcDecl.id, "y");
  cr_assert_eq(fn->as.funcDecl.params, params);
  cr_assert_eq(fn->as.funcDecl.body, body);
  cr_assert_eq(fn->dataType, TYPE_INT);
  cr_assert_not(fn->as.funcDecl.isMain);
  cr_assert_eq(list_length(fn->as.funcDecl.params), 2);
  cr_assert_eq(list_length(fn->as.funcDecl.body->as.blockStatement.first), 2);
  node_free(fn);
}

Test(funcdecl, without_params) {
  Token name = make_tok(TOK_ID, "f");
  Node *fn = node_funcdecl(&name, NULL, node_block(), TOK_KW_UNIT, false);
  ASSERT_KIND(fn, NODE_FUNCDECL);
  cr_assert_null(fn->as.funcDecl.params);
  cr_assert_eq(fn->dataType, TYPE_UNIT);
  node_free(fn);
}

Test(funcdecl, return_type_keywords) {
  Token name = make_tok(TOK_ID, "f");
  const struct {
    TokenType tok;
    DataType type;
  } cases[] = {{TOK_KW_INT, TYPE_INT},
               {TOK_KW_DOUBLE, TYPE_DOUBLE},
               {TOK_KW_STRING, TYPE_STRING},
               {TOK_KW_UNIT, TYPE_UNIT}};
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    Node *fn = node_funcdecl(&name, NULL, node_block(), cases[i].tok, false);
    cr_assert_not_null(fn);
    cr_assert_eq(fn->dataType, cases[i].type, "case %zu: expected %d, got %d",
                 i, cases[i].type, fn->dataType);
    node_free(fn);
  }
}

Test(funcdecl, missing_return_type_is_unknown) {
  Token name = make_tok(TOK_ID, "f");
  Node *fn = node_funcdecl(&name, NULL, node_block(), TOK_ID, false);
  cr_assert_eq(fn->dataType, TYPE_UNKNOWN);
  node_free(fn);
}

Test(funcdecl, main_flag) {
  Token name = make_tok(TOK_ID, "run");
  Node *fn = node_funcdecl(&name, NULL, node_block(), TOK_KW_UNIT, true);
  cr_assert(fn->as.funcDecl.isMain);
  node_free(fn);
}

Test(funcdecl, name_is_copied) {
  Token name = make_tok(TOK_ID, "f");
  Node *fn = node_funcdecl(&name, NULL, node_block(), TOK_KW_UNIT, false);
  cr_assert_neq(fn->as.funcDecl.id->as.ident.name, name.lexeme);
  node_free(fn);
}

// ---------------------------------------------------------------- funccall

Test(funccall, without_args) {
  Token f = make_tok(TOK_ID, "f");
  Node *call = node_funccall(&f, NULL);
  ASSERT_KIND(call, NODE_CALL);
  assert_ident(call->as.funcCall.id, "f");
  cr_assert_null(call->as.funcCall.args);
  node_free(call);
}

Test(funccall, with_args) {
  Token f = make_tok(TOK_ID, "f");
  Node *args = NULL;
  args = node_list_append(args, int_node(1));
  args = node_list_append(args, id_node("a"));
  args =
      node_list_append(args, node_binary(OP_PLUS, id_node("b"), int_node(2)));

  Node *call = node_funccall(&f, args);
  cr_assert_eq(call->as.funcCall.args, args);
  cr_assert_eq(list_length(call->as.funcCall.args), 3);
  ASSERT_KIND(call->as.funcCall.args, NODE_LITERAL);
  ASSERT_KIND(call->as.funcCall.args->next, NODE_IDENT);
  ASSERT_KIND(call->as.funcCall.args->next->next, NODE_BINARY);
  node_free(call);
}

Test(funccall, id_next_is_not_args) {
  // The list of arguments must not be chained through the id node.
  Token f = make_tok(TOK_ID, "f");
  Node *call = node_funccall(&f, int_node(1));
  cr_assert_null(call->as.funcCall.id->next);
  node_free(call);
}

Test(funccall, nested_call) {
  Token f = make_tok(TOK_ID, "f");
  Token g = make_tok(TOK_ID, "g");
  Node *inner = node_funccall(&g, int_node(1));
  Node *outer = node_funccall(&f, inner);
  ASSERT_KIND(outer->as.funcCall.args, NODE_CALL);
  assert_ident(outer->as.funcCall.args->as.funcCall.id, "g");
  node_free(outer);
}

// ---------------------------------------------------------------- return

Test(return_stmt, with_value) {
  Node *value = id_node("w");
  Node *r = node_return(value);
  ASSERT_KIND(r, NODE_RETURN);
  cr_assert_eq(r->as.returnStatement.value, value);
  assert_ident(r->as.returnStatement.value, "w");
  node_free(r);
}

Test(return_stmt, without_value) {
  Node *r = node_return(NULL);
  ASSERT_KIND(r, NODE_RETURN);
  cr_assert_null(r->as.returnStatement.value);
  node_free(r);
}

Test(return_stmt, has_no_type_yet) {
  Node *r = node_return(int_node(1));
  cr_assert_eq(r->dataType, TYPE_UNKNOWN);
  cr_assert_null(r->next);
  node_free(r);
}

Test(return_stmt, value_is_literal) {
  Node *r = node_return(int_node(7));
  ASSERT_KIND(r->as.returnStatement.value, NODE_LITERAL);
  cr_assert_eq(r->as.returnStatement.value->as.literal.value.i, 7);
  node_free(r);
}

Test(return_stmt, value_is_expression) {
  Node *r = node_return(node_binary(OP_PLUS, id_node("x"), id_node("z")));
  ASSERT_KIND(r->as.returnStatement.value, NODE_BINARY);
  node_free(r);
}

Test(return_stmt, value_is_unary) {
  Node *r = node_return(node_unary(OP_MINUS, id_node("a")));
  ASSERT_KIND(r->as.returnStatement.value, NODE_UNARY);
  node_free(r);
}

Test(return_stmt, value_is_recursive_call) {
  // def fact(n: Int): Int  ->  n * fact(n - 1)
  Token f = make_tok(TOK_ID, "fact");
  Node *arg = node_binary(OP_MINUS, id_node("n"), int_node(1));
  Node *call = node_funccall(&f, arg);
  Node *r = node_return(node_binary(OP_MUL, id_node("n"), call));
  Node *mul = r->as.returnStatement.value;
  ASSERT_KIND(mul, NODE_BINARY);
  ASSERT_KIND(mul->as.binary.right, NODE_CALL);
  assert_ident(mul->as.binary.right->as.funcCall.id, "fact");
  node_free(r);
}

Test(return_stmt, value_is_freed) {
  // run under valgrind: the value subtree must be released by node_free
  Node *r = node_return(node_binary(OP_PLUS, id_node("a"), int_node(1)));
  node_free(r);
}

Test(return_stmt, last_statement_of_function_body) {
  // def y(x: Int, z: Int): Int = { var w = x + z; return w }
  Token name = make_tok(TOK_ID, "y");
  Token x = make_tok(TOK_ID, "x");
  Token z = make_tok(TOK_ID, "z");
  Token w = make_tok(TOK_ID, "w");

  Node *params = NULL;
  params = node_list_append(params, node_param(&x, TOK_KW_INT));
  params = node_list_append(params, node_param(&z, TOK_KW_INT));

  Node *body = node_block();
  Node *init = node_binary(OP_PLUS, id_node("x"), id_node("z"));
  node_add_to_block(body, node_decl(&w, init, true));
  Node *ret = node_return(id_node("w"));
  node_add_to_block(body, ret);

  Node *fn = node_funcdecl(&name, params, body, TOK_KW_INT, false);
  Node *last = fn->as.funcDecl.body->as.blockStatement.last;
  cr_assert_eq(last, ret);
  ASSERT_KIND(last, NODE_RETURN);
  assert_ident(last->as.returnStatement.value, "w");
  cr_assert_eq(list_length(fn->as.funcDecl.body->as.blockStatement.first), 2);
  node_free(fn);
}

Test(return_stmt, function_without_return_ends_with_other_statement) {
  // a unit function: the last statement is not a return
  Token name = make_tok(TOK_ID, "f");
  Token a = make_tok(TOK_ID, "a");
  Node *body = node_block();
  node_add_to_block(body, node_decl(&a, int_node(1), true));
  Node *fn = node_funcdecl(&name, NULL, body, TOK_KW_UNIT, false);
  Node *last = fn->as.funcDecl.body->as.blockStatement.last;
  ASSERT_KIND(last, NODE_DECL);
  cr_assert_eq(fn->dataType, TYPE_UNIT);
  node_free(fn);
}

Test(return_stmt, in_both_branches_of_if) {
  // if a < 0 then { return 0 } else { return a }
  Node *thenB = node_block();
  node_add_to_block(thenB, node_return(int_node(0)));
  Node *elseB = node_block();
  node_add_to_block(elseB, node_return(id_node("a")));
  Node *n =
      node_if(node_binary(OP_LT, id_node("a"), int_node(0)), thenB, elseB);
  ASSERT_KIND(n->as.ifStatement.thenBranch->as.blockStatement.last,
              NODE_RETURN);
  ASSERT_KIND(n->as.ifStatement.elseBranch->as.blockStatement.last,
              NODE_RETURN);
  node_free(n);
}

Test(return_stmt, can_be_chained_in_a_list) {
  Node *r1 = node_return(int_node(1));
  Node *r2 = node_return(int_node(2));
  Node *head = node_list_append(r1, r2);
  cr_assert_eq(head, r1);
  cr_assert_eq(r1->next, r2);
  node_free(head);
}

// ---------------------------------------------------------------- whole program

Test(program, small_program) {
  // var a = 1
  // while a < 10
  //   a = a + 1
  // if a == 10 then { a = 0 } else { a = 1 }
  Node *prog = node_block();

  Token a = make_tok(TOK_ID, "a");
  node_add_to_block(prog, node_decl(&a, int_node(1), true));

  Node *loopBody = node_block();
  node_add_to_block(
      loopBody,
      node_assign(id_node("a"),
                  node_binary(OP_PLUS, id_node("a"), int_node(1))));
  node_add_to_block(
      prog,
      node_while(node_binary(OP_LT, id_node("a"), int_node(10)), loopBody));

  Node *thenB = node_block();
  node_add_to_block(thenB, node_assign(id_node("a"), int_node(0)));
  Node *elseB = node_block();
  node_add_to_block(elseB, node_assign(id_node("a"), int_node(1)));
  node_add_to_block(
      prog, node_if(node_binary(OP_EQ, id_node("a"), int_node(10)), thenB,
                    elseB));

  Node *s = prog->as.blockStatement.first;
  cr_assert_eq(list_length(s), 3);
  ASSERT_KIND(s, NODE_DECL);
  ASSERT_KIND(s->next, NODE_WHILE);
  ASSERT_KIND(s->next->next, NODE_IF);
  cr_assert_eq(prog->as.blockStatement.last, s->next->next);
  node_free(prog); // run under valgrind: no leaks, no invalid frees
}
