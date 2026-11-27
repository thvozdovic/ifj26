/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: ast.c
 * Author: Tomáš Balog (xbalogt00)
 * Description: AST (Abstract syntax tree)
 */

#include "ast.h"
#include "error.h"
#include "token.h"
#include <stdlib.h>
#include <string.h>

char *str_copy(const char *src) {
  size_t len = strlen(src) + 1;
  char *dst = malloc(len);
  if (dst == NULL)
    return NULL;
  memcpy(dst, src, len);
  return dst;
}

Node *node_new(const NodeKind kind) {
  Node *node = calloc(1, sizeof(Node));
  if (node == NULL)
    return NULL;
  node->kind = kind;
  return node;
}

void node_free(Node *node) {
  if (node == NULL)
    return;
  switch (node->kind) {
  case NODE_DECL:
    node_free(node->as.decl.id);
    node_free(node->as.decl.init);
    break;
  case NODE_FUNCDECL:
    node_free(node->as.funcDecl.id);
    node_free(node->as.funcDecl.params);
    node_free(node->as.funcDecl.body);
    break;
  case NODE_IDENT:
    if (node->as.ident.name != NULL)
      free(node->as.ident.name);
    break;
  case NODE_PARAM:
    node_free(node->as.param.id);
    break;
  case NODE_LITERAL:
    if (node->dataType == TYPE_STRING && node->as.literal.value.s != NULL)
      free(node->as.literal.value.s);
    break;
  case NODE_WHILE:
    node_free(node->as.whileStatement.cond);
    node_free(node->as.whileStatement.body);
    break;
  case NODE_IF:
    node_free(node->as.ifStatement.cond);
    node_free(node->as.ifStatement.thenBranch);
    node_free(node->as.ifStatement.elseBranch);
    break;
  case NODE_ASSIGN:
    node_free(node->as.assign.id);
    node_free(node->as.assign.value);
    break;
  case NODE_BINARY:
    node_free(node->as.binary.left);
    node_free(node->as.binary.right);
    break;
  case NODE_UNARY:
    node_free(node->as.unary.expression);
    break;
  case NODE_BLOCK:
    node_free(node->as.blockStatement.first);
    break;
  case NODE_CALL:
    node_free(node->as.funcCall.id);
    node_free(node->as.funcCall.args);
    break;
  case NODE_RETURN:
    node_free(node->as.returnStatement.value);
    break;
  case NODE_MEMBER:
    node_free(node->as.member.object);
    if (node->as.member.name != NULL)
      free(node->as.member.name);
    break;
  default:
    break;
  }
  if (node->next != NULL)
    node_free(node->next);
  free(node);
}

static DataType set_datatype_from_token(const TokenType t) {
  switch (t) {
  case TOK_INT_LIT:
  case TOK_KW_INT:
    return TYPE_INT;
  case TOK_DOUBLE_LIT:
  case TOK_KW_DOUBLE:
    return TYPE_DOUBLE;
  case TOK_STRING_LIT:
  case TOK_KW_STRING:
    return TYPE_STRING;
  case TOK_KW_UNIT:
    return TYPE_UNIT;
  case TOK_BOOL_LIT:
  case TOK_KW_BOOLEAN:
    return TYPE_BOOL;
  default:
    return TYPE_UNKNOWN;
  }
}

void node_add_name_token(Node *node, const Token *token) {
  if (node == NULL || token->lexeme == NULL)
    return;
  switch (node->kind) {
  case NODE_IDENT:
    node->as.ident.name = str_copy(token->lexeme);
    break;
  case NODE_MEMBER:
    node->as.member.name = str_copy(token->lexeme);
  default:
    break;
  }
}

ErrorCode node_add_id(Node *node, const int *id) {
  if (node == NULL || id == NULL)
    return ERR_INTERNAL;
  if (node->kind == NODE_IDENT) {
    node->as.ident.id = *id;
    return ERR_OK;
  }
  return ERR_INTERNAL;
}

ErrorCode node_get_id(const Node *node, int *id) {
  if (node == NULL || id == NULL)
    return ERR_INTERNAL;
  if (node->kind == NODE_IDENT) {
    *id = node->as.ident.id;
    return ERR_OK;
  }
  return ERR_INTERNAL;
}

void node_add_value_token(Node *node, const Token *token) {
  if (node == NULL || token == NULL || node->kind != NODE_LITERAL)
    return;

  node->dataType = set_datatype_from_token(token->type);

  switch (token->type) {
  case TOK_INT_LIT:
    node->as.literal.value.i = token->intVal;
    break;
  case TOK_DOUBLE_LIT:
    node->as.literal.value.d = token->dblVal;
    break;
  case TOK_STRING_LIT:
    node->as.literal.value.s = str_copy(token->lexeme);
    break;
  case TOK_BOOL_LIT:
    node->as.literal.value.b = token->boolVal;
  default:
    break;
  }
}

void node_add_to_block(Node *block, Node *node) {
  if (block == NULL || block->kind != NODE_BLOCK || node == NULL)
    return;
  if (block->as.blockStatement.first == NULL) {
    block->as.blockStatement.first = node;
    block->as.blockStatement.last = node;
  } else {
    block->as.blockStatement.last->next = node;
    block->as.blockStatement.last = node;
  }
}

