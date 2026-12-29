#ifndef ANCALOR_SENTENCE_CHUNKER_HPP
#define ANCALOR_SENTENCE_CHUNKER_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ancalor {

// Splits streamed LLM text into speakable chunks for low-latency Piper TTS.
// First chunk flushes early on ',' / ';' / ':' once min_first_chunk_words is reached;
// all chunks flush on '.', '!', '?', or '\n'.
class SentenceChunker {
 public:
  explicit SentenceChunker(std::size_t min_first_chunk_words = 3,
                           std::size_t max_first_chunk_words = 0) noexcept;

  void reset() noexcept;

  // Feeds streamed text and returns zero or more complete speakable chunks.
  [[nodiscard]] std::vector<std::string> feed(std::string_view delta);

  // Flushes any remaining buffered words at end-of-stream.
  [[nodiscard]] std::vector<std::string> finish();

 private:
  [[nodiscard]] static std::size_t count_words(std::string_view text) noexcept;
  [[nodiscard]] static std::string trim(std::string_view text);

  std::size_t min_first_chunk_words_;
  std::size_t max_first_chunk_words_;
  bool emitted_first_{false};
  std::string buffer_;
};

}  // namespace ancalor

#endif  // ANCALOR_SENTENCE_CHUNKER_HPP
