/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: precedence.c
 * Author: Tomáš Hvozdovič (xhvozdt00)
 * Description: Handling expressions -> ast via a precedence table
 */

#include "precedence.h"
#include <stdlib.h>

// symbol classes, DO NOT REORDER (they index the table)
typedef enum {
  C_UNARY, // unary plus/minus, ! (BOOLTHEN)
  C_MUL,   // * or /
  C_ADD,   // binary plus/minus
  C_REL,   // < <= > >=
  C_EQ,    // == !=
  C_AND,   // && (BOOLTHEN)
  C_OR,    // || (BOOLTHEN)
  C_LPAREN,
  C_RPAREN,
  C_TERM,   // identif or lit
  C_MEMBER, // .name after a value (VALMEM), postfix
  C_END,    // unmatched or matching last closing bracket
} SymClass;

// precedence table cells
typedef enum { P_SHIFT, P_REDUCE, P_EQUAL, P_ERR, P_OK } PrecAction;

#define S P_SHIFT
#define R P_REDUCE
#define EQ P_EQUAL
#define X P_ERR
#define OK P_OK

#define STACK_GROW_MULT 2
#define STACK_START_SIZE 4

// row = top terminal on stack, column = input
// & and | are left associative and below == (spec 5.2), ! shares the unary
// row, . binds tighter than everything (-x.length is -(x.length))
static const PrecAction table[12][12] = {
    //       U  M  A  C  Q  &  |  (  )   t  .  $
    /* U */ {S, R, R, R, R, R, R, S, R, S, S, R},
    /* M */ {S, R, R, R, R, R, R, S, R, S, S, R},
    /* A */ {S, S, R, R, R, R, R, S, R, S, S, R},
    /* C */ {S, S, S, X, R, R, R, S, R, S, S, R},
    /* Q */ {S, S, S, S, X, R, R, S, R, S, S, R},
    /* & */ {S, S, S, S, S, R, R, S, R, S, S, R},
    /* | */ {S, S, S, S, S, S, R, S, R, S, S, R},
    /* ( */ {S, S, S, S, S, S, S, S, EQ, S, X, X},
    /* ) */ {X, R, R, R, R, R, R, X, R, X, R, R},
    /* t */ {X, R, R, R, R, R, R, X, R, X, R, R},
    /* . */ {X, R, R, R, R, R, R, X, R, X, R, R},
    /* $ */ {S, S, S, S, S, S, S, S, X, S, S, OK},
};

#undef S
#undef R
#undef EQ
#undef X
#undef OK

// --- stack ---
typedef enum { ITEM_TERM, ITEM_MARK, ITEM_EXPR } ItemKind;

typedef struct {
  ItemKind kind;
  SymClass class; // ITEM_TERM
  Token tok;      // ITEM_TERM (t = id/literal, operator)
  Node *node;     // ITEM_EXPR
} StackItem;

typedef struct {
  int top, // top points to the first unused index
      capacity;
  StackItem *items;
} PrecStack;

// makes sure at least one slot is empty, if not, resizes the stack
static ErrorCode stack_ensure_space(PrecStack *s) {
  assert(s != NULL);
  if (s->top == s->capacity) {
    int newLength = s->capacity * STACK_GROW_MULT;
    if (s->capacity == 0)
      newLength = STACK_START_SIZE;
    StackItem *grown = realloc(s->items, newLength * sizeof(StackItem));
    if (grown == NULL) {
      return ERR_INTERNAL;
    }
    s->items = grown;
    s->capacity = newLength;
  }
  return ERR_OK;
}

// pushes item to the stack, growing the array if needed
static ErrorCode stack_push(PrecStack *s, StackItem item) {
  assert(s != NULL);
  if (stack_ensure_space(s))
    return ERR_INTERNAL;
  s->items[s->top++] = item;
  return ERR_OK;
}
static StackItem stack_pop(PrecStack *s) {
  // cant return error codes here
  assert(s != NULL && s->top > 0);
  return s->items[--s->top];
}
// returns first terminal idx from the stack from top down, otherwise -1
static int top_terminal(const PrecStack *s) {
  assert(s != NULL);
  for (int i = s->top - 1; i >= 0; i--) {
    if (s->items[i].kind == ITEM_TERM) {
      return i;
    }
  }
  assert(0 && "no terminal on stack");
  return -1;
}
/* puts a mark '[' right above the top terminal, so the next reduce knows where
 * its handle starts.
 * above the top terminal there's always either nothing, or exactly one E
 * (a shift leaves a terminal on top, a reduce leaves one E)
 * so if there's an E on top, take it off, put the mark, put E back,
 * otherwise just push the mark
 */
