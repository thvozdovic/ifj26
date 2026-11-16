/*
 * Project: IFJ26 to IFJcode26 Compiler
 * File: codegen.c
 * Author: Šimon Vraňan (xvranas00)
 * Description: IFJcode26 code generator
 */

#include "codegen.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRASH_RETURN "$return$value"
#define GLOBAL_HELPER1 "$helperVar1"
#define GLOBAL_HELPER2 "$helperVar2"

/** Codegen structs to keep values inbetween codegen processes, holds the
 * final IFJcode26 output **/
typedef struct {
  DynStr *out;   // output
  ErrorCode err; // carries ErrorCode
  const Node *firstFunc;
  const Node *currentFunc;
  int labelCount;
  bool usesSubStr;
} CodeGen;

typedef void (*BuiltInFunc)(CodeGen *cg, const Node *call);

typedef struct {
  const char *name;
  BuiltInFunc gen;
} BuiltIn;

/**
 * @brief Appends one formatted line of IFJcode26.
 *
 * Works like printf, the text is built from @p format and the extra
 * arguments. Appends into @p cg with newline.
 * The line has no length limit, its size is measured first and exactly
 * that much memory is allocated for it.
 * On allocation failure cg->err is set to ERR_INTERNAL.
 *
 * @param cg     code generator
 * @param format printf format string of the line
 * @param ...    values for @p format.
 *
 * AI use: Generated/Edited by Claude Opus 5.5, prompt: "make cg_emit check
 * the max length of inputted line + args, then malloc a string to append
 * into with that length, keep my implementation idea"
 */
static void cg_emit(CodeGen *cg, const char *format, ...) {
  if (cg->err != ERR_OK)
    return;

  va_list args;
  va_list argsCopy;
  va_start(args, format);
  va_copy(argsCopy, args);

  int length = vsnprintf(NULL, 0, format, args);
  va_end(args);
  if (length < 0) {
    va_end(argsCopy);
    cg->err = ERR_INTERNAL;
    return;
  }

  char *string = malloc(length + 1);
  if (string == NULL) {
    va_end(argsCopy);
    cg->err = ERR_INTERNAL;
    return;
  }

  vsnprintf(string, length + 1, format, argsCopy);
  va_end(argsCopy);

  if (!dynstr_append(cg->out, string) || !dynstr_append(cg->out, "\n"))
    cg->err = ERR_INTERNAL;
  free(string);
}

static void emit_var(CodeGen *cg, const char *instruction, const Node *ident) {
  cg_emit(cg, "%s LF@%s", instruction, ident->as.ident.name);
}

static bool escape_string(DynStr *out, const char *text) {
  for (int i = 0; text[i] != '\0'; i++) {
    unsigned char current_char = (unsigned char)text[i];
    if (current_char <= 32 || current_char == 35 || current_char == 92) {
      char code[4];
      snprintf(code, sizeof(code), "%03d", current_char);
      if (!dynstr_append_char(out, '\\')) {
        return false;
      }
      if (!dynstr_append(out, code)) {
        return false;
      }
    } else {
      if (!dynstr_append_char(out, current_char)) {
        return false;
      }
    }
  }
  return true;
}

static void pop_params(CodeGen *cg, const Node *parameter) {
  if (parameter == NULL) {
    return;
  }
  pop_params(cg, parameter->next);
  emit_var(cg, "POPS", parameter->as.param.id);
}

static void gen_literal(CodeGen *cg, const Node *literal) {
  switch (literal->dataType) {
  case TYPE_INT:
    cg_emit(cg, "PUSHS int@%lld", literal->as.literal.value.i);
    break;
  case TYPE_DOUBLE:
    cg_emit(cg, "PUSHS float@%a", literal->as.literal.value.d);
    break;
  case TYPE_STRING: {
    DynStr str;
    if (!dynstr_init(&str)) {
      cg->err = ERR_INTERNAL;

      break;
    }
    if (!escape_string(&str, literal->as.literal.value.s)) {
      cg->err = ERR_INTERNAL;
      dynstr_free(&str);
      break;
    }
    cg_emit(cg, "PUSHS string@%s", str.data);
    dynstr_free(&str);
    break;
  }
  case TYPE_UNIT:
    cg_emit(cg, "PUSHS nil@nil");
    break;
  default:
    cg->err = ERR_INTERNAL;
    break;
  }
}

