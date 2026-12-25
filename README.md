# YACP custom build for the Xteink X4 Pro

A personal fork of [Sichroteph/YACP](https://github.com/Sichroteph/YACP) (from v2.1.0-yacp.10405) for the **Xteink X4 Pro
only**. It aims for longer reading time per charge, no unwanted screen flashes and fixed buttons.

## What is different from YACP

| Change | What it does |
| --- | --- |
| **CPU sleep between page turns** | With the light off and a book open, the CPU sleeps and wakes on a button or touch. |
| **Screen power-off** | On UC8279 panels, the panel supply switches off after 10 seconds on the same page. |
| **New sleep screen** | A large cover with reading time, time left, progress, speed, estimated finish date and a charge forecast. |
| **Performance log** | Writes battery level, page-turn times and CPU sleep to a CSV file on the SD card. It records no book names. |
| **Compiler tuning** | Builds letter drawing with `-O3` and the chapter parser with `-O2`. In emulator tests they ran 15% and 25% fewer instructions. |
| **No automatic full refresh** | Menus, images, sleep and wake no longer flash the screen. You start a full refresh yourself. |
| **No refresh when the light changes** | Switching the light on or off leaves the page alone. |
| **Fixed buttons** | See the table below. They cannot be changed in the settings. |
| **Faster gray pass** | Runs the UC8279 smooth-text pass at a faster setting. |

All of these are in the current [release](https://github.com/hansen1015/yacp-x4pro-custom/releases/latest), build 10429.
The performance log stays on the SD card; the reader does not send it anywhere.

### Buttons

| Button | Action |
| --- | --- |
| Power, short press | Sleep or wake |
| Side Up / Side Down | Light on / light off (they no longer turn pages) |
| Home, tap | Home or back |
| Home, double tap | Reader menu |
| Home, long press | Full refresh |

## Results on a real X4 Pro

The reader logs its own battery level and page-turn times. These figures come from one X4 Pro running build 10429 over
53 hours of normal use, with 7.2 hours of reading and 382 page turns. When the light was on, it was set to 10% brightness
and fully warm.

### Battery

| | Light off | Light on |
| --- | ---: | ---: |
| Reading time logged | 5.7 h | 1.0 h |
| Battery used | 4.5% | 3.6% |
| Battery used per hour of reading | 0.8% | 3.6% |
| **Projected reading time per charge** | **about 126 h** | **about 27 h** |
| Range across 5-minute samples (middle 80%) | 119 to 154 h | 27 to 29 h |
| Time the CPU was asleep | 94.5% | 0% |

The other half hour of reading mixed light on and light off, so it is not in the table.

- **Overall:** the battery went from 77.9% to 68.1% in those 53 hours, including the time switched off. At that pace, one
  charge lasts about three weeks.
- **Switched off:** about 45 hours of standby used roughly 0.1% in total, too little to measure reliably.
- **Why light off lasts so long:** in a typical 5 minutes with about four page turns, the CPU is awake for only 12
  seconds. About 4 of those are the page turns; the rest is mostly the short wait after each touch and preparing the next
  page.
- **Why light on uses more:** in build 10429 the CPU stays awake to keep the light running. At 10% brightness, that probably
  costs far more than the light itself. A version that sleeps with the light on is being tested.

### Page turns

| | Time |
| --- | ---: |
| Average, from touch to finished page | 1.07 s |
| Typical turn | about 0.9 s |
| Slowest turn, just after a restart | 6.1 s |
| Part spent preparing the page image | 0.09 s |

Page turns are **not** noticeably faster than before. Software takes less than a tenth of the time; most of the rest is
sending the image to the e-ink panel and waiting for the ink to move.

### Reliability

- No crashes in 44 starts.
- 40,728 CPU sleeps. Two failed to start, and the reader carried on normally.

### How far to trust this

- One device, one reader and about 10% of one charge. Hours per charge are projected from the battery gauge, not from a
  full discharge.
- There is no measured "before" figure. A calculation from datasheet values gave about 30 hours with the light off and no
  CPU sleep, so the gain is roughly 4x, but that is an estimate.
- To check your own reader, copy `yacp-performance.csv` from the SD card and run
  `python scripts/analyze_yacp_perf.py yacp-performance.csv`.

## Install

Only for the Xteink X4 Pro. If it already runs YACP:

1. Copy the `.bin` from the [release page](https://github.com/hansen1015/yacp-x4pro-custom/releases/latest) to the SD card.
2. Open **Settings > SD Card Firmware Update**, choose the file and confirm.
3. Do not turn the reader off during the update.

If page turns become slow or a press is missed, put an empty file named `yacp-no-light-sleep.txt` in the main folder of
the SD card and restart. That turns the CPU sleep off.

Keep a copy of your current firmware so you can go back. Build and technical notes are in
[CUSTOM_X4PRO.md](CUSTOM_X4PRO.md).

## Highlights from YACP

Everything else comes from the original project:

- **Back to your book quickly:** the reader wakes straight to your page and avoids unnecessary SD card work.
- **Home screen as a book switcher:** move between recent books and see progress and time left without opening the library.
- **Reading statistics:** daily rhythm, streaks, finished books and time left.
- **Sleep images:** your own pictures or per-book galleries, converted for the e-ink screen.
- **Smooth chapter changes:** the next chapter is prepared before you reach it.
- **More:** offline dictionary, SD card fonts and Wi-Fi file transfer.

Read more in the [YACP README](https://github.com/Sichroteph/YACP#readme) and this repository's
[user guide](USER_GUIDE.md). Some defaults and buttons in those guides do not apply to this fork.

## Credits and license

Built on [YACP](https://github.com/Sichroteph/YACP) by Sichroteph, which builds on
[CrossInk](https://github.com/uxjulia/CrossInk) and
[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). It keeps the upstream license: see
[LICENSE](LICENSE) and [licenses](licenses).
