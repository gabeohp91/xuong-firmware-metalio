#include "FirmwareGuard.h"

#include <Arduino.h>
#include <Logging.h>

namespace fwguard {
namespace {
bool loopAlive = false;
bool confirmed = false;
}  // namespace
}  // namespace fwguard

#ifdef SIMULATOR

#include <cstdlib>

// One process has no app slots. CROSSPOINT_SIM_PREVIOUS_FW names a pretend
// image in the other slot, CROSSPOINT_SIM_ROLLED_BACK=1 a rejected update. The
// real logic below runs in the chip emulator.
namespace fwguard {

void begin() {}

void tick(const bool uiAlive) {
  if (uiAlive) loopAlive = true;
  if (!confirmed && uiAlive && millis() >= STABLE_MS) confirmIfRunning();
}

void keepTrial() {}

void confirmIfRunning() {
  if (confirmed || !loopAlive) return;
  confirmed = true;
  LOG_INF("GUARD", "Firmware confirmed");
}

std::string previousVersion() {
  const char* version = std::getenv("CROSSPOINT_SIM_PREVIOUS_FW");
  return version ? version : "";
}

bool switchToPrevious() {
  const std::string version = previousVersion();
  if (version.empty()) return false;
  LOG_INF("GUARD", "Switching to previous firmware %s", version.c_str());
  return true;
}

bool takeRollbackNotice() {
  static bool pending = std::getenv("CROSSPOINT_SIM_ROLLED_BACK") != nullptr;
  const bool notice = pending;
  pending = false;
  return notice;
}

}  // namespace fwguard

#else

#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_rom_sys.h>
#include <esp_system.h>

#include "network/OtaBootSwitch.h"

// Arduino's start-up code accepts a pending image before setup() runs. Taking
// that over is what lets a crash or hang later in the start count as a failure.
extern "C" bool verifyRollbackLater() { return true; }

namespace fwguard {
namespace {

constexpr uint32_t MAGIC = 0x46574731;  // "FWG1"

// Survives a panic or software reset, not a power cut.
struct CrashRecord {
  uint32_t magic;
  uint32_t panics;
  uint32_t check;
};
RTC_NOINIT_ATTR CrashRecord record;

uint32_t checksum() { return record.magic ^ (record.panics * 31u); }

void store(const uint32_t panics) {
  record.magic = MAGIC;
  record.panics = panics;
  record.check = checksum();
}

bool isCrash(const esp_reset_reason_t reason) {
  return reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT ||
         reason == ESP_RST_CPU_LOCKUP;
}

// Set when the crash counter changes slots. In NVS because both images must
// read it, and each links its RTC memory at its own address.
constexpr char NVS_SPACE[] = "fwguard";
constexpr char NVS_LEFT[] = "left";      // 1: slot changed, no stable run since; 2: also shown to the user
constexpr char NVS_REJECTED[] = "rejected";
constexpr char NVS_TRIALS[] = "trials";

bool isPending() {
  esp_ota_img_states_t state;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

// The other slot, when it holds an image that was not rejected before.
const esp_partition_t* previousSlot(esp_app_desc_t& description) {
  const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot || slot == esp_ota_get_running_partition()) return nullptr;
  if (esp_ota_get_partition_description(slot, &description) != ESP_OK) return nullptr;
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(slot, &state) == ESP_OK &&
      (state == ESP_OTA_IMG_ABORTED || state == ESP_OTA_IMG_INVALID)) {
    return nullptr;
  }
  return slot;
}

// The running image's own otadata entry; false when it has none.
bool ownEntry(const esp_partition_t*& otadata, size_t& offset, ota_boot::SelectEntry& entry) {
  otadata = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, nullptr);
  if (!otadata) return false;
  const uint32_t slot = esp_ota_get_running_partition()->subtype - ESP_PARTITION_SUBTYPE_APP_OTA_0;
  for (offset = 0; offset <= otadata->erase_size; offset += otadata->erase_size) {
    if (esp_partition_read(otadata, offset, &entry, sizeof(entry)) != ESP_OK) return false;
    if (entry.ota_state == ESP_OTA_IMG_PENDING_VERIFY && entry.crc == ota_boot::computeSeqCrc(entry.ota_seq) &&
        (entry.ota_seq - 1) % 2 == slot) {
      return true;
    }
  }
  return false;
}

}  // namespace

