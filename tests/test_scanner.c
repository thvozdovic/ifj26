/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: tests/scanner.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Scanner tests
 * AI use: Written mostly using Claude Opus 5.5, prompts: "write a test file for
 * the scanner using criterion", "Add tests for doubles, comments and anything
 * else that's missing."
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
  cr_assert_not_null(f);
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
  cr_assert_not_null(f);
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
      cr_assert_eq(err, code, "in \"%s\": expected error %d, got %d", src, code,
                   err);
      break;
    }
    free(t.lexeme);
    cr_assert_neq(t.type, TOK_EOF,
                  "in \"%s\": expected error %d, but input scanned fine", src,
                  code);
  }
  fclose(f);
}

// ---------------------------------------------------------------- basics

Test(scanner, single_chars) {
  EXPECT_TOKENS("( ) : , ; + - * /", T(TOK_LPAREN), T(TOK_RPAREN), T(TOK_COLON),
                T(TOK_COMMA), T(TOK_SEMI), T(TOK_PLUS), T(TOK_MINUS),
                T(TOK_STAR), T(TOK_SLASH), T(TOK_EOF));
}

Test(scanner, comparisons) {
  EXPECT_TOKENS("= == < <= > >= !=", T(TOK_ASSIGN), T(TOK_EQ), T(TOK_LT),
                T(TOK_LE), T(TOK_GT), T(TOK_GE), T(TOK_NE), T(TOK_EOF));
}

Test(scanner, comparisons_no_spaces) {
  EXPECT_TOKENS("a<=b!=c==d", ID("a"), T(TOK_LE), ID("b"), T(TOK_NE), ID("c"),
                T(TOK_EQ), ID("d"), T(TOK_EOF));
}

Test(scanner, repeated_eof) {
  EXPECT_TOKENS("(", T(TOK_LPAREN), T(TOK_EOF), T(TOK_EOF), T(TOK_EOF));
}

Test(scanner, empty_input) { EXPECT_TOKENS("", T(TOK_EOF)); }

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
  EXPECT_TOKENS("x=a+b*c-d/e", ID("x"), T(TOK_ASSIGN), ID("a"), T(TOK_PLUS),
                ID("b"), T(TOK_STAR), ID("c"), T(TOK_MINUS), ID("d"),
                T(TOK_SLASH), ID("e"), T(TOK_EOF));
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

Test(scanner, member_access) {
  EXPECT_TOKENS("ifj.write(x)", ID("ifj"), T(TOK_DOT), ID("write"),
                T(TOK_LPAREN), ID("x"), T(TOK_RPAREN), T(TOK_EOF));
}

Test(scanner, line_numbers) {
  const char *src = "a\n\nb";
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  cr_assert_not_null(f);
  Scanner s;
  scanner_init(&s, f);
  const int lines[] = {1, 1, 2, 3}; // a, EOL, EOL, b
  for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
    Token t;
    cr_assert_eq(scanner_next(&s, &t), ERR_OK);
    cr_assert_eq(t.line, lines[i], "token %zu (%s): expected line %d, got %d",
                 i, token_name(t.type), lines[i], t.line);
    free(t.lexeme);
  }
  fclose(f);
}

Test(scanner, lone_underscore) { expect_error("val _ = a", ERR_LEXICAL); }
Test(scanner, unknown_char) { expect_error("a $ b", ERR_LEXICAL); }
Test(scanner, unknown_brace) { expect_error("{", ERR_LEXICAL); }
Test(scanner, lone_bang) { expect_error("a ! b", ERR_LEXICAL); }

// ---------------------------------------------------------------- @label

Test(at_label, main) {
  EXPECT_TOKENS("@main", {TOK_AT_LABEL, "main"}, T(TOK_EOF));
}

Test(at_label, underscore_start) {
  EXPECT_TOKENS("@_x1", {TOK_AT_LABEL, "_x1"}, T(TOK_EOF));
}

Test(at_label, lone_at) { expect_error("@", ERR_LEXICAL); }
Test(at_label, at_space) { expect_error("@ main", ERR_LEXICAL); }
Test(at_label, at_digit) { expect_error("@1", ERR_LEXICAL); }

// ---------------------------------------------------------------- ints

Test(ints, valid) {
  expect_int("0", 0);
  expect_int("7", 7);
  expect_int("42", 42);
  expect_int("1_000_000", 1000000);
  expect_int("1__0", 10);
  expect_int("1___2_3", 123);
}

