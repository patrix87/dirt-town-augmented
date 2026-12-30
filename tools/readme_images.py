"""Draws the README's pictures of the interface into docs/images/: a picture of the launcher or of a tab of the in-game
menu on the right, a title and short lines on the left, over a blurred game picture (docs/images/first_person.jpg), at
1280 x 720 pixels. Microsoft Edge, without a window, draws the page; plain Python, so nothing to install.

  python tools/readme_images.py [folder of the tests' pictures, build/tests/Release by default]

The pictures of the interface (page_*.png) come from the test dtvr_launcher_preview (ctest): build and run the tests
first, so they show the launcher as it is. Game pictures are not made here: they are added to docs/images/ by hand.
"""

import argparse
import dataclasses
import html
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
IMAGES = ROOT / "docs/images"
BACKDROP = IMAGES / "first_person.jpg"
# The page is laid out at 1920 x 1080 and drawn at two thirds of it: sharp text, and a few hundred KB a picture.
LAYOUT_WIDTH, LAYOUT_HEIGHT = 1920, 1080
SCALE = 2 / 3
TIME_LIMIT = 60  # seconds for one picture; Edge takes a few
# Where Edge installs itself, under each of these folders of Windows.
EDGE_FOLDERS = ("ProgramFiles(x86)", "ProgramFiles", "LOCALAPPDATA")
EDGE = "Microsoft/Edge/Application/msedge.exe"

PAGE = """<!doctype html><meta charset="utf-8"><style>
* {{ box-sizing: border-box; margin: 0 }}
body {{ width: {width}px; height: {height}px; overflow: hidden; background: #111; color: #fff;
  font-family: Bahnschrift, 'Segoe UI'; position: relative }}
.backdrop {{ position: absolute; inset: -60px; background: url('{backdrop}') center/cover;
  filter: blur(16px) brightness(.42) saturate(1.1) }}
.row {{ position: absolute; inset: 0 40px 26px 60px; display: flex; align-items: center;
  justify-content: space-between; gap: 40px }}
.words {{ flex: 1; font-stretch: condensed; font-weight: 700 }}
h1 {{ font-size: {title_size}px; line-height: .95; color: #f2b321; text-shadow: 0 4px 18px #000 }}
ul {{ list-style: none; padding: 0; margin-top: 34px }}
li {{ font-size: 46px; line-height: 1.1; margin-bottom: 26px; padding-left: 30px; border-left: 8px solid #f2b321;
  text-shadow: 0 3px 10px #000 }}
img {{ width: {picture_width}px; border-radius: 22px; box-shadow: 0 20px 70px #000d }}
.tape {{ position: absolute; bottom: 0; left: 0; right: 0; height: 26px;
  background: repeating-linear-gradient(-45deg, #f2b321 0 34px, #16140e 34px 68px) }}
</style>
<div class="backdrop"></div>
<div class="row"><div class="words"><h1>{title}</h1><ul>{lines}</ul></div><img src="{picture}"></div>
<div class="tape"></div>
"""


@dataclasses.dataclass(frozen=True)
class Page:
    name: str  # of the tests' page_<name>.png and the README's ui_<name>.png
    title: str
    lines: tuple[str, ...]
    picture_width: int = 1180  # pixels of the layout
    title_size: int = 128  # pixels of the layout; smaller where the picture leaves a long title less room


PAGES = (
    Page(
        "launcher",
        "The launcher",
        ("Two buttons: VR or desktop", "It finds the game by itself", "No game files changed"),
        picture_width=870,  # the launcher is taller than the menu
        title_size=104,
    ),
    Page(
        "comfort", "Comfort", ("First person, in VR and on the desktop", "A level horizon", "A steady seat in the cab")
    ),
    Page("camera", "Camera", ("Softer turns and fewer bumps", "On foot and driving", "Sound follows your head in VR")),
    Page(
        "graphics",
        "Graphics",
        ("DLSS, DLAA, FSR, TAA, SMAA", "Enhanced Mirrors", "Sharper Shadows", "Advanced options to fine-tune"),
        picture_width=1050,  # the tallest tab: narrower, so that it fits in the height
    ),
    Page(
        "controls",
        "Controls",
        ("Any key, on any layout", "Gamepad, wheel, flight stick or button box", "Turn each mirror"),
    ),
    Page(
        "quality",
        "Quality of Life",
        ("Small improvements to the game itself", "Off until you turn them on"),
        title_size=104,
    ),
)


def find_edge() -> pathlib.Path | None:
    for folder in EDGE_FOLDERS:
        root = os.environ.get(folder)
        if root and (pathlib.Path(root) / EDGE).is_file():
            return pathlib.Path(root) / EDGE
    found = shutil.which("msedge")
    return pathlib.Path(found) if found else None


def page_html(page: Page, picture: pathlib.Path) -> str:
    return PAGE.format(
        width=LAYOUT_WIDTH,
        height=LAYOUT_HEIGHT,
        backdrop=BACKDROP.as_uri(),
        title_size=page.title_size,
        picture_width=page.picture_width,
        title=html.escape(page.title),
        lines="".join(f"<li>{html.escape(line)}</li>" for line in page.lines),
        picture=picture.as_uri(),
    )


def draw(edge: pathlib.Path, work: pathlib.Path, page: Page, picture: pathlib.Path) -> bytes:
    """The page as a PNG. Raises when Edge does not draw it in time."""
    source = work / f"{page.name}.html"
    drawn = work / f"{page.name}.png"
    source.write_text(page_html(page, picture), encoding="utf-8")
    command = [
        str(edge),
        "--headless",
        "--disable-gpu",
        "--no-first-run",
        "--hide-scrollbars",
        f"--user-data-dir={work / 'profile'}",  # its own, so that an open Edge is left alone
        f"--window-size={LAYOUT_WIDTH},{LAYOUT_HEIGHT}",
        f"--force-device-scale-factor={SCALE}",
        f"--screenshot={drawn}",
        source.as_uri(),
    ]
    subprocess.run(command, check=True, capture_output=True, timeout=TIME_LIMIT)
    return drawn.read_bytes()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", nargs="?", type=pathlib.Path, default=ROOT / "build/tests/Release")
    folder: pathlib.Path = parser.parse_args().folder.resolve()
    pictures = {page: folder / f"page_{page.name}.png" for page in PAGES}
    missing = [path.name for path in pictures.values() if not path.is_file()]
    if missing:
        print(f"readme_images: not in {folder}: {', '.join(missing)}; build and run ctest first", file=sys.stderr)
        return 1
    if not BACKDROP.is_file():
        print(f"readme_images: the backdrop is missing: {BACKDROP}", file=sys.stderr)
        return 1
    edge = find_edge()
    if edge is None:
        print("readme_images: Microsoft Edge not found; it draws the pictures", file=sys.stderr)
        return 1
    # Edge's processes may still hold files of their profile for a moment after it ends.
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as work:
        for page, picture in pictures.items():
            try:
                drawn = draw(edge, pathlib.Path(work), page, picture)
            except (OSError, subprocess.SubprocessError) as error:
                print(f"readme_images: Edge did not draw {page.name}: {error}", file=sys.stderr)
                return 1
            (IMAGES / f"ui_{page.name}.png").write_bytes(drawn)
            print(f"readme_images: wrote docs/images/ui_{page.name}.png, {len(drawn) // 1024} KB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
