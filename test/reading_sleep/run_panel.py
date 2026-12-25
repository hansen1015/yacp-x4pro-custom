"""Build and run the panel idle test against the real driver and the SDK's host stubs."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
LIB = HERE.parents[1] / "freeink-sdk/libs/display/FreeInkDisplay"
STUBS = LIB / "test/host/pro_stubs"
with tempfile.TemporaryDirectory(prefix="panel-idle-") as directory:
    out = Path(directory)
    for folder in ("driver", "lut"):
        shutil.copytree(LIB / "src" / folder, out / "src" / folder)
    (out / "src/bus").mkdir()
    shutil.copytree(LIB / "include", out / "include")
    shutil.copy2(STUBS / "EpdBus.h", out / "src/bus/EpdBus.h")
    for stub in STUBS.glob("*.h"):
        if stub.name != "EpdBus.h":
            shutil.copy2(stub, out / stub.name)
    exe = out / "test.exe"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-DARDUINO=1", "-DBOARD_HAS_PSRAM=1", f"-I{out}",
                    f"-I{out / 'include'}", str(HERE / "PanelIdleTest.cpp"),
                    str(out / "src/driver/Uc8279X4Driver.cpp"), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
