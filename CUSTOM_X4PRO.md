# X4 Pro custom build

A fork of [Sichroteph/YACP](https://github.com/Sichroteph/YACP) at v2.1.0-yacp.10405 with fixed behavior for the Xteink X4 Pro.

- No screen refresh when the light changes (slide switch or power double-click).
- Full/half refreshes are suppressed everywhere (menus, images, sleep, wake); only a manual refresh runs one.
- Fixed buttons (hidden from the settings menu):
  - Short power: sleep / wake.
  - Side Up: light on. Side Down: light off. (They no longer turn pages.)
  - Home tap: home / back. Home double tap: reader menu. Home long press: manual full refresh.
- While a page is being read with the light off, the CPU light-sleeps and wakes on a button or touch (`src/util/ReadingSleepPolicy.h`). It stays awake with the light on, on USB, or with Wi-Fi/Bluetooth on.
- On UC8279 panels the panel supply switches off after 10 s on the same page (SDK patch 008); the next turn powers it on again.

Build: `python scripts/build_yacp.py x4pro` (see the upstream docs). Build 10429 has been used for two days of reading on one X4 Pro; the results are in the README.

## Notes
- `scripts/sdk_patches/007-yacp-no-auto-full-refresh.patch` stops the display drivers from promoting paints to full/half flashes on their own (wake, after anti-aliased text, after grayscale). Apply the SDK patches once from a clean `freeink-sdk` checkout; building again on an already patched SDK fails (`git -C freeink-sdk checkout -- .` first).
- The saved settings file can no longer override the fixed power/Home button mapping.
- Flashing note: the X4 Pro has two app slots (0x10000 and 0x7F0000). If the device keeps booting an older firmware, erase the boot marker so it boots the first slot: `esptool erase-region 0xe000 0x2000`, then `write-flash 0x10000 <bin>`.
- Field log: the device appends to `/yacp-performance.csv` on the SD card every 5 minutes, at each start and before each sleep (battery, page-turn times, light sleep, restart reason; no book names). Summarise it with `python scripts/analyze_yacp_perf.py <file>`.
- To turn light sleep off, put an empty `yacp-no-light-sleep.txt` in the SD card root and restart. It is also off for the one start after a crash.
- Compiler: letter drawing builds with `-O3` and the chapter parser with `-O2`; everything else stays at `-Os`. On the emulated chip `-O2` ran more instructions for font rendering and unzip. The numbers are in `scripts/yacp_speed_optimization.py`.
- Light-sleep tests, on a PC: `python test/reading_sleep/run.py`, `run_panel.py`, `run_simulation.py`, and `budget.py` (battery estimate from datasheet values, not measured).
- To rebuild without resetting the SDK (which would drop local edits there), un-apply patches 008 and then 007 with `git -C freeink-sdk apply --ignore-whitespace --reverse <patch>`; the build puts them back.
- Build 10429 was made with one extra local edit in the SDK: `freeink-sdk/libs/hardware/SDCardManager/library.json` depends on `"SdFat": "https://github.com/greiman/SdFat.git#2.3.1"` instead of `"greiman/SdFat": "^2.3.1"`. It is not in the SDK patches.
