
#include "ast.h"
#include <memory>

class Analyzer {
  Analyzer(std::vector<std::unique_ptr<ast>> ast);
  std::vector<std::unique_ptr<ast>> analyze();
};
