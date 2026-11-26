/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: ast.h
 * Author: Tomáš Balog (xbalogt00)
 * Description: AST (Abstract syntax tree) declarations
 */

#ifndef AST_H
#define AST_H
#include "error.h"
#include "stdbool.h"
#include "token.h"
#include "types.h"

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
  NODE_UNARY,
  NODE_BLOCK,
  NODE_CALL,
  NODE_RETURN,
  NODE_MEMBER,
} NodeKind;

typedef enum {
  OP_PLUS,
  OP_MINUS,
  OP_DIV,
  OP_MUL,
  OP_LT,
  OP_GT,
  OP_EQ,
  OP_NE,
  OP_LE,
  OP_GE,
  OP_AND,
  OP_OR,
  OP_NOT,
} OpType;

typedef struct Node {
  NodeKind kind;
  struct Node *next;
  DataType dataType;
  union {
    // ---DECLARATIONS---

    // NODE_DECL
    struct {
      bool isMutable;
      struct Node *id;
      struct Node *init;
    } decl;

    // NODE_FUNCDECL
    struct {
      bool isMain;
      struct Node *id;
      struct Node *params;
      struct Node *body;
    } funcDecl;

    // ---VALUE NODES---

    // NODE_IDENT
    struct {
      char *name;
      int id; // semantics usage
    } ident;

    // NODE_PARAM
    struct {
      struct Node *id;
    } param;

    // NODE_LITERAL
    struct {
      union {
        bool b;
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
      OpType op;
      struct Node *left;
      struct Node *right;
    } binary;

    // NODE_UNARY
    struct {
      OpType op;
      struct Node *expression;
    } unary;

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

    // NODE_RETURN
    struct {
      struct Node *value;
    } returnStatement;

    // NODE_MEMBER (VALMEM): object.name
    struct {
      struct Node *object;
      char *name;
    } member;
  } as;
} Node;

Node *node_new(NodeKind kind);

void node_free(Node *node);

char *str_copy(const char *src);

void node_add_name_token(Node *node, const Token *token);

void node_add_value_token(Node *node, const Token *token);

void node_add_to_block(Node *block, Node *node);

ErrorCode node_add_id(Node *node, const int *id);

ErrorCode node_get_id(const Node *node, int *id);

Node *node_list_append(Node *head, Node *node);

Node *node_decl(const Token *idToken, Node *init, bool isMutable);

Node *node_funcdecl(const Token *funcId, Node *params, Node *body,
                    TokenType retType, bool isMain);

Node *node_ident(const Token *id);

Node *node_param(const Token *paramId, TokenType paramType);

Node *node_literal(const Token *value);

Node *node_if(Node *cond, Node *thenB, Node *elseB);

Node *node_while(Node *cond, Node *body);

Node *node_assign(Node *ident, Node *value);

Node *node_binary(OpType op, Node *left, Node *right);

Node *node_unary(OpType op, Node *node);

Node *node_block(void);

Node *node_funccall(const Token *funcId, Node *args);

Node *node_return(Node *value);

Node *node_member(Node *object, const Token *name);

#endif