#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace crossfolio {
enum class Language : uint8_t { German, English };

// Dessen API 1 has no input-purpose flag. New prompts and apps default to private.
inline bool allowsHistory(std::string_view path, std::string_view prompt) {
  return path == "/plugins/crossfolio-todo/app.bin" && (prompt == "Task title" || prompt == "New title");
}

inline char lower(std::string_view word, size_t i) {
  const auto c = static_cast<uint8_t>(word[i]);
  if (i && static_cast<uint8_t>(word[i - 1]) == 0xc3 && (c == 0x84 || c == 0x96 || c == 0x9c))
    return static_cast<char>(c + 32);
  return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

struct History {
  static constexpr size_t CAPACITY = 32;
  static constexpr size_t MAX_BYTES = 20;
  struct Entry {
    char word[MAX_BYTES + 1]{};
    Language language{};
    uint8_t uses = 0;
  };
  Entry entries[CAPACITY]{};

  static bool eligible(std::string_view word) {
    size_t letters = 0;
    for (size_t i = 0; i < word.size(); ++i) {
      ++letters;
      if (word[i] >= 'a' && word[i] <= 'z') continue;
      if (static_cast<uint8_t>(word[i]) != 0xc3 || ++i == word.size()) return false;
      const auto c = static_cast<uint8_t>(word[i]);
      if (c != 0xa4 && c != 0xb6 && c != 0xbc && c != 0x9f) return false;
    }
    // Leave room for wide letters in a portrait suggestion cell.
    return letters >= 3 && letters <= 12;
  }

  bool valid() const {
    uint8_t previous = 255;
    for (const auto& entry : entries) {
      if (entry.uses > previous || entry.word[MAX_BYTES] ||
          (entry.language != Language::German && entry.language != Language::English))
        return false;
      if (entry.uses ? !eligible(entry.word) : entry.word[0] != 0) return false;
      previous = entry.uses;
    }
    return true;
  }

  // Each confirmed title counts at most once per word. Never split email
  // addresses, links or mixed codes into apparently harmless fragments.
  bool learn(std::string_view title, Language language) {
    if (title.size() > 72 || title.find_first_of("@:/\\") != std::string_view::npos) return false;
    bool changed = false;
    bool touched[CAPACITY]{};
    // Refresh existing matches before any eviction, even if a new word
    // occurs first in the title.
    const auto record = [&](std::string_view title, bool existingOnly) {
      while (!title.empty()) {
        auto word = title.substr(0, title.find_first_of(" \t\r\n"));
        title.remove_prefix(word.size() + (word.size() < title.size()));
        if (!word.empty() && std::string_view(".,!?;").find(word.back()) != std::string_view::npos)
          word.remove_suffix(1);
        if (word.empty() || word.size() > MAX_BYTES) continue;
        Entry item{};
        for (size_t i = 0; i < word.size(); ++i) item.word[i] = lower(word, i);
        if (!eligible({item.word, word.size()})) continue;
        item.language = language;
        size_t slot = 0;
        while (slot < CAPACITY && entries[slot].uses &&
               (entries[slot].language != language || std::strcmp(entries[slot].word, item.word)))
          ++slot;
        const bool found = slot < CAPACITY && entries[slot].uses;
        if (found != existingOnly) continue;
        if (slot == CAPACITY) {
          // Evict the least frequent untouched word, oldest first on ties.
          do {
            --slot;
          } while (slot && touched[slot]);
        } else {
          if (touched[slot]) continue;
          item.uses = entries[slot].uses;
        }
        if (item.uses == 255) {
          for (auto& entry : entries) entry.uses = (entry.uses + 1) / 2;
          item.uses = entries[slot].uses;
        }
        ++item.uses;
        // Most frequent first, most recently confirmed first on ties.
        while (slot && item.uses >= entries[slot - 1].uses) {
          entries[slot] = entries[slot - 1];
          touched[slot] = touched[slot - 1];
          --slot;
        }
        while (slot + 1 < CAPACITY && item.uses < entries[slot + 1].uses) {
          entries[slot] = entries[slot + 1];
          touched[slot] = touched[slot + 1];
          ++slot;
        }
        entries[slot] = item;
        touched[slot] = true;
        changed = true;
      }
    };
    record(title, true);
    record(title, false);
    return changed;
  }

  bool load();
  bool save() const;
  static bool clear();
};
static_assert(sizeof(History) == 736);
}  // namespace crossfolio