void begin() {
  // Serial is not up yet; the ROM console is. The bootloader prints errors only,
  // so this line is what tells the two images apart in a boot log.
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_rom_printf("GUARD: running %s from %s%s\n", CROSSPOINT_VERSION, running->label, isPending() ? ", on trial" : "");
  const bool known = record.magic == MAGIC && record.check == checksum();
  if (!known || esp_reset_reason() == ESP_RST_POWERON) store(0);
  if (isCrash(esp_reset_reason())) {
    store(record.panics + 1);
    esp_rom_printf("GUARD: crash %u of %u in a row\n", static_cast<unsigned>(record.panics), CRASH_LIMIT);
    if (record.panics >= CRASH_LIMIT) {
      store(0);
      Preferences preferences;
      if (preferences.begin(NVS_SPACE, false)) {
        const bool alreadyLeft = preferences.getUChar(NVS_LEFT, 0) != 0;
        if (!alreadyLeft && switchToPrevious()) {
          preferences.putUChar(NVS_LEFT, 1);
          preferences.end();
          esp_rom_printf("GUARD: returning to the previous firmware\n");
          delay(50);
          esp_restart();
        }
        preferences.end();
      }
    }
  }
#ifdef CROSSPOINT_TEST_CRASH
  // simu.py builds this to prove the way back works. Sequence 4 plays an image
  // that keeps powering off during setup, any other one that crashes.
  const esp_partition_t* otadata;
  size_t offset;
  ota_boot::SelectEntry entry;
  if (ownEntry(otadata, offset, entry) && entry.ota_seq == 4) {
    keepTrial();
    esp_restart();
  }
  abort();
#endif
}

void tick(const bool uiAlive) {
  if (uiAlive) loopAlive = true;
  if (!confirmed && uiAlive && millis() >= STABLE_MS) confirmIfRunning();
}

void keepTrial() {
  const esp_partition_t* otadata;
  size_t offset;
  ota_boot::SelectEntry entry;
  if (!isPending() || !ownEntry(otadata, offset, entry)) return;
  Preferences preferences;
  if (!preferences.begin(NVS_SPACE, false)) return;
  const uint8_t trials = preferences.getUChar(NVS_TRIALS, 0) + 1;
  preferences.putUChar(NVS_TRIALS, trials > TRIAL_LIMIT ? 0 : trials);
  preferences.end();
  if (trials > TRIAL_LIMIT) return;
  // Same entry, same sequence: the other image's entry must stay intact. If the
  // power fails in between, the bootloader takes that other image.
  entry.ota_state = ESP_OTA_IMG_NEW;
  if (esp_partition_erase_range(otadata, offset, otadata->erase_size) != ESP_OK ||
      esp_partition_write(otadata, offset, &entry, sizeof(entry)) != ESP_OK) {
    LOG_ERR("GUARD", "Keeping the trial open failed");
  }
}

void confirmIfRunning() {
  if (confirmed || !loopAlive) return;
  confirmed = true;
  store(0);
  Preferences preferences;
  if (preferences.begin(NVS_SPACE, false)) {
    if (preferences.isKey(NVS_LEFT)) preferences.remove(NVS_LEFT);
    if (preferences.isKey(NVS_TRIALS)) preferences.remove(NVS_TRIALS);
    preferences.end();
  }
  if (!isPending()) return;
  const esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
  if (err == ESP_OK) {
    esp_rom_printf("GUARD: firmware confirmed\n");
  } else {
    LOG_ERR("GUARD", "Confirming firmware failed: %s", esp_err_to_name(err));
  }
}

std::string previousVersion() {
  esp_app_desc_t description;
  return previousSlot(description) ? std::string(description.version) : std::string();
}

bool switchToPrevious() {
  esp_app_desc_t description;
  const esp_partition_t* slot = previousSlot(description);
  if (!slot) return false;
  LOG_INF("GUARD", "Switching to previous firmware %s", description.version);
  return ota_boot::switchTo(slot);
}

bool takeRollbackNotice() {
  Preferences preferences;
  if (!preferences.begin(NVS_SPACE, false)) return false;
  bool notice = preferences.getUChar(NVS_LEFT, 0) == 1;
  if (notice) preferences.putUChar(NVS_LEFT, 2);
  const esp_partition_t* rejected = esp_ota_get_last_invalid_partition();
  esp_app_desc_t description;
  if (rejected && esp_ota_get_partition_description(rejected, &description) == ESP_OK) {
    uint32_t id;
    memcpy(&id, description.app_elf_sha256, sizeof(id));
    if (preferences.getUInt(NVS_REJECTED, 0) != id) {
      preferences.putUInt(NVS_REJECTED, id);
      notice = true;
    }
  }
  preferences.end();
  return notice;
}

}  // namespace fwguard

#endif
