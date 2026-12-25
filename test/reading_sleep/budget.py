"""Battery and speed budget for the X4 Pro reading with the light off.

Datasheet typicals, not measurements of this board. Prints the old polling loop, the
new light-sleep loop, and the hard limits. Battery 1100 mAh (Xteink FAQ).
"""
CAP = 1100.0
# mA. ESP32-S3 datasheet v2.2 tables 5-9/5-10 (typ1 .. typ2); GT911 datasheet 10.4.
IDLE80 = (22.0, 36.1)      # both cores idle at 80 MHz
IDLE240 = (32.9, 47.6)     # both cores idle at 240 MHz
RUN240 = (51.2, 65.9)      # one core busy at 240 MHz
SLEEP = 0.240 + 0.140      # light sleep + 8 MB octal PSRAM
TOUCH = 3.3                # GT911 green mode, needed for tap-to-turn
EXTRA = (0.0, 5.0)         # unknown board/panel/SD draw, same before and after
PAGE_MA_S = (30.0, 30.0)   # assumed extra charge of one e-ink refresh, mA*s
BUSY_S = 1.0               # page turn incl. waveform, CPU busy
SETTLE_S = 0.8             # reading_sleep::SETTLE_MS
OLD_IDLE_S = 3.0           # IDLE_POWER_SAVING_MS
WAKE_DUTY = 0.005 / 0.505  # 5 ms pass (assumed) per 500 ms slice


def hours(page_s, i, new):
    turn = RUN240[i] * BUSY_S + PAGE_MA_S[i]
    if new:
        rest = page_s - BUSY_S - SETTLE_S
        idle = IDLE240[i] * SETTLE_S + rest * (SLEEP + WAKE_DUTY * IDLE80[i])
    else:
        idle = IDLE240[i] * OLD_IDLE_S + (page_s - BUSY_S - OLD_IDLE_S) * IDLE80[i]
    return CAP / ((turn + idle) / page_s + TOUCH + EXTRA[i])


print("page_s  old_h        new_h         gain")
for page_s in (20, 40, 60):
    old = [hours(page_s, i, False) for i in (0, 1)]
    new = [hours(page_s, i, True) for i in (0, 1)]
    print(f"{page_s:>4}  {old[1]:4.0f}-{old[0]:<4.0f}   {new[1]:5.0f}-{new[0]:<5.0f}   "
          f"{min(n / o for n, o in zip(new, old)):.1f}x-{max(n / o for n, o in zip(new, old)):.1f}x")
for i in (0, 1):
    old = hours(40, i, False)
    need = CAP / (old * 100)
    print(f"100x battery at 40 s/page means {old * 100:.0f} h at {need:.2f} mA average; touch alone needs {TOUCH} mA")
wave, bw, aa = 443, 120016 * 8 / 10e6 * 1000, 240257 * 8 / 10e6 * 1000
print(f"page turn floor: waveform {wave} ms (recorded in the driver); bus {bw:.0f} ms B/W, {aa:.0f} ms anti-aliased")
print(f"infinitely fast software: B/W {(wave + bw) / wave:.2f}x at most once the bus is free too; 100x would need {(wave + bw) / 100:.1f} ms")
