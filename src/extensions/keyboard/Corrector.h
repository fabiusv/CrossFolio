#pragma once

#include "History.h"
#include "Model.h"

namespace crossfolio {

const Model& modelFor(Language language);

inline char upperLetter(char c) {
  const auto u = static_cast<uint8_t>(c);
  return (u >= 'a' && u <= 'z') || (u >= 0xE0 && u != 0xF7 && u != 0xFF) ? static_cast<char>(u - 32) : c;
}

// How the keyboard behaves for the app that opened it. A new app gets the general
// profile; add a line in profileFor() for its own weights.
struct Profile {
  bool enabled = true;
  bool tasks = false;  // favour words for task titles
  bool learn = false;  // remember the words of saved text
};

// Apps cannot state what a field is for, so the prompt decides. Never touch
// credentials, addresses or codes.
inline Profile profileFor(std::string_view app, std::string_view prompt) {
  std::string text(prompt);
  for (auto& c : text) c = foldLetter(static_cast<uint8_t>(c));
  const auto letter = [&](size_t i) { return i < text.size() && text[i] >= 'a' && text[i] <= 'z'; };
  // Up to four letters must stand alone: a shopping list is not a PIN.
  for (const std::string_view word :
       {"pass",    "password", "passwort", "passcode", "passphrase",  "kennwort", "pin",      "pincode",
        "key",     "token",    "secret",   "code",     "zugangscode", "user",     "username", "nutzer",
        "login",   "account",  "konto",    "iban",     "mail",        "email",    "url",      "http",
        "server",  "host",     "hostname", "ssid",     "wi-fi",       "wifi",     "wlan",     "address",
        "adresse", "date",     "datum",    "yyyy",     "jjjj",        "hh"})
    for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1))
      if (word.size() > 4 || (!(at && letter(at - 1)) && !letter(at + word.size()))) return {.enabled = false};
  const bool task = allowsHistory(app, prompt);
  return {.tasks = task, .learn = task};
}

inline Vocabulary vocabularyFor(const Profile& profile, const Model& model, const History* history, Language language) {
  Vocabulary out;
  out.tasks = profile.tasks;
  if (!history) return out;
  // Words from at least two saved titles.
  for (const auto& entry : history->entries) {
    std::string latin;
    if (entry.uses < 2 || entry.language != language || !toLatin(entry.word, latin)) continue;
    int32_t id = model.find(latin);
    if (id < 0) {  // history is lowercase, German nouns are not
      auto noun = latin;
      noun[0] = upperLetter(noun[0]);
      id = model.find(noun);
    }
    if (id < 0)
      out.learned.push_back(std::move(latin));
    else
      out.favourites.push_back(static_cast<uint32_t>(id));
  }
  std::sort(out.favourites.begin(), out.favourites.end());
  return out;
}

// Which letter is likely after `text`, for likelyKey().
class NextLetter {
 public:
  NextLetter(const Model& model, std::string_view text) : model(model) {
    std::string latin;
    // The last two letters take at most four bytes. Cut characters are skipped.
    text = text.substr(text.size() > 4 ? text.size() - 4 : 0);
    while (!text.empty() && (static_cast<uint8_t>(text[0]) & 0xC0) == 0x80) text.remove_prefix(1);
    if (!toLatin(text, latin)) return;
    for (const char c : latin) {
      a = b;
      b = code(static_cast<uint8_t>(c));
      if (!b) a = 0;
    }
  }
  int operator()(int value) const {
    if (value != ' ' && (value < 'A' || value > 'z' || !code(static_cast<uint8_t>(value)))) return -1;
    return model.letterCost(a, b, code(static_cast<uint8_t>(value)));
  }

 private:
  static int code(uint8_t c) {
    const char f = foldLetter(c);
    return f >= 'a' && f <= 'z' ? f - 'a' + 1 : 0;
  }
  const Model& model;
  int a = 0;
  int b = 0;
};

