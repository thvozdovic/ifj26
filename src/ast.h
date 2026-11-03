/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: ast.h
 * Author: Tomáš Balog (xbalogt00)
 * Description: AST (Abstract syntax tree) declarations
 */

#ifndef AST_H
#define AST_H
#include "token.h"

typedef enum {
  NODE_DECL,
  NODE_FUNCDECL,
  NODE_IDENT,
  NODE_PARAM,
  NODE_LITERAL,
  NODE_IF,
  NODE_WHILE,
  NODE_ASSIGN,
  NODE_BINARY,
  NODE_BLOCK,
  NODE_CALL
} NodeKind;

typedef struct Node {
  NodeKind kind;
  struct Node *next;
  union {
    // ---DECLARATIONS---

    // NODE_DECL
    struct {
      TokenType declType; // TOKEN_KW_VAR or TOKEN_KW_VAL
      struct Node *id;
      TokenType varType;
      struct Node *init;
    } decl;

    // NODE_FUNCDECL
    struct {
      struct Node *id;
      struct Node *params;
      TokenType returnType;
      struct Node *body;
    } funcDecl;

    // ---VALUE NODES---

    // NODE_IDENT
    struct {
      char *name;
    } ident;

    // NODE_PARAM
    struct {
      struct Node *id;
      TokenType tType;
    } param;

    // NODE_LITERAL
    struct {
      TokenType tType;
      union {
        long long i;
        double d;
        char *s;
      } value;
    } literal;

    // ---LOOPS AND IF---

    // NODE_IF
    struct {
      struct Node *cond;
      struct Node *thenBranch;
      struct Node *elseBranch;
    } ifStatement;

    // NODE_WHILE
    struct {
      struct Node *cond;
      struct Node *body;
    } whileStatement;

    // NODE_ASSIGN
    struct {
      struct Node *id;
      struct Node *value;
    } assign;

    // NODE_BINARY
    struct {
      TokenType op;
      struct Node *left;
      struct Node *right;
    } binary;

    // NODE_BLOCK
    struct {
      struct Node *first;
      struct Node *last;
    } blockStatement;

    // NODE_CALL
    struct {
      struct Node *id;
      struct Node *args;
    } funcCall;
  } as;
} Node;

Node *node_new(NodeKind kind);

void node_free(Node *node);

char *str_copy(const char *src);

void node_add_name_token(Node *node, Token *token);

void node_add_value_token(Node *node, Token *token);

void node_add_to_block(Node *block, Node *node);

Node *node_list_append(Node *head, Node *node);

Node *node_decl(TokenType declType, Token *idToken, TokenType varType,
                Node *init);

Node *node_funcdecl(Token *funcId, Node *params, Node *body, TokenType retType);

Node *node_ident(Token *id);

Node *node_param(Token *paramId, TokenType paramType);

Node *node_literal(Token *value);

Node *node_if(Node *cond, Node *thenB, Node *elseB);

Node *node_while(Node *cond, Node *body);

Node *node_assign(Node *ident, Node *value);

Node *node_binary(TokenType op, Node *left, Node *right);

Node *node_block(void);

Node *node_funccall(Token *funcId, Node *args);

#endif