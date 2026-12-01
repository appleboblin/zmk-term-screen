#!/usr/bin/env python3
"""Turn a simulator log with a frame dump (CONFIG_TERM_SCREEN_SIM_DUMP_STEP)
into a PNG, scaled 2x. Standard library only.

Usage: sim/frame_to_png.py <log> <out.png>
The dump is RGB565, big-endian, as the panel receives it (sim.conf).
"""
import re
import struct
import sys
import zlib

W, H, SCALE = 280, 240, 2

data = bytearray(W * H * 2)
seen = 0
for line in open(sys.argv[1], errors="replace"):
    m = re.search(r"sim: frame (\d+) ([0-9a-f]+)", line)
    if m:
        off, hexs = int(m.group(1)), bytes.fromhex(m.group(2))
        data[off:off + len(hexs)] = hexs
        seen += len(hexs)
if seen < len(data):
    sys.exit(f"frame_to_png: only {seen} of {len(data)} bytes in the log")

rows = []
for y in range(H):
    row = bytearray()
    for x in range(W):
        (v,) = struct.unpack_from(">H", data, (y * W + x) * 2)
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
        row += bytes((r * 255 // 31, g * 255 // 63, b * 255 // 31)) * SCALE
    rows += [b"\0" + bytes(row)] * SCALE


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W * SCALE, H * SCALE, 8, 2, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
open(sys.argv[2], "wb").write(png)
print(f"wrote {sys.argv[2]}")
