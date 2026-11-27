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

// ---BASIC NODE HANDLING---

/* Allocates a node of the given kind. Returns NULL when out of memory. */
Node *node_new(NodeKind kind);

/* Frees the node, all its children and the whole 'next' chain. */
void node_free(Node *node);

/* Returns a copy of the string, NULL when out of memory. */
char *str_copy(const char *src);

/* Copies the token's lexeme into the node's name. Works for NODE_IDENT and
 * NODE_MEMBER, other kinds are ignored. */
void node_add_name_token(Node *node, const Token *token);

/* Fills a NODE_LITERAL from a literal token: (int, double, string or bool).
 * Other node kinds are ignored. */
void node_add_value_token(Node *node, const Token *token);

/* Appends a statement to the end of a NODE_BLOCK. */
void node_add_to_block(Node *block, Node *node);

/* Semantic analysis: stores / reads the unique id of a NODE_IDENT.
 * Returns ERR_INTERNAL for any other node kind. */
ErrorCode node_add_id(Node *node, const int *id);
ErrorCode node_get_id(const Node *node, int *id);

/* Appends 'node' to the end of a list linked through 'next' (parameters,
 * arguments). Returns the head of the list, which is 'node' for an empty one.
 */
Node *node_list_append(Node *head, Node *node);

// ---CONSTRUCTORS---

/* val / var declaration. 'init' is the initializing expression. */
Node *node_decl(const Token *idToken, Node *init, bool isMutable);

/* Function definition. 'params' is a list of NODE_PARAM, 'body' a NODE_BLOCK or
 * an expression, 'retType' the return type keyword (TOK_NONE when omitted). */
Node *node_funcdecl(const Token *funcId, Node *params, Node *body,
                    TokenType retType, bool isMain);

/* Identifier node with a copy of the token's name. */
Node *node_ident(const Token *id);

/* One function parameter 'id : type'. The type is stored in dataType. */
Node *node_param(const Token *paramId, TokenType paramType);

/* Literal (int, double, string, bool) built from a literal token. */
Node *node_literal(const Token *value);

/* If statement. 'elseB' is NULL when there is no else branch; 'else if' is a
 * block holding a nested NODE_IF. */
Node *node_if(Node *cond, Node *thenB, Node *elseB);

/* While loop with a condition and a body block. */
Node *node_while(Node *cond, Node *body);

/* Assignment 'ident = value'. 'ident' is a NODE_IDENT. */
Node *node_assign(Node *ident, Node *value);

/* Binary operation 'left op right'. */
Node *node_binary(OpType op, Node *left, Node *right);

/* Unary operation (minus or logical not) on one operand. */
Node *node_unary(OpType op, Node *node);

/* Empty block, statements are added by node_add_to_block. */
Node *node_block(void);

/* Function call. 'args' is a list of argument expressions (may be NULL). */
Node *node_funccall(const Token *funcId, Node *args);

/* Return statement. 'value' is NULL for a plain 'return'. */
Node *node_return(Node *value);

/* Member access 'object.name' (VALMEM), e.g. x.toString. */
Node *node_member(Node *object, const Token *name);

#endif