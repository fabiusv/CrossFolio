#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "History.h"

namespace crossfolio {

// Keep the small task vocabulary in flash, in suggestion order. No per-key
// allocation, storage access or background work.
inline constexpr const char* GERMAN[] = {
    "heute",       "holen",         "hallo",        "helfen",       "morgen",        "montag",        "mittwoch",
    "müll",        "milch",         "miete",        "anrufen",      "antworten",     "antrag",        "anmeldung",
    "anmelden",    "angebot",       "abholen",      "abgeben",      "absagen",       "abschicken",    "abend",
    "arbeit",      "arzt",          "apotheke",     "anfangen",     "aufgabe",       "aufräumen",     "ausschalten",
    "bestellen",   "bezahlen",      "besorgen",     "besuchen",     "besprechen",    "bescheid",      "bericht",
    "bestätigen",  "bearbeiten",    "buchen",       "buch",         "bücher",        "büro",          "brief",
    "brot",        "bahn",          "bank",         "blumen",       "dienstag",      "donnerstag",    "drucken",
    "danke",       "dokumente",     "datei",        "denken",       "durchlesen",    "einkaufen",     "einkauf",
    "einladen",    "eintragen",     "einpacken",    "einreichen",   "essen",         "erledigen",     "erinnern",
    "erstellen",   "email",         "freitag",      "fragen",       "fahren",        "fertig",        "frühstück",
    "familie",     "fahrrad",       "flüge",        "für",          "geburtstag",    "geschenk",      "gehen",
    "geld",        "gemüse",        "gießen",       "getränke",     "geschäft",      "haus",          "hund",
    "heizung",     "handy",         "informieren",  "januar",       "kaufen",        "kaffee",        "kochen",
    "kinder",      "kündigen",      "klären",       "kalender",     "küche",         "lesen",         "lernen",
    "liste",       "laufen",        "liefern",      "machen",       "mail",          "meeting",       "mitbringen",
    "mitnehmen",   "melden",        "nachricht",    "nachfragen",   "nachmittag",    "nächste",       "notizen",
    "nummer",      "öffnen",        "online",       "organisieren", "paket",         "planen",        "projekt",
    "prüfen",      "post",          "putzen",       "pflanzen",     "papier",        "passwort",      "rechnung",
    "reservieren", "reparieren",    "reise",        "rufen",        "rückgabe",      "rückruf",       "schreiben",
    "schicken",    "schlüssel",     "schule",       "samstag",      "sonntag",       "senden",        "suchen",
    "sparen",      "später",        "sport",        "steuer",       "termin",        "treffen",       "telefon",
    "ticket",      "training",      "tanken",       "überweisen",   "überprüfen",    "unterlagen",    "urlaub",
    "vereinbaren", "verschieben",   "vorbereiten",  "vertrag",      "versenden",     "verlängern",    "woche",
    "wochenende",  "wohnung",       "wasser",       "waschen",      "wäsche",        "wecker",        "wechseln",
    "warten",      "zahlen",        "zeitung",      "zurück",       "zug",           "abstimmen",     "abonnieren",
    "ausfüllen",   "ausdrucken",    "ausleihen",    "abfahrt",      "bahnhof",       "bäckerei",      "bibliothek",
    "besorgungen", "bewerbung",     "besprechung",  "bestellung",   "einkaufsliste", "erinnerung",    "einladung",
    "fenster",     "fertigstellen", "gebühren",     "impfung",      "jahrestag",     "kontrollieren", "krankenkasse",
    "kündigung",   "laden",         "leihen",       "medikamente",  "nachbestellen", "notieren",      "plan",
    "quittung",    "rezept",        "spazieren",    "theater",      "überweisung",   "vorlesen",      "werkstatt",
    "zahnarzt",    "zimmer",        "zurückbringen"};
inline constexpr const char* ENGLISH[] = {
    "hello",     "help",      "health",      "home",        "house",     "hotel",        "today",    "tomorrow",
    "tonight",   "tuesday",   "thursday",    "appointment", "arrange",   "ask",          "apply",    "application",
    "answer",    "address",   "add",         "account",     "after",     "afternoon",    "buy",      "book",
    "bring",     "birthday",  "bread",       "breakfast",   "bank",      "bike",         "bills",    "books",
    "budget",    "call",      "cancel",      "check",       "clean",     "collect",      "confirm",  "coffee",
    "change",    "contact",   "calendar",    "cook",        "doctor",    "delivery",     "dinner",   "dentist",
    "documents", "drive",     "download",    "draft",       "email",     "exercise",     "evening",  "event",
    "finish",    "follow",    "friday",      "friends",     "flight",    "family",       "find",     "flowers",
    "file",      "fix",       "food",        "feedback",    "groceries", "gym",          "gift",     "garden",
    "grocery",   "insurance", "invoice",     "january",     "keys",      "kitchen",      "kids",     "lunch",
    "laundry",   "list",      "leave",       "library",     "letter",    "meeting",      "monday",   "milk",
    "message",   "morning",   "make",        "money",       "notes",     "next",         "night",    "office",
    "order",     "online",    "organize",    "open",        "pick",      "pay",          "payment",  "prepare",
    "project",   "plan",      "phone",       "parcel",      "package",   "plants",       "print",    "proposal",
    "read",      "review",    "reply",       "report",      "return",    "reminder",     "reserve",  "renew",
    "repair",    "rent",      "run",         "send",        "saturday",  "sunday",       "shop",     "shopping",
    "schedule",  "school",    "submit",      "study",       "start",     "setup",        "share",    "sign",
    "sleep",     "tickets",   "train",       "travel",      "task",      "take",         "time",     "team",
    "test",      "update",    "upload",      "visit",       "vacation",  "work",         "weekend",  "week",
    "wednesday", "write",     "water",       "wash",        "walk",      "watch",        "with",     "yesterday",
    "arrive",    "attend",    "backup",      "balance",     "battery",   "bedtime",      "booking",  "borrow",
    "cancelled", "charger",   "cleaning",    "clothes",     "concert",   "conference",   "cookbook", "deadline",
    "deposit",   "discuss",   "electricity", "forms",       "garage",    "homework",     "hospital", "interview",
    "medicine",  "monthly",   "packing",     "paperwork",   "pickup",    "prescription", "purchase", "reading",
    "receipt",   "recycle",   "register",    "reservation", "service",   "station",      "supplies", "transfer",
    "wedding",   "weekly",    "workout"};

struct Matches {
  const char* words[2]{};
  uint8_t ids[2]{};
  size_t typed = 0;
  char next = 0;
};

inline Matches predict(std::string_view text, Language language, const History* history = nullptr) {
  Matches result;
  const auto prefix = text.substr(text.find_last_of(" \t\n,;:(") + 1);
  if (prefix.empty() || prefix.size() > History::MAX_BYTES) return result;
  result.typed = prefix.size();
  char folded[History::MAX_BYTES];
  for (size_t i = 0; i < prefix.size(); ++i) folded[i] = lower(prefix, i);
  const auto consider = [&](const char* word, uint8_t id) {
    size_t i = 0;
    while (i < prefix.size() && word[i] == folded[i] && word[i]) ++i;
    if (i != prefix.size() || !word[i]) return;
    if (!result.words[0]) {
      result.words[0] = word;
      result.ids[0] = id;
      if (i >= 2 && word[i] >= 'a' && word[i] <= 'z') result.next = word[i];
      return;
    }
    if (!result.words[1] && std::strcmp(result.words[0], word) != 0) {
      result.words[1] = word;
      result.ids[1] = id;
    }
    // A third completion may disagree even when both displayed ones agree.
    if (result.next != word[i]) result.next = 0;
  };
  if (history && prefix.size() >= 2) {
    for (size_t i = 0; i < History::CAPACITY; ++i) {
      const auto& entry = history->entries[i];
      if (entry.uses < 2) break;
      if (entry.language == language) consider(entry.word, 255 - i);
      if (result.words[1] && !result.next) return result;
    }
  }
  const auto scan = [&](const auto& words) {
    static_assert(sizeof(words) / sizeof(words[0]) + History::CAPACITY <= 255);
    uint8_t id = 0;
    for (const char* word : words) {
      consider(word, ++id);
      if (result.words[1] && !result.next) break;
    }
  };
  if (language == Language::German)
    scan(GERMAN);
  else
    scan(ENGLISH);
  return result;
}

// The SDK publishes keys in row order. Route a release through its normal
// hit test, preserving long-press suppression, controls and non-letter rows.
template <class Key>
int letterTapX(const Key* keys, size_t count, int x, int y, char next, int gap) {
  for (size_t i = 1; i < count; ++i) {
    const auto& left = keys[i - 1];
    const auto& right = keys[i];
    const auto& a = left.rect;
    const auto& b = right.rect;
    if (x < a.right() - a.width / 8 || x >= b.x + b.width / 8) continue;
    if (a.y != b.y || b.x < a.right() || b.x - a.right() > gap || !a.contains(a.x, y) || !b.contains(b.x, y)) continue;
    if (left.value < 'a' || left.value > 'z' || right.value < 'a' || right.value > 'z') continue;
    if (left.value == next) return a.right() - 1;
    if (right.value == next) return b.x;
    if (x >= a.right() && x < b.x) return x - a.right() < b.x - x ? a.right() - 1 : b.x;
    return x;
  }
  return x;
}
}  // namespace crossfolio
