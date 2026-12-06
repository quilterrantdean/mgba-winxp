#!/usr/bin/env python3
"""Test FPS and native-speed calculations used by the SDL on-screen display."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = root / 'scripts/tests/sdl-osd.c'
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'sdl-osd'
    subprocess.run([
        os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror',
        str(source), '-o', str(binary),
    ], cwd=root, check=True)
    subprocess.run([str(binary)], cwd=root, check=True)
print('SDL OSD FPS and speed tests passed')
