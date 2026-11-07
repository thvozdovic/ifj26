/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: test_symtable.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: Symbol table tests
 * AI use: Written mostly using Claude Opus 5.5, prompt: "make tests for
 * symtable" (test_scanner.c and src/symtable.h provided as context).
 */

#include <criterion/criterion.h>
#include <stdio.h>
#include <string.h>

#include "../src/symtable.h"

#define T_INT TYPE_INT
#define T_DOUBLE TYPE_DOUBLE
#define T_STRING TYPE_STRING
#define T_UNIT TYPE_UNIT

static SymTable st;

static void setup(void) {
  cr_assert_eq(symtable_init(&st), ERR_OK, "symtable_init failed");
}

static void setup_with_scope(void) {
  setup();
  cr_assert_eq(symtable_push_scope(&st), ERR_OK, "push_scope failed");
}

static void teardown(void) { symtable_destroy(&st); }

/** Defines a variable and asserts success. */
static Symbol *define_ok(const char *name, DataType type, bool isMutable) {
  Symbol *sym = NULL;
  ErrorCode err = symtable_define_var(&st, name, type, isMutable, &sym);
  cr_assert_eq(err, ERR_OK, "define_var(\"%s\") returned %d", name, err);
  cr_assert_not_null(sym, "define_var(\"%s\") did not fill *out", name);
  return sym;
}

// ---------------------------------------------------------------- init

TestSuite(init, .init = setup, .fini = teardown);

Test(init, empty_after_init) {
  cr_assert_null(st.top, "no scope should exist after init");
  cr_assert_eq(st.nextId, 0);
  cr_assert_null(symtable_lookup_var(&st, "x"));
  cr_assert_null(symtable_lookup_func(&st, "f"));
}

Test(init, null_table) { cr_assert_eq(symtable_init(NULL), ERR_INTERNAL); }

Test(init, destroy_null_is_safe) { symtable_destroy(NULL); }

// ---------------------------------------------------------------- scopes

TestSuite(scopes, .init = setup, .fini = teardown);

Test(scopes, push_sets_top) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_not_null(st.top);
  cr_assert_null(st.top->parent);
}

Test(scopes, push_links_parent) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  Scope *outer = st.top;
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_eq(st.top->parent, outer);
}

Test(scopes, pop_restores_parent) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  Scope *outer = st.top;
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  symtable_pop_scope(&st);
  cr_assert_eq(st.top, outer);
  symtable_pop_scope(&st);
  cr_assert_null(st.top);
}

Test(scopes, pop_empty_is_safe) {
  symtable_pop_scope(&st);
  symtable_pop_scope(&st);
  cr_assert_null(st.top);
}

Test(scopes, pop_null_is_safe) { symtable_pop_scope(NULL); }

Test(scopes, push_null) {
  cr_assert_eq(symtable_push_scope(NULL), ERR_INTERNAL);
}

Test(scopes, deep_nesting_destroyed) {
  // teardown destroys everything; run under valgrind to check for leaks
  for (int i = 0; i < 100; i++) {
    cr_assert_eq(symtable_push_scope(&st), ERR_OK);
    char name[16];
    snprintf(name, sizeof name, "v%d", i);
    define_ok(name, T_INT, true);
  }
}

// ---------------------------------------------------------------- variables

TestSuite(vars, .init = setup_with_scope, .fini = teardown);

Test(vars, define_and_lookup) {
  Symbol *sym = define_ok("x", T_INT, true);
  cr_assert_eq(symtable_lookup_var(&st, "x"), sym);
  cr_assert_eq(symtable_lookup_current(&st, "x"), sym);
}

Test(vars, fields_are_set) {
  Symbol *sym = define_ok("x", T_STRING, false);
  cr_assert_str_eq(sym->name, "x");
  cr_assert_eq(sym->kind, SYM_VAR);
  cr_assert_eq(sym->type, T_STRING);
  cr_assert_eq(sym->isMutable, false);
  cr_assert_null(sym->paramTypes, "variable must not have paramTypes");
  cr_assert_eq(sym->paramCount, 0);
}

Test(vars, mutable_flag) {
  cr_assert_eq(define_ok("a", T_INT, true)->isMutable, true);
  cr_assert_eq(define_ok("b", T_INT, false)->isMutable, false);
}

Test(vars, name_is_copied) {
  char buf[] = "abc";
  Symbol *sym = define_ok(buf, T_INT, true);
  cr_assert_neq(sym->name, buf, "symbol must own a copy of the name");
  buf[0] = 'z';
  cr_assert_str_eq(sym->name, "abc");
  cr_assert_not_null(symtable_lookup_var(&st, "abc"));
  cr_assert_null(symtable_lookup_var(&st, "zbc"));
}

