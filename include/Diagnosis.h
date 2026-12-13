#pragma once
#include <colors.h>
#include <iostream>
#include <string>

enum class DiagLevel { Note, Warning, Error, Fatal };

struct SourceLoc {
  std::string file;
  unsigned line;
  unsigned col;
};

void show_code(const std::string code, SourceLoc loc);

class Diagnosis {
public:
  const std::string code;
  Diagnosis(const std::string &c) : code(c) {}

  void note(SourceLoc &loc, std::string_view msg);
  void warn(SourceLoc &loc, std::string_view msg);
  void error(SourceLoc &loc, std::string_view msg);
};