static void emit_operator(CodeGen *cg, const Node *binaryExpression) {
  DataType leftDataType = binaryExpression->as.binary.left->dataType;
  DataType rightDataType = binaryExpression->as.binary.right->dataType;
  switch (binaryExpression->as.binary.op) {
  case OP_PLUS:
    // exception for CONCAT
    // POPS into 2 global variables
    // concat string1 + string2 -> result ends up in GLOBAL_HELPER1
    // PUSHS value onto stack to match other operators;
    if (leftDataType == TYPE_STRING && rightDataType == TYPE_STRING) {
      cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER2);
      cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
      cg_emit(cg, "CONCAT GF@%s GF@%s GF@%s", GLOBAL_HELPER1, GLOBAL_HELPER1,
              GLOBAL_HELPER2);
      cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
    } else {
      cg_emit(cg, "ADDS");
    }
    break;
  case OP_MINUS:
    cg_emit(cg, "SUBS");
    break;
  case OP_MUL:
    cg_emit(cg, "MULS");
    break;
  case OP_DIV:
    if (leftDataType == TYPE_INT && rightDataType == TYPE_INT) {
      cg_emit(cg, "IDIVS");
    } else {
      cg_emit(cg, "DIVS");
    }
    break;
  // AI use: Empty relational cases added by Claude Fable 5.2, prompt: "finish
  // case statement with OP_LT, OP_GT, ... add only break; into statement"
  case OP_LT:
    cg_emit(cg, "LTS");
    break;
  case OP_GT:
    cg_emit(cg, "GTS");
    break;
  case OP_EQ:
    cg_emit(cg, "EQS");
    break;
  case OP_GE:
    cg_emit(cg, "LTS");
    cg_emit(cg, "NOTS");
    break;
  case OP_LE:
    cg_emit(cg, "GTS");
    cg_emit(cg, "NOTS");
    break;
  case OP_NE:
    cg_emit(cg, "EQS");
    cg_emit(cg, "NOTS");
    break;
  default:
    break;
  }
}

static void gen_call(CodeGen *cg, const Node *call);

static void gen_expression(CodeGen *cg, const Node *expression) {
  switch (expression->kind) {
  case NODE_LITERAL:
    gen_literal(cg, expression);
    break;
  case NODE_IDENT:
    emit_var(cg, "PUSHS", expression);
    break;
  case NODE_BINARY: {
    const Node *left = expression->as.binary.left;
    const Node *right = expression->as.binary.right;
    gen_expression(cg, left);
    if (left->dataType == TYPE_INT && right->dataType == TYPE_DOUBLE) {
      cg_emit(cg, "INT2FLOATS");
    }
    gen_expression(cg, right);
    if (left->dataType == TYPE_DOUBLE && right->dataType == TYPE_INT) {
      cg_emit(cg, "INT2FLOATS");
    }
    emit_operator(cg, expression);
    break;
  }
  case NODE_UNARY: {
    const OpType operator = expression->as.unary.op;
    if (operator == OP_PLUS) {
      gen_expression(cg, expression->as.unary.expression);
    }
    if (operator == OP_MINUS) {
      if (expression->as.unary.expression->dataType == TYPE_INT) {
        cg_emit(cg, "PUSHS int@-1");
      } else if (expression->as.unary.expression->dataType == TYPE_DOUBLE) {
        cg_emit(cg, "PUSHS float@-0x1p+0");
      } else {
        cg->err = ERR_INTERNAL;
        break;
      }
      gen_expression(cg, expression->as.unary.expression);
      cg_emit(cg, "MULS");
    }
    break;
  }
  case NODE_CALL:
    gen_call(cg, expression);
    break;
  default:
    cg->err = ERR_INTERNAL;
    break;
  }
}

