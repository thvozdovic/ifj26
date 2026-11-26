/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: test_scanner.c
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

#include "../src/error.h"
#include "../src/scanner.h"
#include "../src/token.h"

/** An expected token where only the type matters. */
#define T(type) {(type), NULL}
/** An expected identifier with the given name. */
#define ID(name) {TOK_ID, (name)}

#define EOL T(TOK_EOL)
#define INDENT T(TOK_INDENT)
#define DEDENT T(TOK_DEDENT)
#define END T(TOK_EOF)
/** An expected string literal with the given content. */
#define STR(text) {TOK_STRING_LIT, (text)}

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
  errorQuiet = true;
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
  cr_assert_eq(t.intVal, value, "in \"%s\": expected %lld, got %lld", src,
               (long long)value, (long long)t.intVal);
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
  cr_assert_float_eq(t.dblVal, value, 1e-12, "in \"%s\": expected %g, got %g",
                     src, value, t.dblVal);
  cr_assert_eq(scanner_next(&s, &t), ERR_OK);
  cr_assert_eq(t.type, TOK_EOF, "in \"%s\": extra token %s after number", src,
               token_name(t.type));
  fclose(f);
}

/** Scans @p src until the scanner fails and checks it failed with @p code. */
static void expect_error(const char *src, ErrorCode code) {
  errorQuiet = true;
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
  EXPECT_TOKENS("for match type", T(TOK_KW_FOR), T(TOK_KW_RESERVED),
                T(TOK_KW_RESERVED), T(TOK_EOF));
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
  const int lines[] = {1, 1, 3}; // a, EOL (one, collapsed), b
  for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
    Token t;
    cr_assert_eq(scanner_next(&s, &t), ERR_OK);
    cr_assert_eq(t.line, lines[i], "token %zu (%s): expected line %d, got %d",
                 i, token_name(t.type), lines[i], t.line);
    free(t.lexeme);
  }
  fclose(f);
}

Test(scanner, lone_underscore) {
  EXPECT_TOKENS("val _ = a", T(TOK_KW_VAL), T(TOK_UNDERSCORE), T(TOK_ASSIGN),
                ID("a"), END);
}
Test(scanner, unknown_char) { expect_error("a $ b", ERR_LEXICAL); }
Test(scanner, unknown_brace) { expect_error("{", ERR_LEXICAL); }
Test(scanner, lone_bang) {
  EXPECT_TOKENS("a ! b", ID("a"), T(TOK_NOT), ID("b"), END);
}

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
// a number followed by letters is split into two tokens, the parser then
// rejects them (syntax error 2)
Test(ints, hex) { EXPECT_TOKENS("0x1F", T(TOK_INT_LIT), ID("x1F"), END); }
Test(ints, long_suffix) { EXPECT_TOKENS("10L", T(TOK_INT_LIT), ID("L"), END); }
Test(ints, followed_by_letters) {
  EXPECT_TOKENS("12abc", T(TOK_INT_LIT), ID("abc"), END);
}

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
// VALMEM: a letter after "1." is a member access (like Scala), not a double
Test(doubles, dot_then_exponent) {
  EXPECT_TOKENS("1.e5", T(TOK_INT_LIT), T(TOK_DOT), ID("e5"), END);
}
Test(ints, member_access) {
  EXPECT_TOKENS("5.toString.length", T(TOK_INT_LIT), T(TOK_DOT), ID("toString"),
                T(TOK_DOT), ID("length"), END);
}
Test(ints, zero_member_access) {
  EXPECT_TOKENS("0.toString", T(TOK_INT_LIT), T(TOK_DOT), ID("toString"), END);
}
Test(ints, leading_zero_member_access) {
  expect_error("007.toString", ERR_LEXICAL);
}
Test(doubles, member_access) {
  EXPECT_TOKENS("1.5.floor", T(TOK_DOUBLE_LIT), T(TOK_DOT), ID("floor"), END);
}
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
Test(doubles, float_suffix) {
  EXPECT_TOKENS("1.5f", T(TOK_DOUBLE_LIT), ID("f"), END);
}
Test(doubles, letter_after_exponent) {
  EXPECT_TOKENS("1e5x", T(TOK_DOUBLE_LIT), ID("x"), END);
}

