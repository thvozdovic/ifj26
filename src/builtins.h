/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: builtins.h
 * Author: Nina Papučíková (xpapucn00)
 * Description: builtins header
 */

#ifndef BUILTINS_H
#define BUILTINS_H
#include "symtable.h"

// Registers every functions in the hashtable
// returns ERR_OK in case of success or ERR_INTERNAL in case of allocation
// failure
ErrorCode builtins_register(SymTable *st);

#endif