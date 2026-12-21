#include "ast.h"
#include "lexer.h"
#include "utils.h"
#include <Diagnosis.h>
#include <cctype>
#include <colors.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <llvm-21/llvm/Support/AtomicOrdering.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/IRPrintingPasses.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instruction.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PassManager.h>
#include <llvm/IR/Type.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Host.h>
#include <memory>
#include <parser.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

std::uint16_t GetIntegerSize(std::string_view str) {
  llvm::APInt value(1024, str, 10);

  if (value.isSignedIntN(32))
    return 32;

  if (value.isSignedIntN(64))
    return 64;

  if (value.isSignedIntN(128))
    return 128;

  if (value.isSignedIntN(256))
    return 256;

  if (value.isSignedIntN(512))
    return 512;

  if (value.isSignedIntN(1024))
    return 1024;

  return 0;
}

Token Parser::Peek() {
  if (x < input.size()) {
    return input[x];
  }
  return {TokenType::EOF_TOKEN, ""};
}

Token Parser::PeekNext() {
  if (x + 1 < input.size()) {
    return input[x + 1];
  }
  return {TokenType::EOF_TOKEN, ""};
}

Token Parser::Consume() {
  if (x < input.size()) {
    return input[x++];
  }
  throw Diagnostics::FatalError("You are not responsible for this error, The "
                                "developers who built this compiler are");
}

Token Parser::Expect(TokenType tk, const std::string &msg) {
  if (Peek().type == tk) {
    return Consume();
  }

  if (msg.empty()) {
    diag.error(loc(), "expected '" + std::string(tokenName(tk)) + "', got '" +
                          tokenName(Peek().type) + "'");
  } else {
    diag.error(loc(), msg);
  }
  // throw Diagnostics::FatalError("parse failure");
  std::exit(EXIT_FAILURE);
}

SourceLoc Parser::loc() {
  Token t = Peek();
  return {t.file, t.line, t.col};
}

SystemType Parser::ParseType() {
  SystemType output;
  if (Peek().type == STAR) {
    output.is_ptr = true;
    output.ptrdepth++;
    Consume();
  }
  while (Peek().type == STAR) {
    output.ptrdepth++;
    Consume();
  }

  if (!(Peek().type == IDENTIFIER || Peek().type == TYPES)) {
    diag.error(loc(), "Expected types or structs instead of " + Peek().value);
  }

  if (Peek().type == IDENTIFIER) {
    output.struct_name = Peek().value;
  }

  TurnTokenToType(output, Peek());
  Consume();

  if (Peek().type == LBRACKET) {
    Consume();
    output.is_arr = true;
    auto save = ParseExpression()->codegen(cc);
    Expect(RBRACKET, "Expected a ] after [ while declaring size");
    if (save.ActualValue->getType()->isIntegerTy()) {
      if (auto *integer = llvm::dyn_cast<llvm::ConstantInt>(save.ActualValue)) {
        output.size_arr = integer->getZExtValue();
      }
    }
  }

  return output;
}