Test(vars, out_may_be_null) {
  cr_assert_eq(symtable_define_var(&st, "x", T_INT, true, NULL), ERR_OK);
  cr_assert_not_null(symtable_lookup_var(&st, "x"));
}

Test(vars, not_found) {
  define_ok("x", T_INT, true);
  cr_assert_null(symtable_lookup_var(&st, "y"));
  cr_assert_null(symtable_lookup_current(&st, "y"));
}

Test(vars, names_are_case_sensitive) {
  define_ok("x", T_INT, true);
  cr_assert_null(symtable_lookup_var(&st, "X"));
}

Test(vars, redefinition_same_scope) {
  Symbol *first = define_ok("x", T_INT, true);
  Symbol *out = NULL;
  cr_assert_eq(symtable_define_var(&st, "x", T_STRING, false, &out),
               ERR_REDEFINITION);
  cr_assert_null(out, "*out must not be set on failure");
  Symbol *found = symtable_lookup_var(&st, "x");
  cr_assert_eq(found, first, "original symbol must stay");
  cr_assert_eq(found->type, T_INT);
}

Test(vars, shadowing) {
  Symbol *outer = define_ok("x", T_INT, true);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  Symbol *inner = define_ok("x", T_STRING, false);
  cr_assert_neq(inner, outer);
  cr_assert_eq(symtable_lookup_var(&st, "x"), inner);
  symtable_pop_scope(&st);
  cr_assert_eq(symtable_lookup_var(&st, "x"), outer);
}

Test(vars, visible_in_inner_scope) {
  Symbol *outer = define_ok("x", T_INT, true);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_eq(symtable_lookup_var(&st, "x"), outer);
}

Test(vars, lookup_current_ignores_parents) {
  define_ok("x", T_INT, true);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_null(symtable_lookup_current(&st, "x"));
  cr_assert_not_null(symtable_lookup_var(&st, "x"));
}

Test(vars, gone_after_pop) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  define_ok("y", T_INT, true);
  symtable_pop_scope(&st);
  cr_assert_null(symtable_lookup_var(&st, "y"));
}

Test(vars, sibling_scopes_independent) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK); // then-branch
  define_ok("y", T_INT, true);
  symtable_pop_scope(&st);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK); // else-branch
  define_ok("y", T_STRING, true);                 // must not be a redefinition
  cr_assert_eq(symtable_lookup_var(&st, "y")->type, T_STRING);
}

Test(vars, unique_ids) {
  Symbol *a = define_ok("a", T_INT, true);
  Symbol *b = define_ok("b", T_INT, true);
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  Symbol *a2 = define_ok("a", T_INT, true); // shadowing
  cr_assert_neq(a->id, b->id);
  cr_assert_neq(a->id, a2->id);
  cr_assert_neq(b->id, a2->id);
}

Test(vars, many_vars_resize) {
  // SCOPE_INIT_CAP is small, so this forces the hash table to resize
  for (int i = 0; i < 200; i++) {
    char name[16];
    snprintf(name, sizeof name, "var%d", i);
    define_ok(name, T_INT, true);
  }
  for (int i = 0; i < 200; i++) {
    char name[16];
    snprintf(name, sizeof name, "var%d", i);
    cr_assert_not_null(symtable_lookup_current(&st, name), "lost %s", name);
  }
}

Test(vars, null_arguments) {
  cr_assert_eq(symtable_define_var(NULL, "x", T_INT, true, NULL), ERR_INTERNAL);
  cr_assert_eq(symtable_define_var(&st, NULL, T_INT, true, NULL), ERR_INTERNAL);
  cr_assert_null(symtable_lookup_var(NULL, "x"));
  cr_assert_null(symtable_lookup_var(&st, NULL));
  cr_assert_null(symtable_lookup_current(NULL, "x"));
  cr_assert_null(symtable_lookup_current(&st, NULL));
}

// variables without any scope (separate suite, no scope pushed)
TestSuite(vars_no_scope, .init = setup, .fini = teardown);

Test(vars_no_scope, define_without_scope) {
  Symbol *out = NULL;
  cr_assert_eq(symtable_define_var(&st, "x", T_INT, true, &out), ERR_INTERNAL);
  cr_assert_null(out);
}

Test(vars_no_scope, lookup_without_scope) {
  cr_assert_null(symtable_lookup_var(&st, "x"));
  cr_assert_null(symtable_lookup_current(&st, "x"));
}

// ---------------------------------------------------------------- functions

TestSuite(funcs, .init = setup, .fini = teardown);

