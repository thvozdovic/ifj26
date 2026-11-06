/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: dynstr.h
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Dynamic string ADT
 */

#ifndef DYNSTR_H
#define DYNSTR_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Dynamically allocated string
 *
 * Grows automatically as characters/char* are appended. Must be initialized
 * with `dynstr_init()` before use and released with `dynstr_free()`.
 */
typedef struct {
  char *data; // null terminated
  size_t len; // excl. null
  size_t cap; // allocated bytes
} DynStr;

/**
 * Initializes the dynstr.
 * @returns False if malloc failed
 */
bool dynstr_init(DynStr *str);
/**
 * Frees the allocated memory
 */
void dynstr_free(DynStr *str);
/**
 * Clears the contents while keeping the allocated memory
 */
void dynstr_clear(DynStr *str);
/**
 * Appends a char* to the dynstr
 * @returns False if realloc was triggered and failed
 */
bool dynstr_append(DynStr *str, const char *text);
/**
 * Appends a char to the dynstr
 * @returns False if realloc was triggered and failed
 */
bool dynstr_append_char(DynStr *str, char c);

#endif
