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
