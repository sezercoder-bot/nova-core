#include "modules.h"
#include <iostream>

int main() {
  using Handler = std::string (*)(const std::string &);
  const std::unordered_map<std::string, Handler> modules = {
      {"frequent", frequent}, {"stats", stats}, {"compact", compact}};
  std::string request;
  while (std::getline(std::cin, request)) {
    const auto split = request.find('\t');
    auto handler = modules.find(request.substr(0, split));
    if (split == std::string::npos || handler == modules.end()) {
      std::cout << "ERR\tUnknown module or missing data" << std::endl;
      continue;
    }
    std::cout << "OK\t" << handler->second(request.substr(split + 1))
              << std::endl;
  }
}
