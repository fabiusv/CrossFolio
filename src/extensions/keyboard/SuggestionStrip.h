#pragma once
#include <array>
#include <cstdint>

#include "Corrector.h"
namespace crossfolio {
constexpr int STRIP_HEIGHT = 48;
constexpr int LANGUAGE_WIDTH = 56;
constexpr int ROTATE_WIDTH = 56;
constexpr int STRIP_MARGIN = 4;

// What one frame of the strip shows. A tap on an old frame must not accept a newly
// computed word, so every frame has its own token: top, language, action and a count.
struct Strip {
  std::array<char, 2 * MAX_WORD + 1> words[2] = {};
  size_t text = 0;  // hash of the text it belongs to
};
constexpr uint32_t HISTORY_ACTION = 1U << 10;
inline uint32_t stripToken(uint32_t frame, Language language, int y) {
  return static_cast<uint32_t>(y) | (static_cast<uint32_t>(language) << 11) | (frame << 12);
}
inline bool isHistoryAction(uint32_t token) { return token & HISTORY_ACTION; }
inline int stripTop(uint32_t token) { return token & 1023; }
inline Language stripLanguage(uint32_t token) { return static_cast<Language>((token >> 11) & 1); }
inline uint32_t stripFrame(uint32_t token) { return token >> 12; }
inline int cellWidth(int width) { return (width - LANGUAGE_WIDTH - ROTATE_WIDTH) / 2; }
inline bool sameFrame(uint32_t pressed, uint32_t shown) { return shown && pressed == shown; }
}  // namespace crossfolio
