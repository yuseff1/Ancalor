#include "ancalor/sentence_chunker.hpp"

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace ancalor {
namespace {

bool is_strong_boundary(char c) noexcept { return c == '.' || c == '!' || c == '?' || c == '\n'; }

bool is_soft_boundary(char c) noexcept { return c == ',' || c == ';' || c == ':'; }

}  // namespace

SentenceChunker::SentenceChunker(std::size_t min_first_chunk_words,
                                 std::size_t max_first_chunk_words) noexcept
    : min_first_chunk_words_(min_first_chunk_words),
      max_first_chunk_words_(max_first_chunk_words) {}

void SentenceChunker::reset() noexcept {
  emitted_first_ = false;
  buffer_.clear();
}

std::size_t SentenceChunker::count_words(std::string_view text) noexcept {
  std::size_t words = 0;
  bool in_word = false;
  for (const char ch : text) {
    const bool space = std::isspace(static_cast<unsigned char>(ch)) != 0;
    if (!space && !in_word) {
      ++words;
      in_word = true;
    } else if (space) {
      in_word = false;
    }
  }
  return words;
}

std::string SentenceChunker::trim(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
    text.remove_prefix(1);
  }
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
    text.remove_suffix(1);
  }
  return std::string(text);
}

std::vector<std::string> SentenceChunker::feed(std::string_view delta) {
  std::vector<std::string> chunks;
  for (const char ch : delta) {
    buffer_.push_back(ch);
    const bool strong = is_strong_boundary(ch);
    const bool soft =
        !emitted_first_ && is_soft_boundary(ch) && count_words(buffer_) >= min_first_chunk_words_;
    const bool word_cap = !emitted_first_ && max_first_chunk_words_ > 0 &&
                          std::isspace(static_cast<unsigned char>(ch)) != 0 &&
                          count_words(buffer_) >= max_first_chunk_words_;
    if (strong || soft || word_cap) {
      std::string cleaned = trim(buffer_);
      buffer_.clear();
      if (!cleaned.empty()) {
        emitted_first_ = true;
        chunks.push_back(std::move(cleaned));
      }
    }
  }
  return chunks;
}

std::vector<std::string> SentenceChunker::finish() {
  std::vector<std::string> chunks;
  std::string cleaned = trim(buffer_);
  buffer_.clear();
  if (!cleaned.empty()) {
    emitted_first_ = true;
    chunks.push_back(std::move(cleaned));
  }
  return chunks;
}

}  // namespace ancalor