static ErrorCode insert_mark(PrecStack *s) {
  assert(s != NULL);
  if (stack_ensure_space(s) != ERR_OK)
    return ERR_INTERNAL;
  StackItem mark = {.kind = ITEM_MARK};
  if (s->items[s->top - 1].kind == ITEM_EXPR) {
    StackItem top = stack_pop(s);
    stack_push(s, mark);
    stack_push(s, top);
  } else {
    stack_push(s, mark);
  }
  return ERR_OK;
}
static void stack_free(PrecStack *s) {
  for (int i = 0; i < s->top; i++) {
    if (s->items[i].kind == ITEM_TERM) {
      token_free(&s->items[i].tok);
      node_free(s->items[i].node); // call node
    } else if (s->items[i].kind == ITEM_EXPR) {
      node_free(s->items[i].node);
    }
  }
  free(s->items);
  s->capacity = 0;
  s->top = 0;
  s->items = NULL;
}

// helpers
static SymClass token_class(TokenType t, SymClass prevClass, int depth) {
  if (t == TOK_PLUS || t == TOK_MINUS) {
    // if prev token was a term (e.g. b in  a+b), then curr is binary
    // in "(a) - b", minus should be binary as well
    if (prevClass == C_TERM || prevClass == C_RPAREN || prevClass == C_MEMBER) {
      return C_ADD;
    }
    return C_UNARY; // otherwise it's just unary
  }
  if (t == TOK_NOT) {
    return C_UNARY;
  }
  if (t == TOK_AND) {
    return C_AND;
  }
  if (t == TOK_OR) {
    return C_OR;
  }
  // a dot only continues the expression right after a value
  if (t == TOK_DOT &&
      (prevClass == C_TERM || prevClass == C_RPAREN || prevClass == C_MEMBER)) {
    return C_MEMBER;
  }
  if (t == TOK_STAR || t == TOK_SLASH) {
    return C_MUL;
  }
  if (t == TOK_GE || t == TOK_LE || t == TOK_GT || t == TOK_LT) {
    return C_REL;
  }
  if (t == TOK_EQ || t == TOK_NE) {
    return C_EQ;
  }
  if (t == TOK_LPAREN) {
    return C_LPAREN;
  }
  if (t == TOK_RPAREN) {
    // if there isn't an open bracket
    // then the rparen doesn't belong in the expr
    if (depth == 0) {
      return C_END;
    }
    return C_RPAREN;
  }
  if (t == TOK_INT_LIT || t == TOK_DOUBLE_LIT || t == TOK_STRING_LIT ||
      t == TOK_BOOL_LIT || t == TOK_ID) {
    return C_TERM;
  }
  return C_END;
}

static OpType token_to_op(TokenType t) {
  switch (t) {
  case TOK_PLUS:
    return OP_PLUS;
  case TOK_MINUS:
    return OP_MINUS;
  case TOK_STAR:
    return OP_MUL;
  case TOK_SLASH:
    return OP_DIV;
  case TOK_LT:
    return OP_LT;
  case TOK_LE:
    return OP_LE;
  case TOK_GT:
    return OP_GT;
  case TOK_GE:
    return OP_GE;
  case TOK_EQ:
    return OP_EQ;
  case TOK_NE:
    return OP_NE;
  case TOK_AND:
    return OP_AND;
  case TOK_OR:
    return OP_OR;
  default: {
    assert(0 && "passed non-op to token_to_op()");
    return OP_DIV; // unreachable, to satisfy the compiler
  }
  }
}

