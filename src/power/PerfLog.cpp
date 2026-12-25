#include "PerfLog.h"

#if FREEINK_DEVICE_X4PRO && !defined(SIMULATOR)

#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I2cBusLock.h>
#include <Logging.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>

#include <atomic>
#include <cstring>
#include <ctime>
#include <utility>

#include "PerfLogCore.h"

namespace {
constexpr char LOG_PATH[] = "/yacp-performance.csv";
constexpr char OLD_LOG_PATH[] = "/yacp-performance.old.csv";
constexpr char NO_LIGHT_SLEEP_PATH[] = "/yacp-no-light-sleep.txt";

portMUX_TYPE windowLock = portMUX_INITIALIZER_UNLOCKED;
perf_log::Window window;                  // render and loop tasks, under windowLock
std::atomic<uint32_t> turnStartedAt{0};  // 0 = no turn in progress
uint32_t windowStartMs = 0;
uint32_t lastTickMs = 0;
bool allowSleep = false;
bool bootRowPending = false;
int bootWakeCause = 0;
constexpr uint32_t MAX_TURN_MS = 60000;  // longer: the turn never painted, another repaint did

// The gauge's percentage with its fraction byte, which the SDK API drops.
uint32_t batteryPct256() {
  uint16_t percent = 0;
  if (!powerManager.readBatteryPercentage(percent)) return perf_log::UNKNOWN_BATTERY;  // also starts the gauge
  const auto& gauge = BoardConfig::ACTIVE.batteryGauge;
  if (gauge.gaugeType != BoardConfig::GaugeType::Cw2017) return percent * 256UL;
  constexpr uint8_t SOC_REGISTER = 0x04;
  const freeink::I2cBusLock busLock;
  Wire.beginTransmission(gauge.gaugeAddr);
  Wire.write(SOC_REGISTER);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(gauge.gaugeAddr, static_cast<uint8_t>(2)) < 2) {
    return percent * 256UL;
  }
  const uint32_t whole = Wire.read();
  const uint32_t fraction = Wire.read();
  return whole <= 100 ? whole * 256UL + fraction : percent * 256UL;
}

bool isCrash(const esp_reset_reason_t reason) {
  return reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT ||
         reason == ESP_RST_BROWNOUT;
}

bool append(const char* row, const size_t length) {
  HalFile file = Storage.open(LOG_PATH, O_RDWR | O_CREAT | O_APPEND);
  if (!file) return false;
  size_t size = file.size();
  if (size >= perf_log::MAX_FILE_BYTES) {
    file.close();
    if (!Storage.replaceFile(LOG_PATH, OLD_LOG_PATH)) return false;
    file = Storage.open(LOG_PATH, O_RDWR | O_CREAT | O_APPEND);
    if (!file) return false;
    size = file.size();
  }
  bool ok = true;
  if (size == 0) {
    const size_t headerLength = strlen(perf_log::HEADER);
    ok = file.write(reinterpret_cast<const uint8_t*>(perf_log::HEADER), headerLength) == headerLength;
  } else {
    // A power cut can leave an unfinished line; end it so this row stays readable.
    char last = '\n';
    if (file.seek(size - 1)) file.read(&last, 1);
    if (last != '\n') ok = file.write(static_cast<uint8_t>('\n')) == 1;
  }
  ok = ok && file.write(reinterpret_cast<const uint8_t*>(row), length) == length;
  return file.close() && ok;
}
}  // namespace

void PerfLog::begin() {
  allowSleep = !isCrash(esp_reset_reason()) && !Storage.exists(NO_LIGHT_SLEEP_PATH);
  bootWakeCause = static_cast<int>(esp_sleep_get_wakeup_cause());  // before light sleep overwrites it
  windowStartMs = lastTickMs = millis();
  bootRowPending = true;  // written at the first quiet moment, so waking stays fast
}

bool PerfLog::lightSleepAllowed() { return allowSleep; }

void PerfLog::turnStarted() {
  const uint32_t now = millis();
  turnStartedAt.store(now ? now : 1, std::memory_order_release);
}

void PerfLog::pageDrawn(const uint32_t softwareMs) {
  if (turnStartedAt.load(std::memory_order_acquire) == 0) return;
  portENTER_CRITICAL(&windowLock);
  window.addDraw(softwareMs);
  portEXIT_CRITICAL(&windowLock);
}

void PerfLog::pageShown() {
  const uint32_t started = turnStartedAt.exchange(0, std::memory_order_acq_rel);
  if (started == 0) return;
  const uint32_t elapsed = millis() - started;
  if (elapsed > MAX_TURN_MS) return;
  portENTER_CRITICAL(&windowLock);
  window.addTurn(elapsed);
  portEXIT_CRITICAL(&windowLock);
}

void PerfLog::tick(const uint32_t now, const bool lightOn, const bool usbPresent) {
  const uint32_t elapsed = now - lastTickMs;
  lastTickMs = now;
  portENTER_CRITICAL(&windowLock);
  if (lightOn) window.lightOnMs += elapsed;
  if (usbPresent) window.usbMs += elapsed;
  portEXIT_CRITICAL(&windowLock);
}

void PerfLog::noteSleep(const bool slept, const uint32_t sleptMs, const uint32_t requestedMs) {
  portENTER_CRITICAL(&windowLock);
  if (slept) {
    window.addSleep(sleptMs, requestedMs);
  } else {
    ++window.sleepFailures;
  }
  portEXIT_CRITICAL(&windowLock);
}

bool PerfLog::rowDue(const uint32_t now) {
  return bootRowPending || now - windowStartMs >= perf_log::ROW_INTERVAL_MS;
}

void PerfLog::writeRow(const char* event) {
  if (std::exchange(bootRowPending, false)) {
    // Asleep again before the first quiet moment: keep both rows.
    if (strcmp(event, "sleep") == 0) writeRow("boot");
    else event = "boot";
  }
  const uint32_t now = millis();
  perf_log::Context context;
  context.event = event;
  char localTime[24] = "";
  struct tm date = {};
  if (halClock.localTime(date)) strftime(localTime, sizeof(localTime), "%Y-%m-%d %H:%M:%S", &date);
  context.localTime = localTime;
  context.uptimeMs = now;
  context.windowMs = now - windowStartMs;
  context.batteryPct256 = batteryPct256();
  static const BatteryMonitor battery;
  context.batteryMv = battery.readMillivolts();
  context.lightSleep = allowSleep;
  context.resetReason = static_cast<int>(esp_reset_reason());
  context.wakeCause = bootWakeCause;
  context.firmware = CROSSPOINT_VERSION;

  portENTER_CRITICAL(&windowLock);
  const perf_log::Window finished = std::exchange(window, perf_log::Window{});
  portEXIT_CRITICAL(&windowLock);
  windowStartMs = now;

  static char row[perf_log::MAX_ROW];
  const size_t length = perf_log::formatRow(row, sizeof(row), context, finished);
  if (length == 0 || !append(row, length)) LOG_ERR("PERF", "Could not write %s", LOG_PATH);
}

#endif
