"""Copies the launcher's and the in-game menu's pictures that the tests draw into the README's pictures, docs/images/,
at half their size (the tests draw at twice the window's size; half is the window's own and a third of the bytes).
Plain Python (zlib and struct), so it needs nothing installed.

  python tools/readme_images.py [folder of the tests' pictures, build/tests/Release by default]

The pictures come from the test dtvr_launcher_preview (ctest): build and run the tests first, so they show the
launcher as it is. Game screenshots are not made here: they are added to docs/images/ by hand.
"""

import argparse
import pathlib
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
IMAGES = ROOT / "docs/images"
# The tests' pictures the README shows, under the same names.
PICTURES = ("launcher_ready.png", "menu_comfort.png", "menu_graphics.png", "menu_keys.png")
SIGNATURE = b"\x89PNG\r\n\x1a\n"
RGB = 2  # PNG colour types
RGBA = 6


def read_chunks(data: bytes) -> dict[bytes, bytes]:
    """The PNG's chunks by type, the IDAT chunks joined."""
    if not data.startswith(SIGNATURE):
        raise ValueError("not a PNG")
    chunks: dict[bytes, bytes] = {}
    pos = len(SIGNATURE)
    while pos + 8 <= len(data):
        (length,) = struct.unpack(">I", data[pos : pos + 4])
        kind = data[pos + 4 : pos + 8]
        chunks[kind] = chunks.get(kind, b"") + data[pos + 8 : pos + 8 + length]
        pos += 12 + length
    return chunks


def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def predictor(kind: int, a: int, b: int, c: int) -> int:
    """PNG's filter prediction from the left (a), above (b) and upper left (c) bytes."""
    return (0, a, b, (a + b) >> 1, paeth(a, b, c))[kind]


def unfilter(raw: bytes, width: int, height: int, bpp: int) -> list[bytes]:
    """The picture's rows of bytes, PNG's filters undone."""
    stride = width * bpp
    rows: list[bytes] = []
    above = bytearray(stride)
    pos = 0
    for _ in range(height):
        kind = raw[pos]
        line = bytearray(raw[pos + 1 : pos + 1 + stride])
        pos += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            c = above[x - bpp] if x >= bpp else 0
            line[x] = (line[x] + predictor(kind, a, above[x], c)) & 0xFF
        rows.append(bytes(line))
        above = line
    return rows


def halve(rows: list[bytes], width: int, bpp: int) -> list[bytes]:
    """Each 2 x 2 block of pixels averaged into one."""
    half: list[bytes] = []
    for y in range(0, len(rows) - 1, 2):
        top, bottom = rows[y], rows[y + 1]
        line = bytearray()
        for x in range(0, (width // 2) * 2 * bpp, 2 * bpp):
            for k in range(bpp):
                total = top[x + k] + top[x + bpp + k] + bottom[x + k] + bottom[x + bpp + k]
                line.append((total + 2) >> 2)
        half.append(bytes(line))
    return half


def filter_rows(rows: list[bytes], bpp: int) -> bytes:
    """Each row with the PNG filter that leaves the smallest differences, the usual guess for the best compression."""
    out = bytearray()
    above = bytes(len(rows[0]))
    for line in rows:
        best: tuple[int, int, bytes] | None = None
        for kind in range(5):
            filtered = bytearray(len(line))
            for x in range(len(line)):
                a = line[x - bpp] if x >= bpp else 0
                c = above[x - bpp] if x >= bpp else 0
                filtered[x] = (line[x] - predictor(kind, a, above[x], c)) & 0xFF
            cost = sum(v if v < 128 else 256 - v for v in filtered)
            if best is None or cost < best[0]:
                best = (cost, kind, bytes(filtered))
        assert best is not None
        out.append(best[1])
        out += best[2]
        above = line
    return bytes(out)


def chunk(kind: bytes, payload: bytes) -> bytes:
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def half_size_png(data: bytes) -> bytes:
    """An 8-bit RGB or RGBA PNG at half its size, without its alpha when it is opaque everywhere."""
    chunks = read_chunks(data)
    width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", chunks[b"IHDR"])
    if depth != 8 or colour not in (RGB, RGBA) or interlace != 0:
        raise ValueError("not an 8-bit RGB or RGBA PNG without interlacing")
    bpp = 4 if colour == RGBA else 3
    rows = halve(unfilter(zlib.decompress(chunks[b"IDAT"]), width, height, bpp), width, bpp)
    if bpp == 4 and all(row[3::4] == b"\xff" * (len(row) // 4) for row in rows):
        rows = [bytes(byte for i, byte in enumerate(row) if i % 4 != 3) for row in rows]
        bpp = 3
    header = struct.pack(">IIBBBBB", width // 2, height // 2, 8, RGBA if bpp == 4 else RGB, 0, 0, 0)
    body = zlib.compress(filter_rows(rows, bpp), 9)
    return SIGNATURE + chunk(b"IHDR", header) + chunk(b"IDAT", body) + chunk(b"IEND", b"")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", nargs="?", type=pathlib.Path, default=ROOT / "build/tests/Release")
    folder: pathlib.Path = parser.parse_args().folder
    missing = [name for name in PICTURES if not (folder / name).is_file()]
    if missing:
        print(f"readme_images: not in {folder}: {', '.join(missing)}; build and run ctest first", file=sys.stderr)
        return 1
    IMAGES.mkdir(parents=True, exist_ok=True)
    for name in PICTURES:
        picture = half_size_png((folder / name).read_bytes())
        (IMAGES / name).write_bytes(picture)
        print(f"readme_images: wrote docs/images/{name}, {len(picture) // 1024} KB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
