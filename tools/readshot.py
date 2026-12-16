#!/usr/bin/env python3
"""Capture a SAMTV screenshot over USB serial and save it as a PNG.

Usage (PowerShell / bash):
    python tools/readshot.py COM4 out/screen.png [--page N] [--scale 2]

Wire format emitted by Ui::dumpRle() in src/ui.cpp:
    SHOTBEG 240 135
    RRRRCCCC              run length (hex, pixels) + RGB565 colour (hex), repeated
    SHOTEND
"""
import argparse
import struct
import sys
import time
import zlib


def rgb565_to_rgb(c):
    r = ((c >> 11) & 0x1F) * 255 // 31
    g = ((c >> 5) & 0x3F) * 255 // 63
    b = (c & 0x1F) * 255 // 31
    return bytes((r, g, b))


def write_png(path, width, height, rows, scale=1):
    """rows: list of bytearray RGB rows of length width*3."""
    if scale != 1:
        out = []
        for row in rows:
            px = b"".join(row[i:i + 3] * scale for i in range(0, len(row), 3))
            for _ in range(scale):
                out.append(px)
        rows = out
        width *= scale
        height *= scale
    raw = b"".join(b"\x00" + bytes(r) for r in rows)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(
            ">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def read_line(ser, timeout=5.0):
    end = time.time() + timeout
    buf = bytearray()
    while time.time() < end:
        b = ser.read(1)
        if not b:
            continue
        if b == b"\n":
            return buf.decode("ascii", errors="replace").strip("\r")
        buf += b
    return None


def parse_shot(ser):
    """Read a SHOTBEG..SHOTEND block from an open serial port -> (w, h, rows)."""
    line = None
    end = time.time() + 5.0
    while time.time() < end:
        line = read_line(ser, 1.0)
        if line and line.startswith("SHOTBEG"):
            break
    else:
        raise RuntimeError("no SHOTBEG received")
    _, sw, sh = line.split()
    w, h = int(sw), int(sh)
    runs = []
    while True:
        line = read_line(ser, 5.0)
        if line is None:
            raise RuntimeError("timeout inside shot")
        if line == "SHOTEND":
            break
        if len(line) == 8:
            runs.append((int(line[:4], 16), int(line[4:], 16)))
    pixels = []
    for count, colour in runs:
        pixels.extend([colour] * count)
    if len(pixels) != w * h:
        raise RuntimeError(f"pixel count {len(pixels)} != {w*h}")
    rows = []
    palette = {}
    for y in range(h):
        row = bytearray()
        for x in range(w):
            c = pixels[y * w + x]
            rgb = palette.get(c)
            if rgb is None:
                rgb = rgb565_to_rgb(c)
                palette[c] = rgb
            row += rgb
        rows.append(row)
    return w, h, rows


def open_port(port, timeout=0.05):
    """Open the Cardputer's USB-Serial/JTAG port without resetting the chip.

    pyserial asserts DTR and RTS when it opens a port; clearing them afterwards
    is the RTS/DTR sequence the ESP32-S3 USB-Serial/JTAG treats as a reset
    request, which reboots the firmware and can leave it in ROM download mode.
    Setting both lines low before open() keeps them low the whole time.
    """
    import serial
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = timeout
    ser.dtr = False
    ser.rts = False
    ser.open()
    return ser


def capture(ser, out_path, page=None, scale=1):
    """Request a screenshot on an open pyserial port and write a PNG."""
    if page is not None:
        ser.write(f"page {page}\r\n".encode())
        time.sleep(0.12)
    # give the firmware a moment to finish the redraw before asking for the frame
    ser.write(b"shot\r\n")
    w, h, rows = parse_shot(ser)
    write_png(out_path, w, h, rows, scale=scale)
    return w, h


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("out")
    ap.add_argument("--page", type=int, default=None)
    ap.add_argument("--scale", type=int, default=2)
    args = ap.parse_args()
    ser = open_port(args.port, timeout=0.1)
    time.sleep(0.2)
    w, h = capture(ser, args.out, page=args.page, scale=args.scale)
    ser.close()
    print(f"saved {args.out} ({w}x{h} -> x{args.scale})")


if __name__ == "__main__":
    sys.exit(main())
