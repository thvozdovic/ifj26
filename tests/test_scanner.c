/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: tests/scanner.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Scanner tests
 * AI use: Written mostly using Claude Opus 5.5, prompt: "write a test file for
 * the scanner using criterion"
 */

#define _POSIX_C_SOURCE 200809L

#include <criterion/criterion.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/scanner.h"
#include "../src/token.h"

/** An expected token where only the type matters. */
#define T(type) {(type), NULL}
/** An expected identifier with the given name. */
#define ID(name) {TOK_ID, (name)}

#define EXPECT_TOKENS(src, ...)                                                \
  do {                                                                         \
    const Expected expected_[] = {__VA_ARGS__};                                \
    expect_tokens(src, expected_, sizeof expected_ / sizeof expected_[0]);     \
  } while (0)

/** One expected token. A NULL lexeme means "don't check the text". */
typedef struct {
  TokenType type;
  const char *lexeme;
} Expected;

/** Scans @p src and checks that it produces exactly the tokens in @p exp. */
static void expect_tokens(const char *src, const Expected *exp, size_t count) {
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  cr_assert_not_null(f);
  Scanner s;
  scanner_init(&s, f);

  for (size_t i = 0; i < count; i++) {
    Token t;
    ErrorCode err = scanner_next(&s, &t);
    cr_assert_eq(err, ERR_OK, "in \"%s\", token %zu: scanner returned error %d",
                 src, i, err);
    cr_assert_eq(t.type, exp[i].type,
                 "in \"%s\", token %zu: expected %s, got %s", src, i,
                 token_name(exp[i].type), token_name(t.type));
    if (exp[i].lexeme != NULL) {
      cr_assert_not_null(t.lexeme,
                         "in \"%s\", token %zu: expected \"%s\", got no lexeme",
                         src, i, exp[i].lexeme);
      cr_assert_str_eq(t.lexeme, exp[i].lexeme,
                       "in \"%s\", token %zu: expected \"%s\", got \"%s\"", src,
                       i, exp[i].lexeme, t.lexeme);
    }
    free(t.lexeme);
  }
  fclose(f);
}

/** Scans @p src and checks it is exactly one int literal with @p value. */
static void expect_int(const char *src, int64_t value) {
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  Scanner s;
  scanner_init(&s, f);
  Token t;
  cr_assert_eq(scanner_next(&s, &t), ERR_OK, "in \"%s\": scanner error", src);
  cr_assert_eq(t.type, TOK_INT_LIT, "in \"%s\": expected INT_LIT, got %s", src,
               token_name(t.type));
  cr_assert_eq(t.int_val, value, "in \"%s\": expected %lld, got %lld", src,
               (long long)value, (long long)t.int_val);
  cr_assert_eq(scanner_next(&s, &t), ERR_OK);
  cr_assert_eq(t.type, TOK_EOF, "in \"%s\": extra token %s after number", src,
               token_name(t.type));
  fclose(f);
}

/** Same for a double literal. */
static void expect_double(const char *src, double value) {
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  Scanner s;
  scanner_init(&s, f);
  Token t;
  cr_assert_eq(scanner_next(&s, &t), ERR_OK, "in \"%s\": scanner error", src);
  cr_assert_eq(t.type, TOK_DOUBLE_LIT, "in \"%s\": expected DOUBLE_LIT, got %s",
               src, token_name(t.type));
  cr_assert_float_eq(t.dbl_val, value, 1e-12, "in \"%s\": expected %g, got %g",
                     src, value, t.dbl_val);
  cr_assert_eq(scanner_next(&s, &t), ERR_OK);
  cr_assert_eq(t.type, TOK_EOF, "in \"%s\": extra token %s after number", src,
               token_name(t.type));
  fclose(f);
}

/** Scans @p src until the scanner fails and checks it failed with @p code. */
static void expect_error(const char *src, ErrorCode code) {
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  cr_assert_not_null(f);
  Scanner s;
  scanner_init(&s, f);

  for (;;) {
    Token t;
    ErrorCode err = scanner_next(&s, &t);
    if (err != ERR_OK) {
      cr_assert_eq(err, code, "expected error %d, got %d", code, err);
      break;
    }
    free(t.lexeme);
    cr_assert_neq(t.type, TOK_EOF, "expected error %d, but input scanned fine",
                  code);
  }
  fclose(f);
}