Test(ints, leading_zero) { expect_error("007", ERR_LEXICAL); }
Test(ints, double_zero) { expect_error("00", ERR_LEXICAL); }
Test(ints, zero_with_underscore) { expect_error("0_0", ERR_LEXICAL); }
Test(ints, zero_trailing_underscore) { expect_error("0_", ERR_LEXICAL); }
Test(ints, trailing_underscore) { expect_error("1_", ERR_LEXICAL); }
Test(ints, trailing_underscores) { expect_error("1__", ERR_LEXICAL); }
Test(ints, hex) { expect_error("0x1F", ERR_LEXICAL); }
Test(ints, long_suffix) { expect_error("10L", ERR_LEXICAL); }
Test(ints, followed_by_letters) { expect_error("12abc", ERR_LEXICAL); }

Test(ints, in_context) {
  EXPECT_TOKENS("x = -5", ID("x"), T(TOK_ASSIGN), T(TOK_MINUS), T(TOK_INT_LIT),
                T(TOK_EOF));
}

Test(ints, before_paren) {
  EXPECT_TOKENS("f(0)", ID("f"), T(TOK_LPAREN), T(TOK_INT_LIT), T(TOK_RPAREN),
                T(TOK_EOF));
}

// ---------------------------------------------------------------- doubles

Test(doubles, fraction) {
  expect_double("1.5", 1.5);
  expect_double("0.5", 0.5);
  expect_double(".5", 0.5);
  expect_double("3.14", 3.14);
  expect_double("1.05", 1.05);
}

Test(doubles, exponent) {
  expect_double("2e10", 2e10);
  expect_double("2E10", 2e10);
  expect_double("1E+5", 1e5);
  expect_double("1.5e-3", 1.5e-3);
  expect_double(".5e3", 500.0);
  expect_double("0e5", 0.0);
  expect_double("1e0", 1.0);
  expect_double("1e-0", 1.0);
  expect_double("1e05", 1e5);
}

Test(doubles, separators) {
  expect_double("1_000.000_1", 1000.0001);
  expect_double("1__0.5", 10.5);
  expect_double("1e1_0", 1e10);
  expect_double("1.5e1__0", 1.5e10);
}

Test(doubles, suffix) {
  expect_double("1.5d", 1.5);
  expect_double("1.5D", 1.5);
  expect_double("2e3d", 2e3);
  expect_double("1d", 1.0);
  expect_double("0d", 0.0);
}

Test(doubles, no_fraction_digit) { expect_error("1.", ERR_LEXICAL); }
Test(doubles, zero_no_fraction_digit) { expect_error("0.", ERR_LEXICAL); }
Test(doubles, dot_then_exponent) { expect_error("1.e5", ERR_LEXICAL); }
Test(doubles, empty_exponent) { expect_error("1e", ERR_LEXICAL); }
Test(doubles, exponent_sign_only) { expect_error("1e+", ERR_LEXICAL); }
Test(doubles, exponent_minus_only) { expect_error("1e-", ERR_LEXICAL); }
Test(doubles, underscore_after_dot) { expect_error("1._5", ERR_LEXICAL); }
Test(doubles, underscore_before_dot) { expect_error("1_.5", ERR_LEXICAL); }
Test(doubles, trailing_underscore) { expect_error("1.5_", ERR_LEXICAL); }
Test(doubles, underscore_before_e) { expect_error("1.5_e3", ERR_LEXICAL); }
Test(doubles, underscore_after_e) { expect_error("1e_5", ERR_LEXICAL); }
Test(doubles, underscore_after_sign) { expect_error("1e+_5", ERR_LEXICAL); }
Test(doubles, exponent_trailing_underscore) {
  expect_error("1e5_", ERR_LEXICAL);
}
Test(doubles, double_suffix) { expect_error("1.5dd", ERR_LEXICAL); }
Test(doubles, digit_after_suffix) { expect_error("1.5d0", ERR_LEXICAL); }
Test(doubles, float_suffix) { expect_error("1.5f", ERR_LEXICAL); }
Test(doubles, letter_after_exponent) { expect_error("1e5x", ERR_LEXICAL); }

Test(doubles, dot_vs_double) {
  EXPECT_TOKENS("x.y a.5", ID("x"), T(TOK_DOT), ID("y"), ID("a"),
                T(TOK_DOUBLE_LIT), T(TOK_EOF));
}

Test(doubles, lone_dot) { EXPECT_TOKENS(".", T(TOK_DOT), T(TOK_EOF)); }

Test(doubles, in_context) {
  EXPECT_TOKENS("val x = 1.5 * 2", T(TOK_KW_VAL), ID("x"), T(TOK_ASSIGN),
                T(TOK_DOUBLE_LIT), T(TOK_STAR), T(TOK_INT_LIT), T(TOK_EOF));
}

// ---------------------------------------------------------------- comments