std::unique_ptr<ast> Parser::ParseFactor() {
  if (Peek().type == TokenType::INT_LITERAL) {

    SourceLoc start = loc();
    std::string val = Peek().value;

    std::uint8_t size = GetIntegerSize(val);

    Consume();
    SourceLoc end = loc();
    return std::make_unique<IntegerNode>(val, size, true, codeloc{start, end});
  } else if (Peek().type == TokenType::FLOAT_LITERAL) {
    SourceLoc start = loc();
    std::string val = Peek().value;
    Consume();
    SourceLoc end = loc();
    return std::make_unique<FloatNode>(val, 64, codeloc{start, end});
  } else if (Peek().type == TokenType::BOOLEAN_LITERAL) {
    SourceLoc start = loc();
    Token tok = Peek();

    for (auto &val : tok.value) {
      val = std::toupper(static_cast<unsigned char>(val));
    }

    if (tok.value == "TRUE") {
      Consume();
      SourceLoc end = loc();
      return std::make_unique<BooleanNode>(true, codeloc{start, end});
    }

    Consume();
    SourceLoc end = loc();
    return std::make_unique<BooleanNode>(false, codeloc{start, end});
  } else if (Peek().type == STRING_LITERAL) {
    SourceLoc start = loc();
    std::string value = Peek().value;
    Consume();
    SourceLoc end = loc();
    return std::make_unique<StringNode>(value, codeloc{start, end});
  }

  else if (Peek().type == TokenType::LPAREN) {
    SourceLoc start = loc();
    Consume();
    if (auto val = ParseExpression()) {
      Expect(TokenType::RPAREN);
      return val;
    } else {
      SystemType ActualType = ParseType();
      // Consume();
      Expect(RPAREN);
      auto v = ParseExpression();

      return std::make_unique<CastNode>(
          std::move(v), std::make_unique<SystemType>(ActualType),
          codeloc{start, loc()});
    }
    diag.error(loc(), "Invalid Syntax after (");

  } else if (Peek().type == TokenType::LBRACKET) {
    SourceLoc start = loc();
    Consume();
    std::vector<std::unique_ptr<ast>> elements;

    while (Peek().type != TokenType::RBRACKET) {
      elements.push_back(ParseExpression());
      if (Peek().type == TokenType::COMMA) {
        Consume();
      } else {
        break;
      }
    }

    Expect(TokenType::RBRACKET);
    SourceLoc end = loc();
    return std::make_unique<ArrayLiteralNode>(std::move(elements),
                                              codeloc{start, end});
  } else if (Peek().type == TokenType::IDENTIFIER) {

    SourceLoc start = loc();
    Token name = Peek();
    Consume();
    if (Peek().type == LPAREN) {

      Consume();
      std::vector<std::unique_ptr<ast>> args;

      while (Peek().type != RPAREN) {
        if (Peek().type == EOF_TOKEN) {
          throw std::runtime_error(
              "Unexpected end of input while parsing function arguments for " +
              name.value);
        }
        auto arg = ParseExpression();
        args.push_back(std::move(arg));
        if (Peek().type == COMMA) {
          Consume();
        } else {
          break;
        }
      }

      Expect(RPAREN);

      return std::make_unique<CallNode>(name.value, std::move(args),
                                        codeloc{start, loc()});
    } else if (Peek().type == LBRACKET) {
      Consume();
      auto val = ParseExpression();
      Expect(RBRACKET,
             "Expected ] after [ while accesing an array accessing arrays");

      return std::make_unique<ArrayAccessNode>(name.value, std::move(val),
                                               codeloc{start, loc()});
    } else {
      return std::make_unique<VariableReferenceNode>(name.value,
                                                     codeloc{start, loc()});
    }
  } else if (Peek().type == CHAR_LITERAL) {
    SourceLoc start = loc();
    Token val = Consume();
    if (val.value.size() < 1) {
      diag.error(loc(), "Expected a single char value as the char but got " +
                            std::to_string(val.value.size()) + "many values");
    }
    return std::make_unique<CharNode>(val.value[0], codeloc{start, loc()});
  } else if (Peek().type == SYSCALL) {
    SourceLoc start = loc();
    Consume();
    Expect(LPAREN);
    // Token name = Expect(STRING_LITERAL);
    Token name = Expect(INT_LITERAL);
    Expect(COMMA);
    std::vector<std::unique_ptr<ast>> args;
    while (Peek().type != RPAREN) {
      args.push_back(ParseExpression());

      if (Peek().type == COMMA) {
        Consume();
        continue;
      } else {
        break;
      }
    }

    Expect(RPAREN);

    return std::make_unique<SyscallNode>(std::stoi(name.value), std::move(args),
                                         codeloc{start, loc()});
  } else if (Peek().type == ANDPERCENT) {
    SourceLoc start = loc();
    Consume();
    auto value = ParseExpression();
    return std::make_unique<PointerReferenceNode>(std::move(value),
                                                  codeloc{start, loc()});
  } else if (Peek().type == STAR) {
    SourceLoc start = loc();
    Consume();
    // std::cout << "STARPARS PEEK:" << Peek().value << "\n";

    auto value = ParseExpression();
    return std::make_unique<DeReferenceNode>(std::move(value),
                                             codeloc{start, loc()});
    return nullptr;
  } else {
    if (Peek().type == SEMICOLON) {
      return nullptr;
    } else {
      diag.error(loc(), "unexpected token '" +
                            std::string(tokenName(Peek().type)) +
                            "' in expression");
      return nullptr;
    }
  }
}

