#include <BoardConfig.h>

#if FREEINK_DEVICE_PICCO
#include <esp_heap_caps.h>

#include "Corrector.h"
#include "ModelVersion.h"

// Built by build_model.py. The path is relative to the project folder.
#define CROSSFOLIO_EMBED(name, path)                                                                \
  asm(".section .rodata." #name ",\"a\"\n.balign 4\n.global " #name "\n" #name ":\n.incbin \"" path \
      "\"\n.balign 4\n.previous\n");                                                                \
  extern "C" const uint8_t name[]
CROSSFOLIO_EMBED(crossfolio_model_de, "src/extensions/keyboard/de.bin");
CROSSFOLIO_EMBED(crossfolio_model_en, "src/extensions/keyboard/en.bin");

namespace crossfolio {
const Model& modelFor(Language language) {
  static const auto open = [](const uint8_t* data) {
    Model m;
    if (!m.open(data)) abort();
    // Kept until restart. Without it the keyboard only answers more slowly.
    auto* copy = static_cast<uint8_t*>(heap_caps_malloc(m.wordListSize(), MALLOC_CAP_SPIRAM));
    if (copy) m.moveWordList(copy);
    return m;
  };
  static const Model german = open(crossfolio_model_de);
  static const Model english = open(crossfolio_model_en);
  return language == Language::German ? german : english;
}
}  // namespace crossfolio
#endif
