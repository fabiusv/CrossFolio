#pragma once
#include "Prediction.h"
namespace crossfolio {
constexpr int STRIP_HEIGHT = 48;
constexpr int LANGUAGE_WIDTH = 56;
constexpr int ROTATE_WIDTH = 56;
constexpr int STRIP_MARGIN = 4;
inline uint32_t stripToken(const Matches& matches, Language language, int y) {
  // A tap on an old frame must not accept a newly computed completion.
  // Picco has at most 800 rows. Pack top, prefix length, language and two word IDs.
  return static_cast<uint32_t>(y) | (matches.typed << 10) | (static_cast<uint32_t>(language) << 15) |
         (uint32_t{matches.ids[0]} << 16) | (uint32_t{matches.ids[1]} << 24);
}

// Prefix length 31 marks the history action on an empty field.
static_assert(History::MAX_BYTES < 31);
constexpr uint32_t HISTORY_ACTION = 31U << 10;
inline bool isHistoryAction(uint32_t token) { return (token & HISTORY_ACTION) == HISTORY_ACTION; }

inline int stripTop(uint32_t token) { return token & 1023; }
inline Language stripLanguage(uint32_t token) { return static_cast<Language>((token >> 15) & 1); }
inline int cellWidth(int width) { return (width - LANGUAGE_WIDTH - ROTATE_WIDTH) / 2; }
inline bool sameFrame(uint32_t pressed, uint32_t shown) { return shown && pressed == shown; }
}  // namespace crossfolio
