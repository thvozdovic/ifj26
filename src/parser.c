/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: parser.c
 * Author: Tomáš Balog (xbalogt00)
 * Description: Parser with recursive descend
 */

#include "parser.h"
#include <string.h>

// ---BASIC TOKEN HANDLING---

ErrorCode parser_init(Parser *p, Scanner *scanner) {
  p->scanner = scanner;
  token_init(&p->cur);
  return scanner_next(scanner, &p->cur);
}

void parser_destroy(Parser *p) { token_free(&p->cur); }

ErrorCode parser_advance(Parser *p) {
  token_free(&p->cur);
  token_init(&p->cur);
  return scanner_next(p->scanner, &p->cur);
}

ErrorCode parser_take(Parser *p, Token *out) {
  *out = p->cur;       // out now owns the lexeme
  token_init(&p->cur); // cur is empty, so advance won't free the lexeme
  return parser_advance(p);
}

ErrorCode parser_syntax_error(const Parser *p, const char *msg) {
  error_report(ERR_SYNTAX, p->cur.line, "%s (got %s)", msg,
               token_name(p->cur.type));
  return ERR_SYNTAX;
}

ErrorCode parser_expect(Parser *p, const TokenType type) {
  if (p->cur.type != type) {
    error_report(ERR_SYNTAX, p->cur.line, "expected %s, got %s",
                 token_name(type), token_name(p->cur.type));
    return ERR_SYNTAX;
  }
  return parser_advance(p);
}

// ---HELPERS---

/* A simple statement ends with EOL. DEDENT / EOF are accepted without consuming
 * them (the block / program loop handles them). */
static ErrorCode end_of_statement(Parser *p) {
  switch (p->cur.type) {
  case TOK_EOL:
  case TOK_SEMI:
    return parser_advance(p);
  case TOK_DEDENT:
  case TOK_EOF:
    return ERR_OK;
  default:
    return parser_syntax_error(p, "expected end of line");
  }
}

static DataType tok_to_type(const TokenType t) {
  switch (t) {
  case TOK_KW_INT:
    return TYPE_INT;
  case TOK_KW_DOUBLE:
    return TYPE_DOUBLE;
  case TOK_KW_STRING:
    return TYPE_STRING;
  case TOK_KW_UNIT:
    return TYPE_UNIT;
  default:
    return TYPE_UNKNOWN;
  }
}

/* VAR_TYPE (Int | Double | String), or Unit if allowUnit is enabled (return
 * types only). Stores the keyword token type in *out. */
static ErrorCode parse_type(Parser *p, bool allowUnit, TokenType *out) {
  bool ok = p->cur.type == TOK_KW_INT || p->cur.type == TOK_KW_DOUBLE ||
            p->cur.type == TOK_KW_STRING ||
            (allowUnit && p->cur.type == TOK_KW_UNIT);
  if (!ok) {
    return parser_syntax_error(p, "expected type");
  }
  *out = p->cur.type;
  return parser_advance(p);
}

static ErrorCode parse_statement(Parser *p, Node **out);

/* Tokens that can never be part of an expression: whatever follows it
 * (end of statement, `then` / `do` of if / while, '=' of an assignment). */
static bool is_expr_end(TokenType t) {
  return t == TOK_EOL || t == TOK_SEMI || t == TOK_DEDENT || t == TOK_EOF ||
         t == TOK_KW_THEN || t == TOK_KW_DO || t == TOK_ASSIGN;
}

// TODO: change to parse_expression when operator precedence table is done
ErrorCode eval_expression(Parser *p, Node **out) {
  if (is_expr_end(p->cur.type))
    return parser_syntax_error(p, "expected expression");
  while (!is_expr_end(p->cur.type)) {
    ErrorCode err = parser_advance(p);
    if (err != ERR_OK)
      return err;
  }
  Node *expr = node_new(NODE_IDENT);
  if (expr == NULL)
    return ERR_INTERNAL;
  *out = expr;
  return ERR_OK;
}

// ---BLOCKS---

