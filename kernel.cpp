#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

std::string stats(const std::string &text) {
  std::istringstream input(text);
  std::string word;
  std::size_t words = 0;
  while (input >> word)
    ++words;
  return std::to_string(words) + " words, " + std::to_string(text.size()) +
         " UTF-8 bytes";
}

std::string compact(const std::string &text) {
  std::istringstream input(text);
  std::string result, word;
  while (input >> word) {
    if (!result.empty())
      result += ' ';
    result += word;
  }
  return result;
}

// Count exact whitespace-delimited tokens with a deterministic tie break.
std::string frequent(const std::string &text) {
  std::istringstream input(text);
  std::unordered_map<std::string, size_t> counts;
  for (std::string word; input >> word;)
    ++counts[word];
  std::vector<std::pair<std::string, size_t>> words(counts.begin(),
                                                    counts.end());
  std::sort(words.begin(), words.end(),
            [](const auto &left, const auto &right) {
              if (left.second != right.second)
                return left.second > right.second;
              return left.first < right.first;
            });
  std::ostringstream output;
  for (size_t i = 0; i < words.size() && i < 5; ++i) {
    if (i)
      output << " | ";
    output << words[i].first << " (" << words[i].second << ")";
  }
  return output.str();
}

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