std::unique_ptr<ast> Parser::ParseField() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseFactor();
  while (Peek().type == DOT || Peek().type == DASHGREATER) {
    TokenType type = Peek().type;
    Consume();

    Token right = Expect(IDENTIFIER);

    if (type == DOT) {
      left = std::make_unique<FieldAccessNode>(std::move(left), right.value,
                                               codeloc{start, loc()});
    } else {
      left = std::make_unique<PointerFieldAccessNode>(
          std::move(left), right.value, codeloc{start, loc()});
    }
  }
  return left;
}

std::unique_ptr<ast> Parser::ParseTerm() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseField();
  while (Peek().type == TokenType::STAR || Peek().type == TokenType::SLASH) {
    TokenType type = Peek().type;
    Consume();

    // std::unique_ptr<ast> right = ParseFactor();
    std::unique_ptr<ast> right = ParseField();

    if (!right)
      diag.error(loc(),
                 "Expected a number or an expressin after *(mul) or /(div)");

    left = std::make_unique<BinaryOperationNode>(
        type, std::move(left), std::move(right), codeloc{start, loc()});
  }

  return left;
}

std::unique_ptr<ast> Parser::ParseAddSub() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseTerm();
  while (Peek().type == TokenType::PLUS || Peek().type == TokenType::MINUS) {
    TokenType type = Peek().type;
    Consume();
    std::unique_ptr<ast> right = ParseTerm();
    if (!right)
      diag.error(loc(),
                 "Expected a number or an expressin after +(plus) or -(minus)");
    left = std::make_unique<BinaryOperationNode>(
        type, std::move(left), std::move(right), codeloc{start, loc()});
  }
  return left;
}

std::unique_ptr<ast> Parser::ParseComparison() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseAddSub();
  while (Peek().type == TokenType::GT || Peek().type == TokenType::GTE ||
         Peek().type == TokenType::LT || Peek().type == TokenType::LTE ||
         Peek().type == TokenType::EQEQ || Peek().type == NOTEQ) {
    TokenType type = Peek().type;
    Consume();
    std::unique_ptr<ast> right = ParseAddSub();
    if (!right)
      diag.error(loc(), "Expected expression after comparison");

    left = std::make_unique<BinaryOperationNode>(
        type, std::move(left), std::move(right), codeloc{start, loc()});
  }
  return left;
}

std::unique_ptr<ast> Parser::ParseAssignment() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseComparison();
  if (Peek().type == EQ) {
    Consume();
    auto right = ParseExpression();
    if (!right)
      diag.error(loc(), "Expected expression after =");
    left = std::make_unique<AssignmentNode>(std::move(left), std::move(right),
                                            codeloc{start, loc()});
  }
  return left;
}

std::unique_ptr<ast> Parser::ParseExpression() {
  SourceLoc start = loc();
  std::unique_ptr<ast> left = ParseAssignment();
  while (Peek().type == TokenType::AND) {
    TokenType type = Peek().type;
    Consume();
    std::unique_ptr<ast> right = ParseComparison();
    if (!right)
      diag.error(loc(), "Expected expression after &&");
    left = std::make_unique<BinaryOperationNode>(
        type, std::move(left), std::move(right), codeloc{start, loc()});
  }
  return left;
}

std::unique_ptr<VariableDeclareNode> Parser::ParseVariable() {
  SourceLoc start = loc();
  Expect(TokenType::LET);
  Token name = Expect(TokenType::IDENTIFIER);

  Expect(TokenType::COLON);
  SystemType type;

  type = ParseType();
  std::unique_ptr<ast> val = nullptr;
  if (Peek().type == TokenType::EQ) {
    Consume();
    val = ParseExpression();
  }

  Expect(TokenType::SEMICOLON);

  return std::make_unique<VariableDeclareNode>(
      name.value, std::move(val), std::make_unique<SystemType>(type),
      codeloc{start, loc()});
}

