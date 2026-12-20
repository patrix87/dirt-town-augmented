"""Draws the launcher's icon, src/launcher/launcher.ico: VR goggles in the launcher's dark earth on the yellow of the
game's machines. Plain Python (zlib and struct), so it needs nothing installed.

  python tools/make_icon.py
"""

import pathlib
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
ICON = ROOT / "src/launcher/launcher.ico"
SIZES = (16, 24, 32, 48, 64, 256)
SAMPLES = 4  # per side of a pixel, for smooth edges

YELLOW = (242, 179, 33)  # the launcher's kYellow
DARK = (28, 26, 23)  # its kBackground


def rounded_box(x: float, y: float, left: float, top: float, right: float, bottom: float, radius: float) -> bool:
    nearest_x = min(max(x, left + radius), right - radius)
    nearest_y = min(max(y, top + radius), bottom - radius)
    return (x - nearest_x) ** 2 + (y - nearest_y) ** 2 <= radius**2


def colour_at(x: float, y: float) -> tuple[int, int, int, int]:
    """The icon's colour at a point of the unit square, y down."""
    if not rounded_box(x, y, 0.02, 0.02, 0.98, 0.98, 0.2):
        return (0, 0, 0, 0)
    goggles = rounded_box(x, y, 0.12, 0.31, 0.88, 0.69, 0.15)
    lens = any((x - cx) ** 2 + (y - 0.5) ** 2 <= 0.115**2 for cx in (0.33, 0.67))
    nose = abs(x - 0.5) < 0.09 - (0.69 - y) * 0.5 and y > 0.55  # a notch for the nose, under the middle
    strap = 0.44 < y < 0.56 and (x < 0.12 or x > 0.88)
    if (goggles and not lens and not nose) or strap:
        return (*DARK, 255)
    return (*YELLOW, 255)


def pixels(size: int) -> bytes:
    rows = bytearray()
    for row in range(size):
        rows.append(0)  # PNG: no filter
        for column in range(size):
            total = [0, 0, 0, 0]
            for i in range(SAMPLES):
                for j in range(SAMPLES):
                    x = (column + (i + 0.5) / SAMPLES) / size
                    y = (row + (j + 0.5) / SAMPLES) / size
                    r, g, b, a = colour_at(x, y)
                    total = [total[0] + r * a, total[1] + g * a, total[2] + b * a, total[3] + a]
            alpha = total[3] / (SAMPLES * SAMPLES)
            if total[3] == 0:
                rows += bytes(4)
            else:
                rows += bytes((round(total[0] / total[3]), round(total[1] / total[3]), round(total[2] / total[3])))
                rows.append(round(alpha))
    return bytes(rows)


def png(size: int) -> bytes:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)  # 8 bits, RGBA
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(pixels(size), 9))
        + chunk(b"IEND", b"")
    )


def ico(images: list[tuple[int, bytes]]) -> bytes:
    """An .ico of PNG images, which Windows reads since Vista."""
    directory = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    for size, data in images:
        side = 0 if size >= 256 else size  # 0 stands for 256
        entries += struct.pack("<BBBBHHII", side, side, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    return directory + entries + b"".join(data for _, data in images)


def main() -> int:
    ICON.write_bytes(ico([(size, png(size)) for size in SIZES]))
    print(f"make_icon: wrote {ICON}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
