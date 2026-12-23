#pragma once
#include <string>

struct SourceLoc {
  std::string file;
  unsigned line;
  unsigned col;
};

struct codeloc {
  SourceLoc start{};
  SourceLoc end{};
};
