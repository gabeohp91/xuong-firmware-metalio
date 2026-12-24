#pragma once

#include <string>

// Keeps a way back to the firmware in the other app slot.
//
// 1. A freshly installed image stays "pending" until the main loop has run for
//    STABLE_MS. The bootloader returns to the other slot at the next reset if
//    the image crashed, hung or was reset before that.
// 2. An already confirmed image that panics CRASH_LIMIT times in a row, without
//    a stable run in between, switches to the other slot by itself. Only once
//    until some image runs stably, so two broken ones cannot bounce forever.
// 3. switchToPrevious() serves the settings row and the boot key.
namespace fwguard {

constexpr unsigned long STABLE_MS = 20000;
constexpr unsigned CRASH_LIMIT = 3;

// First call of setup(): counts consecutive panics; may restart into the other slot.
void begin();

// Every loop pass. uiAlive: the render task is not stuck holding the render lock.
void tick(bool uiAlive);

// Before a restart, sleep or update the user or firmware asked for: accepts a
// pending image whose main loop is already running, so an early power-off is
// not mistaken for a failed start.
void confirmIfRunning();

// Before a power-off during setup(), such as a power key that was only tapped:
// the image was not to blame, so its trial starts over at the next boot. Limited
// to TRIAL_LIMIT times, in case the image itself is what never gets further.
constexpr unsigned TRIAL_LIMIT = 5;
void keepTrial();

// Version of the bootable image in the other slot; empty when there is none.
std::string previousVersion();

// Selects the other slot for the next boot. Does not restart.
bool switchToPrevious();

// True once after the bootloader or the crash counter left an image.
bool takeRollbackNotice();

}  // namespace fwguard
