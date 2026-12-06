#!/usr/bin/env python3
"""Build actual rewind/PatchFast/VFS sources with native ASan/UBSan.

The harness substitutes deterministic snapshot serialization, not the rewind
algorithm or patch engine. Tests scheduling with pending work and real POSIX
threads; it is not a Windows XP runtime or ROM compatibility test.
"""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
sources = [
    'scripts/tests/rewind-regression.c',
    'src/core/rewind.c',
    'src/util/patch-fast.c',
    'src/util/vfs/vfs-mem.c',
    'src/util/vfs.c',
    'src/platform/posix/memory.c',
]
with tempfile.TemporaryDirectory() as directory:
    binary = Path(directory) / 'rewind-regression'
    subprocess.run([
        os.environ.get('CC', 'cc'), '-g', '-O1', '-Wall', '-Wextra',
        '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
        '-ffunction-sections', '-fdata-sections', '-Iinclude', '-Isrc',
        '-DENABLE_VFS', '-DENABLE_VFS_FD', '-DENABLE_DIRECTORIES',
        '-DUSE_PTHREADS', *sources, '-pthread', '-Wl,--gc-sections',
        '-o', str(binary),
    ], cwd=root, check=True)
    for case in ['patch', 'history']:
        subprocess.run([str(binary), case], cwd=root, check=True, timeout=60)
