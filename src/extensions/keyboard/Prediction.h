#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace crossfolio {
enum class Language { German, English };

// Keep the small task vocabulary in flash, in suggestion order. No per-key
// allocation, SD access, user history or background work.
inline constexpr const char* GERMAN[] = {
    "heute",      "holen",      "hallo",       "helfen",       "morgen",      "montag",     "mittwoch",    "müll",
    "milch",      "miete",      "anrufen",     "antworten",    "antrag",      "anmeldung",  "anmelden",    "angebot",
    "abholen",    "abgeben",    "absagen",     "abschicken",   "abend",       "arbeit",     "arzt",        "apotheke",
    "anfangen",   "aufgabe",    "aufräumen",   "ausschalten",  "bestellen",   "bezahlen",   "besorgen",    "besuchen",
    "besprechen", "bescheid",   "bericht",     "bestätigen",   "bearbeiten",  "buchen",     "buch",        "bücher",
    "büro",       "brief",      "brot",        "bahn",         "bank",        "blumen",     "dienstag",    "donnerstag",
    "drucken",    "danke",      "dokumente",   "datei",        "denken",      "durchlesen", "einkaufen",   "einkauf",
    "einladen",   "eintragen",  "einpacken",   "einreichen",   "essen",       "erledigen",  "erinnern",    "erstellen",
    "email",      "freitag",    "fragen",      "fahren",       "fertig",      "frühstück",  "familie",     "fahrrad",
    "flüge",      "für",        "geburtstag",  "geschenk",     "gehen",       "geld",       "gemüse",      "gießen",
    "getränke",   "geschäft",   "haus",        "hund",         "heizung",     "handy",      "informieren", "januar",
    "kaufen",     "kaffee",     "kochen",      "kinder",       "kündigen",    "klären",     "kalender",    "küche",
    "lesen",      "lernen",     "liste",       "laufen",       "liefern",     "machen",     "mail",        "meeting",
    "mitbringen", "mitnehmen",  "melden",      "nachricht",    "nachfragen",  "nachmittag", "nächste",     "notizen",
    "nummer",     "öffnen",     "online",      "organisieren", "paket",       "planen",     "projekt",     "prüfen",
    "post",       "putzen",     "pflanzen",    "papier",       "passwort",    "rechnung",   "reservieren", "reparieren",
    "reise",      "rufen",      "rückgabe",    "rückruf",      "schreiben",   "schicken",   "schlüssel",   "schule",
    "samstag",    "sonntag",    "senden",      "suchen",       "sparen",      "später",     "sport",       "steuer",
    "termin",     "treffen",    "telefon",     "ticket",       "training",    "tanken",     "überweisen",  "überprüfen",
    "unterlagen", "urlaub",     "vereinbaren", "verschieben",  "vorbereiten", "vertrag",    "versenden",   "verlängern",
    "woche",      "wochenende", "wohnung",     "wasser",       "waschen",     "wäsche",     "wecker",      "wechseln",
    "warten",     "zahlen",     "zeitung",     "zurück",       "zug"};