Test(doubles, dot_vs_double) {
  EXPECT_TOKENS("x.y a.5", ID("x"), T(TOK_DOT), ID("y"), ID("a"),
                T(TOK_DOUBLE_LIT), T(TOK_EOF));
}

Test(doubles, lone_dot) { EXPECT_TOKENS(".", T(TOK_DOT), T(TOK_EOF)); }

Test(doubles, in_context) {
  EXPECT_TOKENS("val x = 1.5 * 2", T(TOK_KW_VAL), ID("x"), T(TOK_ASSIGN),
                T(TOK_DOUBLE_LIT), T(TOK_STAR), T(TOK_INT_LIT), T(TOK_EOF));
}

Test(doubles, leading_zero_fraction) {
  expect_double("00.5", 0.5);
  expect_double("007.5", 7.5);
}
Test(doubles, leading_zero_exponent) { expect_double("00e5", 0.0); }
Test(doubles, leading_zero_suffix) { expect_double("01d", 1.0); }
Test(doubles, leading_zero_separator) { expect_double("0_1.5", 1.5); }
Test(ints, leading_zero_separator) { expect_error("0_1", ERR_LEXICAL); }
Test(doubles, leading_zero_sep_before_dot) {
  expect_error("00_.5", ERR_LEXICAL);
}
Test(doubles, leading_zero_no_fraction) { expect_error("00.", ERR_LEXICAL); }
Test(doubles, leading_zero_empty_exponent) { expect_error("00e", ERR_LEXICAL); }

// forum: exponent may have leading zeros, but is always an integer
Test(doubles, exponent_leading_zeros) {
  expect_double("2e001", 20.0);
  expect_double("2e-001", 0.2);
}
Test(doubles, fractional_exponent_is_two_tokens) {
  EXPECT_TOKENS("2e0.01", T(TOK_DOUBLE_LIT), T(TOK_DOUBLE_LIT), END);
}

// ---------------------------------------------------------------- comments

Test(comments, line) {
  EXPECT_TOKENS("a // comment\nb", ID("a"), T(TOK_EOL), ID("b"), T(TOK_EOF));
}

Test(comments, line_at_eof) {
  EXPECT_TOKENS("a // no newline", ID("a"), T(TOK_EOF));
}

// the newline should be ignored
// "Fyzické řádky, které jsou pouze prázdné, obsahují jen bílé znaky či
// komentáře, jsou ignorovány.”
Test(comments, line_only) { EXPECT_TOKENS("// only\n", T(TOK_EOF)); }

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
  EXPECT_TOKENS("/* a/\n */\nb", ID("b"), T(TOK_EOF));
}