static void gen_print(CodeGen *cg, const Node *call) {
  gen_expression(cg, call->as.funcCall.args);
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
  if (call->as.funcCall.args->dataType == TYPE_UNIT) {
    cg_emit(cg, "WRITE string@()");
  } else {
    cg_emit(cg, "WRITE GF@%s", GLOBAL_HELPER1);
  }
  cg_emit(cg, "PUSHS nil@nil");
}

static void gen_read_line(CodeGen *cg, const Node *call) {
  (void)call;
  cg_emit(cg, "READ GF@%s string", GLOBAL_HELPER1);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
}

static void gen_read_int(CodeGen *cg, const Node *call) {
  (void)call;
  cg->labelCount++;
  cg_emit(cg, "READ GF@%s int", GLOBAL_HELPER1);
  cg_emit(cg, "JUMPIFNEQ $readInt$%i$end GF@%s nil@nil", cg->labelCount,
          GLOBAL_HELPER1);
  cg_emit(cg, "MOVE GF@%s int@0", GLOBAL_HELPER1);
  cg_emit(cg, "LABEL $readInt$%i$end", cg->labelCount);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
}

static void gen_read_double(CodeGen *cg, const Node *call) {
  (void)call;
  cg->labelCount++;
  cg_emit(cg, "READ GF@%s float", GLOBAL_HELPER1);
  cg_emit(cg, "JUMPIFNEQ $readDouble$%i$end GF@%s nil@nil", cg->labelCount,
          GLOBAL_HELPER1);
  cg_emit(cg, "MOVE GF@%s float@0x0p+0", GLOBAL_HELPER1);
  cg_emit(cg, "LABEL $readDouble$%i$end", cg->labelCount);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
}

static void gen_to_str(CodeGen *cg, const Node *call) {
  const Node *argument = call->as.funcCall.args;
  gen_expression(cg, argument);
  switch (argument->dataType) {
  case TYPE_INT:
    cg_emit(cg, "INT2STRS");
    break;
  case TYPE_DOUBLE:
    cg_emit(cg, "FLOAT2STRS");
    break;
  case TYPE_UNIT:
    cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
    cg_emit(cg, "PUSHS string@()");
    break;
  case TYPE_STRING:
  default:
    break;
  }
}

static void gen_to_int(CodeGen *cg, const Node *call) {
  const Node *argument = call->as.funcCall.args;
  gen_expression(cg, argument);
  if (argument->dataType == TYPE_INT) {
    cg_emit(cg, "INT2FLOATS");
  }
  cg_emit(cg, "FLOAT2INTS");
}

static void gen_str_length(CodeGen *cg, const Node *call) {
  const Node *argument = call->as.funcCall.args;
  gen_expression(cg, argument);
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "STRLEN GF@%s GF@%s", GLOBAL_HELPER2, GLOBAL_HELPER1);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER2);
  cg_emit(cg, "MOVE GF@%s nil@nil", GLOBAL_HELPER1);
}

static void gen_sub_str(CodeGen *cg, const Node *call) {
  cg->usesSubStr = true;
  const Node *string = call->as.funcCall.args;
  const Node *start = string->next;
  const Node *end = start->next;
  gen_expression(cg, string);
  gen_expression(cg, start);
  gen_expression(cg, end);
  cg_emit(cg, "CALL $$subStr");
}

static void gen_ord(CodeGen *cg, const Node *call) {
  int n = cg->labelCount++;
  const Node *string = call->as.funcCall.args;
  const Node *index = string->next;
  gen_expression(cg, string);
  gen_expression(cg, index);
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER2); // index
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1); // string

  // if index < 0 end and return -1
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER2);
  cg_emit(cg, "PUSHS int@0");
  cg_emit(cg, "LTS");
  cg_emit(cg, "PUSHS bool@true");
  cg_emit(cg, "JUMPIFEQS $ord$%i$ret_err", n);

  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "STRLEN GF@%s GF@%s", GLOBAL_HELPER1, GLOBAL_HELPER1);

  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER2);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "LTS");  // index < length
  cg_emit(cg, "NOTS"); // index >= length

  cg_emit(cg, "PUSHS bool@true");
  cg_emit(cg, "JUMPIFEQS $ord$%i$ret_err_pop", n);

  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "STRI2INT GF@%s GF@%s GF@%s", GLOBAL_HELPER1, GLOBAL_HELPER1,
          GLOBAL_HELPER2);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "JUMP $ord$%i$end", n);

  cg_emit(cg, "LABEL $ord$%i$ret_err_pop", n);
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "LABEL $ord$%i$ret_err", n);
  cg_emit(cg, "PUSHS int@-1");
  cg_emit(cg, "LABEL $ord$%i$end", n);
}

