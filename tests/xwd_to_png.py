#!/usr/bin/env python3
"""Convert 24/32-bit TrueColor XWD window dumps to PNG without third-party packages.

Usage: xwd_to_png.py INPUT.xwd [INPUT.xwd ...]  (writes INPUT.png next to each file)
"""
import struct
import sys
import zlib
from pathlib import Path


def shift_of(mask: int) -> int:
    return (mask & -mask).bit_length() - 1


def convert(path: Path) -> Path:
    data = path.read_bytes()
    fields = struct.unpack(">25I", data[:100])
    header_size, _, _, _, width, height = fields[:6]
    byte_order, bits_per_pixel, bytes_per_line = fields[7], fields[11], fields[12]
    red_mask, green_mask, blue_mask = fields[14:17]
    ncolors = fields[19]
    if bits_per_pixel not in (24, 32):
        raise ValueError(f"{path}: unsupported {bits_per_pixel} bits per pixel")
    offset = header_size + 12 * ncolors
    step = bits_per_pixel // 8
    endian = "little" if byte_order == 0 else "big"
    shifts = [shift_of(m) for m in (red_mask, green_mask, blue_mask)]
    rows = bytearray()
    for y in range(height):
        line = data[offset + y * bytes_per_line: offset + y * bytes_per_line + width * step]
        rows.append(0)
        for x in range(0, width * step, step):
            v = int.from_bytes(line[x:x + step], endian)
            rows += bytes(((v & m) >> s) & 0xFF for m, s in zip((red_mask, green_mask, blue_mask), shifts))

    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b"")
    out = path.with_suffix(".png")
    out.write_bytes(png)
    return out


if __name__ == "__main__":
    for name in sys.argv[1:]:
        print(convert(Path(name)))
