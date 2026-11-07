/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: types.h
 * Author: Nina Papučíková (xpapucn00)
 * Description: types header
 */

#ifndef TYPES_H
#define TYPES_H

typedef enum {
  TYPE_UNKNOWN, // not inferred YET
  TYPE_INT,
  TYPE_DOUBLE,
  TYPE_STRING,
  TYPE_UNIT,
  TYPE_BOOL, // result of relational expressions
  TYPE_ANY   // builtin parameters only
} DataType;

#endif