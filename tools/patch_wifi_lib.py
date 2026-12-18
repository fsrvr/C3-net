#!/usr/bin/env python3
import os
import shutil
import subprocess
import sys
import tempfile

IDF = os.environ.get("IDF_PATH", "/opt/esp-idf")
SRC = os.path.join(IDF, "components/esp_wifi/lib/esp32c3/libnet80211.a")
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DST = os.path.join(HERE, "libs", "libnet80211_patched.a")

os.makedirs(os.path.dirname(DST), exist_ok=True)
shutil.copyfile(SRC, DST)

with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(["ar", "x", SRC, "ieee80211_output.o"], cwd=tmp, check=True)
    path = os.path.join(tmp, "ieee80211_output.o")
    data = bytearray(open(path, "rb").read())
    data[0x300A:0x300E] = bytes([0x01, 0x45, 0x82, 0x80])
    open(path, "wb").write(data)
    subprocess.run(["ar", "r", DST, "ieee80211_output.o"], cwd=tmp, check=True)
    subprocess.run(["ar", "s", DST], cwd=tmp, check=True)

print("patched", DST)
sys.exit(0)
