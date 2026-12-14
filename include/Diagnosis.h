#pragma once
#include <colors.h>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utils.h>
#include <vector>

enum class DiagLevel { Note, Warning, Error, Fatal };

class Diagnostics {
public:
  explicit Diagnostics(const std::vector<std::string> &sourceLines)
      : lines(sourceLines) {}

  // Main emit function
  void emit(DiagLevel level, const SourceLoc &loc, const std::string &msg,
            const std::string &hint = "") {

    // ── header:  file:line:col: severity: message
    std::cerr << Colors::WHITE << loc.file << ":" << loc.line << ":" << loc.col
              << ": " << Colors::RESET;

    switch (level) {
    case DiagLevel::Error:
      std::cerr << Colors::RED << "error: ";
      break;
    case DiagLevel::Warning:
      std::cerr << Colors::YELLOW << "warning: ";
      break;
    case DiagLevel::Note:
      std::cerr << Colors::CYAN << "note: ";
      break;
    case DiagLevel::Fatal:
      std::cerr << Colors::RED << "fatal: ";
      break;
    }
    std::cerr << Colors::WHITE << msg << Colors::RESET << "\n";

    if (loc.line >= 1 && loc.line <= lines.size()) {
      const std::string &srcLine = lines[loc.line - 1];
      std::cerr << "  " << srcLine << "\n";

      // ── caret  ^~~~~
      std::cerr << Colors::GREEN << "  ";
      for (unsigned i = 1; i < loc.col; ++i)
        std::cerr << ' ';
      std::cerr << "^";
      std::cerr << Colors::RESET << "\n";
    }

    // ── optional fix-it hint
    if (!hint.empty()) {
      std::cerr << Colors::CYAN << "  hint: " << hint << Colors::RESET << "\n";
    }

    if (level == DiagLevel::Error || level == DiagLevel::Fatal)
      errorCount++;
    if (level == DiagLevel::Fatal)
      throw FatalError(msg);
  }

  // Convenience wrappers
  void error(const SourceLoc &loc, const std::string &msg,
             const std::string &hint = "") {
    emit(DiagLevel::Error, loc, msg, hint);
    // std::exit(EXIT_FAILURE);
  }
  void warning(const SourceLoc &loc, const std::string &msg,
               const std::string &hint = "") {
    emit(DiagLevel::Warning, loc, msg, hint);
  }
  void note(const SourceLoc &loc, const std::string &msg) {
    emit(DiagLevel::Note, loc, msg);
  }

  bool hasErrors() const { return errorCount > 0; }
  unsigned getErrorCount() const { return errorCount; }

  struct FatalError : std::exception {
    std::string msg;
    explicit FatalError(std::string m) : msg(std::move(m)) {}
    const char *what() const noexcept override { return msg.c_str(); }
  };

private:
  const std::vector<std::string> &lines;
  unsigned errorCount = 0;
};
