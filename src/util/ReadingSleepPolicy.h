#pragma once

#include <cstdint>

// When the main loop may halt the CPU between page turns. Header-only and free of
// Arduino types so test/reading_sleep can run it on a PC.
namespace reading_sleep {

// Longer than every click/tap window that is timed by polling (power double click
// 500 ms, Home double tap 350 ms), so a gesture is always finished while awake.
constexpr uint32_t SETTLE_MS = 800;
// Upper bound of one sleep. Popup expiry, auto page turn, auto-sleep, the slide
// switch and charger detection are still polled, so they run at most this late.
constexpr uint32_t MAX_SLICE_MS = 500;
// The panel's analog supply stays up for quick successive turns, then goes off.
constexpr uint32_t PANEL_OFF_MS = 10000;
// A loop pass at least this long did real work (e.g. preparing the next page).
constexpr uint32_t WORK_PASS_MS = 15;

struct Conditions {
  bool readerShown = false;
  bool frontlightOn = false;  // its PWM clock stops in light sleep
  bool usbPresent = false;    // serial console and charging display
  bool radioOn = false;
  bool motionSensorPolled = false;
  bool inputPending = false;  // contact closed, touch reported, debounce or hold running
};

constexpr bool mayHalt(const Conditions& c) {
  return c.readerShown && !c.frontlightOn && !c.usbPresent && !c.radioOn && !c.motionSensorPolled && !c.inputPending;
}

// 0 = stay awake; otherwise how long to halt. Unsigned subtraction survives the
// millis() wrap. sleepTimeoutMs == 0 means auto-sleep is off.
constexpr uint32_t sliceMs(const Conditions& c, const uint32_t now, const uint32_t lastBusyMs,
                           const uint32_t idleForSleepMs, const uint32_t sleepTimeoutMs) {
  if (!mayHalt(c) || now - lastBusyMs < SETTLE_MS) return 0;
  if (sleepTimeoutMs == 0) return MAX_SLICE_MS;
  if (idleForSleepMs >= sleepTimeoutMs) return 0;
  const uint32_t left = sleepTimeoutMs - idleForSleepMs;
  return left < MAX_SLICE_MS ? left : MAX_SLICE_MS;
}

constexpr bool panelMayPowerOff(const uint32_t now, const uint32_t lastBusyMs) {
  return now - lastBusyMs >= PANEL_OFF_MS;
}

}  // namespace reading_sleep
