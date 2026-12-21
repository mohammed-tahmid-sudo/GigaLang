#pragma once

#include "lexer.h"
#include <iterator>
#include <llvm-21/llvm/IR/DerivedTypes.h>
#include <llvm-21/llvm/IR/IRBuilder.h>
#include <llvm-21/llvm/IR/LLVMContext.h>
#include <llvm-21/llvm/IR/Type.h>
#include <llvm-21/llvm/IR/Value.h>
#include <llvm-21/llvm/Support/Endian.h>
#include <memory>
#include <string>
#include <strings.h>
#include <types.h>
#include <utility>
#include <utils.h>
#include <vector>

struct ast {
  codeloc loc{};

  ast(codeloc location = {}) : loc(std::move(location)) {}

  virtual ~ast() = default;
  virtual codeloc getloc() { return loc; }
  virtual CodegenResults codegen(CodegenContext &cc) = 0;
};

struct CharNode : ast {
  char val;

  CharNode(char value, codeloc location = {})
      : ast(std::move(location)), val(value) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct StringNode : ast {
  std::string val;

  StringNode(const std::string &value, codeloc location = {})
      : ast(std::move(location)), val(value) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct IntegerNode : ast {
  std::string val;
  std::uint8_t size = 0;
  bool is_singed = true;

  IntegerNode(const std::string v, std::uint8_t siz, bool is_s,
              codeloc location = {})
      : ast(std::move(location)), val(v), size(siz), is_singed(is_s) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct FloatNode : ast {
  std::string val;
  std::uint8_t size;

  FloatNode(std::string v, std::uint8_t siz, codeloc location = {})
      : ast(std::move(location)), val(v), size(siz) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct BooleanNode : ast {
  bool val;

  BooleanNode(bool v, codeloc location = {})
      : ast(std::move(location)), val(v) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct VariableDeclareNode : ast {
  std::string name;
  std::unique_ptr<ast> val;
  std::unique_ptr<SystemType> type;

  VariableDeclareNode(const std::string &n, std::unique_ptr<ast> v,
                      std::unique_ptr<SystemType> t, codeloc location = {})
      : ast(std::move(location)), name(n), val(std::move(v)),
        type(std::move(t)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct AssignmentNode : ast {
  std::unique_ptr<ast> lhs;
  std::unique_ptr<ast> rhs;

  AssignmentNode(std::unique_ptr<ast> n, std::unique_ptr<ast> v,
                 codeloc location = {})
      : ast(std::move(location)), lhs(std::move(n)), rhs(std::move(v)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct ReturnNode : ast {
  std::unique_ptr<ast> expr;

  ReturnNode(std::unique_ptr<ast> exp, codeloc location = {})
      : ast(std::move(location)), expr(std::move(exp)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct CompoundNode : ast {
  std::vector<std::unique_ptr<ast>> blocks;

  CompoundNode(std::vector<std::unique_ptr<ast>> b, codeloc location = {})
      : ast(std::move(location)), blocks(std::move(b)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct FunctionNode : ast {
  std::string name;
  std::vector<std::tuple<std::string, std::unique_ptr<SystemType>>> args;
  std::unique_ptr<ast> content;
  std::unique_ptr<SystemType> ReturnType;
  bool isVaridic;

  FunctionNode(
      const std::string &s,
      std::vector<std::tuple<std::string, std::unique_ptr<SystemType>>> ars,
      std::unique_ptr<ast> cntnt, std::unique_ptr<SystemType> RetType,
      bool varidic, codeloc location = {})
      : ast(std::move(location)), name(s), args(std::move(ars)),
        content(std::move(cntnt)), ReturnType(std::move(RetType)),
        isVaridic(varidic) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct VariableReferenceNode : ast {
  std::string Name;

  VariableReferenceNode(const std::string &s, codeloc location = {})
      : ast(std::move(location)), Name(s) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct WhileNode : ast {
  std::unique_ptr<ast> condition;
  std::unique_ptr<ast> body;

  WhileNode(std::unique_ptr<ast> condtn, std::unique_ptr<ast> bdy,
            codeloc location = {})
      : ast(std::move(location)), condition(std::move(condtn)),
        body(std::move(bdy)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct IfNode : ast {
  std::unique_ptr<ast> condition;
  std::unique_ptr<ast> thenBlock;
  std::unique_ptr<ast> elseBlock;

  IfNode(std::unique_ptr<ast> cond, std::unique_ptr<ast> thenB,
         std::unique_ptr<ast> elseB, codeloc location = {})
      : ast(std::move(location)), condition(std::move(cond)),
        thenBlock(std::move(thenB)), elseBlock(std::move(elseB)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct BinaryOperationNode : ast {
  TokenType Type;
  std::unique_ptr<ast> Left;
  std::unique_ptr<ast> Right;

  BinaryOperationNode(TokenType tp, std::unique_ptr<ast> LHS,
                      std::unique_ptr<ast> RHS, codeloc location = {})
      : ast(std::move(location)), Type(tp), Left(std::move(LHS)),
        Right(std::move(RHS)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct BreakNode : ast {
  CodegenResults codegen(CodegenContext &cc) override;
};

struct ContinueNode : ast {
  CodegenResults codegen(CodegenContext &cc) override;
};

struct CallNode : ast {
  std::string name;
  std::vector<std::unique_ptr<ast>> args;

  CallNode(const std::string &s, std::vector<std::unique_ptr<ast>> arg,
           codeloc location = {})
      : ast(std::move(location)), name(s), args(std::move(arg)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct ForNode : ast {
  std::unique_ptr<ast> init;
  std::unique_ptr<ast> condition;
  std::unique_ptr<ast> increment;
  std::unique_ptr<ast> body;

  ForNode(std::unique_ptr<ast> init, std::unique_ptr<ast> cond,
          std::unique_ptr<ast> inc, std::unique_ptr<ast> body,
          codeloc location = {})
      : ast(std::move(location)), init(std::move(init)),
        condition(std::move(cond)), increment(std::move(inc)),
        body(std::move(body)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct ArrayLiteralNode : ast {
  std::vector<std::unique_ptr<ast>> Elements;

  ArrayLiteralNode(std::vector<std::unique_ptr<ast>> elements,
                   codeloc location = {})
      : ast(std::move(location)), Elements(std::move(elements)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct ArrayAccessNode : ast {
  std::string arrayName;
  std::unique_ptr<ast> indexExpr;

  ArrayAccessNode(const std::string &name, std::unique_ptr<ast> index,
                  codeloc location = {})
      : ast(std::move(location)), arrayName(name), indexExpr(std::move(index)) {
  }

  CodegenResults codegen(CodegenContext &cc) override;
};

struct SyscallNode : ast {
  int name;
  std::vector<std::unique_ptr<ast>> args;

  SyscallNode(int syscall_name, std::vector<std::unique_ptr<ast>> syscall_args,
              codeloc location = {})
      : ast(std::move(location)), name(syscall_name),
        args(std::move(syscall_args)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct PointerReferenceNode : ast {
  std::unique_ptr<ast> name;

  PointerReferenceNode(std::unique_ptr<ast> s, codeloc location = {})
      : ast(std::move(location)), name(std::move(s)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct DeReferenceNode : ast {
  std::unique_ptr<ast> val;

  DeReferenceNode(std::unique_ptr<ast> v, codeloc location = {})
      : ast(std::move(location)), val(std::move(v)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct CastNode : ast {
  std::unique_ptr<ast> Value;
  std::unique_ptr<SystemType> targetType;

  CastNode(std::unique_ptr<ast> V, std::unique_ptr<SystemType> type,
           codeloc location = {})
      : ast(std::move(location)), Value(std::move(V)),
        targetType(std::move(type)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct StructCreateNode : ast {
  std::string name;
  std::unordered_map<std::string, std::unique_ptr<SystemType>> types;

  StructCreateNode(
      const std::string &s,
      std::unordered_map<std::string, std::unique_ptr<SystemType>> tps,
      codeloc location = {})
      : ast(std::move(location)), name(s), types(std::move(tps)) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct FieldAccessNode : ast {
  std::unique_ptr<ast> base;
  std::string name;

  FieldAccessNode(std::unique_ptr<ast> Base, const std::string &s,
                  codeloc location = {})
      : ast(std::move(location)), base(std::move(Base)), name(s) {}

  CodegenResults codegen(CodegenContext &cc) override;
};

struct PointerFieldAccessNode : ast {
  std::unique_ptr<ast> base;
  std::string name;

  PointerFieldAccessNode(std::unique_ptr<ast> Base, const std::string &s,
                         codeloc location = {})
      : ast(std::move(location)), base(std::move(Base)), name(s) {}

  CodegenResults codegen(CodegenContext &cc) override;
};