Test(comments, newline_after_inner_star) {
  EXPECT_TOKENS("/* a*\n */\nb", ID("b"), T(TOK_EOF));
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

Test(comments, multiline_then_tab) {
  EXPECT_TOKENS("a\n/*\n*/\t\nb", ID("a"), EOL, ID("b"), END);
}
Test(comments, multiline_then_line_comment) {
  EXPECT_TOKENS("a\n/*\n*/ // c\nb", ID("a"), EOL, ID("b"), END);
}
Test(comments, multiline_then_slash) {
  expect_error("/*\n*/ /\nb", ERR_LEXICAL);
}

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

// ---------------------------------------------------------------- blank lines

Test(lines, eols_collapse) {
  EXPECT_TOKENS("a\n\n\nb", ID("a"), EOL, ID("b"), END);
}
Test(lines, no_eol_before_first_token) {
  EXPECT_TOKENS("\n\n  \na", ID("a"), END);
}
Test(lines, whitespace_only_line) {
  EXPECT_TOKENS("a\n     \nb", ID("a"), EOL, ID("b"), END);
}
Test(lines, comment_only_line) {
  EXPECT_TOKENS("a\n// x\nb", ID("a"), EOL, ID("b"), END);
}
Test(lines, block_comment_only_lines) {
  EXPECT_TOKENS("a\n/* x\n y */\nb", ID("a"), EOL, ID("b"), END);
}
Test(lines, no_eol_without_newline) { EXPECT_TOKENS("a", ID("a"), END); }
Test(lines, trailing_blank_lines) {
  EXPECT_TOKENS("a\n\n\n", ID("a"), EOL, END);
}

// ---------------------------------------------------------------- indentation

Test(indent, simple_block) {
  EXPECT_TOKENS("a\n  b\nc", ID("a"), EOL, INDENT, ID("b"), EOL, DEDENT,
                ID("c"), END);
}
Test(indent, same_level) {
  EXPECT_TOKENS("a\n  b\n  c", ID("a"), EOL, INDENT, ID("b"), EOL, ID("c"),
                DEDENT, END);
}
Test(indent, nested_double_dedent) {
  EXPECT_TOKENS("a\n  b\n    c\nd", ID("a"), EOL, INDENT, ID("b"), EOL, INDENT,
                ID("c"), EOL, DEDENT, DEDENT, ID("d"), END);
}
Test(indent, partial_dedent) {
  EXPECT_TOKENS("a\n  b\n    c\n  d\ne", ID("a"), EOL, INDENT, ID("b"), EOL,
                INDENT, ID("c"), EOL, DEDENT, ID("d"), EOL, DEDENT, ID("e"),
                END);
}
Test(indent, dedents_at_eof_no_newline) {
  EXPECT_TOKENS("a\n  b\n    c", ID("a"), EOL, INDENT, ID("b"), EOL, INDENT,
                ID("c"), DEDENT, DEDENT, END);
}
Test(indent, dedents_at_eof_with_newline) {
  EXPECT_TOKENS("a\n  b\n", ID("a"), EOL, INDENT, ID("b"), EOL, DEDENT, END);
}
Test(indent, eof_repeats_after_dedents) {
  EXPECT_TOKENS("a\n  b", ID("a"), EOL, INDENT, ID("b"), DEDENT, END, END, END);
}
Test(indent, any_width) {
  EXPECT_TOKENS("a\n     b\nc", ID("a"), EOL, INDENT, ID("b"), EOL, DEDENT,
                ID("c"), END);
}
Test(indent, bad_dedent) { expect_error("a\n    b\n  c", ERR_LEXICAL); }
Test(indent, first_line_indented) { // scanner emits it, parser rejects (2)
  EXPECT_TOKENS("  a", INDENT, ID("a"), DEDENT, END);
}

// blank / comment lines must not change the indentation level
Test(indent, blank_line_in_block) {
  EXPECT_TOKENS("a\n  b\n\n  c", ID("a"), EOL, INDENT, ID("b"), EOL, ID("c"),
                DEDENT, END);
}
Test(indent, less_indented_whitespace_line) {
  EXPECT_TOKENS("a\n  b\n \n  c", ID("a"), EOL, INDENT, ID("b"), EOL, ID("c"),
                DEDENT, END);
}
Test(indent, more_indented_whitespace_line) {
  EXPECT_TOKENS("a\n  b\n        \n  c", ID("a"), EOL, INDENT, ID("b"), EOL,
                ID("c"), DEDENT, END);
}
Test(indent, comment_at_col0_in_block) {
  EXPECT_TOKENS("a\n  b\n// x\n  c", ID("a"), EOL, INDENT, ID("b"), EOL,
                ID("c"), DEDENT, END);
}
Test(indent, multiline_comment_in_block) {
  EXPECT_TOKENS("a\n  b\n/* x\n y */\n  c", ID("a"), EOL, INDENT, ID("b"), EOL,
                ID("c"), DEDENT, END);
}
Test(indent, inline_block_comment_before_token) { // indent = spaces before /*
  EXPECT_TOKENS("a\n  /* c */ b", ID("a"), EOL, INDENT, ID("b"), DEDENT, END);
}
Test(indent, multiline_comment_ends_block_line) {
  EXPECT_TOKENS("a\n  b /* x\n*/", ID("a"), EOL, INDENT, ID("b"), EOL, DEDENT,
                END);
}

Test(indent, tab_at_line_start) { expect_error("a\n\tb", ERR_LEXICAL); }
Test(indent, tab_after_spaces) { expect_error("a\n  \tb", ERR_LEXICAL); }
Test(indent, tab_only_line_is_blank) {
  EXPECT_TOKENS("a\n\t\nb", ID("a"), EOL, ID("b"), END);
}

// ---------------------------------------------------------------- parentheses

Test(parens, newline_is_whitespace) {
  EXPECT_TOKENS("f(a,\n  b)", ID("f"), T(TOK_LPAREN), ID("a"), T(TOK_COMMA),
                ID("b"), T(TOK_RPAREN), END);
}
Test(parens, eol_after_close) {
  EXPECT_TOKENS("f(a,\n  b)\nx", ID("f"), T(TOK_LPAREN), ID("a"), T(TOK_COMMA),
                ID("b"), T(TOK_RPAREN), EOL, ID("x"), END);
}
Test(parens, nested) {
  EXPECT_TOKENS("f(g(a,\n  b),\n  c)\nx", ID("f"), T(TOK_LPAREN), ID("g"),
                T(TOK_LPAREN), ID("a"), T(TOK_COMMA), ID("b"), T(TOK_RPAREN),
                T(TOK_COMMA), ID("c"), T(TOK_RPAREN), EOL, ID("x"), END);
}
Test(parens, no_indent_inside) { // deeper continuation line is NOT an INDENT
  EXPECT_TOKENS("a\n  f(x,\n        y)\n  b", ID("a"), EOL, INDENT, ID("f"),
                T(TOK_LPAREN), ID("x"), T(TOK_COMMA), ID("y"), T(TOK_RPAREN),
                EOL, ID("b"), DEDENT, END);
}
Test(parens, line_comment_inside) {
  EXPECT_TOKENS("f(a, // c\n  b)", ID("f"), T(TOK_LPAREN), ID("a"),
                T(TOK_COMMA), ID("b"), T(TOK_RPAREN), END);
}
Test(parens, multiline_block_comment_inside) { // spec: no tokens after it
  expect_error("f(a /* x\n y */, b)", ERR_LEXICAL);
}
Test(parens, multiline_block_comment_ends_line_inside) {
  EXPECT_TOKENS("f(a /* x\n y */\n  b)", ID("f"), T(TOK_LPAREN), ID("a"),
                ID("b"), T(TOK_RPAREN), END);
}
Test(parens, paren_in_string_not_counted) {
  EXPECT_TOKENS("\"(\"\na", STR("("), EOL, ID("a"), END);
}
Test(parens, stray_close_does_not_go_negative) {
  EXPECT_TOKENS("a)\nb", ID("a"), T(TOK_RPAREN), EOL, ID("b"), END);
}
Test(parens, continuation_not_indented_more) {
  expect_error("a\n  g(x,\n  y)", ERR_SYNTAX); // y must be deeper than 2
}

Test(parens, close_paren_not_indented_more) {
  expect_error("f(\n  a,\n)", ERR_SYNTAX);
}
Test(parens, close_paren_indented_more) {
  EXPECT_TOKENS("f(\n  a,\n  )", ID("f"), T(TOK_LPAREN), ID("a"), T(TOK_COMMA),
                T(TOK_RPAREN), END);
}

// ---------------------------------------------------------------- full program
// clang-format off
Test(program, spec_factorial) {
  EXPECT_TOKENS(
      "import ifj26.*\n"
      "\n"
      "def factorial(n: Int): Int =\n"
      "  var result = 1\n"
      "  var i: Int = n  // optional type\n"
      "  while i > 1 do\n"
      "    result = result * i\n"
      "    i = i - 1\n"
      "  result  // last expression\n"
      "\n"
      "@main def runFoo(): Unit =\n"
      "  val n = readInt()\n"
      "  val result = factorial(n)\n"
      "  print(result)\n"
      "  print(\"\\n\")\n",
      T(TOK_KW_IMPORT), ID("ifj26"), T(TOK_DOT), T(TOK_STAR), EOL,
      T(TOK_KW_DEF), ID("factorial"), T(TOK_LPAREN), ID("n"), T(TOK_COLON),
      T(TOK_KW_INT), T(TOK_RPAREN), T(TOK_COLON), T(TOK_KW_INT), T(TOK_ASSIGN),
      EOL, INDENT,
      T(TOK_KW_VAR), ID("result"), T(TOK_ASSIGN), T(TOK_INT_LIT), EOL,
      T(TOK_KW_VAR), ID("i"), T(TOK_COLON), T(TOK_KW_INT), T(TOK_ASSIGN),
      ID("n"), EOL,
      T(TOK_KW_WHILE), ID("i"), T(TOK_GT), T(TOK_INT_LIT), T(TOK_KW_DO), EOL,
      INDENT,
      ID("result"), T(TOK_ASSIGN), ID("result"), T(TOK_STAR), ID("i"), EOL,
      ID("i"), T(TOK_ASSIGN), ID("i"), T(TOK_MINUS), T(TOK_INT_LIT), EOL,
      DEDENT,
      ID("result"), EOL,
      DEDENT,
      {TOK_AT_LABEL, "main"}, T(TOK_KW_DEF), ID("runFoo"), T(TOK_LPAREN),
      T(TOK_RPAREN), T(TOK_COLON), T(TOK_KW_UNIT), T(TOK_ASSIGN), EOL, INDENT,
      T(TOK_KW_VAL), ID("n"), T(TOK_ASSIGN), ID("readInt"), T(TOK_LPAREN),
      T(TOK_RPAREN), EOL,
      T(TOK_KW_VAL), ID("result"), T(TOK_ASSIGN), ID("factorial"),
      T(TOK_LPAREN), ID("n"), T(TOK_RPAREN), EOL,
      ID("print"), T(TOK_LPAREN), ID("result"), T(TOK_RPAREN), EOL,
      ID("print"), T(TOK_LPAREN), STR("\n"), T(TOK_RPAREN), EOL,
      DEDENT, END);
}
// clang-format on

/** Returns the n-th token (0-based) of src. */
// AI Generated, as almost everything in here, as stated in the top comment.
static Token nth_token(const char *src, size_t n) {
  FILE *f = fmemopen((void *)src, strlen(src), "r");
  cr_assert_not_null(f);
  Scanner s;
  scanner_init(&s, f);
  Token t;
  for (size_t i = 0; i <= n; i++) {
    cr_assert_eq(scanner_next(&s, &t), ERR_OK, "in \"%s\": scanner error", src);
    if (i < n)
      token_free(&t);
  }
  fclose(f);
  return t;
}

Test(parens, rparen_after_newline) {
  Token t = nth_token("f(a,\n  )", 4); // f ( a , )
  cr_assert_eq(t.type, TOK_RPAREN);
  cr_assert(t.afterNewline);
}
Test(parens, rparen_same_line) {
  Token t = nth_token("f(a,)", 4);
  cr_assert_eq(t.type, TOK_RPAREN);
  cr_assert_not(t.afterNewline);
}
Test(parens, flag_resets) { // only the first token after the newline
  Token t = nth_token("f(a,\n  b, c)", 5); // f ( a , b ,
  cr_assert_eq(t.type, TOK_COMMA);
  cr_assert_not(t.afterNewline);
}
// ---------------------------------------------------------- multiline strings
// AI use: generated with Claude Opus 5.5, prompt: "Create multiline string
// tests, include AI disclaimer"

Test(ml_strings, simple) { EXPECT_TOKENS("\"\"\"abc\"\"\"", STR("abc"), END); }
Test(ml_strings, empty) { EXPECT_TOKENS("\"\"\"\"\"\"", STR(""), END); }
Test(ml_strings, spec_example) { // spec 1.1, the value of x
  EXPECT_TOKENS("val x = \"\"\"A\n  hoj s\\nvete\n   \"\"\"", T(TOK_KW_VAL),
                ID("x"), T(TOK_ASSIGN), STR("A\n  hoj s\\nvete\n   "), END);
}
Test(ml_strings, escapes_are_literal) {
  EXPECT_TOKENS("\"\"\"\\t\\\\\\n\"\"\"", STR("\\t\\\\\\n"), END);
}
Test(ml_strings, comment_chars_inside) {
  EXPECT_TOKENS("\"\"\"// x /* y\n*/\"\"\"", STR("// x /* y\n*/"), END);
}
Test(ml_strings, tab_inside) { // not indentation, just content
  EXPECT_TOKENS("\"\"\"a\n\tb\"\"\"", STR("a\n\tb"), END);
}
Test(ml_strings, one_quote_inside) {
  EXPECT_TOKENS("\"\"\"say \"hi\" ok\"\"\"", STR("say \"hi\" ok"), END);
}
Test(ml_strings, two_quotes_inside) {
  EXPECT_TOKENS("\"\"\"a\"\"b\"\"\"", STR("a\"\"b"), END);
}
Test(ml_strings, quote_right_after_open) {
  EXPECT_TOKENS("\"\"\"\"a\"\"\"", STR("\"a"), END);
}
Test(ml_strings, four_quotes_close) { // last three close, one is content
  EXPECT_TOKENS("\"\"\"a\"\"\"\"", STR("a\""), END);
}
Test(ml_strings, five_quotes_close) {
  EXPECT_TOKENS("\"\"\"a\"\"\"\"\"", STR("a\"\""), END);
}
Test(ml_strings, only_quotes) { // 7 quotes: open, one content quote, close
  EXPECT_TOKENS("\"\"\"\"\"\"\"", STR("\""), END);
}
Test(ml_strings, token_after) {
  EXPECT_TOKENS("\"\"\"a\"\"\")", STR("a"), T(TOK_RPAREN), END);
}
Test(ml_strings, in_call) {
  EXPECT_TOKENS("print(\"\"\"a\nb\"\"\")", ID("print"), T(TOK_LPAREN),
                STR("a\nb"), T(TOK_RPAREN), END);
}
Test(ml_strings, newline_inside_is_not_eol) {
  EXPECT_TOKENS("x = \"\"\"a\nb\"\"\" + y\nz", ID("x"), T(TOK_ASSIGN),
                STR("a\nb"), T(TOK_PLUS), ID("y"), EOL, ID("z"), END);
}
Test(ml_strings, does_not_change_indentation) {
  // the less-indented line inside the string must not cause a DEDENT
  EXPECT_TOKENS("a\n  b = \"\"\"x\ny\"\"\"\n  c", ID("a"), EOL, INDENT, ID("b"),
                T(TOK_ASSIGN), STR("x\ny"), EOL, ID("c"), DEDENT, END);
}
Test(ml_strings, line_numbers) { // string keeps its start line, newlines count
  const char *src = "\"\"\"a\nb\nc\"\"\" d";
  Token str = nth_token(src, 0);
  Token after = nth_token(src, 1);
  int strLine = str.line, afterLine = after.line;
  token_free(&str);
  token_free(&after);
  cr_assert_eq(strLine, 1);
  cr_assert_eq(afterLine, 3);
}
Test(ml_strings, empty_then_other) { // "" followed by a non-quote is just ""
  EXPECT_TOKENS("\"\"x", STR(""), ID("x"), END);
}
Test(ml_strings, two_empty_strings) { // "" "" with a space is not """
  EXPECT_TOKENS("\"\" \"\"", STR(""), STR(""), END);
}
Test(ml_strings, unterminated) { expect_error("\"\"\"abc", ERR_LEXICAL); }
Test(ml_strings, unterminated_one_quote) {
  expect_error("\"\"\"abc\"", ERR_LEXICAL);
}
Test(ml_strings, unterminated_two_quotes) {
  expect_error("\"\"\"abc\"\"", ERR_LEXICAL);
}
Test(ml_strings, unterminated_open_only) {
  expect_error("\"\"\"", ERR_LEXICAL);
}
// AI: Claude Opus 5.5, prompt: "fix tests"
Test(scanner, bool_literals) {
  Token t = nth_token("true", 0);
  cr_assert_eq(t.type, TOK_BOOL_LIT);
  cr_assert(t.boolVal);
  t = nth_token("false", 0);
  cr_assert_eq(t.type, TOK_BOOL_LIT);
  cr_assert_not(t.boolVal);
}
Test(scanner, bool_operators) {
  EXPECT_TOKENS("!a && b || c", T(TOK_NOT), ID("a"), T(TOK_AND), ID("b"),
                T(TOK_OR), ID("c"), END);
}
