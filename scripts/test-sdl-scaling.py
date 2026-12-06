#!/usr/bin/env python3
"""Test the resolution-independent integer-fit decision used by the SDL2 renderer.

This checks the layout policy only; it does not emulate an SDL renderer,
Direct3D driver, or Windows XP. The XP cross-build and hardware test remain
necessary for presentation behavior.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = root / 'scripts/tests/sdl-scaling.c'
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'sdl-scaling'
    subprocess.run([
        os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror',
        str(source), '-o', str(binary),
    ], cwd=root, check=True)
    subprocess.run([str(binary)], cwd=root, check=True)
print('SDL scaling policy tests passed')