/* BLOCK ::= [EOL] INDENT STATEMENT { STATEMENT } DEDENT */
static ErrorCode parse_block(Parser *p, Node **out) {
  ErrorCode err = parser_expect(p, TOK_EOL);
  if (err == ERR_OK)
    err = parser_expect(p, TOK_INDENT);
  if (err != ERR_OK)
    return err;
  Node *block = node_block();
  if (block == NULL)
    return ERR_INTERNAL;

  int count = 0;
  while (err == ERR_OK) {
    if (p->cur.type == TOK_DEDENT) {
      if (count == 0) {
        err = parser_syntax_error(p, "empty block");
      }
      break;
    }
    if (p->cur.type == TOK_EOF) {
      err = parser_syntax_error(p, "unexpected end of file inside a block");
      break;
    }
    if (p->cur.type == TOK_KW_ELSE || p->cur.type == TOK_KW_DO ||
        p->cur.type == TOK_KW_THEN || p->cur.type == TOK_KW_DEF) {
      err = parser_syntax_error(p, "unexpected statement inside a block");
      break;
    }
    Node *st = NULL;
    err = parse_statement(p, &st);
    if (err == ERR_OK) {
      node_add_to_block(block, st);
      count++;
    }
  }

  if (err == ERR_OK)
    err = parser_advance(p); // skip DEDENT
  if (err != ERR_OK) {
    node_free(block);
    return err;
  }
  *out = block;
  return ERR_OK;
}

// ---STATEMENTS---

/* VAL_DECL / VAR_DECL ::= (token_VAL | token_VAR) ID() [ : VAR_TYPE ] =
 * EXPRESSION */
static ErrorCode parse_decl(Parser *p, Node **out) {
  bool isMutable = (p->cur.type == TOK_KW_VAR);
  Token id;
  token_init(&id);
  Node *init = NULL;
  TokenType typeTok = TOK_NONE;

  ErrorCode err = parser_advance(p); // skip val / var
  if (err == ERR_OK && p->cur.type != TOK_ID)
    err = parser_syntax_error(p, "expected variable name");
  if (err == ERR_OK)
    err = parser_take(p, &id);
  if (err == ERR_OK && p->cur.type == TOK_COLON) {
    err = parser_advance(p);
    if (err == ERR_OK)
      err = parse_type(p, false, &typeTok);
  }
  if (err == ERR_OK)
    err = parser_expect(p, TOK_ASSIGN);
  if (err == ERR_OK)
    err = eval_expression(p, &init);
  if (err == ERR_OK) {
    Node *decl = node_decl(&id, init, isMutable);
    if (decl) {
      if (typeTok != TOK_NONE) {
        decl->dataType = tok_to_type(typeTok); // declared type, else UNKNOWN
      }
      init = NULL; // now owned by decl
      *out = decl;
    } else {
      err = ERR_INTERNAL;
    }
  }

  token_free(&id);
  if (init)
    node_free(init);
  return err;
}

/* ASSIGN_REST ::= = EXPRESSION
 * The ID was already consumed by parse_id_statement, cur = '='. */
static ErrorCode parse_assign_rest(Parser *p, const Token *id, Node **out) {
  Node *ident = node_ident(id);
  Node *value = NULL;

  ErrorCode err = ident ? ERR_OK : ERR_INTERNAL;
  if (err == ERR_OK)
    err = parser_expect(p, TOK_ASSIGN);

  if (err == ERR_OK)
    err = eval_expression(p, &value);

  if (err == ERR_OK) {
    Node *assign = node_assign(ident, value);
    if (assign) {
      ident = NULL; // owned by assign
      value = NULL;
      *out = assign;
    } else {
      err = ERR_INTERNAL;
    }
  }

  if (ident)
    node_free(ident);
  if (value)
    node_free(value);
  return err;
}

/* RETURN ::= return [EXPRESSION] */
static ErrorCode parse_return(Parser *p, Node **out) {
  Node *value = NULL;

  ErrorCode err = parser_advance(p); // skip 'return'
  if (err == ERR_OK && p->cur.type != TOK_EOL && p->cur.type != TOK_DEDENT &&
      p->cur.type != TOK_EOF) {
    err = eval_expression(p, &value);
  }
  if (err == ERR_OK) {
    Node *ret = node_return(value);
    if (ret) {
      *out = ret;
      return ERR_OK;
    }
    err = ERR_INTERNAL;
  }

  if (value)
    node_free(value);
  return err;
}

/* IF ::= if EXPRESSION then BLOCK else BLOCK */
static ErrorCode parse_if(Parser *p, Node **out) {
  Node *cond = NULL;
  Node *thenB = NULL;
  Node *elseB = NULL;

  ErrorCode err = parser_advance(p); // skip 'if'
  if (err == ERR_OK)
    err = eval_expression(p, &cond);

  if (err == ERR_OK)
    err = parser_expect(p, TOK_KW_THEN);

  if (err == ERR_OK)
    err = parse_block(p, &thenB);

  if (err == ERR_OK)
    err = parser_expect(p, TOK_KW_ELSE);

  if (err == ERR_OK)
    err = parse_block(p, &elseB);

  if (err == ERR_OK) {
    Node *ifNode = node_if(cond, thenB, elseB);
    if (ifNode) {
      *out = ifNode;
      return ERR_OK;
    }
    err = ERR_INTERNAL;
  }

  if (cond)
    node_free(cond);
  if (thenB)
    node_free(thenB);
  if (elseB)
    node_free(elseB);
  return err;
}

