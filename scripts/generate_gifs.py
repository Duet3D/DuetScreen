#!/usr/bin/env python3
# pyright: strict
"""Make the animated pictures of the screen in use that the docs show, docs/images/showcase/<name>.gif.

Each is a storyboard: a test in tests/src/test_cases/UI/Showcase/ uses the screen as a person
does, connected to the simulated Duet, with a finger (a ring) gliding to what it taps or drags. The UI's
time runs 40 ms at a time, so what moves on the screen moves in the GIF. Run with DUETSCREEN_SHOWCASE
naming a folder, the tests film each storyboard there (see tests/src/test_utils/Storyboard.h): its frames,
and how long each shows, in frames.json. This builds the tests, films every storyboard into
out/showcase/, and makes a GIF of each.

    scripts/generate_gifs.py                      build, film every storyboard, make every GIF
    scripts/generate_gifs.py --skip-configure     the same, without configuring CMake first
    scripts/generate_gifs.py --skip-filming move  only make move.gif, from the frames last filmed
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING, TypedDict, cast

from common import cmake
from common.project import ROOT, complete, complete_with, output

if TYPE_CHECKING:
    from PIL.Image import Image

FILMED = ROOT / 'out' / 'showcase'
"""Where the storyboards are filmed, a folder for each."""

GIFS = ROOT / 'docs' / 'images' / 'showcase'
"""Where the GIFs are written."""

TESTS = 'TestShowcase*'
"""The storyboard tests, as a Google Test filter."""

BACKGROUND = (40, 42, 46)
"""Around a frame smaller than the GIF, as a portrait frame in a GIF whose screen turns: a neutral dark grey."""

PALETTE_SAMPLES = 24
"""How many of a storyboard's frames its GIF's colours are chosen from."""


class Frame(TypedDict):
    """A frame, as frames.json lists it."""
    file: str
    ms: int


@dataclass(frozen=True)
class Options:
    """The command line, typed."""
    names: list[str]
    skip_filming: bool
    scale: float
    preset: str
    skip_configure: bool
    skip_build: bool


def storyboards() -> list[str]:
    """The storyboards filmed so far."""
    return sorted(d.name for d in FILMED.glob('*') if (d / 'frames.json').exists())


def parse_options(argv: Sequence[str]) -> Options:
    """Read the command line."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    complete_with(parser.add_argument('names', nargs='*', metavar='name',
                                      help='only make the GIFs of these storyboards (default: every one)'), storyboards)
    parser.add_argument('--skip-filming', action='store_true',
                        help='make the GIFs from the frames last filmed, without building or running the tests')
    parser.add_argument('--scale', type=float, default=0.75,
                        help="the GIFs' size against the screen's, to keep the files small (default: 0.75)")
    complete_with(parser.add_argument('-p', '--preset', default='Test',
                                      help='the CMake preset whose tests film the storyboards (default: Test)'),
                  cmake.local_presets)
    parser.add_argument('--skip-configure', action='store_true', help='build the tests without configuring first')
    parser.add_argument('--skip-build', action='store_true', help='film with the tests as last built')
    complete(parser)
    return Options(**vars(parser.parse_args(argv)))


def storyboard_tests(binary: Path) -> list[str]:
    """The storyboard tests in the test binary, each as suite.name."""
    listing = output([binary, f'--gtest_filter={TESTS}', '--gtest_list_tests']) or ''
    tests: list[str] = []
    suite = ''
    for line in listing.splitlines():
        if not line.startswith(' '):
            suite = line.strip()
        elif line.strip():
            tests.append(suite + line.split('#')[0].strip())
    return tests


def film_one(binary: Path, test: str) -> tuple[str, bool, str]:
    """Film one storyboard in a process of its own, as CTest runs each test, so settings one changes (the theme, the
    UI's size) don't carry into the next; the test, whether it passed, and what it printed."""
    result = subprocess.run([str(binary), f'--gtest_filter={test}'], cwd=ROOT, capture_output=True, text=True,
                            env={**os.environ, 'DUETSCREEN_SHOWCASE': str(FILMED)}, check=False)
    return test, result.returncode == 0, result.stdout + result.stderr