std::unique_ptr<FunctionNode> Parser::ParseFunction() {
  SourceLoc start = loc();
  Expect(TokenType::FUNC);
  bool varidicType = false;
  Token name = Expect(TokenType::IDENTIFIER);
  Expect(LPAREN);

  std::vector<std::tuple<std::string, std::unique_ptr<SystemType>>> args;

  while (Peek().type != RPAREN) {
    Token paramName = Expect(IDENTIFIER);
    Expect(COLON);
    SystemType type;
    if (Peek().type == TYPES || Peek().type == IDENTIFIER) {
      type = ParseType();
    }

    // llvm::Type *llvmType = GetTypeVoid(type, cc);

    // unsigned arraySize = 0;
    // if (Peek().type == LBRACKET) {
    //   Consume();
    //   Token sizeTok = Expect(INT_LITERAL);
    //   arraySize = std::stoi(sizeTok.value);
    //   Expect(RBRACKET);

    //   llvmType = llvm::ArrayType::get(llvmType, arraySize);
    // }

    args.push_back({paramName.value, std::make_unique<SystemType>(type)});

    if (Peek().type == COMMA) {
      Consume();
      if (Peek().type == VARIDIC) {
        Consume();
        varidicType = true;
        break;
      }
    } else {
      break;
    }
  }
  Expect(RPAREN);
  SystemType rettype;
  if (Peek().type != DASHGREATER) {
    rettype.kind = VOID;
  } else {
    Expect(DASHGREATER);
    if (Peek().type == TYPES || Peek().type == IDENTIFIER) {
      rettype = ParseType();
    }
  }

  std::unique_ptr<ast> block = ParseStatement();
  if (!block)
    diag.error(loc(), "function '" + name.value + "' has no body");

  return std::make_unique<FunctionNode>(name.value, std::move(args),
                                        std::move(block),
                                        std::make_unique<SystemType>(rettype),
                                        varidicType, codeloc{start, loc()});
}

std::unique_ptr<CompoundNode> Parser::ParseCompound() {
  SourceLoc start = loc();
  std::vector<std::unique_ptr<ast>> vals;

  Expect(LBRACE);

  while (Peek().type != RBRACE && Peek().type != EOF_TOKEN) {
    if (Peek().type == SEMICOLON) {
      Consume();
      continue;
    }
    std::unique_ptr<ast> val = ParseStatement();
    if (!val) {
      diag.error(loc(), "Syntax error");
    }
    vals.push_back(std::move(val));
  }
  if (Peek().type == EOF_TOKEN) {
    diag.error(loc(), "Expected '}' ");
    std::exit(EXIT_FAILURE);
    return nullptr;
  }

  Expect(RBRACE);

  return std::make_unique<CompoundNode>(std::move(vals), codeloc{start, loc()});
}

std::unique_ptr<ReturnNode> Parser::ParseReturn() {
  SourceLoc start = loc();
  Expect(RETURN);
  auto val = ParseExpression();

  Expect(SEMICOLON);
  return std::make_unique<ReturnNode>(std::move(val), codeloc{start, loc()});
}

std::unique_ptr<IfNode> Parser::ParseIfElse() {
  SourceLoc start = loc();
  Expect(IF);
  Expect(LPAREN);
  auto args = ParseExpression();
  if (!args) {
    diag.error(loc(), "If statement Expected arguments");
  }

  Expect(RPAREN);
  std::unique_ptr<ast> TrueBlock = ParseStatement();

  if (!TrueBlock) {
    diag.error(loc(), "If satement Expected TrueBlock");
  }

  std::unique_ptr<ast> ElseBlock = nullptr;

  if (Peek().type == ELSE) {
    Consume();
    ElseBlock = ParseStatement();
    if (!ElseBlock) {
      diag.error(loc(), "If satement Expected ElesBlock");
    }
  }

  return std::make_unique<IfNode>(std::move(args), std::move(TrueBlock),
                                  std::move(ElseBlock), codeloc{start, loc()});
}

