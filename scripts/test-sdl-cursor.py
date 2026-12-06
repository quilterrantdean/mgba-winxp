#!/usr/bin/env python3
"""Test SDL2 fullscreen cursor timeout and visibility transitions.

The test compiles the production cursor helpers with a deterministic SDL clock;
it does not simulate a real window, mouse driver, or Windows XP.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'src/platform/sdl/sdl-events.c').read_text()
start = source.index('static void _mSDLSetCursorVisibility(')
end = source.index('\n#else\nvoid mSDLPlayerCursorActivity', start)
helpers = source[start:end]

event_start = source.index('void mSDLHandleEvent(')
event_end = source.index('\n#if SDL_VERSION_ATLEAST(2, 0, 0)\nstatic void _mSDLSetRumble', event_start)
event_dispatch = source[event_start:event_end]
for event in ('SDL_MOUSEMOTION', 'SDL_MOUSEBUTTONDOWN', 'SDL_MOUSEBUTTONUP', 'SDL_MOUSEWHEEL'):
    assert f'case {event}:' in event_dispatch
assert 'mSDLPlayerCursorActivity(sdlContext);' in event_dispatch

config = (root / 'res/mgba-sdl-config.ini').read_text()
assert 'cursorHideDelay=2' in config

preamble = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define SDL_VERSION_ATLEAST(a, b, c) ((a) < 3)
#define SDL_ENABLE 1
#define SDL_DISABLE 0
typedef uint32_t Uint32;
struct mSDLPlayer {
    int fullscreen;
    struct {
        int cursorHideDelay;
        Uint32 cursorLastActivity;
        bool cursorHidden;
        bool focused;
        bool minimized;
    } runtime;
};
static Uint32 fakeTicks;
static int cursorVisible = 1;
static int visibilityCalls;
static Uint32 SDL_GetTicks(void) { return fakeTicks; }
static int SDL_ShowCursor(int toggle) {
    int previous = cursorVisible;
    if (toggle == SDL_ENABLE) cursorVisible = 1;
    else if (toggle == SDL_DISABLE) cursorVisible = 0;
    ++visibilityCalls;
    return previous;
}
'''

tests = r'''
int main(void) {
    struct mSDLPlayer player = {0};
    player.fullscreen = 1;
    player.runtime.focused = true;
    player.runtime.cursorHideDelay = 2;
    player.runtime.cursorLastActivity = 100;

    player.fullscreen = 0;
    fakeTicks = 10000;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible); // inactivity alone never hides the windowed cursor
    player.fullscreen = 1;

    fakeTicks = 2099;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible && !player.runtime.cursorHidden);

    fakeTicks = 2100;
    mSDLPlayerUpdateCursor(&player);
    assert(!cursorVisible && player.runtime.cursorHidden);
    int calls = visibilityCalls;
    fakeTicks = 9000;
    mSDLPlayerUpdateCursor(&player);
    assert(visibilityCalls == calls); // no redundant hide calls

    fakeTicks = 9001;
    mSDLPlayerCursorActivity(&player);
    assert(cursorVisible && !player.runtime.cursorHidden);
    assert(player.runtime.cursorLastActivity == fakeTicks);
    fakeTicks = 11000;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible); // still below two seconds
    fakeTicks = 11001;
    mSDLPlayerUpdateCursor(&player);
    assert(!cursorVisible && player.runtime.cursorHidden);

    // Leaving fullscreen, losing focus, or minimizing must restore the cursor.
    player.fullscreen = 0;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible && !player.runtime.cursorHidden);
    player.fullscreen = 1;
    player.runtime.cursorLastActivity = fakeTicks;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible);
    fakeTicks += 2000;
    mSDLPlayerUpdateCursor(&player);
    assert(!cursorVisible);
    player.runtime.focused = false;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible);
    player.runtime.focused = true;
    player.runtime.minimized = true;
    fakeTicks += 2000;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible);

    // Zero disables auto-hide, and SDL tick wraparound is handled safely.
    player.runtime.minimized = false;
    player.runtime.cursorHideDelay = 0;
    player.runtime.cursorLastActivity = 1;
    fakeTicks = 100000;
    mSDLPlayerUpdateCursor(&player);
    assert(cursorVisible);
    player.runtime.cursorHideDelay = 2;
    player.runtime.cursorLastActivity = UINT32_MAX - 1000U;
    fakeTicks = 999U;
    mSDLPlayerUpdateCursor(&player);
    assert(!cursorVisible && player.runtime.cursorHidden);

    // Any new mouse activity immediately restores the cursor and restarts time.
    fakeTicks = 1000;
    mSDLPlayerCursorActivity(&player);
    assert(cursorVisible && !player.runtime.cursorHidden);
    assert(player.runtime.cursorLastActivity == 1000U);

    puts("SDL2 fullscreen cursor auto-hide tests passed");
    return 0;
}
'''

with tempfile.TemporaryDirectory() as directory:
    cfile = Path(directory) / 'sdl-cursor.c'
    binary = Path(directory) / 'sdl-cursor'
    cfile.write_text(preamble + helpers + tests)
    subprocess.run([
        os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror',
        str(cfile), '-o', str(binary),
    ], check=True)
    subprocess.run([str(binary)], check=True)