Test(funcs, define_and_lookup) {
  DataType params[] = {T_INT, T_STRING};
  Symbol *sym = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "foo", 2, params, T_DOUBLE, true, false, &sym),
      ERR_OK);
  cr_assert_not_null(sym);
  cr_assert_eq(symtable_lookup_func(&st, "foo"), sym);
}

Test(funcs, fields_are_set) {
  DataType params[] = {T_INT, T_STRING, T_DOUBLE};
  Symbol *sym = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "foo", 3, params, T_UNIT, true, true, &sym),
      ERR_OK);
  cr_assert_str_eq(sym->name, "foo");
  cr_assert_eq(sym->kind, SYM_FUNC);
  cr_assert_eq(sym->paramCount, 3);
  cr_assert_eq(sym->paramTypes[0], T_INT);
  cr_assert_eq(sym->paramTypes[1], T_STRING);
  cr_assert_eq(sym->paramTypes[2], T_DOUBLE);
  cr_assert_eq(sym->returnType, T_UNIT);
  cr_assert_eq(sym->hasExplicitReturn, true);
  cr_assert_eq(sym->isMain, true);
}

Test(funcs, params_are_copied) {
  DataType params[] = {T_INT, T_STRING};
  Symbol *sym = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "foo", 2, params, T_INT, true, false, &sym),
      ERR_OK);
  cr_assert_neq(sym->paramTypes, params, "paramTypes must be a copy");
  params[0] = T_DOUBLE; // changing the caller's array must not matter
  cr_assert_eq(sym->paramTypes[0], T_INT);
}

Test(funcs, no_params) {
  Symbol *sym = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "run", 0, NULL, T_UNIT, true, true, &sym),
      ERR_OK);
  cr_assert_eq(sym->paramCount, 0);
  cr_assert_null(sym->paramTypes);
}

Test(funcs, out_may_be_null) {
  cr_assert_eq(
      symtable_define_func(&st, "f", 0, NULL, T_INT, false, false, NULL),
      ERR_OK);
  cr_assert_not_null(symtable_lookup_func(&st, "f"));
}

Test(funcs, redefinition) {
  DataType params[] = {T_INT};
  Symbol *first = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "f", 1, params, T_INT, true, false, &first),
      ERR_OK);
  Symbol *out = NULL;
  cr_assert_eq(
      symtable_define_func(&st, "f", 0, NULL, T_UNIT, true, false, &out),
      ERR_REDEFINITION, "overloading is not allowed");
  cr_assert_null(out);
  cr_assert_eq(symtable_lookup_func(&st, "f"), first);
}

Test(funcs, params_count_without_types) {
  cr_assert_eq(
      symtable_define_func(&st, "f", 2, NULL, T_INT, true, false, NULL),
      ERR_INTERNAL);
  cr_assert_null(symtable_lookup_func(&st, "f"));
}

Test(funcs, not_found) { cr_assert_null(symtable_lookup_func(&st, "nope")); }

Test(funcs, survive_scope_pop) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_eq(
      symtable_define_func(&st, "f", 0, NULL, T_INT, true, false, NULL),
      ERR_OK);
  symtable_pop_scope(&st);
  cr_assert_not_null(symtable_lookup_func(&st, "f"));
}

Test(funcs, separate_from_vars) {
  cr_assert_eq(symtable_push_scope(&st), ERR_OK);
  cr_assert_eq(
      symtable_define_func(&st, "x", 0, NULL, T_INT, true, false, NULL),
      ERR_OK);
  define_ok("x", T_STRING, true); // different table, no redefinition
  cr_assert_eq(symtable_lookup_func(&st, "x")->kind, SYM_FUNC);
  cr_assert_eq(symtable_lookup_var(&st, "x")->kind, SYM_VAR);
}

Test(funcs, many_funcs_resize) {
  for (int i = 0; i < 200; i++) {
    char name[16];
    snprintf(name, sizeof name, "fn%d", i);
    cr_assert_eq(
        symtable_define_func(&st, name, 0, NULL, T_INT, true, false, NULL),
        ERR_OK);
  }
  for (int i = 0; i < 200; i++) {
    char name[16];
    snprintf(name, sizeof name, "fn%d", i);
    cr_assert_not_null(symtable_lookup_func(&st, name), "lost %s", name);
  }
}

Test(funcs, null_arguments) {
  cr_assert_eq(
      symtable_define_func(NULL, "f", 0, NULL, T_INT, true, false, NULL),
      ERR_INTERNAL);
  cr_assert_eq(
      symtable_define_func(&st, NULL, 0, NULL, T_INT, true, false, NULL),
      ERR_INTERNAL);
  cr_assert_null(symtable_lookup_func(NULL, "f"));
  cr_assert_null(symtable_lookup_func(&st, NULL));
}