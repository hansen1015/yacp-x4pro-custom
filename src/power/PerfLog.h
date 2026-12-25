#pragma once

#include <cstdint>

// Field log of battery, page-turn time and light sleep, for the X4 Pro only:
// /yacp-performance.csv in the root of the SD card. It holds no book names.
namespace PerfLog {

#if FREEINK_DEVICE_X4PRO && !defined(SIMULATOR)
// After the SD card is mounted. Decides whether light sleep may be used.
void begin();
// False if /yacp-no-light-sleep.txt exists, or for the one boot after a crash.
bool lightSleepAllowed();

// Any task.
void turnStarted();
void pageDrawn(uint32_t softwareMs);
void pageShown();

// Main loop only.
void tick(uint32_t now, bool lightOn, bool usbPresent);
void noteSleep(bool slept, uint32_t sleptMs, uint32_t requestedMs);
bool rowDue(uint32_t now);
void writeRow(const char* event);
#else
inline void begin() {}
inline void turnStarted() {}
inline void pageDrawn(uint32_t) {}
inline void pageShown() {}
inline void writeRow(const char*) {}
#endif

}  // namespace PerfLog
