/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: builtins.c
 * Author: Nina Papučíková (xpapucn00)
 * Description: builtins implementation
 */

#include "builtins.h"
#include <stdlib.h>
#define BUILTINS_MAX_PARAMS 3

typedef struct {
  const char *name;
  int paramCount;
  DataType paramTypes[BUILTINS_MAX_PARAMS];
  DataType returnType;
} BuiltinFunc;

static const BuiltinFunc builtinFuncs[] = {
    {"print", 1, {TYPE_ANY}, TYPE_UNIT},
    {"readLine", 0, {0}, TYPE_STRING},
    {"readInt", 0, {0}, TYPE_INT},
    {"readDouble", 0, {0}, TYPE_DOUBLE},
    {"toStr", 1, {TYPE_ANY}, TYPE_STRING},
    {"toInt", 1, {TYPE_DOUBLE}, TYPE_INT},
    {"strLength", 1, {TYPE_STRING}, TYPE_INT},
    {"subStr", 3, {TYPE_STRING, TYPE_INT, TYPE_INT}, TYPE_STRING},
    {"ord", 2, {TYPE_STRING, TYPE_INT}, TYPE_INT},
    {"chr", 1, {TYPE_INT}, TYPE_STRING},
    {"readBoolean", 0, {0}, TYPE_BOOL},
};

ErrorCode builtins_register(SymTable *st) {
  if (st == NULL) {
    return ERR_INTERNAL;
  }
  for (size_t n = 0; n < (sizeof(builtinFuncs) / sizeof(builtinFuncs[0]));
       n++) {
    ErrorCode res = symtable_define_func(
        st, builtinFuncs[n].name, builtinFuncs[n].paramCount,
        builtinFuncs[n].paramTypes, builtinFuncs[n].returnType, true, false,
        NULL);
    if (res != ERR_OK) {
      return res;
    }
  }
  return ERR_OK;
}