#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

#include "extensions/keyboard/SuggestionStrip.h"
#include "extensions/keyboard/Touch.h"
using namespace crossfolio;
using namespace std::literals;
struct Box {
  int x, y, width;
  int right() const { return x + width; }
  int bottom() const { return y + 40; }
  bool contains(int px, int py) const { return px >= x && px < right() && py >= y && py < y + 40; }
};
struct Key {
  Box rect;
  int value;
};
std::string load(const char* path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}
// Type word by word, as on the device.
const Vocabulary tasks{true, {}, {}};
std::string typeText(const Model& model, std::string_view typed) {
  Corrector corrector;
  std::string text;
  for (const char c : typed) {
    text += c;
    if (c == ' ') text = corrector.finish(model, text, tasks);
  }
  return typed.ends_with(' ') ? text : corrector.finish(model, text + ' ', tasks);
}
int main() {
  static const auto deData = load("src/extensions/keyboard/de.bin");
  static const auto enData = load("src/extensions/keyboard/en.bin");
  Model de, en;
  assert(de.open(reinterpret_cast<const uint8_t*>(deData.data())));
  assert(en.open(reinterpret_cast<const uint8_t*>(enData.data())));

  // Several wrong letters per word, judged by the whole sentence. Typed on a Picco.
  assert(typeText(en,
                  "this js a natibe typed text in tge boox pico all run kn an esp32. The predictive tyling still nsdds "
                  "quite a lot ig wlfk bdcuaawy iphond would have just figured this all out on its osn. this waa all "
                  "typed in vertical mode.") ==
         "this is a native typed text in the BOOX Pico all run in an esp32. The predictive tyling still needs quite a "
         "lot of work because iPhone would have just figured this all out on its own. this was all typed in vertical "
         "mode. ");
  assert(typeText(de, "milch und brot kaufrn") == "Milch und Brot kaufen ");
  assert(typeText(de, "steuererklarung bis freitag fertig machrn") == "Steuererklärung bis Freitag fertig machen ");
  assert(typeText(de, "MUELL rausbringrn") == "MÜLL rausbringen ");
  // Codes, addresses and correct words stay.
  for (const char* text : {"a1b2 x@y.de www.exbmple.de ", "xqzvkw "}) assert(typeText(de, text) == text);
  assert(typeText(en, "the quick brown fox jumps over a lazy dog") == "the quick brown fox jumps over a lazy dog ");

  // Names survive, known to the dictionary or not. OK is more careful, but still repairs clear slips.
  for (const char* text : {"Edeka ", "Anruf Yilmaz ", "Kallax Regal ", "Jira Ticket ", "Djamila treffen ", "mopiru "})
    assert(typeText(de, text) == text);
  assert(Corrector{}.finish(de, "Milch kaufrn", tasks, Corrector::BEFORE_SAVING) == "Milch kaufen");

  // A saved title, an undone correction and a chosen suggestion are never replaced.
  Corrector corrector;
  corrector.begin("tge kaufrn ");
  assert(corrector.finish(de, "tge kaufrn milvh ", tasks) == "tge kaufrn Milch ");
  corrector.begin("tge kaufrn milvh ");
  assert(corrector.finish(de, "tge kaufrn milvh ", tasks) == "tge kaufrn milvh ");
  // Editing before protected words keeps their protection.
  corrector.begin("kauf tge milvh ");
  assert(corrector.finish(de, "tge milvh ", tasks) == "tge milvh ");
  assert(corrector.finish(de, "und noch tge milvh ", tasks).ends_with(" tge milvh "));
  // Words already checked are protected too once they are restored or chosen.
  Corrector chosen;
  chosen.finish(de, "milvh ", tasks);
  chosen.begin("milvh ");
  assert(chosen.finish(de, "milvh und brot ", tasks).starts_with("milvh "));
  for (const auto& w : (chosen.fixLast("Milch und brpt"), chosen.words)) assert(!w.fixed || w.candidates.empty());
  assert(chosen.finish(de, "Milch und brpt kaufen ", tasks) == "Milch und brpt kaufen ");
  // Switching the language judges what was typed again.
  Corrector switched;
  const auto wrong = switched.finish(de, "tge ", tasks);
  switched.languageChanged();
  assert(switched.finish(en, wrong + "house ", tasks) == "the house ");

  const auto first = [](const Model& m, std::string_view text, const std::vector<std::string>& learned = {}) {
    const auto words = Corrector::suggest(m, text, {true, learned, {}});
    return words.empty() ? std::string{} : words[0];
  };
  assert(first(de, "Milch und Brot kauf") == "kaufen" && first(de, "bitte abjol") == "abholen");
  assert(Corrector::suggest(de, "Geld uberw", tasks)[1] == "überweisen" && first(en, "see you tomo") == "tomorrow");
  assert(!first(en, "I would like to ").empty());
  assert(first(de, "zumb", {"zumba"}) == "zumba");
  assert(Corrector::accept("bitte abjol", "abholen") == "bitte abholen" && Corrector::accept("", "Ich") == "Ich");
  assert(Corrector::accept("Hallo,", "und") == "Hallo, und" && Corrector::accept("Fertig. ", "Ich") == "Fertig. Ich");
  assert(Corrector::accept("Fertig.", "Ich") == "Fertig. Ich" && Corrector::accept("(", "und") == "(und");
  assert(Corrector::wordStart("für Müll") == 5 && Corrector::wordStart("ab ") == 3);

  const auto frame = stripToken(1, Language::German, 350);
  assert(sameFrame(frame, frame) && !sameFrame(frame, stripToken(2, Language::German, 350)) && !sameFrame(0, 0));
  assert(stripTop(frame) == 350 && stripFrame(frame) == 1 && stripLanguage(frame) == Language::German);
  assert(isHistoryAction(frame | HISTORY_ACTION) && !isHistoryAction(frame));
  assert(stripLanguage(stripToken(3, Language::English, 799)) == Language::English);

  assert(allowsHistory("/plugins/crossfolio-todo/app.bin", "Task title"));
  assert(allowsHistory("/plugins/crossfolio-todo/app.bin", "New title"));
  for (auto field : {"Replace note", "YYYY-MM-DD", "Password", "URL", "Task title ", ""})
    assert(!allowsHistory("/plugins/crossfolio-todo/app.bin", field));
  assert(!allowsHistory("/plugins/crossfolio-other/app.bin", "Task title"));
  assert(!allowsHistory("/plugins/crossfolio-todo/app.bin", "Task title\0Password"sv));

  // Every app gets the keyboard, but only Todo titles are learned, and nothing touches credentials.
  constexpr std::string_view todo = "/plugins/crossfolio-todo/app.bin", other = "/plugins/other/app.bin";
  assert(profileFor(todo, "Task title").tasks && profileFor(todo, "Task title").learn);
  for (auto field : {"Replace note", "Task title", "Shopping list", "Notiz", "Keynote", "Updates"}) {
    const auto profile = profileFor(other, field);
    assert(profile.enabled && !profile.tasks && !profile.learn);
  }
  for (auto field : {"Password", "Passwort", "Wi-Fi name", "Server URL", "User", "Benutzername", "E-Mail", "PIN",
                     "API key", "Due (YYYY-MM-DD)", "Address", "IP-Adresse", "Due date", "Geburtsdatum", "Nutzername",
                     "Netzwerkpasswort", "Zugangscode", "Kontonummer"})
    assert(!profileFor(other, field).enabled);

  // Every touch on the keyboard reaches a key: side margins and the gaps between rows and keys.
  const Key margins[] = {{{11, 0, 44}, 'q'}, {{425, 0, 44}, 'p'}, {{34, 42, 44}, 'a'}, {{80, 42, 44}, 's'}};
  const auto snapped = [&](int x, int y, size_t count = 4) {
    snapToKey(margins, count, 2, 0, x, y);
    for (size_t i = 0; i < count; ++i)
      if (margins[i].rect.contains(x, y)) return margins[i].value;
    return 0;
  };
  assert(snapped(0, 12) == 'q' && snapped(479, 12) == 'p' && snapped(30, 12) == 'q');
  assert(snapped(5, 50) == 'a' && snapped(200, 50) == 's');
  assert(snapped(30, 40) == 'q' && snapped(40, 41) == 'a');
  assert(snapped(78, 50) == 'a' && snapped(79, 50) == 's');
  int lowX = 40, lowY = 45;  // just inside A, meant for Q
  snapToKey(margins, 4, 2, 12, lowX, lowY);
  assert(margins[0].rect.contains(lowX, lowY));
  lowY = 5;  // the first row has none above it
  snapToKey(margins, 4, 2, 12, lowX, lowY);
  assert(margins[0].rect.contains(lowX, lowY));
  assert(!snapped(30, 200) && !snapped(30, 85) && !snapped(30, 12, 0));

  // Near an edge the letter that fits wins, the middle of a key never changes.
  const Key letterKeys[] = {
      {{0, 0, 42}, 'e'}, {{44, 0, 42}, 'r'}, {{0, 42, 42}, 'd'}, {{44, 42, 42}, 'f'}, {{88, 42, 42}, -1}};
  const auto typed = [&](std::string_view before, int x, int y) {
    likelyKey(letterKeys, 5, 2, 12, NextLetter(en, before), x, y);
    for (const auto& key : letterKeys)
      if (key.rect.contains(x, y)) return key.value;
    return 0;
  };
  assert(typed("th", 43, 30) == 'e' && typed("th", 47, 30) == 'e' && typed("wo", 43, 30) == 'r');
  assert(typed("wo", 40, 30) == 'r' && typed("an", 21, 52) == 'd');
  for (const char* before : {"", "th", "wo", "für", "ü", "a1", "x "})
    assert(typed(before, 21, 30) == 'e' && typed(before, 65, 30) == 'r' && typed(before, 65, 72) == 'f');
  assert(typed("th", 100, 70) == -1 && typed("th", 300, 300) == 0);
  assert(NextLetter(en, "")(-1) < 0 && NextLetter(en, "")('1') < 0 && NextLetter(en, "th")('E') >= 0);

  // Quick taps after shift or ?123 still see the old layer on the panel.
  struct Row {
    const Key* keys;
    int count;
  };
  struct Layout {
    const Row* rows;
    int rowCount;
  };
  const Key upper1[] = {{{}, 'Q'}, {{}, 'W'}}, upper2[] = {{{}, -1}, {{}, 'Z'}, {{}, 'X'}, {{}, -2}};
  const Key lower1[] = {{{}, 'q'}, {{}, 'w'}}, lower2[] = {{{}, -1}, {{}, 'z'}, {{}, 'x'}, {{}, -2}};
  const Key digits[] = {{{}, '1'}, {{}, '2'}}, signs[] = {{{}, '.'}, {{}, ','}, {{}, -2}};
  const Row upperRows[] = {{upper1, 2}, {upper2, 4}}, lowerRows[] = {{digits, 2}, {lower1, 2}, {lower2, 4}};
  const Row symbolRows[] = {{digits, 2}, {signs, 3}};
  const Layout upper{upperRows, 2}, lowerNumbers{lowerRows, 3}, symbols{symbolRows, 2};
  assert(keyInLayer(upper, lowerNumbers, 'W')->value == 'w' && keyInLayer(upper, lowerNumbers, 'Z')->value == 'z');
  assert(keyInLayer(lowerNumbers, upper, 'x')->value == 'X' && !keyInLayer(lowerNumbers, upper, '1'));
  assert(keyInLayer(upper, symbols, 'Q')->value == '1' && keyInLayer(upper, symbols, 'X')->value == ',');
  assert(!keyInLayer(upper, symbols, '%'));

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
  assert(history.learn("Pico, Äpfel", german));
  assert(history.learn("ÄPFEL", german));
  assert(history.valid());
  assert(history.learn("Help Helium", english));
  assert(history.learn("help helium", english));
  assert(history.learn("help", english));
  // Dictionary words that were learned come first, other learned words are offered at all.
  assert(vocabularyFor({}, en, &history, english).favourites.size() == 2);
  assert(vocabularyFor({}, de, nullptr, german).learned.empty());
  History own;
  for (int i = 0; i < 2; ++i) assert(own.learn("mopiqu pizza", german));
  const auto mine = vocabularyFor({}, de, &own, german);
  assert(mine.learned == std::vector<std::string>{"mopiqu"} && mine.favourites.size() == 1);
  assert(Corrector::suggest(de, "mo", mine)[0] == "mopiqu" && Corrector::suggest(de, "pi", mine)[0] == "Pizza");
  assert(typeText(de, "abhoK") == "abhoK " && typeText(de, "macOS") == "macOS ");
  History repeated;
  for (int i = 0; i < 300; ++i) assert(repeated.learn("hello", english));
  assert(repeated.valid());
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
  assert(full.learn("low new", german) && full.valid());
  assert(full.entries[30].uses == 3 && full.entries[31].uses == 1);
  repeated.entries[0].word[History::MAX_BYTES] = 'x';
  assert(!repeated.valid());
  history.entries[0].language = static_cast<Language>(23);
  assert(!history.valid());
}
