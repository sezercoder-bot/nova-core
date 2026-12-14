#pragma once
#include <algorithm>
#include <array>
#include <string_view>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

inline std::string describe(const std::string &text, bool turkish) {
  std::istringstream input(text);
  std::string word;
  std::size_t words = 0;
  while (input >> word)
    ++words;
  return std::to_string(words) + (turkish ? " sözcük, " : " words, ") +
         std::to_string(text.size()) + (turkish ? " UTF-8 bayt" : " UTF-8 bytes");
}

inline std::string stats(const std::string &text) {
  return describe(text, false);
}

inline std::string statsTr(const std::string &text) {
  return describe(text, true);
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
inline Counts topWords(const std::string &text, bool pairs = false) {
  std::istringstream input(text);
  std::unordered_map<std::string, size_t> counts;
  std::string previous;
  for (std::string word; input >> word;) {
    if (!pairs)
      ++counts[word];
    else if (!previous.empty())
      ++counts[previous + " " + word];
    if (pairs)
      previous = std::move(word);
  }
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
inline std::string formatCounts(const Counts &words) {
  std::ostringstream output;
  for (size_t i = 0; i < words.size() && i < 5; ++i) {
    if (i)
      output << " | ";
    output << words[i].first << " (" << words[i].second << ")";
  }
  return output.str();
}

inline std::string frequent(const std::string &text) {
  return formatCounts(topWords(text));
}

inline std::string bigrams(const std::string &text) {
  return formatCounts(topWords(text, true));
}

namespace nova {
inline constexpr std::size_t maxTextBytes = 16384;
using Handler = std::string (*)(const std::string &);
struct Module {
  const char *id;
  const char *title;
  Handler run;
  Handler localized;
};

inline constexpr std::array modules{
    Module{"frequent", "Sözcük sıklığı", frequent, frequent},
    Module{"stats", "İstatistik", stats, statsTr},
    Module{"compact", "Boşlukları düzenle", compact, compact},
    Module{"bigrams", "Sözcük çiftleri", bigrams, bigrams},
};

inline const Module *find(std::string_view id) {
  for (const auto &module : modules)
    if (id == module.id)
      return &module;
  return nullptr;
}
} // namespace nova
