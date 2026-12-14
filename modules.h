#pragma once
#include <algorithm>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

inline std::string stats(const std::string &text) {
  std::istringstream input(text);
  std::string word;
  std::size_t words = 0;
  while (input >> word)
    ++words;
  return std::to_string(words) + " words, " + std::to_string(text.size()) +
         " UTF-8 bytes";
}

inline std::string compact(const std::string &text) {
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
using Counts = std::vector<std::pair<std::string, size_t>>;
inline Counts topWords(const std::string &text) {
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
  if (words.size() > 5)
    words.resize(5);
  return words;
}
inline std::string frequent(const std::string &text) {
  const auto words = topWords(text);
  std::ostringstream output;
  for (size_t i = 0; i < words.size() && i < 5; ++i) {
    if (i)
      output << " | ";
    output << words[i].first << " (" << words[i].second << ")";
  }
  return output.str();
}
