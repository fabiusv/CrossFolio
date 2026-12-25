#pragma once

#include <cstddef>

namespace crossfolio {

// Move a touch in a gap or beside a row onto the nearest key, so the keyboard
// has no dead space. Rows win over columns: the margins beside A and L belong to them.
// Fingers land low more often than high, so the first `reach` pixels of a row
// still belong to the row above.
template <class Key>
void snapToKey(const Key* keys, size_t count, int maxRowGap, int reach, int& x, int& y) {
  for (size_t i = 0; i < count; ++i) {
    if (y - reach < keys[i].rect.y) continue;
    y -= reach;
    break;
  }
  const auto distance = [](int v, int start, int end) { return v < start ? start - v : v >= end ? v - end + 1 : 0; };
  const Key* best = nullptr;
  int bestX = 0;
  int bestY = 0;
  for (size_t i = 0; i < count; ++i) {
    const auto& r = keys[i].rect;
    const int dx = distance(x, r.x, r.right());
    const int dy = distance(y, r.y, r.bottom());
    if (dy > maxRowGap || (best && (dy > bestY || (dy == bestY && dx >= bestX)))) continue;
    best = &keys[i];
    bestX = dx;
    bestY = dy;
  }
  if (!best) return;
  const auto& r = best->rect;
  if (bestX) x = x < r.x ? r.x : r.right() - 1;
  if (bestY) y = y < r.y ? r.y : r.bottom() - 1;
}

// Near the edge of a letter or space, weigh the distance to each neighbour against how
// well its letter fits: `cost(value)` is a negative log probability in steps of 1/8, or
// negative for other keys. The middle of a key always gives that key. Tuned with
// simulated taps; the spread and drift are guesses from one screenshot of real slips.
template <class Key, class Cost>
void likelyKey(const Key* keys, size_t count, int maxGap, int reach, const Cost& cost, int& x, int& y) {
  constexpr int SIDE = 10;
  constexpr float SPREAD_X = 11, SPREAD_Y = 15;
  const auto at = [&](int px, int py) -> const Key* {
    for (size_t i = 0; i < count; ++i)
      if (keys[i].rect.contains(px, py)) return &keys[i];
    return nullptr;
  };
  int rawX = x, rawY = y;
  const int touchX = x, touchY = y;
  snapToKey(keys, count, maxGap, 0, rawX, rawY);
  snapToKey(keys, count, maxGap, reach, x, y);
  const Key* touched = at(rawX, rawY);
  const Key* best = at(x, y);
  if (!touched || !best || cost(touched->value) < 0 || cost(best->value) < 0) return;
  const auto& r = touched->rect;
  const int height = r.bottom() - r.y;
  const bool left = touchX < r.x + SIDE, right = touchX >= r.right() - SIDE;
  const bool top = touchY < r.y + height / 3, bottom = touchY >= r.bottom() - height / 9;
  const auto beside = [&](int gap) { return gap >= 0 && gap <= maxGap; };
  float bestScore = 0;
  best = nullptr;
  for (size_t i = 0; i < count; ++i) {
    const auto& k = keys[i].rect;
    const int letter = cost(keys[i].value);
    const bool column = touchX >= k.x - SIDE && touchX < k.right() + SIDE;
    const bool near = &keys[i] == touched ||
                      (k.y == r.y && ((left && beside(r.x - k.right())) || (right && beside(k.x - r.right())))) ||
                      (column && ((top && beside(r.y - k.bottom())) || (bottom && beside(k.y - r.bottom()))));
    if (letter < 0 || !near) continue;
    // Fingers aim at the middle of a letter, but anywhere on the space bar.
    const int half = height / 4;
    const int from = keys[i].value == ' ' ? k.x + half : (k.x + k.right()) / 2;
    const int to = keys[i].value == ' ' ? k.right() - half : from;
    const float dx = (touchX < from ? from - touchX : touchX > to ? touchX - to : 0) / SPREAD_X;
    const float dy = (touchY - reach - (k.y + k.bottom()) / 2) / SPREAD_Y;
    const float score = 4 * (dx * dx + dy * dy) + letter;
    if (best && score >= bestScore) continue;
    best = &keys[i];
    bestScore = score;
  }
  x = (best->rect.x + best->rect.right()) / 2;
  y = (best->rect.y + best->rect.bottom()) / 2;
}

// Taps are matched against the keys on the panel, which show the previous layer
// until the refresh ends. Returns the key now at the tapped position. Rows and
// columns align at the bottom right, where all layers share backspace and OK.
template <class Layout>
auto keyInLayer(const Layout& shown, const Layout& current, int value) -> decltype(current.rows[0].keys) {
  for (int r = 0; r < shown.rowCount; ++r) {
    for (int c = 0; c < shown.rows[r].count; ++c) {
      if (shown.rows[r].keys[c].value != value) continue;
      const int row = r + current.rowCount - shown.rowCount;
      if (row < 0 || row >= current.rowCount) return nullptr;
      const int col = c + current.rows[row].count - shown.rows[r].count;
      return col < 0 || col >= current.rows[row].count ? nullptr : &current.rows[row].keys[col];
    }
  }
  return nullptr;
}

}  // namespace crossfolio