std::unique_ptr<WhileNode> Parser::ParseWhile() {
  SourceLoc start = loc();
  Expect(WHILE);

  auto args = ParseExpression();

  auto block = ParseStatement();

  return std::make_unique<WhileNode>(std::move(args), std::move(block),
                                     codeloc{start, loc()});
}

std::unique_ptr<ForNode> Parser::ParseFor() {
  SourceLoc start = loc();
  Expect(FOR);
  Expect(LPAREN);

  auto init = ParseExpression();

  Expect(SEMICOLON);

  auto condition = ParseExpression();

  Expect(SEMICOLON);

  auto incremnt = ParseExpression();

  Expect(RPAREN);

  auto body = ParseStatement();

  return std::make_unique<ForNode>(std::move(init), std::move(condition),
                                   std::move(incremnt), std::move(body),
                                   codeloc{start, loc()});
}

std::unique_ptr<StructCreateNode> Parser::ParseStruct() {
  SourceLoc start = loc();
  Expect(STRUCT);
  Token name = Expect(IDENTIFIER);
  Expect(LBRACKET);

  std::unordered_map<std::string, std::unique_ptr<SystemType>> types;
  while (Peek().type != RBRACKET) {
    Token identifier = Expect(IDENTIFIER);
    Expect(COLON);

    SystemType type;
    type = ParseType();

    types.emplace(identifier.value, std::make_unique<SystemType>(type));

    if (Peek().type == COMMA) {
      Expect(COMMA);
    } else {
      break;
    }
  }
  Expect(RBRACKET);
  Expect(SEMICOLON);
  return std::make_unique<StructCreateNode>(name.value, std::move(types),
                                            codeloc{start, loc()});
}

std::unique_ptr<ast> Parser::ParseStatement() {
  if (Peek().type == TokenType::LET) {
    return ParseVariable();
  } else if (Peek().type == FUNC) {
    return ParseFunction();
  } else if (Peek().type == RETURN) {
    return ParseReturn();
  } else if (Peek().type == LBRACE) {
    return ParseCompound();
  } else if (Peek().type == IF) {
    return ParseIfElse();
  } else if (Peek().type == WHILE) {
    return ParseWhile();
  } else if (Peek().type == FOR) {
    return ParseFor();
  } else if (Peek().type == STRUCT) {
    return ParseStruct();
  } else if (Peek().type == BREAK) {
    SourceLoc start = loc();
    Consume();
    auto node = std::make_unique<BreakNode>();
    node->loc = codeloc{start, loc()};
    return node;
  } else if (Peek().type == CONTINUE) {
    SourceLoc start = loc();
    auto node = std::make_unique<ContinueNode>();
    node->loc = codeloc{start, loc()};
    return node;
    Consume();
  } else {
    if (auto v = ParseExpression()) {
      return v;
    } else {
      if (Peek().type == SEMICOLON)
        return nullptr;

      diag.error(loc(), "Syntax error: " + Peek().value);
    }
  }
  diag.error(loc(), "Syntax error " + Peek().value);
  return nullptr;
}

std::vector<std::unique_ptr<ast>> Parser::Parse() {
  std::vector<std::unique_ptr<ast>> output;

  while (Peek().type != TokenType::EOF_TOKEN) {
    if (Peek().type == TokenType::SEMICOLON) {
      Consume();
      continue;
    }

    auto stmt = ParseStatement();
    if (!stmt) {
      diag.error(loc(), "Invalid Syntax");
    }
    output.push_back(std::move(stmt));
  }
  return output;
}

void printIRWithLineNumbers(llvm::Module *module) {
  std::string irStr;
  llvm::raw_string_ostream rso(irStr);
  module->print(rso, nullptr);
  rso.flush();

  std::istringstream iss(irStr);
  std::string line;
  int lineno = 1;
  while (std::getline(iss, line)) {
    std::cout << std::setw(4) << lineno << ": " << line << "\n";
    lineno++;
  }
}