def film(options: Options) -> bool:
    """Build the tests, if asked, and film every storyboard, several at once; whether all of them passed."""
    if not options.skip_configure and not cmake.configure(options.preset):
        sys.exit('Configuring failed')
    if not options.skip_build and not cmake.build(options.preset, ['DuetScreen.tests']):
        sys.exit('Building the tests failed')
    # Every storyboard is filmed afresh: one renamed or removed since leaves no frames to make a GIF of
    shutil.rmtree(FILMED, ignore_errors=True)
    FILMED.mkdir(parents=True)
    binary = cmake.build_dir(options.preset) / 'tests' / 'DuetScreen.tests'
    tests = storyboard_tests(binary)
    if not tests:
        sys.exit(f'{binary.relative_to(ROOT)} has no storyboard tests ({TESTS})')
    passed = True
    with ThreadPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) // 2)) as pool:
        for test, ok, printed in pool.map(film_one, [binary] * len(tests), tests):
            print(f'{"Filmed" if ok else "FAILED"} {test}', flush=True)
            if not ok:
                passed = False
                print('\n'.join(printed.splitlines()[-30:]))
    return passed


def frames_of(name: str) -> list[Frame]:
    """A storyboard's frames, in order, as it was last filmed."""
    return cast(list[Frame], json.loads((FILMED / name / 'frames.json').read_text())['frames'])


def centred(picture: Image, width: int, height: int) -> Image:
    """`picture` in the middle of a canvas `width` by `height`, the rest of it BACKGROUND."""
    from PIL import Image as PilImage

    canvas = PilImage.new('RGB', (width, height), BACKGROUND)
    canvas.paste(picture, ((width - picture.width) // 2, (height - picture.height) // 2))
    return canvas


def make_gif(name: str, options: Options) -> Path:
    """Make the GIF of a storyboard's frames, and say where it is."""
    from PIL import Image as PilImage, ImageOps  # Only needed here, so --help works without Pillow

    frames = frames_of(name)
    if not frames:
        sys.exit(f'{name} was filmed with no frames')
    pictures: list[Image] = []
    for frame in frames:
        with PilImage.open(FILMED / name / frame['file']) as image:
            picture = image.convert('RGB')
        pictures.append(ImageOps.scale(picture, options.scale, PilImage.Resampling.LANCZOS)
                        if options.scale != 1 else picture)

    # A storyboard whose screen turns (portrait) has frames of both shapes: each is centred on a canvas that holds
    # either, as a screen seen turning
    width = max(p.width for p in pictures)
    height = max(p.height for p in pictures)
    if any(p.size != (width, height) for p in pictures):
        pictures = [centred(p, width, height) for p in pictures]

    # One palette for every frame, chosen by octree from frames across the storyboard: a pixel that doesn't change
    # keeps its colour, so each frame stores only what moved. Median cut, Pillow's own choice, gives the few pixels
    # of a small bright thing (a thumbnail, a colour key) no colour of their own, turning a green cube grey.
    step = max(1, len(pictures) // PALETTE_SAMPLES)
    samples = pictures[::step]
    sheet = PilImage.new('RGB', (pictures[0].width, pictures[0].height * len(samples)))
    for i, sample in enumerate(samples):
        sheet.paste(sample, (0, pictures[0].height * i))
    palette = sheet.quantize(256, PilImage.Quantize.FASTOCTREE, dither=PilImage.Dither.NONE)
    indexed = [p.quantize(palette=palette, dither=PilImage.Dither.NONE) for p in pictures]

    gif = GIFS / f'{name}.gif'
    gif.parent.mkdir(parents=True, exist_ok=True)
    indexed[0].save(gif, save_all=True, append_images=indexed[1:], duration=[f['ms'] for f in frames], loop=0,
                    optimize=False)
    return gif


def main() -> int:
    """Film the storyboards, unless asked not to, and make their GIFs."""
    options = parse_options(sys.argv[1:])
    passed = options.skip_filming or film(options)
    if unknown := sorted(set(options.names) - set(storyboards())):
        sys.exit(f'Nothing filmed for {", ".join(unknown)} in {FILMED.relative_to(ROOT)}')
    for name in options.names or storyboards():
        gif = make_gif(name, options)
        seconds = sum(f['ms'] for f in frames_of(name)) / 1000
        print(f'{gif.relative_to(ROOT)}: {len(frames_of(name))} frames, {seconds:.1f} s, '
              f'{gif.stat().st_size // 1024} KB')
    if not passed:
        print('Some storyboard tests failed: their GIFs show what was filmed before they failed')
    return 0 if passed else 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
