// Runs the real ReadingSleepPolicy.h and the real lightSleepUntilInput() from
// HalPowerManager.cpp (extracted by run.py) against a model of the wake hardware.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "src/util/ReadingSleepPolicy.h"

#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

// --- model of the ESP-IDF calls -------------------------------------------------
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1;
enum gpio_num_t : int {};
enum { GPIO_INTR_DISABLE, GPIO_INTR_LOW_LEVEL };
enum { ESP_SLEEP_WAKEUP_ALL };
static uint64_t nowUs = 0, pressAtUs = UINT64_MAX, haltedUs = 0;
static int pressPin = -1, failArmPin = -1;
static bool wake[49], levelIntr[49], timerOn = false, gpioOn = false, rejectSleep = false;
static uint64_t timerUs = 0;
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t us) { timerOn = true; timerUs = us; return ESP_OK; }
esp_err_t esp_sleep_enable_gpio_wakeup() { gpioOn = true; return ESP_OK; }
esp_err_t gpio_wakeup_enable(gpio_num_t p, int) { if (p == failArmPin) return ESP_FAIL; wake[p] = levelIntr[p] = true; return ESP_OK; }
esp_err_t gpio_wakeup_disable(gpio_num_t p) { wake[p] = false; return ESP_OK; }
esp_err_t gpio_set_intr_type(gpio_num_t p, int t) { levelIntr[p] = t == GPIO_INTR_LOW_LEVEL; return ESP_OK; }
esp_err_t esp_sleep_disable_wakeup_source(int) { timerOn = gpioOn = false; return ESP_OK; }
esp_err_t esp_light_sleep_start() {
  if (rejectSleep) return ESP_FAIL;
  CHECK(timerOn && gpioOn);
  uint64_t end = nowUs + timerUs;
  if (pressPin >= 0 && wake[pressPin] && pressAtUs < end) end = pressAtUs > nowUs ? pressAtUs : nowUs;
  haltedUs += end - nowUs;
  nowUs = end;
  return ESP_OK;
}
struct HalGPIO {
  static constexpr uint8_t MAX_WAKE_PINS = 8;
  std::vector<int> wakePins{10, 3, 0, 7};  // X4 Pro: touch INT, power, up, down
  uint8_t lightSleepWakePins(int8_t (&pins)[MAX_WAKE_PINS]) const {
    for (size_t i = 0; i < wakePins.size(); ++i) pins[i] = static_cast<int8_t>(wakePins[i]);
    return static_cast<uint8_t>(wakePins.size());
  }
};
struct HalPowerManager { bool lightSleepUntilInput(const HalGPIO& gpio, uint32_t maxMs) const; };
#include "extracted.inc"

static bool cleanedUp() {
  for (int i = 0; i < 49; ++i) if (wake[i] || levelIntr[i]) return false;
  return !timerOn && !gpioOn;
}

int main() {
  using namespace reading_sleep;
  Conditions ok; ok.readerShown = true;
  // Every blocker keeps the CPU awake.
  CHECK(sliceMs(ok, 10000, 0, 10000, 600000) == MAX_SLICE_MS);
  for (bool Conditions::*blocker : {&Conditions::frontlightOn, &Conditions::usbPresent, &Conditions::radioOn,
                                    &Conditions::motionSensorPolled, &Conditions::inputPending}) {
    Conditions c = ok; c.*blocker = true;
    CHECK(sliceMs(c, 10000, 0, 10000, 600000) == 0);
  }
  CHECK(sliceMs(Conditions{}, 10000, 0, 10000, 600000) == 0);
  // Settling, the auto-sleep deadline, auto-sleep off, and the 49-day millis() wrap.
  CHECK(sliceMs(ok, SETTLE_MS - 1, 0, 0, 0) == 0 && sliceMs(ok, SETTLE_MS, 0, 0, 0) == MAX_SLICE_MS);
  CHECK(sliceMs(ok, 600000, 0, 599900, 600000) == 100 && sliceMs(ok, 600000, 0, 600000, 600000) == 0);
  CHECK(sliceMs(ok, 100, UINT32_MAX - 99, 200, 600000) == 0);
  CHECK(sliceMs(ok, SETTLE_MS, UINT32_MAX - 99, 900, 600000) == MAX_SLICE_MS);
  CHECK(!panelMayPowerOff(PANEL_OFF_MS - 1, 0) && panelMayPowerOff(PANEL_OFF_MS, 0));

  HalPowerManager power; HalGPIO gpio;
  // Each input wakes it at once; nothing pressed wakes it on the timer.
  for (int pin : gpio.wakePins) {
    pressPin = pin; pressAtUs = nowUs + 123000;
    const uint64_t t = pressAtUs;
    CHECK(power.lightSleepUntilInput(gpio, 500) && nowUs == t && cleanedUp());
  }
  // A press that is already down when it halts is not lost either.
  pressAtUs = nowUs; const uint64_t before = nowUs;
  CHECK(power.lightSleepUntilInput(gpio, 500) && nowUs == before);
  pressPin = -1;
  CHECK(power.lightSleepUntilInput(gpio, 500) && nowUs == before + 500000);
  // Touch cannot wake (no pins), arming fails, or the SoC refuses: no sleep, no leftovers.
  HalGPIO noWake; noWake.wakePins.clear();
  CHECK(!power.lightSleepUntilInput(noWake, 500));
  failArmPin = 7; CHECK(!power.lightSleepUntilInput(gpio, 500) && cleanedUp()); failArmPin = -1;
  rejectSleep = true; CHECK(!power.lightSleepUntilInput(gpio, 500) && cleanedUp()); rejectSleep = false;

  // One hour of reading with the real policy: page every PAGE_S seconds, each turn
  // busy for BUSY_MS, and a PASS_US loop pass after each timer wake.
  constexpr uint64_t PASS_US = 5000, HOUR_US = 3600ull * 1000000;
  for (uint32_t pageS : {20u, 40u, 60u}) {
    constexpr uint32_t BUSY_MS = 1000;
    nowUs = 0; haltedUs = 0; pressPin = 7;
    uint64_t turns = 0, worstWakeUs = 0;
    while (nowUs < HOUR_US) {
      nowUs += BUSY_MS * 1000ull; ++turns;
      const uint32_t busyEnd = static_cast<uint32_t>(nowUs / 1000);
      pressAtUs = turns * pageS * 1000000ull;
      while (nowUs < pressAtUs) {
        const uint32_t now = static_cast<uint32_t>(nowUs / 1000);
        const uint32_t slice = sliceMs(ok, now, busyEnd, now - busyEnd, 600000);
        if (slice) CHECK(power.lightSleepUntilInput(gpio, slice));
        if (nowUs < pressAtUs) nowUs += slice ? PASS_US : 10000;
      }
      if (nowUs - pressAtUs > worstWakeUs) worstWakeUs = nowUs - pressAtUs;
    }
    std::printf("SIM page_s=%u turns=%llu halted_pct=%.2f worst_press_to_awake_ms=%.1f\n", pageS,
                static_cast<unsigned long long>(turns), 100.0 * haltedUs / nowUs, worstWakeUs / 1000.0);
    CHECK(worstWakeUs <= 10000);
  }
  std::puts("reading sleep: policy, wake sources, cleanup and session passed");
}
