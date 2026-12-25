"""Summarise /yacp-performance.csv from an X4 Pro. Pass one or more files, oldest first.

Drain is taken from the fuel gauge, which is an estimate itself: trust a figure only
once it covers several percent of battery.
"""
import argparse
import csv
from datetime import datetime
from pathlib import Path

CAPACITY_MAH = 1100.0  # Xteink X4 Pro specification
MIN_DROP_PCT = 3.0
CRASHES = {"4": "crash", "5": "interrupt watchdog", "6": "task watchdog", "7": "watchdog", "9": "brownout"}


def number(row, key):
    try:
        return float(row[key])
    except (KeyError, TypeError, ValueError):
        return None


def read(paths):
    rows = []
    for path in paths:
        with Path(path).open(encoding="utf-8", errors="replace", newline="") as file:
            for row in csv.DictReader(file):
                # A power cut can leave half a line; the header repeats after a rotation.
                if None in row or row.get("firmware") in (None, "", "firmware") or number(row, "window_s") is None:
                    continue
                rows.append(row)
    return rows


def group_of(row):
    window = number(row, "window_s")
    if number(row, "usb_s") > 0:
        return None
    light = number(row, "light_on_s")
    if 0.1 * window < light < 0.9 * window:
        return None  # mixed: cannot be attributed
    return ("light on" if light >= 0.9 * window else "light off",
            "light sleep on" if row["light_sleep"] == "1" else "light sleep off", row["firmware"])


def summarise(rows):
    groups, standby = {}, {"hours": 0.0, "drop": 0.0, "nights": 0}
    for previous, row in zip([None] + rows, rows):
        key = group_of(row)
        if key is not None:
            g = groups.setdefault(key, dict.fromkeys(("s", "drain_s", "drop", "turns", "turn_ms", "max", "draw_ms",
                                                      "asleep", "sleeps", "input", "fail"), 0.0))
            turns = number(row, "turns")
            g["s"] += number(row, "window_s")
            g["turns"] += turns
            g["turn_ms"] += turns * number(row, "turn_avg_ms")
            g["draw_ms"] += turns * number(row, "draw_avg_ms")
            g["max"] = max(g["max"], number(row, "turn_max_ms"))
            for name, column in (("asleep", "asleep_s"), ("sleeps", "sleeps"), ("input", "input_wakes"),
                                 ("fail", "sleep_failures")):
                g[name] += number(row, column)
        if previous is None:
            continue
        before, after = number(previous, "battery_pct"), number(row, "battery_pct")
        if before is None or after is None:
            continue
        if row["event"] != "boot":
            if key is not None and after <= before + 0.5:
                groups[key]["drop"] += before - after
                groups[key]["drain_s"] += number(row, "window_s")
        elif previous["event"] == "sleep" and previous["local_time"] and row["local_time"] and after <= before + 0.5:
            form = "%Y-%m-%d %H:%M:%S"
            gap = datetime.strptime(row["local_time"], form) - datetime.strptime(previous["local_time"], form)
            hours = gap.total_seconds() / 3600 - number(row, "window_s") / 3600
            if hours >= 1:
                standby["hours"] += hours
                standby["drop"] += before - after
                standby["nights"] += 1
    return groups, standby


def report(rows):
    groups, standby = summarise(rows)
    print(f"{len(rows)} rows, {sum(r['event'] == 'boot' for r in rows)} starts")
    for (light, sleeping, firmware), g in sorted(groups.items()):
        print(f"\n{light}, {sleeping}, firmware {firmware}: {g['s'] / 3600:.1f} h, {g['turns']:.0f} page turns")
        if g["turns"]:
            print(f"  page turn: {g['turn_ms'] / g['turns']:.0f} ms average, {g['max']:.0f} ms worst; "
                  f"{g['draw_ms'] / g['turns']:.0f} ms of it is drawing")
        if g["s"]:
            print(f"  CPU halted {100 * g['asleep'] / g['s']:.0f}% of the time; {g['sleeps']:.0f} sleeps, "
                  f"{g['input']:.0f} ended by a button or touch, {g['fail']:.0f} failures")
        if g["drop"] >= MIN_DROP_PCT:
            hours = g["drain_s"] / 3600
            print(f"  battery: {g['drop']:.1f}% in {hours:.1f} h = about {g['drop'] / 100 * CAPACITY_MAH / hours:.1f} mA, "
                  f"{100 * hours / g['drop']:.0f} h per charge")
        else:
            print(f"  battery: only {g['drop']:.1f}% used so far, too little to judge (need {MIN_DROP_PCT:.0f}%)")
    if standby["nights"]:
        print(f"\nswitched off: {standby['drop']:.1f}% lost in {standby['hours']:.0f} h "
              f"({standby['drop'] / standby['hours'] * 24:.2f}% per day)")
    crashes = [r for r in rows if r["event"] == "boot" and r["reset_reason"] in CRASHES]
    print(f"\nabnormal restarts: {len(crashes)}")
    for r in crashes:
        print(f"  {r['local_time'] or 'time unknown'}: {CRASHES[r['reset_reason']]}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+")
    data = read(parser.parse_args().files)
    if not data:
        raise SystemExit("No complete rows found")
    report(data)
