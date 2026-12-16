#!/usr/bin/env python3
"""End-to-end test for the SAMTV Cardputer firmware.

Drives the firmware over its USB-serial debug console (see src/debug_console.cpp):
synthetic key taps/holds go in, TX log lines and screenshots come back out. This
exercises the real firmware on the real board: keymap -> layering -> repeat /
hold / channel-entry logic -> Samsung IR send calls -> rendered UI.

Usage:  python tools/e2e_test.py COM4 [--shots DIR]
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from readshot import capture, open_port  # noqa: E402

TX_RE = re.compile(r"^TX (.+?) 0x([0-9A-F]{2})(.*)$")

PASS = 0
FAIL = 0
FAILURES = []


def check(name, cond, detail=""):
    global PASS, FAIL
    if cond:
        PASS += 1
        print(f"  ok   {name}")
    else:
        FAIL += 1
        FAILURES.append(f"{name}: {detail}")
        print(f"  FAIL {name}  {detail}")


class Board:
    def __init__(self, port):
        self.ser = open_port(port)
        time.sleep(0.3)
        self.buf = ""

    def close(self):
        self.ser.close()

    def read_lines(self, secs):
        end = time.time() + secs
        lines = []
        while time.time() < end:
            chunk = self.ser.read(8192)
            if chunk:
                self.buf += chunk.decode("ascii", errors="replace")
                while "\n" in self.buf:
                    line, self.buf = self.buf.split("\n", 1)
                    line = line.strip("\r")
                    if line:
                        lines.append(line)
        return lines

    def send(self, line):
        self.ser.write((line + "\r\n").encode())

    def wait_for(self, pattern, secs=1.5):
        """Wait for a line matching regex; returns list of lines seen."""
        rx = re.compile(pattern)
        end = time.time() + secs
        seen = []
        while time.time() < end:
            for line in self.read_lines(0.05):
                seen.append(line)
                if rx.search(line):
                    return seen, line
        return seen, None

    def cmd_wait(self, cmd, pattern, secs=1.5):
        self.send(cmd)
        return self.wait_for(pattern, secs)

    def drain(self, secs=0.15):
        return self.read_lines(secs)


def parse_tx(line):
    m = TX_RE.match(line)
    if not m:
        return None
    return m.group(1), int(m.group(2), 16), m.group(3).strip()


def tap_expect(board, combo, name, code, tag=""):
    lines, hit = board.cmd_wait(f"tap {combo}", r"^TX ")
    tx = parse_tx(hit) if hit else None
    ok = tx is not None and tx[0] == name and tx[1] == code
    check(f"tap {combo:<8} -> {name} 0x{code:02X}{tag}", ok, f"got {hit!r}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("--shots", default=None)
    args = ap.parse_args()

    board = Board(args.port)
    print("== boot/ping ==")
    lines = board.drain(0.4)
    for l in lines:
        print("   ", l)
    if not any("PONG" in l for l in lines):
        board.send("ping")
        lines2, hit = board.wait_for(r"^PONG$", 1.5)
        for l in lines2:
            print("   ", l)
        if not hit:
            print("no PONG -- firmware not responding; is the board in download mode?")
            return 2

    board.cmd_wait("info", r"^INFO ", 1.0)
    lines, _ = board.cmd_wait("info", r"^INFO ", 1.0)
    info = next((l for l in lines if l.startswith("INFO ")), "")
    print("  ", info)
    check("display 240x135", "display=240x135" in info, info)

    print("== keymap table ==")
    board.send("keys")
    kl = []
    deadline = time.time() + 2.0
    while time.time() < deadline:
        kl.extend(board.read_lines(0.05))
        if sum(1 for l in kl if l.startswith("MAP ")) >= 58:
            break
    maps = [l for l in kl if l.startswith("MAP ")]
    check("keymap dump", len(maps) == 58, f"{len(maps)} bindings")

    print("== base layer taps ==")
    board.drain(0.1)
    base = [
        ("w", "UP", 0x60), ("a", "LEFT", 0x65), ("s", "DOWN", 0x61), ("d", "RIGHT", 0x62),
        ("space", "OK", 0x68), ("enter", "OK", 0x68),
        ("p", "POWER", 0xE6), ("m", "MUTE", 0x0F), ("h", "HOME", 0x79), ("x", "SOURCE", 0x01),
        ("o", "MENU", 0x1A), ("e", "EXIT", 0x2D), ("t", "TOOLS", 0x4B), ("g", "GUIDE", 0x4F),
        ("i", "INFO", 0x1F), ("=", "VOL +", 0x07), ("-", "VOL -", 0x0B),
        (".", "CH +", 0x12), (",", "CH -", 0x10), ("q", "PRE-CH", 0x13), ("l", "CH LIST", 0x6B),
        ("k", "PLAY/PAUSE", 0xB9), ("r", "REWIND", 0x45), ("f", "FORWARD", 0x48),
        (";", "STOP", 0x46), ("n", "NETFLIX", 0xF3), ("z", "SLEEP", 0x03),
        ("c", "SUBTITLE", 0x25), ("bsp", "BACK", 0x58),
    ]
    for combo, name, code in base:
        tap_expect(board, combo, name, code)
        board.drain(0.05)

    print("== fn layer taps ==")
    fn = [
        ("fn+1", "HDMI 1", 0xE9), ("fn+2", "HDMI 2", 0xBE), ("fn+3", "HDMI 3", 0xC2),
        ("fn+4", "HDMI 4", 0xC5), ("fn+0", "PWR OFF", 0x98), ("fn+p", "PWR OLD", 0x02),
        ("fn+h", "AMBIENT", 0xF6), ("fn+n", "PRIME VIDEO", 0xF4), ("fn+i", "BROWSER", 0x37),
        ("fn+o", "PICTURE", 0x28), ("fn+m", "SOUND", 0x2B), ("fn+t", "E-MANUAL", 0x3F),
    ]
    for combo, name, code in fn:
        tap_expect(board, combo, name, code)
        board.drain(0.05)

    print("== opt layer taps ==")
    for combo, name, code in [("opt+1", "RED", 0x6C), ("opt+2", "GREEN", 0x14),
                              ("opt+3", "YELLOW", 0x15), ("opt+4", "BLUE", 0x16)]:
        tap_expect(board, combo, name, code)
        board.drain(0.05)

    print("== digits + channel auto-commit ==")
    digits = [("1", 0x04), ("2", 0x05), ("3", 0x06), ("4", 0x08), ("5", 0x09),
              ("6", 0x0A), ("7", 0x0C), ("8", 0x0D), ("9", 0x0E), ("0", 0x11)]
    for i, (combo, code) in enumerate(digits):
        lines, hit = board.cmd_wait(f"tap {combo}", rf"^TX {combo} 0x")
        tx = parse_tx(hit) if hit else None
        # Every 5th digit (buffer of 4 full) first commits the previous entry.
        committed = any("ch-commit" in l for l in lines)
        ok = tx is not None and tx[1] == code and committed == (i % 4 == 0 and i > 0)
        check(f"tap {combo:<8} -> {combo} 0x{code:02X}" + (" (after commit)" if i in (4, 8) else ""),
              ok, f"got {lines!r}")
        board.drain(0.05)
    board.drain(1.6)  # last digit commit
    lines, hit = board.cmd_wait("tap 1", r"^TX 1 0x04")
    lines2, hit2 = board.cmd_wait("tap 2", r"^TX 2 0x05")
    lines3, hit3 = board.wait_for(r"^TX OK 0x68 ch-commit", 2.5)
    check("channel commit OK 0x68", hit3 is not None, str(lines3))
    check("digits pipeline intact", hit is not None and hit2 is not None, "")
    # Backspace cancels pending entry, then idle sends nothing
    board.cmd_wait("tap 5", r"^TX 5 0x09", 1.0)
    lines, hit = board.cmd_wait("tap bsp", r"^TX BACK 0x58", 1.0)
    check("bsp cancels channel entry", hit is not None, str(lines))
    lines = board.drain(1.7)
    check("no commit after cancel", not any("ch-commit" in l for l in lines), str(lines))

    # E (Exit) cancels the entry like Back does: no OK commit.
    board.drain(0.2)
    board.cmd_wait("tap 6", r"^TX 6 0x0A", 1.0)
    lines, hit = board.cmd_wait("tap e", r"^TX EXIT 0x2D", 1.0)
    lines += board.drain(1.6)
    check("E cancels channel entry", hit is not None and
          not any("ch-commit" in l for l in lines), str(lines))

    # A 5th digit commits the first four before starting a new entry.
    board.drain(0.2)
    seen = []
    for d in "12345":
        ls, _ = board.cmd_wait(f"tap {d}", rf"^TX {d} 0x", 1.0)
        seen += ls
    seen += board.drain(1.8)
    txs = [l for l in seen if l.startswith("TX ")]
    want = ["TX 1 0x04 ch=1", "TX 2 0x05 ch=12", "TX 3 0x06 ch=123", "TX 4 0x08 ch=1234",
            "TX OK 0x68 ch-commit", "TX 5 0x09 ch=5", "TX OK 0x68 ch-commit"]
    check("5th digit commits first four", txs == want, str(txs))

    print("== hold: auto-repeat ==")
    board.drain(0.2)
    board.send("hold = 900")
    lines, _ = board.wait_for(r"^TX VOL \+ 0x07 repeat$", 2.2)
    lines += board.drain(0.4)
    txs = [parse_tx(l) for l in lines if l.startswith("TX ")]
    txs = [t for t in txs if t]
    vol_tx = [t for t in txs if t[0] == "VOL +"]
    check("vol hold repeats", len(vol_tx) >= 4, f"{len(vol_tx)} frames: {lines}")

    print("== hold: long-press actions ==")

    def tx_names(lines):
        return [parse_tx(l)[0] for l in lines if parse_tx(l)]

    # A long press sends only the hold code: POWER + PWR OLD would be two
    # power toggles (TV off and straight back on).
    board.drain(0.2)
    board.send("hold p 850")
    lines, _ = board.wait_for(r"^TX PWR OLD 0x02$", 2.2)
    lines += board.drain(0.6)  # past the release: it must not add a POWER
    names = tx_names(lines)
    check("hold P -> PWR OLD only", names == ["PWR OLD"], str(names))

    board.drain(0.2)
    board.send("hold bsp 850")
    lines, _ = board.wait_for(r"^TX EXIT 0x2D$", 2.2)
    lines += board.drain(0.6)
    names = tx_names(lines)
    check("hold BSP -> EXIT only", names == ["EXIT"], str(names))

    # Tap/hold keys decide on release: a 300 ms press sends POWER at release.
    board.drain(0.2)
    t0 = time.time()
    board.send("hold p 300")
    lines, hit = board.wait_for(r"^TX POWER 0xE6$", 1.5)
    dt = time.time() - t0
    check("short press P -> POWER on release", hit is not None and dt >= 0.25,
          f"{tx_names(lines)} after {dt:.2f}s")

    # Hold BSP during channel entry cancels it (EXIT, no OK commit).
    board.drain(0.2)
    board.cmd_wait("tap 7", r"^TX 7 0x0C", 1.0)
    board.send("hold bsp 850")
    lines, _ = board.wait_for(r"^TX EXIT 0x2D$", 2.2)
    lines += board.drain(1.6)
    check("hold BSP cancels channel entry", tx_names(lines) == ["EXIT"] and
          not any("ch-commit" in l for l in lines), str(lines))

    print("== arrows repeat ==")
    board.drain(0.2)
    board.send("hold w 800")
    lines, _ = board.wait_for(r"^TX UP 0x60 repeat$", 2.0)
    lines += board.drain(0.3)
    ups = [parse_tx(l) for l in lines if l.startswith("TX ")]
    ups = [t for t in ups if t and t[0] == "UP"]
    check("arrow hold repeats", len(ups) >= 3, f"{len(ups)} frames")

    print("== pages ==")

    def page_now():
        board.drain(0.1)
        board.send("info")
        ls, _ = board.wait_for(r"^INFO ", 1.0)
        info = next((l for l in ls if l.startswith("INFO")), "")
        m = re.search(r"page=(\d+)", info)
        return int(m.group(1)) if m else -1

    board.drain(0.2)
    board.cmd_wait("tap tab", r"^UI NEXT PAGE$", 1.0)
    cur = page_now()
    check("tab -> page 1", cur == 1, f"page={cur}")
    board.cmd_wait("tap ]", r"^UI NEXT PAGE$", 1.0)
    cur = page_now()
    check("] -> page 2", cur == 2, f"page={cur}")
    board.cmd_wait("tap tab", r"^UI NEXT PAGE$", 1.0)
    cur = page_now()
    check("tab wraps 2 -> 0", cur == 0, f"page={cur}")
    board.cmd_wait("tap [", r"^UI PREV PAGE$", 1.0)
    cur = page_now()
    check("[ wraps 0 -> 2", cur == 2, f"page={cur}")
    board.cmd_wait("tap [", r"^UI PREV PAGE$", 1.0)
    cur = page_now()
    check("[ -> page 1", cur == 1, f"page={cur}")
    board.cmd_wait("tap [", r"^UI PREV PAGE$", 1.0)
    cur = page_now()
    check("[ -> page 0", cur == 0, f"page={cur}")

    print("== idle redraw ==")

    def frames_now():
        board.drain(0.05)
        board.send("info")
        ls, _ = board.wait_for(r"^INFO ", 1.0)
        info = next((l for l in ls if l.startswith("INFO")), "")
        m = re.search(r"frames=(\d+)", info)
        return int(m.group(1)) if m else -1

    board.drain(1.2)  # let toast / key flash / IR pulse animations finish
    f0 = frames_now()
    board.drain(1.5)
    f1 = frames_now()
    # Only the battery poll (every 5 s) may legitimately repaint while idle.
    check("no redraw while idle", f0 >= 0 and 0 <= f1 - f0 <= 1, f"frames {f0} -> {f1}")

    if args.shots:
        print("== screenshots ==")
        os.makedirs(args.shots, exist_ok=True)
        board.drain(1.0)  # let toast expire
        for page, name in [(0, "page0_remote"), (1, "page1_smart"), (2, "page2_keys")]:
            out = os.path.join(args.shots, name + ".png")
            board.drain(0.15)
            w, h = capture(board.ser, out, page=page, scale=2)
            board.buf = ""
            check(f"shot {name}", os.path.getsize(out) > 500, out)
            time.sleep(0.1)
        # toast + pressed-key flash: tap '=' then grab immediately
        board.drain(0.1)
        board.send("page 0")
        board.drain(0.3)
        board.send("tap =")
        board.wait_for(r"^TX VOL \+ 0x07", 1.0)
        out = os.path.join(args.shots, "page0_toast_volplus.png")
        capture(board.ser, out, scale=2)
        board.buf = ""
        check("shot toast", os.path.getsize(out) > 500, out)
        # pending channel entry screenshot
        board.drain(1.8)
        board.send("tap 4")
        board.wait_for(r"^TX 4 0x08", 1.0)
        board.send("tap 2")
        board.wait_for(r"^TX 2 0x05", 1.0)
        out = os.path.join(args.shots, "page0_channel_entry.png")
        capture(board.ser, out, scale=2)
        board.buf = ""
        check("shot channel entry", os.path.getsize(out) > 500, out)
        board.drain(1.8)

    board.close()
    print(f"\n{PASS} passed, {FAIL} failed")
    for f in FAILURES:
        print("  -", f)
    return 0 if FAIL == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
