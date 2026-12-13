#include "colors.h"
#include <Diagnosis.h>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

std::vector<std::string> split(const std::string &s, char d) {
  std::vector<std::string> parts;
  std::stringstream ss(s);
  for (std::string item; std::getline(ss, item, d);)
    parts.push_back(item);
  return parts;
}

void show_code(const std::string code, SourceLoc loc) {
  std::vector<std::string> codes = split(code, '\n');
  std::string line = codes[loc.line - 1];

  std::cout << loc.line << Colors::GREEN << " | " << Colors::RESET << line
            << std::endl;
  std::cout << "    ";
  for (size_t i = 0; i < loc.col - 1; i++) {
    std::cout << ' ';
  }
  std::cout << Colors::RED << '^' << Colors::RESET;
}

void Diagnosis::note(SourceLoc &loc, std::string_view msg) {
  std::cerr << Colors::GREEN << "At " << loc.file << ":" << loc.line << ":"
            << loc.col << "\n"
            << Colors::MAGENTA << "[NOTE]: " << Colors::RESET << msg
            << std::endl;
  show_code(code, loc);
}

int main() {
  std::string code = "let x: U32 = 10;\nlet y: U32 = 20;\nlet z: U32 = x + y;";

  SourceLoc loc = {.file = "main.giga", .line = 2, .col = 5};

  Diagnosis diagnosis(code);
  diagnosis.note(loc, "Something went wrong here.");

  return 0;
}