/* WHILE ::= while EXPRESSION do BLOCK */
static ErrorCode parse_while(Parser *p, Node **out) {
  Node *cond = NULL;
  Node *body = NULL;

  ErrorCode err = parser_advance(p); // skip 'while'
  if (err == ERR_OK)
    err = eval_expression(p, &cond);

  if (err == ERR_OK)
    err = parser_expect(p, TOK_KW_DO);

  if (err == ERR_OK)
    err = parse_block(p, &body);

  if (err == ERR_OK) {
    Node *loop = node_while(cond, body);
    if (loop) {
      *out = loop;
      return ERR_OK;
    }
    err = ERR_INTERNAL;
  }

  if (cond)
    node_free(cond);
  if (body)
    node_free(body);

  return err;
}

/* Left-factored rule:
 *   STATEMENT ::= ID STMT_TAIL
 *   STMT_TAIL ::= = EXPRESSION      -> assignment   (First = {=})
 *               | EXPR_REST         -> expression   (First = anything else) */
static ErrorCode parse_id_statement(Parser *p, Node **out) {
  Token id;
  token_init(&id);

  ErrorCode err = parser_take(p, &id);
  if (err == ERR_OK) {
    if (p->cur.type == TOK_ASSIGN) {
      err = parse_assign_rest(p, &id, out);
    } else if (is_expr_end(p->cur.type)) {
      *out = node_ident(&id);
      if (*out == NULL)
        return ERR_INTERNAL;
    } else if (p->cur.type == TOK_LPAREN) {
      err = eval_expression(p, out);
    } else {
      err = parser_syntax_error(p, "unexpected token after ID");
    }
  }

  token_free(&id);
  return err;
}

static ErrorCode parse_statement(Parser *p, Node **out) {
  Node *n = NULL;
  ErrorCode err;

  switch (p->cur.type) {
  case TOK_KW_IF:
    return parse_if(p, out);
  case TOK_KW_WHILE:
    return parse_while(p, out);
  case TOK_KW_VAL:
  case TOK_KW_VAR:
    err = parse_decl(p, &n);
    break;
  case TOK_KW_RETURN:
    err = parse_return(p, &n);
    break;
  case TOK_ID: // assignment or expression
    err = parse_id_statement(p, &n);
    break;
  default:
    err = eval_expression(p, &n);
    break;
  }

  if (err == ERR_OK) {
    err = end_of_statement(p);
  }
  if (err != ERR_OK) {
    if (n) {
      node_free(n);
    }
    return err;
  }
  *out = n;
  return ERR_OK;
}

// ---FUNCTIONS---

// PARAM ::= ID() : VAR_TYPE
static ErrorCode parse_param(Parser *p, Node **out) {
  Token id;
  token_init(&id);
  TokenType typeTok = TOK_NONE;
  ErrorCode err = ERR_OK;

  if (p->cur.type == TOK_ID) // take ID()
    err = parser_take(p, &id);

  if (err == ERR_OK) // check token_:
    err = parser_expect(p, TOK_COLON);

  if (err == ERR_OK) // check if it's allowed type
    err = parse_type(p, false, &typeTok);

  if (err == ERR_OK) { // param correct, create node
    Node *param = node_param(&id, typeTok);
    if (param)
      *out = param;
    else
      err = ERR_INTERNAL;
  }

  // node created, free token and return
  token_free(&id);
  return err;
}

static ErrorCode parse_params(Parser *p, Node **out) {
  Node *list = NULL;
  ErrorCode err = ERR_OK;

  while (err == ERR_OK && p->cur.type != TOK_RPAREN) {
    Node *param = NULL;
    err = parse_param(p, &param);
    if (err == ERR_OK) {
      list = node_list_append(list, param); // add to param to params
    }
    if (p->cur.type == TOK_COMMA) {
      err = parser_advance(p);
      if (p->cur.type == TOK_RPAREN)
        err = parser_syntax_error(p, "trailing comma in params");
      continue;
    }
    if (p->cur.type != TOK_RPAREN) {
      err = parser_syntax_error(p, "expected ',' or ')'");
    }
  }

  if (err != ERR_OK) {
    node_free(list);
    return err;
  }
  *out = list;
  return ERR_OK;
}

