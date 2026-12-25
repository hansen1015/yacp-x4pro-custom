#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

// The numbers behind /yacp-performance.csv, free of Arduino types so
// test/reading_sleep can run them on a PC.
namespace perf_log {

constexpr uint32_t ROW_INTERVAL_MS = 5UL * 60UL * 1000UL;
constexpr size_t MAX_FILE_BYTES = 512UL * 1024UL;
constexpr size_t MAX_ROW = 320;
constexpr uint32_t UNKNOWN_BATTERY = UINT32_MAX;

constexpr const char* HEADER =
    "event,local_time,uptime_s,window_s,battery_pct,battery_mv,turns,turn_avg_ms,turn_max_ms,draw_avg_ms,"
    "asleep_s,sleeps,input_wakes,sleep_failures,light_on_s,usb_s,light_sleep,reset_reason,wake_cause,firmware\n";

// Everything counted since the previous row.
struct Window {
  uint32_t turns = 0, turnTotalMs = 0, turnMaxMs = 0;
  uint32_t draws = 0, drawTotalMs = 0;
  uint32_t asleepMs = 0, sleeps = 0, inputWakes = 0, sleepFailures = 0;
  uint32_t lightOnMs = 0, usbMs = 0;

  void addTurn(const uint32_t ms) {
    ++turns;
    turnTotalMs += ms;
    if (ms > turnMaxMs) turnMaxMs = ms;
  }
  void addDraw(const uint32_t ms) {
    ++draws;
    drawTotalMs += ms;
  }
  // A sleep that ended clearly before its timer was ended by a button or touch.
  void addSleep(const uint32_t sleptMs, const uint32_t requestedMs) {
    ++sleeps;
    asleepMs += sleptMs;
    if (sleptMs + 5 < requestedMs) ++inputWakes;
  }
};

struct Context {
  const char* event = "";
  const char* localTime = "";  // empty when the clock was never set
  uint32_t uptimeMs = 0, windowMs = 0;
  uint32_t batteryPct256 = UNKNOWN_BATTERY;  // 1/256 % units, as the CW2017 reports it
  uint16_t batteryMv = 0;
  bool lightSleep = false;
  int resetReason = 0, wakeCause = 0;
  const char* firmware = "";
};

// Returns the row length including its newline, or 0 if it did not fit.
inline size_t formatRow(char* out, const size_t size, const Context& c, const Window& w) {
  char battery[16] = "";
  if (c.batteryPct256 != UNKNOWN_BATTERY) {
    std::snprintf(battery, sizeof(battery), "%lu.%03lu", static_cast<unsigned long>(c.batteryPct256 / 256),
                  static_cast<unsigned long>((c.batteryPct256 % 256) * 1000 / 256));
  }
  const auto u = [](const uint32_t v) { return static_cast<unsigned long>(v); };
  const int n = std::snprintf(
      out, size, "%s,%s,%lu,%lu,%s,%u,%lu,%lu,%lu,%lu,%lu.%lu,%lu,%lu,%lu,%lu,%lu,%d,%d,%d,%s\n", c.event, c.localTime,
      u(c.uptimeMs / 1000), u(c.windowMs / 1000), battery, static_cast<unsigned>(c.batteryMv), u(w.turns),
      u(w.turns ? w.turnTotalMs / w.turns : 0), u(w.turnMaxMs), u(w.draws ? w.drawTotalMs / w.draws : 0),
      u(w.asleepMs / 1000), u(w.asleepMs % 1000 / 100), u(w.sleeps), u(w.inputWakes), u(w.sleepFailures),
      u(w.lightOnMs / 1000), u(w.usbMs / 1000), c.lightSleep ? 1 : 0, c.resetReason, c.wakeCause, c.firmware);
  return n > 0 && static_cast<size_t>(n) < size ? static_cast<size_t>(n) : 0;
}

}  // namespace perf_log
