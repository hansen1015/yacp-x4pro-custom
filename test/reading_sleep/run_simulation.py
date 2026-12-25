"""Simulate a week with and without light sleep, then check the analysis recovers the known drain."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from analyze_yacp_perf import CAPACITY_MAH, read, report, summarise  # noqa: E402

out = Path(sys.argv[1]) if len(sys.argv) > 1 else None
with tempfile.TemporaryDirectory(prefix="perf-log-") as directory:
    work = Path(directory)
    exe = work / "simulate.exe"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{ROOT}",
                    str(HERE / "SimulateLog.cpp"), "-o", str(exe)], check=True)
    found = {}
    for mode in ("off", "on"):
        result = subprocess.run([str(exe), mode], check=True, capture_output=True, text=True)
        path = (out or work) / f"simulated-light-sleep-{mode}.csv"
        # End with half a line, as after a power cut.
        path.write_text(result.stdout + "tick,2027-01-0", encoding="utf-8", newline="\n")
        truth = float(re.search(r"([\d.]+)$", result.stderr.strip())[1])
        rows = read([path])
        assert len(rows) == result.stdout.count("\n") - 1, "a complete row was lost"
        print(f"======== light sleep {mode}")
        report(rows)
        group = next(g for key, g in summarise(rows)[0].items() if key[0] == "light off")
        measured = group["drop"] / 100 * CAPACITY_MAH / (group["drain_s"] / 3600)
        print(f"check: analysis {measured:.2f} mA, simulated truth {truth:.2f} mA")
        assert abs(measured - truth) < 0.05 * truth, "analysis does not recover the simulated drain"
        assert group["fail"] == 0 and (group["asleep"] > 0) == (mode == "on")
        found[mode] = measured
    print(f"\nlight-off reading time, simulated: {found['off'] / found['on']:.1f}x")
