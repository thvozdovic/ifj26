/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: semantic.h
 * Author: Nina Papučíková (xpapucn00)
 * Description: semantic header
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H
#include "ast.h"
#include "symtable.h"

// checks program semantic, adds types to AST, fills symbol table
// returns ERR_OK or ERR_INTERNAL incase of allocation failure
ErrorCode semantic_analyze(Node *root, SymTable *st);

#endif