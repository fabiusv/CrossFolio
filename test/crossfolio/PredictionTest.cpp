#include <cassert>
#include <string_view>

#include "extensions/keyboard/SuggestionStrip.h"
using namespace crossfolio;
using namespace std::literals;
struct Box {
  int x, y, width;
  int right() const { return x + width; }
  bool contains(int px, int py) const { return px >= x && px < right() && py >= y && py < y + 40; }
};
struct Key {
  Box rect;
  int value;
};
int main() {
  constexpr Key keys[] = {{{0, 0, 40}, 'k'}, {{40, 0, 40}, 'l'}, {{80, 0, 40}, 1101}, {{40, 40, 40}, 'm'}};
  auto en = predict("Say Hell", Language::English);
  assert(en.next == 'o' && en.words[0] == "hello"sv && en.typed == 4);
  auto de = predict("Bitte abho", Language::German);
  assert(de.next == 'l' && de.words[0] == "abholen"sv);
  assert(predict("überw", Language::German).words[0] == "überweisen"sv);
  assert(predict("Überw", Language::German).words[0] == "überweisen"sv);
  assert(predict("Öf", Language::German).words[0] == "öffnen"sv);
  for (int gap : {6, 10}) {
    const int w = 42 - gap;
    const Key row[] = {{{0, 0, w}, 'k'}, {{42, 0, w}, 'l'}};
    assert(resolveTap(row, 2, 'k', w - 1, 12, de.next, gap) == 'l');
    assert(resolveTap(row, 2, 'k', w / 2, 12, de.next, gap) == 'k');
    assert(resolveTap(row, 2, 'l', 42, 12, 'k', gap) == 'k');
  }
  auto frame = stripToken(predict("h", Language::German), Language::German, 350);
  assert(sameFrame(frame, frame));
  assert(!sameFrame(frame, stripToken(predict("ha", Language::German), Language::German, 350)));
  assert(!sameFrame(frame, stripToken(predict("h", Language::English), Language::English, 350)));
  assert(!predict("abho", Language::English).next);
  assert(!predict("hello ", Language::English).words[0]);
  assert(!predict("hel", Language::English).next);
  for (int x = 0; x < 40; ++x) assert(resolveTap(keys, 4, 'k', x, 12, de.next) == (x < 35 ? 'k' : 'l'));
  assert(resolveTap(keys, 4, 'l', 40, 20, 'k') == 'k');
  assert(resolveTap(keys, 4, 'l', 40, 20, 'm') == 'l');
  assert(resolveTap(keys, 4, 1101, 80, 20, 'l') == 1101);
  assert(resolveTap(keys, 4, 'k', 40, 12, 'l') == 'k');
}