// pops down to the mark, matches one of
//   t | ( E ) | ( ) | U E | E .name | E op E
// pushes a single ITEM_EXPR with the built node, else ERR_SYNTAX or
// ERR_INTERNAL
static ErrorCode reduce(PrecStack *s) {
  assert(s != NULL);
  int mark_idx = -1;
  for (int i = s->top - 1; i > 0; i--) {
    if (s->items[i].kind == ITEM_MARK) {
      mark_idx = i;
      break;
    }
  }
  assert(mark_idx != -1);
  int reduced_count =
      s->top - mark_idx - 1; // count of items on stack to be reduced
  Node *new_node = NULL;
  bool matched =
      false; // basically if new_node was set (to differentiate from errors)
  switch (reduced_count) {
  case 1: {
    // must be a term, either a plain id/literal or a call with a ready node
    StackItem item = s->items[mark_idx + 1];
    if (item.kind != ITEM_TERM || item.class != C_TERM) {
      break;
    }
    if (item.node != NULL) {
      new_node = item.node; // call, node built by parse_call
    } else {
      new_node = item.tok.type == TOK_ID ? node_ident(&item.tok)
                                         : node_literal(&item.tok);
    }
    matched = true;
    break;
  }
  case 2: {
    StackItem first = s->items[mark_idx + 1];
    StackItem second = s->items[mark_idx + 2];
    // could be a unary and a nonterminal
    if (first.kind == ITEM_TERM && first.class == C_UNARY &&
        second.kind == ITEM_EXPR) {
      if (first.tok.type == TOK_MINUS) {
        // plus omitted to make codegen cleaner :)
        new_node = node_unary(OP_MINUS, second.node);
      } else if (first.tok.type == TOK_NOT) {
        new_node = node_unary(OP_NOT, second.node);
      } else {
        new_node = second.node;
      }
      matched = true;
    }
    // could be a unit
    if (first.kind == ITEM_TERM && first.class == C_LPAREN &&
        second.kind == ITEM_TERM && second.class == C_RPAREN) {
      new_node = node_new(NODE_LITERAL);
      if (new_node == NULL) {
        return ERR_INTERNAL;
      };
      new_node->dataType = TYPE_UNIT;
      matched = true;
    }
    // member access, the pushed token is the name (shift dropped the dot)
    if (first.kind == ITEM_EXPR && second.kind == ITEM_TERM &&
        second.class == C_MEMBER) {
      new_node = node_member(first.node, &second.tok);
      matched = true;
    }
    break;
  }
  case 3: {
    StackItem first = s->items[mark_idx + 1];
    StackItem second = s->items[mark_idx + 2];
    StackItem third = s->items[mark_idx + 3];
    // nonterminal wrapped in brackets or 2 nonterminals with an op between
    if (first.kind == ITEM_TERM && first.class == C_LPAREN &&
        second.kind == ITEM_EXPR && third.class == C_RPAREN &&
        third.kind == ITEM_TERM) {
      new_node = second.node;
      matched = true;
    }
    if (first.kind == ITEM_EXPR && third.kind == ITEM_EXPR) {
      // middle must be a bin op
      if (second.kind == ITEM_TERM) {
        SymClass c = second.class;
        if (c == C_MUL || c == C_ADD || c == C_REL || c == C_EQ || c == C_AND ||
            c == C_OR) {
          new_node =
              node_binary(token_to_op(second.tok.type), first.node, third.node);
          matched = true;
        }
      }
    }
    break;
  }
  default:
    break;
  }
  if (!matched) {
    // grab a line from th of the terms
    int line = -1;
    for (int i = mark_idx + 1; i < s->top; i++) {
      if (s->items[i].kind == ITEM_TERM) {
        line = s->items[i].tok.line;
        break;
      }
    }
    error_report(ERR_SYNTAX, line, "malformed expression");
    return ERR_SYNTAX;
  }
  if (new_node == NULL) {
    return ERR_INTERNAL;
  }
  // free inner lexema for the items about to be replaced/removed
  for (int i = mark_idx + 1; i < s->top; i++) {
    if (s->items[i].kind == ITEM_TERM) {
      token_free(&s->items[i].tok);
    }
  }
  s->top = mark_idx;
  stack_push(s, (StackItem){.kind = ITEM_EXPR, .node = new_node});
  return ERR_OK;
}

// p->cur is LPAREN right after a function name, parses the arguments up to and
// including RPAREN and builds a call node, a trailing comma is allowed only
// when the RPAREN is on a new line
static ErrorCode parse_call(Parser *p, const Token *id, Node **out) {
  Node *args = NULL;
  ErrorCode err = parser_advance(p); // skip LPAREN

  while (err == ERR_OK && p->cur.type != TOK_RPAREN) {
    Node *arg = NULL;
    err = parse_expression(p, &arg); // stops at comma or RPAREN (depth 0)
    if (err != ERR_OK)
      break;
    args = node_list_append(args, arg);

    if (p->cur.type == TOK_COMMA) {
      err = parser_advance(p);
      if (err == ERR_OK && p->cur.type == TOK_RPAREN && !p->cur.afterNewline)
        err = parser_syntax_error(p, "trailing comma before ')'");
    } else if (p->cur.type != TOK_RPAREN) {
      err = parser_syntax_error(p, "expected ',' or ')' in call");
    }
  }
  if (err == ERR_OK)
    err = parser_advance(p); // skip ')'

  if (err == ERR_OK) {
    *out = node_funccall(id, args);
    if (*out == NULL)
      err = ERR_INTERNAL;
  }
  if (err != ERR_OK)
    node_free(args); // frees the whole list through next
  return err;
}