inline constexpr const char* ENGLISH[] = {
    "hello",     "help",      "health",   "home",        "house",     "hotel",     "today",   "tomorrow",
    "tonight",   "tuesday",   "thursday", "appointment", "arrange",   "ask",       "apply",   "application",
    "answer",    "address",   "add",      "account",     "after",     "afternoon", "buy",     "book",
    "bring",     "birthday",  "bread",    "breakfast",   "bank",      "bike",      "bills",   "books",
    "budget",    "call",      "cancel",   "check",       "clean",     "collect",   "confirm", "coffee",
    "change",    "contact",   "calendar", "cook",        "doctor",    "delivery",  "dinner",  "dentist",
    "documents", "drive",     "download", "draft",       "email",     "exercise",  "evening", "event",
    "finish",    "follow",    "friday",   "friends",     "flight",    "family",    "find",    "flowers",
    "file",      "fix",       "food",     "feedback",    "groceries", "gym",       "gift",    "garden",
    "grocery",   "insurance", "invoice",  "january",     "keys",      "kitchen",   "kids",    "lunch",
    "laundry",   "list",      "leave",    "library",     "letter",    "meeting",   "monday",  "milk",
    "message",   "morning",   "make",     "money",       "notes",     "next",      "night",   "office",
    "order",     "online",    "organize", "open",        "pick",      "pay",       "payment", "prepare",
    "project",   "plan",      "phone",    "parcel",      "package",   "plants",    "print",   "proposal",
    "read",      "review",    "reply",    "report",      "return",    "reminder",  "reserve", "renew",
    "repair",    "rent",      "run",      "send",        "saturday",  "sunday",    "shop",    "shopping",
    "schedule",  "school",    "submit",   "study",       "start",     "setup",     "share",   "sign",
    "sleep",     "tickets",   "train",    "travel",      "task",      "take",      "time",    "team",
    "test",      "update",    "upload",   "visit",       "vacation",  "work",      "weekend", "week",
    "wednesday", "write",     "water",    "wash",        "walk",      "watch",     "with",    "yesterday"};

struct Matches {
  const char* words[2]{};
  uint8_t ids[2]{};
  size_t typed = 0;
  char next = 0;
};

inline char lower(std::string_view prefix, size_t i) {
  const auto c = static_cast<uint8_t>(prefix[i]);
  if (i && static_cast<uint8_t>(prefix[i - 1]) == 0xc3 && (c == 0x84 || c == 0x96 || c == 0x9c))
    return static_cast<char>(c + 32);
  return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

inline Matches predict(std::string_view text, Language language) {
  Matches result;
  const auto prefix = text.substr(text.find_last_of(" \t\n,;:(") + 1);
  if (prefix.empty() || prefix.size() > 20) return result;
  result.typed = prefix.size();
  const auto scan = [&](const auto& words) {
    static_assert(sizeof(words) / sizeof(words[0]) < 256);
    uint8_t id = 0;
    for (const char* word : words) {
      ++id;
      size_t i = 0;
      while (i < prefix.size() && word[i] && word[i] == lower(prefix, i)) ++i;
      if (i != prefix.size() || !word[i]) continue;
      const size_t j = result.words[0] ? 1 : 0;
      result.words[j] = word;
      result.ids[j] = id;
      if (j) break;
    }
  };
  if (language == Language::German)
    scan(GERMAN);
  else
    scan(ENGLISH);
  if (result.words[0] && prefix.size() >= 2) {
    const char first = result.words[0][prefix.size()];
    if (first >= 'a' && first <= 'z' && (!result.words[1] || first == result.words[1][prefix.size()]))
      result.next = first;
  }
  return result;
}

// Only move a short tap at the shared edge of two letter keys. Never
// reinterpret punctuation, control keys, umlauts, long presses or key centers.
template <class Key>
int16_t resolveTap(const Key* keys, size_t count, int16_t original, int x, int y, char next, int gap = 0) {
  if (!next || original < 'a' || original > 'z' || next == original) return original;
  const Key* hit = nullptr;
  const Key* neighbor = nullptr;
  for (size_t i = 0; i < count; ++i) {
    if (keys[i].value == original) hit = &keys[i];
    if (keys[i].value == next) neighbor = &keys[i];
  }
  if (!hit || !neighbor || !hit->rect.contains(x, y)) return original;
  const auto& a = hit->rect;
  const auto& b = neighbor->rect;
  if (a.y != b.y || b.width <= 0) return original;
  const int margin = a.width / 8;
  if (b.x > a.x && b.x - a.right() <= gap && a.right() - x <= margin) return next;
  if (b.x < a.x && a.x - b.right() <= gap && x - a.x < margin) return next;
  return original;
}
}  // namespace crossfolio
