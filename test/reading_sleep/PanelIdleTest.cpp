// The real UC8279 X4 driver on the SDK's recording bus: powering the panel off
// while a page is read must change nothing but the power commands.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include "Arduino.h"
#include "BoardConfig.h"
#include "esp_heap_caps.h"
#define private public
#include "src/driver/Uc8279X4Driver.h"
#undef private
using namespace freeink;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using Writes = std::vector<EpdBus::Write>;

static std::vector<uint8_t> page(int seed) {
  std::vector<uint8_t> p(48000);
  for (size_t i = 0; i < p.size(); ++i) p[i] = static_cast<uint8_t>(i * 31 + seed * 97);
  return p;
}
static Writes turn(bool idle, bool textAa) {
  Uc8279X4Driver d; EpdBus bus; d.begin(bus); d.setReaderRefresh(true);
  const auto a = page(1), b = page(2);
  std::vector<uint8_t> lsb(48000, 0), msb(48000, 0); lsb[0] = 0x40; msb[0] = 0x20;
  const auto show = [&](const std::vector<uint8_t>& p) {
    if (!textAa) { d.display(bus, p.data(), nullptr, RefreshMode::Fast, false); return; }
    d.beginGrayscale(bus, p.data(), GrayscaleMode::Overlay, RefreshMode::Fast, false);
    if (idle) { const auto n = bus.writes.size(); d.controllerIdle(bus); CHECK(bus.writes.size() == n); }  // page pending
    d.writeGrayscalePlaneStrip(bus, GrayPlane::Lsb, lsb.data(), 0, 480);
    d.writeGrayscalePlaneStrip(bus, GrayPlane::Msb, msb.data(), 0, 480);
    d.displayGray(bus, p.data(), false, nullptr, false);
    d.cleanupGrayscaleBuffers(bus, p.data());
  };
  show(a); show(b); CHECK(d._isScreenOn);
  if (idle) {
    bus.clear(); d.controllerIdle(bus); d.controllerIdle(bus);
    CHECK(bus.writes.size() == 1 && bus.writes[0].command == 0x02 && !d._isScreenOn);
  }
  bus.clear(); show(a); CHECK(d._isScreenOn);
  auto w = bus.writes; free(d._grayBase); return w;
}
int main() {
  for (bool aa : {false, true}) {
    const auto normal = turn(false, aa), after = turn(true, aa);
    Writes rest; size_t pon = 0, refresh = 0;
    for (const auto& w : after) {
      if (w.command == 0x04) { CHECK(refresh == 0); ++pon; continue; }  // powered before the waveform
      refresh += w.command == 0x12; rest.push_back(w);
    }
    CHECK(pon == 1 && refresh >= 1 && rest.size() == normal.size());
    size_t bytes = 0;
    for (size_t i = 0; i < rest.size(); ++i) {
      CHECK(rest[i].command == normal[i].command && rest[i].bytes == normal[i].bytes);
      bytes += rest[i].bytes.size();
    }
    std::printf("PANEL aa=%d identical_after_idle=1 refreshes=%zu spi_bytes=%zu\n", aa, refresh, bytes);
  }
  {  // never while a waveform is running
    Uc8279X4Driver d; EpdBus bus; d.begin(bus); const auto p = page(3);
    d.displayStart(bus, p.data(), nullptr, RefreshMode::Fast, false);
    bus.clear(); d.controllerIdle(bus); CHECK(bus.writes.empty());
    d.displayFinish(bus, p.data()); free(d._grayBase);
  }
  std::puts("panel idle power-off: image commands unchanged");
}
