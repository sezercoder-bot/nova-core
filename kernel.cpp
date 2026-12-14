#include "modules.h"
#include <iostream>

namespace {
// Bound each frame independently and drain invalid frames so a following
// request can still succeed on the same input stream.
void respond(const std::string &request, bool overflow) {
  const auto split = request.find('\t');
  if (overflow || split == std::string::npos || split > 32 ||
      request.size() - split - 1 > nova::maxTextBytes ||
      request.find_first_of("\r\0", 0, 2) != std::string::npos) {
    std::cout << "ERR\tInvalid request" << std::endl;
    return;
  }
  const auto *module = nova::find(std::string_view(request).substr(0, split));
  const auto text = request.substr(split + 1);
  if (!module || text.find_first_not_of(" \t\v\f") == std::string::npos) {
    std::cout << "ERR\tUnknown module or missing data" << std::endl;
    return;
  }
  auto result = module->run(text);
  if (result.empty())
    std::cout << "ERR\tExpected at least two words" << std::endl;
  else
    std::cout << "OK\t" << result << std::endl;
}
} // namespace

int main(int argc, char **argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--modules") {
    for (const auto &module : nova::modules)
      std::cout << module.id << '\n';
    return 0;
  }
  if (argc != 1)
    return 2;
  std::string request;
  bool overflow = false;
  for (char c; std::cin.get(c);) {
    if (c == '\n') {
      respond(request, overflow);
      request.clear();
      overflow = false;
    } else if (request.size() < nova::maxTextBytes + 33) {
      request += c;
    } else {
      overflow = true;
    }
  }
  if (!request.empty())
    respond(request, overflow);
}