Test(scanner, single_chars) {
  EXPECT_TOKENS("( ) : , ; + - *", T(TOK_LPAREN), T(TOK_RPAREN), T(TOK_COLON),
                T(TOK_COMMA), T(TOK_SEMI), T(TOK_PLUS), T(TOK_MINUS),
                T(TOK_STAR), T(TOK_EOF));
}

Test(scanner, repeated_eof) {
  EXPECT_TOKENS("(", T(TOK_LPAREN), T(TOK_EOF), T(TOK_EOF), T(TOK_EOF));
}

Test(scanner, function_header) {
  EXPECT_TOKENS("@main def run(): Unit =\n", {TOK_AT_LABEL, "main"},
                T(TOK_KW_DEF), ID("run"), T(TOK_LPAREN), T(TOK_RPAREN),
                T(TOK_COLON), T(TOK_KW_UNIT), T(TOK_ASSIGN), T(TOK_EOL),
                T(TOK_EOF));
}

Test(scanner, params) {
  EXPECT_TOKENS("def f(a: Int, b: String)", T(TOK_KW_DEF), ID("f"),
                T(TOK_LPAREN), ID("a"), T(TOK_COLON), T(TOK_KW_INT),
                T(TOK_COMMA), ID("b"), T(TOK_COLON), T(TOK_KW_STRING),
                T(TOK_RPAREN), T(TOK_EOF));
}

Test(scanner, condition) {
  EXPECT_TOKENS("while a <= b do", T(TOK_KW_WHILE), ID("a"), T(TOK_LE), ID("b"),
                T(TOK_KW_DO), T(TOK_EOF));
}

Test(scanner, expression_no_spaces) {
  EXPECT_TOKENS("x=a+b*c-d", ID("x"), T(TOK_ASSIGN), ID("a"), T(TOK_PLUS),
                ID("b"), T(TOK_STAR), ID("c"), T(TOK_MINUS), ID("d"),
                T(TOK_EOF));
}

Test(scanner, keywords_are_case_sensitive) {
  EXPECT_TOKENS("Int int", T(TOK_KW_INT), ID("int"), T(TOK_EOF));
}

Test(scanner, keyword_prefix_is_identifier) {
  EXPECT_TOKENS("value valx _x __ x1", ID("value"), ID("valx"), ID("_x"),
                ID("__"), ID("x1"), T(TOK_EOF));
}

Test(scanner, reserved_words) {
  EXPECT_TOKENS("for match", T(TOK_KW_RESERVED), T(TOK_KW_RESERVED),
                T(TOK_EOF));
}

Test(scanner, two_lines) {
  EXPECT_TOKENS("val a = b\nvar c = a\n", T(TOK_KW_VAL), ID("a"), T(TOK_ASSIGN),
                ID("b"), T(TOK_EOL), T(TOK_KW_VAR), ID("c"), T(TOK_ASSIGN),
                ID("a"), T(TOK_EOL), T(TOK_EOF));
}

Test(scanner, lone_underscore) { expect_error("val _ = a", ERR_LEXICAL); }
Test(scanner, unknown_char) { expect_error("a $ b", ERR_LEXICAL); }
Test(scanner, lone_bang) { expect_error("a ! b", ERR_LEXICAL); }

// numbers

Test(numbers, ints) {
  expect_int("0", 0);
  expect_int("42", 42);
  expect_int("1_000_000", 1000000);
}

Test(numbers, leading_zero) { expect_error("007", ERR_LEXICAL); }
Test(numbers, trailing_underscore) { expect_error("1_", ERR_LEXICAL); }
Test(ints, zero_with_underscore) { expect_error("0_0", ERR_LEXICAL); }
Test(ints, double_zero) { expect_error("00", ERR_LEXICAL); }

Test(numbers, in_context) {
  EXPECT_TOKENS("x = -5", ID("x"), T(TOK_ASSIGN), T(TOK_MINUS), T(TOK_INT_LIT),
                T(TOK_EOF));
}