// FUNCDEF ::= def ID() ( PARAM ) [ : RET_TYPE ] = ( EXPRESSION | BLOCK )
static ErrorCode parse_funcdef(Parser *p, bool isMain, Node **out) {
  Token id;
  token_init(&id);
  Node *params = NULL;
  Node *body = NULL;
  TokenType retType = TOK_NONE;

  ErrorCode err = parser_advance(p);          // 'def' was found at start, skip
  if (err == ERR_OK && p->cur.type != TOK_ID) // check if it's ID()
    err = parser_syntax_error(p, "expected function name");

  if (err == ERR_OK) // take ID()
    err = parser_take(p, &id);

  if (err == ERR_OK)
    err = parser_expect(p, TOK_LPAREN);
  if (err == ERR_OK) // found (, expecting params
    err = parse_params(p, &params);

  if (err == ERR_OK) // check ), redundant as it had to have found ) or error
                     // would occur
    err = parser_expect(p, TOK_RPAREN);

  if (err == ERR_OK && p->cur.type == TOK_COLON) {
    // check if there's : (meaning a type should be expected)
    err = parser_advance(p);
    if (err == ERR_OK)
      err = parse_type(p, true, &retType);
  }
  if (err == ERR_OK) // check =
    err = parser_expect(p, TOK_ASSIGN);

  if (err == ERR_OK) { // check if there's new line, or it's an expression
    if (p->cur.type == TOK_EOL) {
      err = parse_block(p, &body); // multi-line form
    } else {
      err = eval_expression(p, &body); // one-line form
      if (err == ERR_OK) {
        err = end_of_statement(p);
      }
    }
  }
  if (err == ERR_OK) {
    // create a function node with specified parameters
    Node *funcNode = node_funcdecl(&id, params, body, retType, isMain);
    if (funcNode) {
      params = NULL; // owned by funcNode
      body = NULL;
      *out = funcNode;
    } else {
      err = ERR_INTERNAL;
    }
  }

  // free used token
  token_free(&id);
  // if creating function node was not successful, free both nodes as they
  // weren't freed
  if (params)
    node_free(params);
  if (body)
    node_free(body);
  return err;
}

/* @main def ... */
static ErrorCode parse_main(Parser *p, Node **out) {
  if (p->cur.lexeme &&                    // lexeme is not null
      strcmp(p->cur.lexeme, "main") != 0) // it's lexeme isn't main
    return parser_syntax_error(p, "unknown @label (only @main is allowed)");

  ErrorCode err = parser_advance(p);           // skip @main
  if (err == ERR_OK && p->cur.type == TOK_EOL) // if a new line is after @main
    err = parser_advance(p);
  if (err == ERR_OK && p->cur.type != TOK_KW_DEF)
    err = parser_syntax_error(p, "expected 'def' after @main");

  if (err != ERR_OK)
    return err;

  return parse_funcdef(p, true, out);
}

// ---PROGRAMS---

/* START ::= PROLOG FUNCDEF EOF
 * PROLOG ::= import ID(ifj26) . * */
ErrorCode parse_program(Parser *p, Node **out) {
  ErrorCode err = parser_expect(p, TOK_KW_IMPORT);
  if (err == ERR_OK && (p->cur.type != TOK_ID || p->cur.lexeme == NULL ||
                        strcmp(p->cur.lexeme, "ifj26") != 0))
    err = parser_syntax_error(p, "expected 'ifj26' in prolog");
  if (err == ERR_OK)
    err = parser_advance(p);
  if (err == ERR_OK)
    err = parser_expect(p, TOK_DOT);
  if (err == ERR_OK)
    err = parser_expect(p, TOK_STAR);
  if (err == ERR_OK)
    err = parser_expect(p, TOK_EOL);
  if (err != ERR_OK)
    return err;

  Node *top = node_block();
  if (!top)
    return ERR_INTERNAL;

  while (err == ERR_OK && p->cur.type != TOK_EOF) {
    Node *item = NULL;
    switch (p->cur.type) {
    case TOK_EOL: // stray empty line between functions
      err = parser_advance(p);
      continue;
    case TOK_KW_DEF:
      err = parse_funcdef(p, false, &item);
      break;
    case TOK_AT_LABEL:
      err = parse_main(p, &item);
      break;
    default: // only function definitions may follow the prolog
      err = parser_syntax_error(p, "expected a function definition");
      break;
    }
    if (err == ERR_OK)
      node_add_to_block(top, item);
  }

  if (err != ERR_OK) {
    node_free(top);
    parser_destroy(p);
    return err;
  }
  *out = top;
  return ERR_OK;
}