Node *node_decl(const Token *idToken, Node *init, const bool isMutable) {
  Node *declNode = node_new(NODE_DECL);
  if (declNode == NULL)
    return NULL;

  Node *identNode = node_ident(idToken);
  if (identNode == NULL) {
    free(declNode);
    return NULL;
  }

  declNode->as.decl.isMutable = isMutable;
  declNode->as.decl.id = identNode;
  declNode->as.decl.init = init;
  return declNode;
}

Node *node_funcdecl(const Token *funcId, Node *params, Node *bodyNode,
                    const TokenType retType, const bool isMain) {
  Node *funcDeclNode = node_new(NODE_FUNCDECL);
  if (funcDeclNode == NULL)
    return NULL;

  Node *idNode = node_ident(funcId);
  if (idNode == NULL) {
    free(funcDeclNode);
    return NULL;
  }

  funcDeclNode->as.funcDecl.id = idNode;
  funcDeclNode->as.funcDecl.isMain = isMain;
  funcDeclNode->as.funcDecl.params = params;
  funcDeclNode->dataType = set_datatype_from_token(retType);
  funcDeclNode->as.funcDecl.body = bodyNode;
  return funcDeclNode;
}

Node *node_ident(const Token *id) {
  Node *identNode = node_new(NODE_IDENT);
  if (identNode == NULL)
    return NULL;

  node_add_name_token(identNode, id);
  return identNode;
}

Node *node_param(const Token *paramId, const TokenType paramType) {
  Node *paramNode = node_new(NODE_PARAM);
  if (paramNode == NULL)
    return NULL;

  Node *idNode = node_ident(paramId);
  if (idNode == NULL) {
    free(paramNode);
    return NULL;
  }

  paramNode->as.param.id = idNode;
  paramNode->dataType = set_datatype_from_token(paramType);
  return paramNode;
}

Node *node_list_append(Node *head, Node *node) {
  if (node == NULL)
    return head;
  if (head == NULL)
    return node;

  Node *cur = head;
  while (cur->next != NULL)
    cur = cur->next;
  cur->next = node;
  return head;
}

Node *node_literal(const Token *value) {
  if (value == NULL)
    return NULL;
  Node *literalNode = node_new(NODE_LITERAL);
  if (literalNode == NULL)
    return NULL;

  node_add_value_token(literalNode, value);
  return literalNode;
}

Node *node_if(Node *condNode, Node *ifBlock, Node *elseBlock) {
  Node *ifNode = node_new(NODE_IF);
  if (ifNode == NULL)
    return NULL;

  ifNode->as.ifStatement.cond = condNode;
  ifNode->as.ifStatement.thenBranch = ifBlock;
  ifNode->as.ifStatement.elseBranch = elseBlock;
  return ifNode;
}

Node *node_while(Node *condNode, Node *whileBlock) {
  Node *whileNode = node_new(NODE_WHILE);
  if (whileNode == NULL)
    return NULL;

  whileNode->as.whileStatement.cond = condNode;
  whileNode->as.whileStatement.body = whileBlock;
  return whileNode;
}

Node *node_assign(Node *idNode, Node *valueNode) {
  Node *assignNode = node_new(NODE_ASSIGN);
  if (assignNode == NULL)
    return NULL;

  assignNode->as.assign.id = idNode;
  assignNode->as.assign.value = valueNode;
  return assignNode;
}

Node *node_binary(const OpType op, Node *leftNode, Node *rightNode) {
  Node *binaryNode = node_new(NODE_BINARY);
  if (binaryNode == NULL)
    return NULL;

  binaryNode->as.binary.op = op;
  binaryNode->as.binary.left = leftNode;
  binaryNode->as.binary.right = rightNode;
  return binaryNode;
}

Node *node_unary(const OpType op, Node *expression) {
  Node *unaryNode = node_new(NODE_UNARY);
  if (unaryNode == NULL)
    return NULL;

  unaryNode->as.unary.op = op;
  unaryNode->as.unary.expression = expression;
  return unaryNode;
}

Node *node_block(void) { return node_new(NODE_BLOCK); }

Node *node_funccall(const Token *funcId, Node *args) {
  Node *funcCallNode = node_new(NODE_CALL);
  if (funcCallNode == NULL)
    return NULL;
  Node *idNode = node_ident(funcId);
  if (idNode == NULL) {
    free(funcCallNode);
    return NULL;
  }
  funcCallNode->as.funcCall.id = idNode;
  funcCallNode->as.funcCall.args = args;
  return funcCallNode;
}

Node *node_return(Node *value) {
  Node *returnNode = node_new(NODE_RETURN);
  if (returnNode == NULL)
    return NULL;

  returnNode->as.returnStatement.value = value;
  return returnNode;
}

Node *node_member(Node *object, const Token *name) {
  Node *memberNode = node_new(NODE_MEMBER);
  if (memberNode == NULL)
    return NULL;

  memberNode->as.member.object = object;
  node_add_name_token(memberNode, name);
  return memberNode;
}