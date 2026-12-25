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
    for (int x = 0; x < 42 + w; ++x) {
      const int unbiased = letterTapX(row, 2, x, 12, 0, gap);
      const int favorLeft = letterTapX(row, 2, x, 12, 'k', gap);
      const int favorRight = letterTapX(row, 2, x, 12, de.next, gap);
      assert(row[x < w + gap / 2 ? 0 : 1].rect.contains(unbiased, 12));
      assert(row[x < 42 + w / 8 ? 0 : 1].rect.contains(favorLeft, 12));
      assert(row[x < w - w / 8 ? 0 : 1].rect.contains(favorRight, 12));
      assert(letterTapX(row, 2, x, 45, 'l', gap) == x);
    }
    assert(letterTapX(row, 2, w, 12, de.next, gap - 1) == w);
  }
  auto frame = stripToken(predict("h", Language::German), Language::German, 350);
  assert(sameFrame(frame, frame));
  assert(!sameFrame(frame, stripToken(predict("ha", Language::German), Language::German, 350)));
  assert(!sameFrame(frame, stripToken(predict("h", Language::English), Language::English, 350)));
  assert(!predict("abho", Language::English).next);
  assert(!predict("hello ", Language::English).words[0]);
  // hello and help share L, but health also matches HE.
  auto ambiguous = predict("he", Language::English);
  assert(ambiguous.words[0] == "hello"sv && ambiguous.words[1] == "help"sv && !ambiguous.next);
  assert(!predict("au", Language::German).next);
  assert(!predict("hel", Language::English).next);
  assert(letterTapX(keys, 4, 39, 12, 'l', 0) == 40);
  assert(letterTapX(keys, 4, 40, 12, 'k', 0) == 39);
  assert(letterTapX(keys, 4, 80, 12, 'l', 0) == 80);
  const Key controls[] = {{{0, 0, 36}, 'm'}, {{42, 0, 36}, -1}, {{84, 0, 36}, 'n'}};
  assert(letterTapX(controls, 3, 38, 12, 'm', 6) == 38);
  assert(letterTapX(controls, 3, 80, 12, 'n', 6) == 80);
  assert(letterTapX(keys, 0, 1, 1, 0, 6) == 1);

  assert(allowsHistory("/plugins/crossfolio-todo/app.bin", "Task title"));
  assert(allowsHistory("/plugins/crossfolio-todo/app.bin", "New title"));
  for (auto field : {"Replace note", "YYYY-MM-DD", "Password", "URL", "Task title ", ""})
    assert(!allowsHistory("/plugins/crossfolio-todo/app.bin", field));
  assert(!allowsHistory("/plugins/crossfolio-other/app.bin", "Task title"));
  assert(!allowsHistory("/plugins/crossfolio-todo/app.bin", "Task title\0Password"sv));

  // QWERTY has no umlaut keys, so plain letters must reach those words.
  const auto accept = [](std::string_view typed) {
    const auto match = predict(typed, Language::German);
    assert(match.words[0]);
    return completeWord(typed, match.words[0]);
  };
  assert(accept("ub") == "überweisen" && accept("Ub") == "Überweisen");
  assert(accept("kundige") == "kündigen" && accept("Kundige") == "Kündigen");
  assert(accept("gies") == "gießen" && accept("giess") == "gießen");
  assert(accept("fur") == "für" && accept("ABHO") == "ABHOlen" && accept("Üb") == "Überweisen");
  assert(!predict("für", Language::German).words[0]);
  assert(predict("zur", Language::German).next == 'u');

  // The A-L row is narrower than the panel: its margins belong to A and L.
  const Key margins[] = {{{11, 0, 44}, 'q'}, {{425, 0, 44}, 'p'}, {{34, 40, 44}, 'a'}, {{402, 40, 44}, 'l'}};
  assert(edgeTapX(margins, 4, 0, 12) == 11 && edgeTapX(margins, 4, 479, 12) == 468);
  assert(edgeTapX(margins, 4, 5, 50) == 34 && edgeTapX(margins, 4, 460, 50) == 445);
  assert(edgeTapX(margins, 4, 200, 50) == 200 && edgeTapX(margins, 4, 5, 200) == 5 && edgeTapX(margins, 0, 5, 5) == 5);

  constexpr auto german = Language::German;
  constexpr auto english = Language::English;
  History history;
  assert(history.valid());
  for (auto title : {"", "x", "to", "123", "abc4", "test@email.com", "abc https://test", "abc.def", "pass-word",
                     "abcdefghijklmnopqrstu", "ab\xc3", "ab\xc3\x88", "abc/def", "ßü"})
    assert(!history.learn(title, german));
  assert(!history.learn("abc\0def"sv, german));
  assert(history.learn("  PICO Pico pico!  ", german));
  assert(history.entries[0].uses == 1 && history.entries[1].uses == 0);
  assert(!predict("pi", german, &history).words[0]);
  assert(history.learn("Pico, Äpfel", german));
  assert(history.learn("ÄPFEL", german));
  assert(history.valid());
  assert(predict("Äp", german, &history).words[0] == "äpfel"sv);
  assert(predict("pi", german, &history).words[0] == "pico"sv);
  assert(predict("pi", english, &history).words[0] == "pick"sv);
  assert(!predict("p", german, &history).words[0] || predict("p", german, &history).words[0] != "pico"sv);
  assert(history.learn("Help Helium", english));
  assert(history.learn("help helium", english));
  assert(history.learn("help", english));
  auto learned = predict("He", english, &history);
  assert(learned.words[0] == "help"sv && learned.words[1] == "helium"sv && !learned.next);
  assert(stripToken(learned, english, 350) != stripToken(ambiguous, english, 350));
  History repeated;
  for (int i = 0; i < 300; ++i) assert(repeated.learn("hello", english));
  assert(repeated.valid());
  assert(predict("he", english, &repeated).words[1] == "help"sv);
  for (int i = 0; i < 60; ++i) {
    char name[] = "wordaa";
    name[4] += i / 26;
    name[5] += i % 26;
    assert(repeated.learn(name, english) && repeated.valid());
  }
  assert(repeated.entries[0].word == "hello"sv);
  assert(repeated.learn("first second third", english));
  assert(repeated.entries[1].word == "third"sv && repeated.entries[3].word == "first"sv);
  assert(repeated.valid());
  History full;
  for (auto& entry : full.entries) entry = {"other", german, 5};
  full.entries[31] = {"low", german, 2};
  auto reverseOrder = full;
  assert(reverseOrder.learn("new low", german) && reverseOrder.valid());
  assert(reverseOrder.entries[30].uses == 3 && reverseOrder.entries[31].uses == 1);
  assert(!reverseOrder.learn("mmmmmmmmmmmmm", german));
  assert(isHistoryAction(stripToken({}, german, 350) | HISTORY_ACTION));
  assert(!isHistoryAction(stripToken(learned, english, 350)));
  assert(full.learn("low new", german) && full.valid());
  assert(full.entries[30].uses == 3 && full.entries[31].uses == 1);
  repeated.entries[0].word[History::MAX_BYTES] = 'x';
  assert(!repeated.valid());
  history.entries[0].language = static_cast<Language>(23);
  assert(!history.valid());
}
