// Names this image in the app slot header. The prebuilt Arduino libraries carry
// a weak description with their own version, which would make every firmware
// look the same when choosing between slots.
#ifndef SIMULATOR

#include <esp_app_desc.h>
#include <sdkconfig.h>

#include <cstddef>

namespace {

constexpr void copyText(char* to, const char* from, const size_t size) {
  for (size_t i = 0; i + 1 < size && from[i]; i++) to[i] = from[i];
}

constexpr esp_app_desc_t describe() {
  esp_app_desc_t d{};
  d.magic_word = ESP_APP_DESC_MAGIC_WORD;
  copyText(d.version, CROSSPOINT_VERSION, sizeof(d.version));
  copyText(d.project_name, "crosspoint", sizeof(d.project_name));
  copyText(d.time, __TIME__, sizeof(d.time));
  copyText(d.date, __DATE__, sizeof(d.date));
  copyText(d.idf_ver, "arduino", sizeof(d.idf_ver));
  d.min_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MIN_FULL;
  d.max_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MAX_FULL;
  d.mmu_page_size = 31 - __builtin_clz(CONFIG_MMU_PAGE_SIZE);
  d.spi_flash_mode = CONFIG_ESPTOOLPY_FLASHMODE_VAL;
  return d;
}

}  // namespace

extern "C" {
extern const esp_app_desc_t esp_app_desc;
__attribute__((used, section(".rodata_desc"))) constexpr esp_app_desc_t esp_app_desc = describe();
}

#endif