// Follows the words of one text field. After each finished word it picks the
// likeliest sentence, so a later word can still repair an earlier one.
class Corrector {
 public:
  static constexpr int BEFORE_SAVING = 24;
  static constexpr size_t CANDIDATES = 8;
  static constexpr size_t BEAM = 12;
  static constexpr size_t WINDOW = 6;  // words that may still change

  struct Word {
    std::string typed;   // Latin-1, as entered
    std::string shown;   // Latin-1, as in the text now
    bool fixed = false;  // never replace: taken from a suggestion, undone or saved before
    bool searched = false;
    std::vector<Candidate> candidates;
  };

  // Text that is already there, such as a saved title or an undone correction, stays as it is.
  void begin(std::string_view text) {
    sync(text);
    for (auto& w : words) fix(w);
  }

  // The last word of `text` came from a suggestion or was restored: leave it alone.
  void fixLast(std::string_view text) {
    sync(text);
    if (!words.empty()) fix(words.back());
  }

  // Another language: judge the recent words again, from what was typed.
  void languageChanged() {
    for (auto& w : words) w.searched = false, w.candidates.clear();
  }

  // Call when the last word of `text` is finished. Returns the corrected text.
  // `caution` holds back changes to the last word that nobody will see before saving.
  std::string finish(const Model& model, const std::string& text, const Vocabulary& vocabulary, int caution = 0) {
    if (!sync(text) || words.empty()) return text;
    const size_t first = words.size() > WINDOW ? words.size() - WINDOW : 0;
    std::vector<Path> beam{Path{}};
    beam[0].context = before(model, first);
    for (size_t i = first; i < words.size(); ++i) {
      auto& w = words[i];
      if (opens[i])
        for (auto& path : beam) path.context = {Model::UNKNOWN, model.start()};
      if (!w.searched) prepare(model, w, i, vocabulary);
      std::vector<Path> next;
      for (const auto& path : beam) {
        for (size_t c = 0; c < w.candidates.size(); ++c) {
          Path p = path;
          const auto& candidate = w.candidates[c];
          if (i + 1 == words.size() && c + 1 < w.candidates.size() && candidate.channel > 0) p.cost += caution;
          p.cost +=
              candidate.channel +
              (candidate.id < 0 ? candidate.score : model.languageCost(path.context, candidate.id, candidate.score));
          p.choice[i - first] = static_cast<uint8_t>(c);
          p.context = {path.context.last, candidate.id};
          next.push_back(p);
        }
      }
      const size_t kept = std::min(BEAM, next.size());
      std::partial_sort(next.begin(), next.begin() + kept, next.end(),
                        [](const Path& a, const Path& b) { return a.cost < b.cost; });
      next.resize(kept);
      beam = std::move(next);
    }
    std::string latin;
    toLatin(text, latin);
    for (size_t i = words.size(); i-- > first;) {
      auto& w = words[i];
      const auto& choice = w.candidates[beam[0].choice[i - first]].text;
      if (choice == w.shown) continue;
      latin.replace(starts[i], w.shown.size(), choice);
      w.shown = choice;
    }
    return toUtf8(latin);
  }

  // Context for the word that starts after `text`.
  Model::Context contextAfter(const Model& model, std::string_view text) {
    if (!sync(text)) return {};
    if (words.empty() || endsSentence) return {Model::UNKNOWN, model.start()};
    return before(model, words.size());
  }

  static size_t wordStart(std::string_view text) {
    size_t start = text.size();
    while (start && inWord(static_cast<uint8_t>(text[start - 1]), true)) --start;
    return start;
  }

  // `text` after tapping the suggestion `word`.
  static std::string accept(std::string text, std::string_view word) {
    const size_t start = wordStart(text);
    const bool glued =
        start && start == text.size() && std::string_view(".,!?:;").find(text.back()) != std::string_view::npos;
    text.replace(start, std::string::npos, glued ? " " : "");
    return text.append(word);
  }

