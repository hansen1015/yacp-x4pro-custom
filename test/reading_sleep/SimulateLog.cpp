// Seven days of reading through the firmware's own ReadingSleepPolicy.h and
// PerfLogCore.h, writing the CSV the device would write. The currents are datasheet
// typicals plus assumptions, so the CSV shows the format and lets the analysis be
// checked against a known answer; it does not predict one particular device.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

#include "src/power/PerfLogCore.h"
#include "src/util/ReadingSleepPolicy.h"

int main(int argc, char** argv) {
  const bool lightSleep = argc > 1 && std::strcmp(argv[1], "on") == 0;
  // ALWAYS = touch chip (datasheet) + 2.5 mA assumed for the rest of the board; INK_MAS = assumed per refresh.
  constexpr double CAPACITY_MAS = 1100.0 * 3600, ALWAYS = 3.3 + 2.5, INK_MAS = 30, HALTED = 0.38 + ALWAYS;
  constexpr double IDLE80 = 29 + ALWAYS, IDLE240 = 40 + ALWAYS, BUSY = 58 + ALWAYS, LIGHT = 20, DEEP = 0.1;
  std::mt19937 rng(7);
  std::uniform_int_distribution<uint32_t> pageMs(25000, 55000), drawMs(60, 160), lagMs(20, 90);
  double charge = CAPACITY_MAS, readingMas = 0, readingS = 0;
  uint64_t wallMs = 0;
  std::fputs(perf_log::HEADER, stdout);
  for (int day = 0; day < 7; ++day) {
    for (int session = 0; session < 2; ++session) {
      const bool lit = session == 1;  // the evening session uses the light
      uint32_t now = 0, windowStart = 0;
      perf_log::Window w;
      bool bootPending = true;
      const auto spend = [&](const uint32_t ms, const double mA) {
        const double used = ms / 1000.0 * (mA + (lit ? LIGHT : 0));
        charge -= used;
        if (!lit) { readingMas += used; readingS += ms / 1000.0; }
        if (lit) w.lightOnMs += ms;
        now += ms;
      };
      const auto row = [&](const char* event) {
        char when[24], line[perf_log::MAX_ROW];
        const uint64_t s = (wallMs + now) / 1000;
        std::snprintf(when, sizeof(when), "2027-01-%02u %02u:%02u:%02u", static_cast<unsigned>(1 + s / 86400),
                      static_cast<unsigned>(s / 3600 % 24), static_cast<unsigned>(s / 60 % 60),
                      static_cast<unsigned>(s % 60));
        perf_log::Context c;
        c.event = event; c.localTime = when; c.uptimeMs = now; c.windowMs = now - windowStart;
        c.batteryPct256 = static_cast<uint32_t>(charge / CAPACITY_MAS * 25600);
        c.batteryMv = static_cast<uint16_t>(3500 + 650 * charge / CAPACITY_MAS);
        c.lightSleep = lightSleep; c.resetReason = 8; c.wakeCause = 3; c.firmware = "simulated";
        const size_t n = perf_log::formatRow(line, sizeof(line), c, w);
        if (n == 0) std::exit(1);
        std::fwrite(line, 1, n, stdout);
        w = {}; windowStart = now;
      };
      while (now < 40u * 60 * 1000) {
        const uint32_t start = now, next = now + pageMs(rng), draw = drawMs(rng);
        spend(draw + 96 + 443 + lagMs(rng), BUSY);
        charge -= INK_MAS;
        if (!lit) readingMas += INK_MAS;
        w.addDraw(draw); w.addTurn(now - start);
        const uint32_t busyEnd = now;
        while (now < next) {
          if (now - busyEnd >= reading_sleep::SETTLE_MS && (bootPending || now - windowStart >= perf_log::ROW_INTERVAL_MS)) {
            row(bootPending ? "boot" : "tick"); bootPending = false;
          }
          reading_sleep::Conditions c; c.readerShown = true; c.frontlightOn = lit;
          const uint32_t slice = lightSleep ? reading_sleep::sliceMs(c, now, busyEnd, now - busyEnd, 600000) : 0;
          if (slice) {
            const uint32_t slept = slice < next - now ? slice : next - now;
            spend(slept, HALTED); w.addSleep(slept, slice);
            spend(5, IDLE80);
          } else {
            spend(10, now - busyEnd < 3000 ? IDLE240 : IDLE80);
          }
        }
      }
      row("sleep");
      wallMs += 12ull * 3600 * 1000;
      charge -= (12.0 * 3600 - now / 1000.0) * DEEP;
    }
  }
  std::fprintf(stderr, "TRUTH light-off reading mA %.2f\n", readingMas / readingS);
}
