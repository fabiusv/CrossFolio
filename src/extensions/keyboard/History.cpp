#include <BoardConfig.h>

#if FREEINK_DEVICE_PICCO
#include <nvs.h>

#include "History.h"

namespace crossfolio {
namespace {
constexpr char STORE[] = "cf_keyboard";
constexpr char KEY[] = "words_v1";
}  // namespace

bool History::load() {
  nvs_handle_t handle;
  const auto opened = nvs_open(STORE, NVS_READONLY, &handle);
  if (opened == ESP_ERR_NVS_NOT_FOUND) return true;
  if (opened != ESP_OK) return false;
  size_t size = sizeof(*this);
  const auto result = nvs_get_blob(handle, KEY, this, &size);
  nvs_close(handle);
  return result == ESP_ERR_NVS_NOT_FOUND || (result == ESP_OK && size == sizeof(*this) && valid());
}

bool History::save() const {
  nvs_handle_t handle;
  if (nvs_open(STORE, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool ok = nvs_set_blob(handle, KEY, this, sizeof(*this)) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return ok;
}

bool History::clear() {
  nvs_handle_t handle;
  if (nvs_open(STORE, NVS_READWRITE, &handle) != ESP_OK) return false;
  const auto result = nvs_erase_key(handle, KEY);
  const bool ok = result == ESP_ERR_NVS_NOT_FOUND || (result == ESP_OK && nvs_commit(handle) == ESP_OK);
  nvs_close(handle);
  return ok;
}
}  // namespace crossfolio
#endif
