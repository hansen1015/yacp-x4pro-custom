"""Build and run the light-sleep test on a PC (needs a C++17 compiler as c++ or $CXX)."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
source = (ROOT / "lib/hal/HalPowerManager.cpp").read_text(encoding="utf-8")
match = re.search(r"^bool HalPowerManager::lightSleepUntilInput\(.*?^}\n", source, re.S | re.M)
assert match, "lightSleepUntilInput() not found"
with tempfile.TemporaryDirectory(prefix="reading-sleep-") as directory:
    out = Path(directory)
    (out / "extracted.inc").write_text(match[0], encoding="utf-8")
    exe = out / "test.exe"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror", f"-I{ROOT}", f"-I{out}",
                    str(HERE / "ReadingSleepTest.cpp"), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
