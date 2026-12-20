# X4 Pro custom build

A fork of [Sichroteph/YACP](https://github.com/Sichroteph/YACP) at v2.1.0-yacp.10405 with fixed behavior for the Xteink X4 Pro.

- No screen refresh when the light changes (slide switch or power double-click).
- Full/half refreshes are suppressed everywhere (menus, images, sleep, wake); only a manual refresh runs one.
- Fixed buttons (hidden from the settings menu):
  - Short power: sleep / wake.
  - Side Up: light on. Side Down: light off. (They no longer turn pages.)
  - Home tap: home / back. Home double tap: reader menu. Home long press: manual full refresh.

Build: `python scripts/build_yacp.py x4pro` (see the upstream docs). Untested on hardware beyond compiling.

## Notes
- `scripts/sdk_patches/007-yacp-no-auto-full-refresh.patch` stops the display drivers from promoting paints to full/half flashes on their own (wake, after anti-aliased text, after grayscale). Apply the SDK patches once from a clean `freeink-sdk` checkout; building again on an already patched SDK fails (`git -C freeink-sdk checkout -- .` first).
- The saved settings file can no longer override the fixed power/Home button mapping.
- Flashing note: the X4 Pro has two app slots (0x10000 and 0x7F0000). If the device keeps booting an older firmware, erase the boot marker so it boots the first slot: `esptool erase-region 0xe000 0x2000`, then `write-flash 0x10000 <bin>`.
