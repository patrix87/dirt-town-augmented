"""Makes the tables of src/stereo/outline_ring.cpp from the game's shaders/outline_fs.dxil.

  py -3.12 tools/outline_ring.py [--game "C:/.../steamapps/common/Dirt Town"] [--write changed.dxil]

The shader's ring of 8 steps is a constant array of 16 floats in its LLVM bitcode, in both of the file's copies of the
code: the diagonals, +-0.70710..., become +-0.5. Each float is kept in the bitcode as a VBR6 number (5 bits of value
and a bit that says more follows), and the new values take as many bits as the old ones, so the change is in place.
The file's checksum, at bytes 4 to 20, is the variant of MD5 that DXBC and DXIL containers use (DXC's
ComputeHashRetail), over the rest of the file; it is checked here on the game's own file before it is made for the
changed one. Prints the size, both checksums and the changed bytes, for the C++ file; --write also writes the changed
shader, to look at it with dxc -dumpbin.
"""

import argparse
import math
import pathlib
import struct
import sys

DEFAULT_GAME = pathlib.Path(r"C:\Program Files (x86)\Steam\steamapps\common\Dirt Town")
CHECKSUM = slice(4, 20)
HALF_ROOT = 0x3F350481  # the float the game's shader has for 0.70710..., a little under the square root of a half
MD5_SHIFTS = [7, 12, 17, 22] * 4 + [5, 9, 14, 20] * 4 + [4, 11, 16, 23] * 4 + [6, 10, 15, 21] * 4
MD5_SINES = [int(abs(math.sin(i + 1)) * 2**32) & 0xFFFFFFFF for i in range(64)]
MASK = 0xFFFFFFFF
BLOCK = 64  # bytes
LENGTH_ROOM = 56  # bytes of the last block before its length


def float_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def vbr6(value: int) -> list[int]:
    """The bits of a VBR6 number, first bit first, as LLVM's bitstream writes them."""
    bits: list[int] = []
    while True:
        chunk = value & 0x1F
        value >>= 5
        more = 1 if value else 0
        bits += [(chunk >> i) & 1 for i in range(5)] + [more]
        if not more:
            return bits


def rotate(x: int, count: int) -> int:
    return ((x << count) | (x >> (32 - count))) & MASK


def md5_block(state: list[int], block: bytes) -> list[int]:
    words = struct.unpack("<16I", block)
    a, b, c, d = state
    for i in range(64):
        if i < 16:
            mixed, word = (b & c) | (~b & d), i
        elif i < 32:
            mixed, word = (d & b) | (~d & c), (5 * i + 1) % 16
        elif i < 48:
            mixed, word = b ^ c ^ d, (3 * i + 5) % 16
        else:
            mixed, word = c ^ (b | ~d), (7 * i) % 16
        mixed = (mixed + a + MD5_SINES[i] + words[word]) & MASK
        a, d, c = d, c, b
        b = (b + rotate(mixed, MD5_SHIFTS[i])) & MASK
    return [(x + y) & MASK for x, y in zip(state, (a, b, c, d), strict=True)]


def container_checksum(data: bytes) -> bytes:
    """ComputeHashRetail: MD5's rounds, with the length first in the last block and twice it plus one at its end."""
    size = len(data)
    left = size % BLOCK
    full = size - left
    padding = b"\x80" + bytes(BLOCK - 1)
    state = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476]
    for at in range(0, full, BLOCK):
        state = md5_block(state, data[at : at + BLOCK])
    head = struct.pack("<I", (size << 3) & MASK)
    tail = struct.pack("<I", ((size << 1) | 1) & MASK)
    if left < LENGTH_ROOM:
        state = md5_block(state, head + data[full:] + padding[: LENGTH_ROOM - left] + tail)
    else:
        state = md5_block(state, data[full:] + padding[: BLOCK - left])
        rest = padding[BLOCK - left : BLOCK - left + LENGTH_ROOM].ljust(LENGTH_ROOM, b"\0")
        state = md5_block(state, head + rest + tail)
    return struct.pack("<4I", *state)


def ring(diagonal: int) -> list[int]:
    """The 16 floats of the game's kRingTaps, as bits: straight across, then the diagonals."""
    one = float_bits(1.0)
    minus = float_bits(-1.0)
    plus_d = diagonal
    minus_d = diagonal | 0x80000000
    return [minus, 0, one, 0, 0, minus, 0, one, minus_d, minus_d, plus_d, minus_d, minus_d, plus_d, plus_d, plus_d]


def bit_text(values: list[int]) -> str:
    return "".join(str(bit) for value in values for bit in vbr6(value))


def change_ring(code: bytes) -> bytes:
    stream = "".join(str((byte >> i) & 1) for byte in code for i in range(8))
    old = bit_text(ring(HALF_ROOT))
    new = bit_text(ring(float_bits(0.5)))
    if len(old) != len(new):
        sys.exit("outline_ring: the new floats take other bits than the old ones")
    places = []
    at = stream.find(old)
    while at != -1:
        places.append(at)
        at = stream.find(old, at + 1)
    if len(places) != 2:  # noqa: PLR2004: the code, and its copy for tools
        sys.exit(f"outline_ring: the ring is in the shader {len(places)} times, not twice")
    changed = bytearray(code)
    for start in places:
        for offset, (was, becomes) in enumerate(zip(old, new, strict=True)):
            if was != becomes:
                bit = start + offset
                changed[bit >> 3] ^= 1 << (bit & 7)
    changed[CHECKSUM] = container_checksum(bytes(changed[CHECKSUM.stop :]))
    return bytes(changed)


def hex_list(data: bytes) -> str:
    return ", ".join(f"0x{byte:02X}" for byte in data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", type=pathlib.Path, default=DEFAULT_GAME, help="folder of dirttown.exe")
    parser.add_argument("--write", type=pathlib.Path, help="where to write the changed shader")
    args = parser.parse_args()
    code = (args.game / "shaders" / "outline_fs.dxil").read_bytes()
    if code[CHECKSUM] != container_checksum(code[CHECKSUM.stop :]):
        sys.exit("outline_ring: the game's shader does not have the checksum this script makes")
    changed = change_ring(code)
    print(f"size {len(code)}")
    print(f"game checksum {hex_list(code[CHECKSUM])}")
    print(f"ring checksum {hex_list(changed[CHECKSUM])}")
    changes = [(at, code[at], changed[at]) for at in range(CHECKSUM.stop, len(code)) if code[at] != changed[at]]
    print(f"{len(changes)} changes:")
    for row in range(0, len(changes), 5):
        print(
            "    " + " ".join(f"{{{at}, 0x{was:02X}, 0x{becomes:02X}}}," for at, was, becomes in changes[row : row + 5])
        )
    if args.write:
        args.write.write_bytes(changed)
    return 0


if __name__ == "__main__":
    sys.exit(main())
