"""Finding where Dirt Town keeps what the mod reads, in the game's exe: the steps of docs/game-memory.md.

  python tools/game_memory.py strings "Switch between chase and cab view"
  python tools/game_memory.py refs 0x1c3c480                 # the code that uses a string, a value or a function
  python tools/game_memory.py disasm 0xcb9f80                # the function around an address
  python tools/game_memory.py find "83 B9 ?? ?? ?? ?? 02 74"  # a byte pattern in the code

Addresses are relative to the exe's start (RVAs), as the mod's log and docs/game-memory.md give them. The exe is the
game's from Steam unless --exe names another, such as an older build kept for comparison. Needs the packages of
tools/requirements-lint.txt (pefile and capstone).
"""

import argparse
import bisect
import pathlib
import re
import struct
import sys
from collections.abc import Iterator
from dataclasses import dataclass

import capstone
import pefile
from capstone import x86

GAME_EXE = pathlib.Path("C:/Program Files (x86)/Steam/steamapps/common/Dirt Town/dirttown.exe")
CONTEXT = 12  # instructions shown before and after a reference
LONGEST_STRING = 160  # characters shown of a string


@dataclass
class Game:
    """The exe as it lies in memory, with its code sections and its functions (from the exception table)."""

    image: bytes
    code: list[tuple[int, int]]  # (start, end) of each executable section
    starts: list[int]  # function starts, sorted
    ends: list[int]  # the end of each function in starts

    def function(self, address: int) -> tuple[int, int] | None:
        i = bisect.bisect_right(self.starts, address) - 1
        if i < 0 or address >= self.ends[i]:
            return None
        return self.starts[i], self.ends[i]


def load(exe: pathlib.Path) -> Game:
    pe = pefile.PE(str(exe), fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXCEPTION"]])
    executable = pefile.SECTION_CHARACTERISTICS["IMAGE_SCN_MEM_EXECUTE"]
    code = [
        (s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize) for s in pe.sections if s.Characteristics & executable
    ]
    entries = getattr(pe, "DIRECTORY_ENTRY_EXCEPTION", [])  # set by parse_data_directories, absent without a table
    functions = sorted({(e.struct.BeginAddress, e.struct.EndAddress) for e in entries})
    return Game(
        image=bytes(pe.get_memory_mapped_image()),
        code=code,
        starts=[start for start, _ in functions],
        ends=[end for _, end in functions],
    )


def disassembler() -> capstone.Cs:
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    return md


def target(ins: capstone.CsInsn) -> int | None:
    """The address an instruction reads, writes, calls or jumps to, when it names one."""
    for op in ins.operands:
        if op.type == x86.X86_OP_MEM and op.mem.base == x86.X86_REG_RIP:
            return ins.address + ins.size + op.mem.disp
        branch = capstone.CS_GRP_JUMP in ins.groups or capstone.CS_GRP_CALL in ins.groups
        if op.type == x86.X86_OP_IMM and branch:
            return op.imm
    return None


def show(ins: capstone.CsInsn, mark: str = " ") -> str:
    return f"{mark} {ins.address:x}: {ins.bytes.hex(' ')}  {ins.mnemonic} {ins.op_str}"


def strings(game: Game, texts: list[str]) -> None:
    for text in texts:
        for m in re.finditer(re.escape(text.encode()), game.image):
            start = game.image.rfind(b"\0", 0, m.start()) + 1
            end = game.image.find(b"\0", m.start())
            print(f"{start:x}: {game.image[start:end][:LONGEST_STRING]!r}")


IMMEDIATE_SIZES = (0, 1, 2, 4)  # bytes an instruction can have after its 4-byte distance


def candidates(game: Game, wanted: int) -> Iterator[int]:
    """Places in the code whose 4 bytes are the distance to wanted from the end of an instruction, which ends 0, 1, 2
    or 4 bytes after them.

    Within a block of 64 KiB such distances share their top two bytes, so a byte search finds the few places to try."""
    block = 0x10000
    for begin, end in game.code:
        for first in range(begin, end, block):
            last = min(first + block, end)
            highs = {((wanted - place - 8) >> 16) & 0xFFFF for place in (first, last)}
            highs |= {((wanted - place - 4) >> 16) & 0xFFFF for place in (first, last)}
            for high in highs:
                needle = struct.pack("<H", high)
                found = game.image.find(needle, first + 2, last + 2)
                while found != -1:
                    place = found - 2
                    distance = struct.unpack_from("<i", game.image, place)[0]
                    if any(place + 4 + size + distance == wanted for size in IMMEDIATE_SIZES):
                        yield place
                    found = game.image.find(needle, found + 1, last + 2)


def refs(game: Game, wanted: list[int]) -> None:
    md = disassembler()
    seen: set[int] = set()
    for address in wanted:
        print(f"== the code that uses {address:x}")
        for place in candidates(game, address):
            function = game.function(place)
            if function is None or function[0] in seen:
                continue
            seen.add(function[0])
            listing = list(md.disasm(game.image[function[0] : function[1]], function[0]))
            hits = [i for i, ins in enumerate(listing) if target(ins) == address]
            if not hits:
                continue
            print(f"-- function {function[0]:x} to {function[1]:x}")
            for hit in hits:
                for i in range(max(0, hit - CONTEXT), min(len(listing), hit + CONTEXT + 1)):
                    print(show(listing[i], ">" if i == hit else " "))
                print()
        seen.clear()


def disasm(game: Game, address: int) -> None:
    function = game.function(address)
    if function is None:
        print(f"{address:x} is in no function of the exception table")
        return
    print(f"-- function {function[0]:x} to {function[1]:x}")
    for ins in disassembler().disasm(game.image[function[0] : function[1]], function[0]):
        print(show(ins, ">" if ins.address <= address < ins.address + ins.size else " "))


def find(game: Game, pattern: str) -> None:
    """Prints where the bytes, written in hex with ?? for any byte, are in the code."""
    parts = pattern.split()
    regex = re.compile(b"".join(b"." if part == "??" else re.escape(bytes.fromhex(part)) for part in parts), re.DOTALL)
    for begin, end in game.code:
        for m in regex.finditer(game.image, begin, end):
            function = game.function(m.start())
            where = f" in function {function[0]:x}" if function else ""
            print(f"{m.start():x}{where}: {m.group().hex(' ')}")


def number(text: str) -> int:
    return int(text, 16)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe", type=pathlib.Path, default=GAME_EXE, help="the game's exe")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("strings", help="the strings that contain these texts").add_argument("texts", nargs="+")
    commands.add_parser("refs", help="the code that uses these addresses").add_argument(
        "addresses", nargs="+", type=number
    )
    commands.add_parser("disasm", help="the function around an address").add_argument("address", type=number)
    commands.add_parser("find", help="a byte pattern in the code, ?? for any byte").add_argument("pattern")
    args = parser.parse_args()
    game = load(args.exe)
    if args.command == "strings":
        strings(game, args.texts)
    elif args.command == "refs":
        refs(game, args.addresses)
    elif args.command == "disasm":
        disasm(game, args.address)
    else:
        find(game, args.pattern)
    return 0


if __name__ == "__main__":
    sys.exit(main())