static void gen_chr(CodeGen *cg, const Node *call) {
  const Node *argument = call->as.funcCall.args;
  gen_expression(cg, argument);
  cg_emit(cg, "POPS GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "INT2CHAR GF@%s GF@%s", GLOBAL_HELPER1, GLOBAL_HELPER1);
  cg_emit(cg, "PUSHS GF@%s", GLOBAL_HELPER1);
}

static const BuiltIn builtIns[] = {
    {"print", gen_print},
    {"readLine", gen_read_line},
    {"readInt", gen_read_int},
    {"readDouble", gen_read_double},
    {"toStr", gen_to_str},
    {"toInt", gen_to_int},
    {"strLength", gen_str_length},
    {"subStr", gen_sub_str},
    {"ord", gen_ord},
    {"chr", gen_chr},
};

static const Node *find_function(const CodeGen *cg, const char *name) {
  const Node *function = cg->firstFunc;
  while (function != NULL) {
    if (strcmp(function->as.funcDecl.id->as.ident.name, name) == 0) {
      return function;
    }
    function = function->next;
  }
  return NULL;
}

static void gen_call(CodeGen *cg, const Node *call) {
  const char *funcName = call->as.funcCall.id->as.ident.name;
  int builtInCount = sizeof(builtIns) / sizeof(builtIns[0]);
  for (int i = 0; i < builtInCount; i++) {
    if (strcmp(funcName, builtIns[i].name) == 0) {
      builtIns[i].gen(cg, call);
      return;
    }
  }
  const Node *function = find_function(cg, funcName);
  if (function == NULL) {
    cg->err = ERR_INTERNAL;
    return;
  }
  const Node *arg = call->as.funcCall.args;
  const Node *param = function->as.funcDecl.params;
  while (arg != NULL && param != NULL) {
    gen_expression(cg, arg);
    if (arg->dataType == TYPE_INT && param->dataType == TYPE_DOUBLE) {
      cg_emit(cg, "INT2FLOATS");
    }
    arg = arg->next;
    param = param->next;
  }
  if (function->as.funcDecl.isMain) {
    cg_emit(cg, "CALL main");
  } else {
    cg_emit(cg, "CALL $%s", funcName);
  }
}

static void gen_declaration(CodeGen *cg, const Node *declaration) {
  emit_var(cg, "DEFVAR", declaration->as.decl.id);
  gen_expression(cg, declaration->as.decl.init);
  if (declaration->dataType == TYPE_DOUBLE &&
      declaration->as.decl.init->dataType == TYPE_INT) {
    cg_emit(cg, "INT2FLOATS");
  }
  emit_var(cg, "POPS", declaration->as.decl.id);
}

static void gen_assignment(CodeGen *cg, const Node *assignment) {
  gen_expression(cg, assignment->as.assign.value);
  if (assignment->as.assign.id->dataType == TYPE_DOUBLE &&
      assignment->as.assign.value->dataType == TYPE_INT) {
    cg_emit(cg, "INT2FLOATS");
  }
  emit_var(cg, "POPS", assignment->as.assign.id);
}

static void gen_return(CodeGen *cg, const Node *statement) {
  const Node *value = statement->as.returnStatement.value;
  if (value == NULL) {
    cg_emit(cg, "PUSHS nil@nil");
  } else {
    gen_expression(cg, statement->as.returnStatement.value);
    if (cg->currentFunc->dataType == TYPE_DOUBLE &&
        value->dataType == TYPE_INT) {
      cg_emit(cg, "INT2FLOATS");
    }
  }
  cg_emit(cg, "JUMP $%s$end", cg->currentFunc->as.funcDecl.id->as.ident.name);
}

/**
 * @brief Tells whether a statement leaves one value on the data stack.
 *
 * @param node statement to inspect
 * @returns true for calls and expressions (literal, identifier, binary,
 *          unary), false otherwise.
 *
 * AI use: Generated by Claude Fable 5.2, prompt: "create a helper function
 * that returns a bool and takes Node * as an argument, it contains a switch
 * statement which returns true for nodes: CALL, LITERAL, IDENT, BINARY,
 * UNARY, false otherwise"
 */
static bool leaves_value(const Node *node) {
  switch (node->kind) {
  case NODE_CALL:
  case NODE_LITERAL:
  case NODE_IDENT:
  case NODE_BINARY:
  case NODE_UNARY:
    return true;
  default:
    return false;
  }
}

static void gen_statement(CodeGen *cg, const Node *statement);

static void gen_block(CodeGen *cg, const Node *block, bool keepReturn) {
  if (block == NULL) {
    return;
  }
  const Node *lastStatement = block->as.blockStatement.last;
  const Node *currentStatement = block->as.blockStatement.first;
  while (currentStatement != NULL) {
    bool isLast = currentStatement == lastStatement;
    gen_statement(cg, currentStatement);
    //     if it leaves a return value AND isnt last or doesnt keep return
    if (leaves_value(currentStatement) && (!isLast || !keepReturn)) {
      cg_emit(cg, "POPS LF@%s", TRASH_RETURN); // throw away
    }
    currentStatement = currentStatement->next;
  }
  //     keepReturn AND (last is NULL OR doesnt leave value on stack)
  if (keepReturn &&
      ((lastStatement == NULL) || (!leaves_value(lastStatement)))) {
    cg_emit(cg, "PUSHS nil@nil");
  }
}

static void gen_if(CodeGen *cg, const Node *statement) {
  // TODO
}

static void gen_while(CodeGen *cg, const Node *statement) {
  // TODO
}

static void gen_statement(CodeGen *cg, const Node *statement) {
  switch (statement->kind) {
  case NODE_IF:
    gen_if(cg, statement);
    break;
  case NODE_WHILE:
    gen_while(cg, statement);
    break;
  case NODE_DECL:
    gen_declaration(cg, statement);
    break;
  case NODE_ASSIGN:
    gen_assignment(cg, statement);
    break;
  case NODE_CALL:
    gen_call(cg, statement);
    break;
  case NODE_RETURN:
    gen_return(cg, statement);
    break;
  case NODE_BLOCK:
    gen_block(cg, statement, false);
    break;
  case NODE_BINARY:
  case NODE_UNARY:
  case NODE_LITERAL:
  case NODE_IDENT:
    gen_expression(cg, statement);
    break;
  default:
    cg->err = ERR_INTERNAL;
    break;
  }
}

static void gen_function(CodeGen *cg, const Node *function) {
  char *name = function->as.funcDecl.id->as.ident.name;
  const Node *param = function->as.funcDecl.params;
  cg->currentFunc = function;
  if (function->as.funcDecl.isMain == true) {
    cg_emit(cg, "LABEL main");
  } else {
    cg_emit(cg, "LABEL $%s", name);
  }
  cg_emit(cg, "CREATEFRAME");
  cg_emit(cg, "PUSHFRAME");
  cg_emit(cg, "DEFVAR LF@%s", TRASH_RETURN);
  while (param != NULL) {
    emit_var(cg, "DEFVAR", param->as.param.id);
    param = param->next;
  }
  pop_params(cg, function->as.funcDecl.params);

  gen_block(cg, function->as.funcDecl.body, true);

  cg_emit(cg, "LABEL $%s$end", name);
  if (function->as.funcDecl.isMain == true) {
    cg_emit(cg, "EXIT int@0");
  } else {
    if (function->dataType == TYPE_UNIT) {
      cg_emit(cg, "POPS LF@%s", TRASH_RETURN);
      cg_emit(cg, "PUSHS nil@nil");
    }
    cg_emit(cg, "POPFRAME");
    cg_emit(cg, "RETURN");
  }
}

static void emit_sub_str(CodeGen *cg) {
  cg_emit(cg, "LABEL $$subStr");
  cg_emit(cg, "CREATEFRAME");
  cg_emit(cg, "PUSHFRAME");
  cg_emit(cg, "DEFVAR LF@string");
  cg_emit(cg, "DEFVAR LF@start");
  cg_emit(cg, "DEFVAR LF@end");

  cg_emit(cg, "DEFVAR LF@loopCount");
  cg_emit(cg, "DEFVAR LF@length");
  cg_emit(cg, "DEFVAR LF@result");
  cg_emit(cg, "DEFVAR LF@tmp");

  cg_emit(cg, "POPS LF@end");
  cg_emit(cg, "POPS LF@start");
  cg_emit(cg, "POPS LF@string");

  cg_emit(cg, "STRLEN LF@length LF@string");

  cg_emit(cg, "LT LF@tmp LF@start int@0");
  cg_emit(cg, "JUMPIFEQ $$subStr$err LF@tmp bool@true"); // start < 0 -> err

  cg_emit(cg, "LT LF@tmp LF@end LF@start");
  cg_emit(cg, "JUMPIFEQ $$subStr$err LF@tmp bool@true"); // end < start -> err

  cg_emit(cg, "LT LF@tmp LF@end int@0");
  cg_emit(cg, "JUMPIFEQ $$subStr$err LF@tmp bool@true"); // end < 0 -> err

  cg_emit(cg, "LT LF@tmp LF@length LF@end");
  cg_emit(cg, "JUMPIFEQ $$subStr$err LF@tmp bool@true"); // length < end -> err

  cg_emit(cg, "LT LF@tmp LF@start LF@length");
  cg_emit(cg,
          "JUMPIFEQ $$subStr$err LF@tmp bool@false"); // start >= length -> err

  cg_emit(cg, "MOVE LF@result string@");
  cg_emit(cg, "SUB LF@loopCount LF@end LF@start");

  cg_emit(cg, "LABEL $$subStr$loop");
  cg_emit(cg, "JUMPIFEQ $$subStr$done LF@loopCount int@0");
  cg_emit(cg, "GETCHAR LF@tmp LF@string LF@start");
  cg_emit(cg, "ADD LF@start LF@start int@1");
  cg_emit(cg, "CONCAT LF@result LF@result LF@tmp");
  cg_emit(cg, "SUB LF@loopCount LF@loopCount int@1");
  cg_emit(cg, "JUMP $$subStr$loop");

  cg_emit(cg, "LABEL $$subStr$done");

  cg_emit(cg, "PUSHS LF@result");
  cg_emit(cg, "POPFRAME");
  cg_emit(cg, "RETURN");

  cg_emit(cg, "LABEL $$subStr$err");
  cg_emit(cg, "EXIT int@40");
}

ErrorCode codegen_program(const Node *program, DynStr *out) {
  CodeGen gen_output = {.out = out, .err = ERR_OK};
  CodeGen *cg = &gen_output;
  cg_emit(cg, ".IFJcode26");
  cg_emit(cg, "DEFVAR GF@%s", GLOBAL_HELPER1);
  cg_emit(cg, "DEFVAR GF@%s", GLOBAL_HELPER2);
  cg_emit(cg, "JUMP main");

  bool hasMain = false;
  const Node *currentFunction = NULL;
  if (program != NULL) {
    if (program->kind == NODE_BLOCK) {
      currentFunction = program->as.blockStatement.first;
      cg->firstFunc = program->as.blockStatement.first;
    } else if (program->kind == NODE_FUNCDECL) {
      currentFunction = program;
      cg->firstFunc = program;
    } else {
      cg->err = ERR_INTERNAL;
    }
    while (currentFunction != NULL) {
      if (currentFunction->as.funcDecl.isMain == true) {
        hasMain = true;
      }
      gen_function(cg, currentFunction);
      if (cg->err != ERR_OK) {
        break;
      }
      currentFunction = currentFunction->next;
    }
  } else {
    cg->err = ERR_INTERNAL;
  }
  if (cg->usesSubStr) {
    emit_sub_str(cg);
  }
  if (hasMain == false) {
    cg->err = ERR_INTERNAL;
  }
  return cg->err;
}