static ErrorCode shift(Parser *p, PrecStack *s, SymClass cls,
                       SymClass *prevClass, int *depth) {
  Token tok;
  token_init(&tok);
  ErrorCode err = parser_take(p, &tok);
  // VALMEM: the dot must be followed by the member name, which becomes the
  // pushed token (the dot itself carries nothing)
  if (err == ERR_OK && cls == C_MEMBER) {
    token_free(&tok);
    if (p->cur.type != TOK_ID)
      return parser_syntax_error(p, "expected a member name after '.'");
    err = parser_take(p, &tok);
  }
  ErrorCode pushErr =
      stack_push(s, (StackItem){.kind = ITEM_TERM, .class = cls, .tok = tok});
  if (pushErr != ERR_OK) {
    token_free(&tok);
    return ERR_INTERNAL;
  }
  if (err != ERR_OK) {
    return err;
  }
  // a name followed by LPAREN is a call, the node is on the pushed term
  StackItem *pushed = &s->items[s->top - 1];
  if (cls == C_TERM && pushed->tok.type == TOK_ID &&
      p->cur.type == TOK_LPAREN) {
    err = parse_call(p, &pushed->tok, &pushed->node);
    if (err != ERR_OK)
      return err;
  }
  *prevClass = cls;
  if (cls == C_LPAREN)
    (*depth)++;
  else if (cls == C_RPAREN)
    (*depth)--;
  return ERR_OK;
}

// runs the precedence analysis on an already initialized stack
// ($ pushed, maybe also a first term), always frees the stack
static ErrorCode run(Parser *p, PrecStack *s, SymClass prevClass, Node **out) {
  assert(p != NULL && s != NULL && out != NULL);
  ErrorCode err = ERR_OK;
  int depth = 0;
  bool done = false;

  while (!done && err == ERR_OK) {
    SymClass b = token_class(p->cur.type, prevClass, depth);
    SymClass a = s->items[top_terminal(s)].class;

    switch (table[a][b]) {
    case P_SHIFT:
      err = insert_mark(s);
      if (err == ERR_OK)
        err = shift(p, s, b, &prevClass, &depth);
      break;
    case P_EQUAL:
      err = shift(p, s, b, &prevClass, &depth);
      break;
    case P_REDUCE:
      err = reduce(s);
      break;
    case P_OK:
      done = true;
      break;
    case P_ERR:
      err = parser_syntax_error(p, "unexpected token in expression");
      break;
    }
  }

  // must be exactly "$ E", anything else means an empty expression
  if (err == ERR_OK && (s->top != 2 || s->items[1].kind != ITEM_EXPR))
    err = parser_syntax_error(p, "expected expression");

  if (err == ERR_OK) {
    *out = s->items[1].node;
    s->items[1].node = NULL; // the caller owns the tree now
  }
  stack_free(s);
  return err;
}

// entry points

ErrorCode parse_expression(Parser *p, Node **out) {
  PrecStack s = {0};
  if (stack_push(&s, (StackItem){.kind = ITEM_TERM, .class = C_END}) !=
      ERR_OK) {
    stack_free(&s);
    return ERR_INTERNAL;
  }
  return run(p, &s, C_END, out);
}

// same as parse_expression, but the first term was already taken by the
// caller (parse_id_statement). takes ownership of first, the caller's copy is
// reset so its token_free does nothing
ErrorCode parse_expression_from(Parser *p, Token *first, Node **out) {
  assert(first != NULL);
  PrecStack s = {0};
  ErrorCode err =
      stack_push(&s, (StackItem){.kind = ITEM_TERM, .class = C_END});
  if (err == ERR_OK)
    err = insert_mark(&s);
  if (err == ERR_OK)
    err = stack_push(
        &s, (StackItem){.kind = ITEM_TERM, .class = C_TERM, .tok = *first});
  if (err != ERR_OK) {
    stack_free(&s);
    return err;
  }
  token_init(first); // the stack owns the lexeme now
  StackItem *pushed = &s.items[s.top - 1];
  if (pushed->tok.type == TOK_ID && p->cur.type == TOK_LPAREN) {
    err = parse_call(p, &pushed->tok, &pushed->node);
    if (err != ERR_OK) {
      stack_free(&s);
      return err;
    }
  }
  return run(p, &s, C_TERM, out);
}