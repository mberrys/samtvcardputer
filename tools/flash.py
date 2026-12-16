#!/usr/bin/env python3
"""Build + flash SAMTV and make sure the firmware is actually running.

    python tools/flash.py COM4 [--no-build]

ESP32-S3 boards on the native USB-Serial/JTAG port often stay in ROM download
mode after esptool's RTS hard reset. This script flashes with PlatformIO, then
pokes the board with `ping`: if the firmware does not answer it triggers a
watchdog reset through the esptool stub, which boots the app from flash.
"""
import argparse
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def ensure_boot(port, tries=3):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from readshot import open_port
    for attempt in range(tries):
        try:
            ser = open_port(port)
        except Exception as exc:  # port may still be re-enumerating
            print("  serial open failed:", exc)
            time.sleep(1.0)
            continue
        time.sleep(0.25)
        try:
            ser.reset_input_buffer()
            for _ in range(3):
                ser.write(b"ping\r\n")
                time.sleep(0.2)
                if b"PONG" in ser.read(4096):
                    ser.close()
                    return True
            ser.close()
        except Exception as exc:
            print("  ping failed:", exc)
        # Firmware not answering: ask the esptool stub for a watchdog reset.
        print("  no PONG -> watchdog reset via stub")
        subprocess.run(
            ["esptool", "--port", port, "--before", "no-reset", "--after", "watchdog-reset", "chip-id"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(1.5)
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("--no-build", action="store_true")
    args = ap.parse_args()

    env = dict(os.environ)
    if not args.no_build:
        r = subprocess.run(["pio", "run", "-e", "cardputer"], cwd=ROOT)
        if r.returncode != 0:
            return r.returncode
    r = subprocess.run(
        ["pio", "run", "-e", "cardputer", "-t", "upload", "--upload-port", args.port], cwd=ROOT)
    if r.returncode != 0:
        return r.returncode
    time.sleep(1.0)
    if ensure_boot(args.port):
        print("firmware running, console answers PONG")
        return 0
    print("FAILED: firmware did not answer on", args.port)
    return 1


if __name__ == "__main__":
    sys.exit(main())
