/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: dynstr.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Dynamic string ADT
 */

#include "dynstr.h"

#include <stdlib.h>
#include <string.h>

#define INITIAL_SIZE 4
#define REALLOC_MULTIPLIER 2

bool dynstr_init(DynStr *str) {
  char *data = malloc(INITIAL_SIZE + 1);
  if (data == NULL)
    return false;
  str->data = data;
  str->cap = INITIAL_SIZE + 1;
  str->len = 0;
  str->data[0] = '\0';
  return true;
}

void dynstr_free(DynStr *str) {
  free(str->data);
  str->data = NULL;
  str->len = 0;
  str->cap = 0;
}

void dynstr_clear(DynStr *str) {
  str->len = 0;
  str->data[0] = '\0';
}

bool dynstr_append_char(DynStr *str, char c) {
  if (str->len + 1 >= str->cap) {
    size_t new_cap = str->cap * REALLOC_MULTIPLIER;
    char *reallocated = realloc(str->data, new_cap);
    if (reallocated == NULL)
      return false;
    str->data = reallocated;
    str->cap = new_cap;
  }
  str->data[str->len] = c;
  str->data[str->len + 1] = '\0';
  str->len++;
  return true;
}

bool dynstr_append(DynStr *str, const char *text) {
  size_t text_len = strlen(text);
  if (str->len + text_len >= str->cap) {
    size_t new_cap = str->cap * REALLOC_MULTIPLIER;
    while (new_cap < str->len + text_len + 1) {
      new_cap *= REALLOC_MULTIPLIER;
    }
    char *reallocated = realloc(str->data, new_cap);
    if (reallocated == NULL)
      return false;
    str->data = reallocated;
    str->cap = new_cap;
  }
  memcpy(&str->data[str->len], text, text_len);
  str->len += text_len;
  str->data[str->len] = '\0';
  return true;
}