Test(comments, line) {
  EXPECT_TOKENS("a // comment\nb", ID("a"), T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, line_at_eof) {
  EXPECT_TOKENS("a // no newline", ID("a"), T(TOK_EOF));
}

Test(comments, line_only) {
  EXPECT_TOKENS("// only\n", T(TOK_EOL), T(TOK_EOF));
}

Test(comments, line_with_symbols) {
  EXPECT_TOKENS("a // $ { @ /* \" \nb", ID("a"), T(TOK_EOL), ID("b"),
                T(TOK_EOF));
}

Test(comments, slash_is_division) {
  EXPECT_TOKENS("a / b", ID("a"), T(TOK_SLASH), ID("b"), T(TOK_EOF));
}

Test(comments, block_is_whitespace) {
  EXPECT_TOKENS("x = /* c */ 1", ID("x"), T(TOK_ASSIGN), T(TOK_INT_LIT),
                T(TOK_EOF));
}

Test(comments, block_separates_tokens) {
  EXPECT_TOKENS("a/**/b", ID("a"), ID("b"), T(TOK_EOF));
}

Test(comments, block_extra_stars) {
  EXPECT_TOKENS("/***/ 1 /** x **/ 2", T(TOK_INT_LIT), T(TOK_INT_LIT),
                T(TOK_EOF));
}

Test(comments, block_star_then_other) {
  EXPECT_TOKENS("/* a*b/c */ 1", T(TOK_INT_LIT), T(TOK_EOF));
}

Test(comments, block_with_slash) {
  EXPECT_TOKENS("/* a / b // c */ 1", T(TOK_INT_LIT), T(TOK_EOF));
}

Test(comments, nested) {
  EXPECT_TOKENS("/* /* x */ */ y", ID("y"), T(TOK_EOF));
}

Test(comments, nested_deep) {
  EXPECT_TOKENS("/* 1 /* 2 /* 3 */ 2 */ 1 */ y", ID("y"), T(TOK_EOF));
}

Test(comments, multiline_is_eol) {
  EXPECT_TOKENS("a /* x\ny */\nb", ID("a"), T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, multiline_trailing_spaces) {
  EXPECT_TOKENS("a /* x\ny */   \nb", ID("a"), T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, multiline_at_eof) {
  EXPECT_TOKENS("a /* x\n*/", ID("a"), T(TOK_EOL), T(TOK_EOF));
}

Test(comments, newline_after_inner_slash) {
  EXPECT_TOKENS("/* a/\n */\nb", T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, newline_after_inner_star) {
  EXPECT_TOKENS("/* a*\n */\nb", T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, token_after_multiline) {
  expect_error("/* x\n */ b", ERR_LEXICAL);
}

Test(comments, unterminated) { expect_error("/* x", ERR_LEXICAL); }
Test(comments, unterminated_after_star) { expect_error("/* x *", ERR_LEXICAL); }
Test(comments, unterminated_after_slash) {
  expect_error("/* x /", ERR_LEXICAL);
}
Test(comments, slash_star_slash) { expect_error("/*/ x", ERR_LEXICAL); }
Test(comments, unterminated_nested) { expect_error("/* /* x */", ERR_LEXICAL); }

// ---------------------------------------------------------------- strings

Test(strings, simple) {
  EXPECT_TOKENS("\"hello\"", {TOK_STRING_LIT, "hello"}, T(TOK_EOF));
}

Test(strings, empty) {
  EXPECT_TOKENS("\"\"", {TOK_STRING_LIT, ""}, T(TOK_EOF));
}

Test(strings, escapes) {
  EXPECT_TOKENS("\"a\\tb\\n\\r\\\\\\\"\"", {TOK_STRING_LIT, "a\tb\n\r\\\""},
                T(TOK_EOF));
}

Test(strings, comment_chars_inside) {
  EXPECT_TOKENS("\"// x /* y */\"", {TOK_STRING_LIT, "// x /* y */"},
                T(TOK_EOF));
}

Test(strings, in_context) {
  EXPECT_TOKENS("ifj.write(\"hi\")", ID("ifj"), T(TOK_DOT), ID("write"),
                T(TOK_LPAREN), {TOK_STRING_LIT, "hi"}, T(TOK_RPAREN),
                T(TOK_EOF));
}

Test(strings, unterminated) { expect_error("\"abc", ERR_LEXICAL); }
Test(strings, real_newline) { expect_error("\"ab\ncd\"", ERR_LEXICAL); }
Test(strings, invalid_escape) { expect_error("\"\\x\"", ERR_LEXICAL); }
Test(strings, invalid_escape_letter) { expect_error("\"\\a\"", ERR_LEXICAL); }
Test(strings, backslash_at_eof) { expect_error("\"\\", ERR_LEXICAL); }

Test(tabs, tab_midline) { EXPECT_TOKENS("a\tb", ID("a"), ID("b"), T(TOK_EOF)); }