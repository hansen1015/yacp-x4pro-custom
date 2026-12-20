# X4 Pro custom build

A fork of [Sichroteph/YACP](https://github.com/Sichroteph/YACP) at v2.1.0-yacp.10405 with fixed behavior for the Xteink X4 Pro.

- No screen refresh when the light changes (slide switch or power double-click).
- Full/half refreshes are suppressed everywhere (menus, images, sleep, wake); only a manual refresh runs one.
- Fixed buttons (hidden from the settings menu):
  - Short power: sleep / wake.
  - Side Up: light on. Side Down: light off. (They no longer turn pages.)
  - Home tap: home / back. Home double tap: reader menu. Home long press: manual full refresh.

Build: `python scripts/build_yacp.py x4pro` (see the upstream docs). Untested on hardware beyond compiling.