  // Up to two words to offer after `text`, in UTF-8. They replace it from wordStart().
  static std::vector<std::string> suggest(const Model& model, std::string_view text, const Vocabulary& vocabulary) {
    std::vector<std::string> out;
    const size_t start = wordStart(text);
    std::string typed;
    if (!toLatin(text.substr(start), typed) || !plain(typed)) return out;
    Corrector before;
    const auto context = before.contextAfter(model, text.substr(0, start));
    for (const auto& c : model.search(typed, context, 4, true, vocabulary)) {
      auto word = toUtf8(matchCase(typed, c.text));
      if (word != text.substr(start) && std::find(out.begin(), out.end(), word) == out.end() && out.size() < 2)
        out.push_back(std::move(word));
    }
    return out;
  }

  // Put the case of the typed letters on a dictionary word.
  static std::string matchCase(std::string_view typed, std::string word) {
    size_t upper = 0;
    size_t letterCount = 0;
    for (const char c : typed) {
      const auto u = static_cast<uint8_t>(c);
      const bool letter = foldLetter(u) >= 'a' && foldLetter(u) <= 'z';
      letterCount += letter;
      upper += letter && isUpper(u);
    }
    if (!upper || !isUpper(static_cast<uint8_t>(typed[0]))) return word;
    const size_t count = upper > 1 && upper == letterCount ? word.size() : 1;
    for (size_t i = 0; i < count && i < word.size(); ++i) word[i] = upperLetter(word[i]);
    return word;
  }

  std::vector<Word> words;

