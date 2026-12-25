#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

// Typing model: which word was meant, given the touched keys and the two words
// before it. The data is memory-mapped flash (see build_model.py). All
// costs are negative log probabilities in steps of 1/8, lower is more likely.
namespace crossfolio {

constexpr size_t MAX_WORD = 23;  // letters

// Tuned on sentences kept out of the model (build_model.py --holdout) with simulated slips.
struct Costs {
  int nearKey = 15;       // the key beside the intended one
  int farKey = 52;        // any other key
  int extra = 40;         // a letter too many
  int repeated = 18;      // a letter doubled, or a double letter typed once
  int missing = 38;       // a tap that got lost
  int swapped = 26;       // two letters in the wrong order
  int accent = 3;         // plain letter for an umlaut, or a missing apostrophe
  int remaining = 1;      // each letter a suggestion adds
  float strange = 0.5F;   // how much an unlikely row of letters speaks against an unknown word
  int unknown = 68;       // the typed word is not in the dictionary, plus its letters
  int keep = 42;          // how much better a replacement must be than the typed word
  float context = 0.75F;  // weight of the language model against the touched keys
};

inline char foldLetter(uint8_t c) {
  if (c >= 'A' && c <= 'Z') return static_cast<char>(c + 32);
  if (c < 0xC0) return static_cast<char>(c);
  constexpr char LATIN[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
  return LATIN[c - 0xC0];
}

// Latin-1 keeps one byte per letter. Returns false for text the model cannot hold.
inline bool toLatin(std::string_view text, std::string& out) {
  out.clear();
  for (size_t i = 0; i < text.size(); ++i) {
    const auto c = static_cast<uint8_t>(text[i]);
    if (c < 0x80) {
      out += static_cast<char>(c);
    } else if ((c == 0xC2 || c == 0xC3) && i + 1 < text.size()) {
      out += static_cast<char>((c << 6) | (static_cast<uint8_t>(text[++i]) & 0x3F));
    } else {
      return false;
    }
  }
  return true;
}

inline std::string toUtf8(std::string_view latin) {
  std::string out;
  for (const char letter : latin) {
    const auto c = static_cast<uint8_t>(letter);
    if (c < 0x80) {
      out += letter;
    } else {
      out += static_cast<char>(0xC0 | (c >> 6));
      out += static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  return out;
}

// What the app that opened the keyboard is likely to need.
struct Vocabulary {
  bool tasks = false;                // favour words for task titles
  std::vector<std::string> learned;  // Latin-1, only words the dictionary lacks
  std::vector<uint32_t> favourites;  // learned dictionary words, sorted
};

struct Candidate {
  int32_t id = -1;      // -1: not in the dictionary
  int channel = 0;      // cost of the slips
  int score = 1 << 20;  // channel plus language model
  std::string text;     // Latin-1
};

class Model {
 public:
  static constexpr int32_t UNKNOWN = -1;
  static constexpr int NONE = 255;

  bool open(const uint8_t* data) {
    uint32_t header[15];
    memcpy(header, data, sizeof(header));
    if (memcmp(data, "CFK2", 4) != 0) return false;
    wordCount = header[1];
    contextCount = header[2];
    const auto at = [&](int i) { return data + header[4 + i]; };
    const auto words32 = [&](int i) { return reinterpret_cast<const uint32_t*>(at(i)); };
    blocks = words32(0);
    text = at(1);
    pairStart = words32(2);
    pairs = words32(3);
    pairRest = at(4);
    tripleContext = words32(5);
    tripleStart = words32(6);
    triples = words32(7);
    tripleRest = at(8);
    letters = at(9);
    taskCount = *words32(10);
    taskWords = words32(10) + 1;
    for (int i = 0; i < 256; ++i) probability[i] = std::exp(-i / 8.0F);
    setCosts({});
    return true;
  }

  // The search reads the whole word list. Give it a copy in faster memory.
  size_t wordListSize() const { return reinterpret_cast<const uint8_t*>(pairStart) - text; }
  void moveWordList(uint8_t* copy) {
    memcpy(copy, text, wordListSize());
    text = copy;
  }

  void setCosts(const Costs& value) {
    costs = value;
    // Rows of the Picco keyboard in key widths. A row is taller than a key is
    // wide, but fingers miss the row just as often.
    constexpr const char* ROWS[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    constexpr float START[] = {0, 0.5F, 1.5F};
    float x[26], y[26];
    for (int r = 0; r < 3; ++r)
      for (int i = 0; ROWS[r][i]; ++i) x[ROWS[r][i] - 'a'] = START[r] + i, y[ROWS[r][i] - 'a'] = r;
    for (int a = 0; a < 26; ++a)
      for (int b = 0; b < 26; ++b) {
        const float d = (x[a] - x[b]) * (x[a] - x[b]) + (y[a] - y[b]) * (y[a] - y[b]);
        slip[a][b] =
            a == b ? 0 : static_cast<uint8_t>(std::min<float>(costs.farKey, costs.nearKey * (0.4F + 0.6F * d)));
      }
  }

  int32_t start() const { return static_cast<int32_t>(wordCount); }

  // Two words of context. `after` lists what follows them, sorted by word.
  struct Context {
    int32_t before = UNKNOWN;
    int32_t last = UNKNOWN;
  };

  // Cost of a word after a context, with the dictionary cost of the word itself.
  int languageCost(const Context& context, int32_t id, int wordCost) const {
    Following f = following(context);
    return f.cost(*this, id, wordCost, true);
  }

  int wordCost(int32_t id, const Vocabulary& vocabulary) const {
    int cost = NONE;
    walk(id, [&](const std::string&, int c) { cost = c; });
    const auto& own = vocabulary.favourites;
    const auto word = static_cast<uint32_t>(id);
    if (std::binary_search(own.begin(), own.end(), word)) return std::min(cost, LEARNED);
    if (vocabulary.tasks && std::binary_search(taskWords, taskWords + taskCount, word))
      return std::min(cost, TASK_WORD);
    return cost;
  }

  // Exact lookup of a Latin-1 word.
  int32_t find(std::string_view word) const {
    uint32_t low = 0, high = blockCount();
    while (high - low > 1) {
      const uint32_t middle = (low + high) / 2;
      const uint8_t* p = text + blocks[middle];
      if (std::string_view(reinterpret_cast<const char*>(p + 3), p[1]) <= word)
        low = middle;
      else
        high = middle;
    }
    std::string current;
    const uint8_t* p = text + blocks[low];
    for (uint32_t id = low * BLOCK; id < std::min(wordCount, (low + 1) * BLOCK); ++id) {
      current.resize(p[0]);
      current.append(reinterpret_cast<const char*>(p + 3), p[1]);
      if (current == word) return static_cast<int32_t>(id);
      p += 3 + p[1];
    }
    return UNKNOWN;
  }

  // How badly letter `c` fits after `a` and `b`. 1 to 26, or 0 for the end or start of a word.
  int letterCost(int a, int b, int c) const { return letters[(a * 27 + b) * 27 + c]; }

  int unknownCost(std::string_view word) const {
    int a = 0, b = 0, total = 0;
    for (size_t i = 0; i <= word.size(); ++i) {
      const char c = i < word.size() ? foldLetter(static_cast<uint8_t>(word[i])) : '`';
      if (c < '`' || c > 'z') continue;
      const int code = c - '`';
      total += letterCost(a, b, code);
      a = b;
      b = code;
    }
    return costs.unknown + static_cast<int>(static_cast<float>(total) * costs.strange);
  }

  // The best words for `typed` (Latin-1), best first. With `complete` a word may
  // go on after the typed letters. An empty `typed` asks for the next word.
  std::vector<Candidate> search(std::string_view typed, const Context& context, size_t limit, bool complete,
                                const Vocabulary& vocabulary) const {
    if (typed.size() > MAX_WORD) return {};
    if (typed.empty()) return complete ? nextWords(context, limit) : std::vector<Candidate>{};
    int widest = 15 * static_cast<int>(typed.size()) + 20;
    // Two letters are too few to doubt them freely.
    if (complete)
      widest = std::min(widest, costs.nearKey * std::max(0, static_cast<int>(typed.size()) - 2) + 2 * costs.accent);
    // Look for close matches first. Most words end there, and otherwise what was
    // found limits how far the full search has to go.
    const int likeliest = following(context).least(*this);
    const int narrow = std::min(widest, 2 * costs.nearKey + 6);
    auto best = scan(typed, context, limit, complete, vocabulary, narrow, likeliest);
    const int needed = std::min(widest, reach(best, limit) - likeliest);
    return needed <= narrow ? best : scan(typed, context, limit, complete, vocabulary, needed, likeliest);
  }

  static constexpr int LEARNED = 40;  // a learned word is as common as the usual verbs
  static constexpr int COMPOUND = 90;
  static constexpr int TASK_WORD = 79;
  static constexpr int SURE_ENOUGH = 32;  // offer a next word from about 1 in 50
  Costs costs;

 private:
  static constexpr uint32_t BLOCK = 32;
  static constexpr uint32_t ID_MASK = (1U << 18) - 1;

  // What the model saw after a context, read alongside the sorted dictionary.
  struct Following {
    const uint32_t* pair = nullptr;
    const uint32_t* pairEnd = nullptr;
    const uint32_t* triple = nullptr;
    const uint32_t* tripleEnd = nullptr;
    float restPair = 1;
    float restTriple = 1;

    static float seen(const Model& m, const uint32_t*& at, const uint32_t* end, uint32_t id, bool jump) {
      if (jump) {
        at = std::lower_bound(at, end, id, [](uint32_t e, uint32_t v) { return (e & ID_MASK) < v; });
      } else {
        while (at != end && (*at & ID_MASK) < id) ++at;
      }
      return at != end && (*at & ID_MASK) == id ? m.probability[(*at >> 18) & 255] : 0;
    }
    // The cost of the likeliest word there can be.
    int least(const Model& m) const {
      const auto top = [&](const uint32_t* at, const uint32_t* end) {
        int cost = NONE;
        for (; at != end; ++at) cost = std::min<int>(cost, (*at >> 18) & 255);
        return cost == NONE ? 0.0F : m.probability[cost];
      };
      constexpr int COMMONEST = 20;
      const float p = top(triple, tripleEnd) + restTriple * (top(pair, pairEnd) + restPair * m.probability[COMMONEST]);
      return std::max(0, static_cast<int>(-std::log(p) * 8 * m.costs.context));
    }
    int cost(const Model& m, int32_t id, int own, bool jump) {
      const float p2 = seen(m, pair, pairEnd, id, jump) + restPair * m.probability[own];
      const float p = seen(m, triple, tripleEnd, id, jump) + restTriple * p2;
      return static_cast<int>(-std::log(p) * 8 * m.costs.context);
    }
  };

  // One row of an edit distance per letter of the dictionary word. Neighbouring
  // words share their first letters, so most rows are reused.
  class Matcher {
   public:
    Matcher(const Model& model, std::string_view typedWord, bool complete)
        : m(model), typed(typedWord), n(typedWord.size()), complete(complete) {
      for (size_t j = 0; j < n; ++j) {
        key[j] = foldLetter(static_cast<uint8_t>(typed[j]));
        upper[j] = isUpper(static_cast<uint8_t>(typed[j]));
        extra[j] = static_cast<uint8_t>(j && key[j] == key[j - 1] ? m.costs.repeated : m.costs.extra);
        row[0][j + 1] = static_cast<uint16_t>(row[0][j] + extra[j]);
        for (int w = 0; w < 26; ++w)
          same[w][j] = static_cast<uint8_t>(key[j] == 'a' + w ? sameCost(j, 'a' + w) : slipCost(key[j], 'a' + w));
      }
      ended[0] = NEVER;
    }

    // Add letter `i` of the word. Returns the least cost any continuation can have.
    int push(const char* word, size_t i) {
      const auto letter = static_cast<uint8_t>(word[i]);
      const char w = foldLetter(letter);
      const char previous = i ? foldLetter(static_cast<uint8_t>(word[i - 1])) : 0;
      const bool mark = w == '\'' || w == '-';
      const int missing = mark ? m.costs.accent : w == previous ? m.costs.repeated : m.costs.missing;
      if (letter < 'a' || letter > 'z') {
        for (size_t j = 0; j < n; ++j) {
          other[j] = static_cast<uint8_t>(key[j] == w ? sameCost(j, letter) : slipCost(key[j], w));
          // "ss" for a sharp s, "ue" for an umlaut
          const bool spelled = letter >= 0x80 && j && key[j] == (letter == 0xDF ? 's' : 'e');
          otherExtra[j] = spelled ? static_cast<uint8_t>(m.costs.accent) : extra[j];
        }
        return fill(i, w, previous, missing, other, otherExtra);
      }
      return fill(i, w, previous, missing, same[letter - 'a'], extra);
    }
    int cost(size_t size) const { return complete ? ended[size] : row[size][n]; }

   private:
    int fill(size_t i, char w, char previous, int missing, const uint8_t* match, const uint8_t* more) {
      const uint16_t* above = row[i];
      uint16_t* now = row[i + 1];
      int left = above[0] + missing;
      int diagonal = above[0];
      int least = left;
      now[0] = static_cast<uint16_t>(left);
      for (size_t j = 0; j < n; ++j) {
        const int up = above[j + 1];
        int cost = std::min({diagonal + match[j], up + missing, left + more[j]});
        if (j && i && key[j] == previous && key[j - 1] == w) cost = std::min(cost, row[i - 1][j - 1] + m.costs.swapped);
        now[j + 1] = static_cast<uint16_t>(cost);
        diagonal = up;
        left = cost;
        least = std::min(least, cost);
      }
      ended[i + 1] = static_cast<uint16_t>(std::min<int>(ended[i] + m.costs.remaining, now[n]));
      return complete ? std::min<int>(least, ended[i + 1]) : least;
    }
    static constexpr uint16_t NEVER = 20000;
    static bool isUpper(uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE); }
    int sameCost(size_t j, uint8_t letter) const {
      const auto t = static_cast<uint8_t>(typed[j]);
      if (t == letter) return 0;
      if (t >= 0x80 && letter < 0x80) return m.costs.nearKey;  // an umlaut was typed on purpose
      return (letter >= 0x80 ? m.costs.accent : 0) + (!upper[j] && isUpper(letter) ? 1 : 0);
    }
    int slipCost(char a, char b) const {
      return a >= 'a' && a <= 'z' && b >= 'a' && b <= 'z' ? m.slip[a - 'a'][b - 'a'] : m.costs.farKey;
    }

    const Model& m;
    std::string_view typed;
    size_t n;
    bool complete;
    char key[MAX_WORD] = {};
    bool upper[MAX_WORD] = {};
    uint8_t extra[MAX_WORD] = {};
    uint8_t same[26][MAX_WORD];  // cost of each typed key for a plain letter
    uint8_t other[MAX_WORD];
    uint8_t otherExtra[MAX_WORD];
    uint16_t row[MAX_WORD + 1][MAX_WORD + 1] = {};
    uint16_t ended[MAX_WORD + 1] = {};
  };

  // The worst score that can still matter: far behind the best word, none can win.
  static int reach(const std::vector<Candidate>& best, size_t limit) {
    constexpr int HOPELESS = 50;
    if (best.empty()) return 1 << 20;
    const int close = best.front().score + HOPELESS;
    return best.size() == limit ? std::min(close, best.back().score) : close;
  }

  // Every word within `bound` slips. No word costs less than `likeliest` besides its slips.
  std::vector<Candidate> scan(std::string_view typed, const Context& context, size_t limit, bool complete,
                              const Vocabulary& vocabulary, int bound, int likeliest) const {
    std::vector<Candidate> best;
    Matcher matcher(*this, typed, complete);
    Following after = following(context);
    const auto offer = [&](int32_t id, std::string_view word, int channel, int score) {
      if (best.size() == limit && score >= best.back().score) return;
      if (best.size() == limit) best.pop_back();
      Candidate c{id, channel, score, std::string(word)};
      best.insert(
          std::upper_bound(best.begin(), best.end(), score, [](int s, const Candidate& o) { return s < o.score; }),
          std::move(c));
      bound = std::min(bound, reach(best, limit) - likeliest);
    };
    char word[MAX_WORD + 1];
    size_t length = 0;
    const uint8_t* p = text;
    const uint32_t* task = taskWords;
    auto favourite = vocabulary.favourites.begin();
    const uint32_t* taskEnd = taskWords + (vocabulary.tasks ? taskCount : 0);
    size_t ready = 0;  // letters of `word` the matcher has seen
    // Half a dozen lost taps in one word are beyond repair.
    const size_t longest = complete ? MAX_WORD : typed.size() + 5;
    size_t cut = MAX_WORD + 1;  // every word sharing more letters than this is hopeless
    const auto sharesCut = [&](const uint8_t* head) { return head[1] > cut && memcmp(head + 3, word, cut + 1) == 0; };
    for (uint32_t id = 0; id < wordCount; ++id) {
      if (id % BLOCK == 0) {
        // The words are sorted: if the next block still starts like a hopeless word, so does all of this one.
        uint32_t block = id / BLOCK;
        while (block + 1 < blockCount() && sharesCut(text + blocks[block + 1])) ++block;
        if (block != id / BLOCK) {
          id = block * BLOCK;
          p = text + blocks[block];
        }
      }
      const uint8_t* entry = p;
      const size_t stored = entry[0];
      const size_t size = stored + entry[1];
      p += 3 + entry[1];
      size_t shared = stored;
      if (id % BLOCK == 0) {  // stored in full: find the shared part again
        const size_t most = std::min({length, size, cut + 1});
        while (shared < most && word[shared] == static_cast<char>(entry[3 + shared])) ++shared;
      }
      if (shared > cut) continue;  // `word` keeps the last word that was not skipped
      for (size_t i = shared; i < size; ++i) word[i] = static_cast<char>(entry[3 + i - stored]);
      length = size;
      int own = entry[2];
      while (task != taskEnd && *task < id) ++task;
      if (task != taskEnd && *task == id) own = std::min(own, TASK_WORD);
      while (favourite != vocabulary.favourites.end() && *favourite < id) ++favourite;
      if (favourite != vocabulary.favourites.end() && *favourite == id) own = std::min(own, LEARNED);
      ready = std::min(ready, shared);
      cut = MAX_WORD + 1;
      if (size > longest) continue;
      while (ready < size && matcher.push(word, ready) <= bound) ++ready;
      if (ready < size) {
        cut = ready;
        continue;
      }
      const int channel = matcher.cost(size);
      if (channel <= bound)
        offer(static_cast<int32_t>(id), std::string_view(word, size), channel,
              channel + after.cost(*this, id, own, false));
    }
    for (const auto& learned : vocabulary.learned) {
      for (size_t i = 0; i < learned.size(); ++i) matcher.push(learned.data(), i);
      const int channel = matcher.cost(learned.size());
      if (channel <= bound) offer(UNKNOWN, learned, channel, channel + LEARNED);
    }
    return best;
  }

  uint32_t blockCount() const { return (wordCount + BLOCK - 1) / BLOCK; }

  template <class Visit>
  void walk(int32_t id, Visit visit) const {
    if (id < 0 || static_cast<uint32_t>(id) >= wordCount) return;
    const uint8_t* p = text + blocks[id / BLOCK];
    std::string word;
    for (uint32_t i = id / BLOCK * BLOCK;; ++i) {
      word.resize(p[0]);
      word.append(reinterpret_cast<const char*>(p + 3), p[1]);
      if (i == static_cast<uint32_t>(id)) return visit(word, p[2]);
      p += 3 + p[1];
    }
  }

  Following following(const Context& context) const {
    Following f;
    if (context.last < 0) return f;
    f.pair = pairs + pairStart[context.last];
    f.pairEnd = pairs + pairStart[context.last + 1];
    f.restPair = probability[pairRest[context.last]];
    if (context.before < 0) return f;
    const uint32_t* first = pairs + pairStart[context.before];
    const uint32_t* end = pairs + pairStart[context.before + 1];
    const auto last = static_cast<uint32_t>(context.last);
    const uint32_t* hit = std::lower_bound(first, end, last, [](uint32_t e, uint32_t v) { return (e & ID_MASK) < v; });
    if (hit == end || (*hit & ID_MASK) != last) return f;
    const auto index = static_cast<uint32_t>(hit - pairs);
    const uint32_t* found = std::lower_bound(tripleContext, tripleContext + contextCount, index);
    if (found == tripleContext + contextCount || *found != index) return f;
    const auto i = found - tripleContext;
    f.triple = triples + tripleStart[i];
    f.tripleEnd = triples + tripleStart[i + 1];
    f.restTriple = probability[tripleRest[i]];
    return f;
  }

  std::vector<Candidate> nextWords(const Context& context, size_t limit) const {
    std::vector<Candidate> best;
    Following f = following(context);
    const bool longer = f.triple != f.tripleEnd;
    for (const uint32_t* p = longer ? f.triple : f.pair; p != (longer ? f.tripleEnd : f.pairEnd); ++p) {
      const int score = (*p >> 18) & 255;
      if (score > SURE_ENOUGH || (best.size() == limit && score >= best.back().score)) continue;
      if (best.size() == limit) best.pop_back();
      Candidate c;
      c.id = static_cast<int32_t>(*p & ID_MASK);
      c.score = score;
      best.insert(
          std::upper_bound(best.begin(), best.end(), score, [](int s, const Candidate& o) { return s < o.score; }), c);
    }
    for (auto& c : best) walk(c.id, [&](const std::string& word, int) { c.text = word; });
    return best;
  }

  uint32_t wordCount = 0;
  uint32_t contextCount = 0;
  const uint32_t* blocks = nullptr;
  const uint8_t* text = nullptr;
  const uint32_t* pairStart = nullptr;
  const uint32_t* pairs = nullptr;
  const uint8_t* pairRest = nullptr;
  const uint32_t* tripleContext = nullptr;
  const uint32_t* tripleStart = nullptr;
  const uint32_t* triples = nullptr;
  const uint8_t* tripleRest = nullptr;
  const uint8_t* letters = nullptr;
  const uint32_t* taskWords = nullptr;
  uint32_t taskCount = 0;
  float probability[256];
  uint8_t slip[26][26];
};

}  // namespace crossfolio