void saveIRAndCompile(llvm::Module *module, const std::string &filename) {
  std::error_code EC;
  llvm::raw_fd_ostream dest(filename + ".ll", EC, llvm::sys::fs::OF_None);
  if (EC) {
    std::cerr << "Could not open file: " << EC.message() << std::endl;
    return;
  }
  module->print(dest, nullptr);
  dest.close();

  std::string objFile = filename + ".o";
  std::string llcCmd = "llc-21 " + filename + ".ll -filetype=obj -o " + objFile;
  if (system(llcCmd.c_str()) != 0) {
    std::cerr << "Error running llc" << std::endl;
    return;
  }

  std::string exeFile = filename + "_exec";
  std::string clangCmd = "clang " + objFile + " -no-pie -o " + exeFile;
  if (system(clangCmd.c_str()) != 0) {
    std::cerr << "Error running clang" << std::endl;
    return;
  }

  std::cout << "Executable created: " << exeFile << std::endl;
}

int main() {
  std::string src = R"(
    func add(x: U32, y: U32) -> U32 {
        return x + y;
    }
  func main() -> U32 {

    // // 1. Missing semicolon
    // let a: U32 = 10;
    //
    // // 2. Missing closing array bracket
    // let arr: U32[5];
    //
    // // 3. Invalid expression
    // let b: U32 = 10 + 12 ;
    //
    //
    // // 5. Missing closing parenthesis in if
    // if (a > b ) {
    //     return 1;
    // }
    //
    // // 6. Missing expression after operator
    // let c: U32 = 10 * 21;
    //
    // // 7. Missing right-hand side of assignment
    // a = 23;
    //
    // // 8. Missing closing bracket in array access
    // arr[1] = 20;
    //
    // // 9. Empty function argument
    // // add(10, 23, 20);
    //
    // // 10. Missing function argument
    // // add(10, );
    //
    // // 11. Missing struct field colon
    // struct Person [
    //     age: U32,
    //     name: *U8 
    // ];
    //
    // // 13. Unexpected comma
    // let d: U32 = 10;
    //
    // let e: U32 = (10 + 20);
    //
    // 16. Missing closing brace
    if (1 == 1) {
        return 1;
    }

    return 0;
}
  )";

  std::vector<std::string> sourceLines;
  {
    std::istringstream ss(src);
    std::string line;
    while (std::getline(ss, line))
      sourceLines.push_back(line);
  }

  Diagnostics diag(sourceLines);

  // --- Lexical Analysis ---
  Lexer lexer(src);
  auto program = lexer.lexer();

  std::cout << "Tokens:\n";
  int count = 0;
  for (const auto &stmt : program) {
    std::cout << tokenName(stmt.type) << ":'" << stmt.value << "'  ";
    count++;
    if (count % 5 == 0) // 5 tokens per line
      std::cout << "\n";
  }
  if (count % 5 != 0)
    std::cout << "\n"; // print final newline if needed

  std::cout << Colors::BOLD << Colors::RED
            << "\n-------------------------------PARSED-AST--------------------"
               "------------------\n"
            << Colors::RESET << std::endl;

  Parser parser(program, "MYMODULE", diag);
  auto astNodes = parser.Parse();

  auto &cc = parser.getCodegenContext();
  for (auto &v : astNodes) {
    try {
      v->codegen(cc);
    } catch (const std::exception &e) {
      std::cerr << "Codegen error: " << e.what() << std::endl;
    }
  }

  std::cout << Colors::BOLD << Colors::RED
            << "\n-------------------------------LLVM_IR-----------------------"
               "---------------\n"
            << Colors::RESET << std::endl;
  printIRWithLineNumbers(cc.Module.get());

  std::cout << Colors::BOLD << Colors::RED
            << "\n-------------------------------COMPILED_OUTPUT---------------"
               "-----------------------\n"
            << Colors::RESET << std::endl;

  saveIRAndCompile(cc.Module.get(), "output");
  return 0;
}