 private:
  static void fix(Word& w) {
    w.fixed = true;
    w.searched = false;  // drop what an earlier check would replace it with
    w.candidates.clear();
  }
  struct Path {
    int cost = 0;
    Model::Context context;
    uint8_t choice[WINDOW] = {};
  };
  static bool isUpper(uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE); }
  static bool plain(std::string_view word) {
    return std::all_of(word.begin(), word.end(), [](char c) {
      const char f = foldLetter(static_cast<uint8_t>(c));
      return (f >= 'a' && f <= 'z') || f == '\'' || f == '-';
    });
  }
  static bool inWord(uint8_t c, bool utf8 = false) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '\'' || c == '-' ||
           c == '@' || c == '_' || c == '/' || c >= (utf8 ? 0x80 : 0xC0);
  }
  static std::string lowered(std::string word) {
    for (auto& c : word)
      if (isUpper(static_cast<uint8_t>(c))) c = static_cast<char>(c + 32);
    return word;
  }

  Model::Context before(const Model& model, size_t index) const {
    Model::Context c{Model::UNKNOWN, model.start()};
    for (size_t i = index > 2 ? index - 2 : 0; i < index; ++i) {
      if (opens[i]) c = {Model::UNKNOWN, model.start()};
      c = {c.last, identify(model, words[i].shown)};
    }
    return c;
  }
  static int32_t identify(const Model& model, const std::string& word) {
    const int32_t id = model.find(word);
    return id >= 0 ? id : model.find(lowered(word));
  }

  static constexpr int COMMON = 95;  // rarer words are too often a slip that happens to exist
  // German joins words freely: "neustarten", "Vermieterbrief", "Geburtstagskarte".
  static bool compound(const Model& model, std::string_view word) {
    if (!plain(word)) return false;
    const auto known = [&](std::string part) {
      const auto common = [&](int32_t id) { return id >= 0 && model.wordCost(id, {}) <= COMMON; };
      if (common(identify(model, part))) return true;
      const auto u = static_cast<uint8_t>(part[0]);
      if (isUpper(u) || !((u >= 'a' && u <= 'z') || u >= 0xE0)) return false;
      part[0] = static_cast<char>(u - 32);
      return common(model.find(part));
    };
    for (size_t i = 3; i + 4 <= word.size(); ++i) {
      if (!known(std::string(word.substr(i)))) continue;
      if (known(std::string(word.substr(0, i))) ||
          (i > 4 && word[i - 1] == 's' && known(std::string(word.substr(0, i - 1)))))
        return true;
    }
    return false;
  }

  // Match the words in the text with the known ones, from both ends: an edit in the
  // middle must not touch what is known about the words around it.
  bool sync(std::string_view text) {
    std::string latin;
    if (!toLatin(text, latin)) return false;
    starts.clear();
    opens.clear();
    endsSentence = true;
    std::vector<std::string> found;
    for (size_t i = 0; i < latin.size();) {
      const auto c = static_cast<uint8_t>(latin[i]);
      if (!inWord(c)) {
        if (c == '.' || c == '!' || c == '?' || c == ':' || c == ';' || c == '\n') endsSentence = true;
        ++i;
        continue;
      }
      size_t end = i;
      // Web addresses and "z.B" are one word.
      while (end < latin.size() &&
             (inWord(static_cast<uint8_t>(latin[end])) ||
              (latin[end] == '.' && end + 1 < latin.size() && inWord(static_cast<uint8_t>(latin[end + 1])))))
        ++end;
      found.push_back(latin.substr(i, end - i));
      starts.push_back(i);
      opens.push_back(endsSentence);
      endsSentence = false;
      i = end;
    }
    const size_t shorter = std::min(found.size(), words.size());
    size_t head = 0;
    while (head < shorter && words[head].shown == found[head]) ++head;
    size_t tail = 0;
    while (tail < shorter - head && words[words.size() - 1 - tail].shown == found[found.size() - 1 - tail]) ++tail;
    words.erase(words.begin() + head, words.end() - tail);
    words.insert(words.begin() + head, found.size() - head - tail, Word{});
    for (size_t i = head; i < found.size() - tail; ++i) words[i].typed = words[i].shown = found[i];
    return true;
  }

  // Candidate::score holds the dictionary cost here, or the whole cost of an unknown word.
  void prepare(const Model& model, Word& w, size_t index, const Vocabulary& vocabulary) const {
    w.searched = true;
    // Capitals inside a word are deliberate.
    const bool mixed =
        std::any_of(w.typed.begin() + 1, w.typed.end(), [](char c) { return isUpper(static_cast<uint8_t>(c)); }) &&
        std::any_of(w.typed.begin(), w.typed.end(), [](char c) { return c != upperLetter(c); });
    if (!mixed && !w.fixed && plain(w.typed) && w.typed.size() <= MAX_WORD) {
      w.candidates = model.search(w.typed, before(model, index), CANDIDATES, false, vocabulary);
      for (auto& c : w.candidates) {
        c.score = c.id < 0 ? Model::LEARNED : model.wordCost(c.id, vocabulary);
        c.text = matchCase(w.typed, c.text);
        // Only case, umlauts or an apostrophe differ: every typed letter was right.
        if (c.channel < model.costs.nearKey * 7 / 10) c.channel -= model.costs.keep;
      }
    }
    // One letter says too little about a longer word.
    if (w.typed.size() == 1) std::erase_if(w.candidates, [](const Candidate& c) { return c.text.size() > 1; });
    // The word as typed. Staying is cheaper than changing.
    const auto& literal = w.fixed ? w.shown : w.typed;
    const int32_t id = identify(model, literal);
    const auto& learned = vocabulary.learned;
    const bool known = id < 0 && std::find(learned.begin(), learned.end(), lowered(literal)) != learned.end();
    std::erase_if(w.candidates, [&](const Candidate& c) { return c.text == literal; });
    Candidate same;
    same.id = id;
    same.channel = -model.costs.keep;
    same.score = id >= 0 ? model.wordCost(id, vocabulary) : known ? Model::LEARNED : model.unknownCost(literal);
    if (id < 0 && !known && compound(model, literal)) same.score = std::min(same.score, Model::COMPOUND);
    same.text = literal;
    w.candidates.push_back(std::move(same));
  }

  std::vector<size_t> starts;
  std::vector<bool> opens;  // the word begins a sentence
  bool endsSentence = true;
};

}  // namespace crossfolio
