#!/usr/bin/env python3
"""Exercise the actual SDL key handler with a small, deterministic C harness.

No SDL window/XP runtime is emulated: this tests shortcut dispatch and state
transitions only. The cross-build and real-hardware tests remain necessary.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'src/platform/sdl/sdl-events.c').read_text()
start = source.index('static void _mSDLHandleKeypress(')
end = source.index('\n#if SDL_VERSION_ATLEAST(2, 0, 0)\nstatic void _mSDLHandleControllerButton', start)
handler = source[start:end]
rewind_start = source.index('static void _mSDLSetRewinding(')
rewind_end = source.index('\nstatic void _mSDLSetFastForward', rewind_start)
rewind_setter = source[rewind_start:rewind_end]
keys = ['UNKNOWN', 'TAB', 'BACKQUOTE', 'BACKSLASH', 'f', 'p', 'n', 'r'] + [f'F{i}' for i in range(1, 13)]
preamble = r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#define SDL_VERSION_ATLEAST(a,b,c) ((a) < 3)
#define USE_PNG
#define SDL_KEYDOWN 1
#define SDL_KEYUP 2
#define KMOD_CTRL 0xc0
#define KMOD_SHIFT 0x3
#define KMOD_NUM 0x1000
#define KMOD_CAPS 0x2000
#define KMOD_ALT 0x300
#define KMOD_GUI 0xc00
#define GUI_MOD KMOD_CTRL
#define SDL_BINDING_KEY 0
#define SDL_WINDOW_FULLSCREEN_DESKTOP 1
#define SDL_EVENTS 0
#define WARN 0
#define mLOG(...) ((void)0)
typedef int SDL_Keycode;
struct SDL_KeyboardEvent { int type, repeat; struct { int sym; uint16_t mod; } keysym; };
struct Core { void (*addKeys)(struct Core*, int); void (*clearKeys)(struct Core*, int); };
struct mCoreThread { struct Core* core; void (*frameCallback)(struct mCoreThread*); };
struct mSDLPlayer { int bindings, window, fullscreen, windowUpdated;
    struct { int rewindKey, fpsCounterKey, saveStateFlags, loadStateFlags;
        bool fastForward, rewinding, muteOnRewind, fpsCounterEnabled; } runtime; };
static void mSDLPlayerCursorActivity(struct mSDLPlayer* p) { (void)p; }
static bool paused, rewinding, mutedByRewind;
static int audioSettingsUpdates;
static bool active = true;
static int saved, loaded, screenshots, resets, failFullscreen, fullscreenCalls, saveCalls, loadCalls;
static bool mCoreThreadIsActive(struct mCoreThread* c) { (void)c; return active; }
static int mInputMapKey(int b, int t, int k) { (void)b; (void)t; (void)k; return -1; }
static void mCoreThreadInterrupt(struct mCoreThread* c) { (void)c; }
static void mCoreThreadContinue(struct mCoreThread* c) { (void)c; }
static void mCoreThreadPause(struct mCoreThread* c) { (void)c; paused = true; }
static void mCoreThreadUnpause(struct mCoreThread* c) { (void)c; paused = false; }
static void mCoreThreadTogglePause(struct mCoreThread* c) { (void)c; paused = !paused; }
static void mCoreThreadReset(struct mCoreThread* c) { (void)c; ++resets; }
static void _pauseAfterFrame(struct mCoreThread* c) { c->frameCallback = NULL; paused = true; }
static void mCoreThreadSetRewinding(struct mCoreThread* c, bool b) { (void)c; rewinding = b; }
static void _mSDLApplyAudioSettings(struct mCoreThread* c, struct mSDLPlayer* p) {
    (void)c; ++audioSettingsUpdates;
    mutedByRewind = p->runtime.rewinding && p->runtime.muteOnRewind;
}
static void _mSDLSetFastForward(struct mCoreThread* c, struct mSDLPlayer* p, bool b) { (void)c; p->runtime.fastForward = b; }
static int SDL_SetWindowFullscreen(int w, int f) { (void)w; (void)f; ++fullscreenCalls; return failFullscreen; }
static void mCoreTakeScreenshot(struct Core* c) { (void)c; ++screenshots; }
static void mCoreSaveState(struct Core* c, int n, int f) { (void)c; (void)f; saved = n; ++saveCalls; }
static void mCoreLoadState(struct Core* c, int n, int f) { (void)c; (void)f; loaded = n; ++loadCalls; }
'''
enum = 'enum { ' + ', '.join('SDLK_' + k for k in keys) + ' };\n'
tests = r'''
static struct Core core;
static struct mCoreThread thread = { .core = &core };
static struct mSDLPlayer player;
static void key(int code, int mods, int type, int repeat) {
    struct SDL_KeyboardEvent e = { .type=type, .repeat=repeat, .keysym={code, mods} };
    _mSDLHandleKeypress(&thread, &player, &e);
}
int main(void) {
    player.runtime.rewindKey = SDLK_F10;
    player.runtime.fpsCounterKey = SDLK_F8;
    const int locks[] = {0, KMOD_NUM, KMOD_CAPS, KMOD_NUM | KMOD_CAPS};
    for (unsigned i = 0; i < sizeof(locks)/sizeof(*locks); ++i) {
        player.runtime.fpsCounterEnabled = false;
        key(SDLK_F8, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(player.runtime.fpsCounterEnabled);
        key(SDLK_F8, KMOD_CTRL | locks[i], SDL_KEYDOWN, 1);
        assert(player.runtime.fpsCounterEnabled); // no repeat toggling
        key(SDLK_F8, KMOD_CTRL | locks[i], SDL_KEYUP, 0);
        key(SDLK_F8, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(!player.runtime.fpsCounterEnabled);
        key(SDLK_F8, KMOD_CTRL | KMOD_SHIFT | locks[i], SDL_KEYDOWN, 0);
        assert(!player.runtime.fpsCounterEnabled); // unrelated modifier is rejected
        key(SDLK_F8, KMOD_CTRL | KMOD_SHIFT | locks[i], SDL_KEYUP, 0);
        player.runtime.fpsCounterKey = SDLK_F7; // the configured key is honored
        key(SDLK_F7, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(player.runtime.fpsCounterEnabled);
        key(SDLK_F7, KMOD_CTRL | locks[i], SDL_KEYUP, 0);
        player.runtime.fpsCounterKey = SDLK_F8;
        key(SDLK_f, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(player.fullscreen);
        key(SDLK_f, KMOD_CTRL | locks[i], SDL_KEYDOWN, 1);
        assert(player.fullscreen); // no repeat toggling
        key(SDLK_f, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(!player.fullscreen);
        key(SDLK_n, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(thread.frameCallback && !paused);
        thread.frameCallback(&thread);
        assert(paused);
        key(SDLK_p, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(!paused && !thread.frameCallback);
        key(SDLK_p, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(paused);
        key(SDLK_p, KMOD_CTRL | locks[i], SDL_KEYDOWN, 0);
        assert(!paused);
        key(SDLK_F3, KMOD_SHIFT | locks[i], SDL_KEYDOWN, 0);
        assert(saved == 3);
        key(SDLK_F3, locks[i], SDL_KEYDOWN, 0);
        assert(loaded == 3);
    }
    // OS shortcuts must not become state loads/saves, even with lock keys.
    int saves = saveCalls, loads = loadCalls;
    const int forbiddenMods[] = { KMOD_ALT, KMOD_CTRL, KMOD_GUI,
        KMOD_ALT | KMOD_SHIFT, KMOD_CTRL | KMOD_SHIFT };
    for (unsigned i = 0; i < sizeof(locks)/sizeof(*locks); ++i) {
        for (unsigned j = 0; j < sizeof(forbiddenMods)/sizeof(*forbiddenMods); ++j) {
            for (int f = SDLK_F1; f <= SDLK_F9; ++f) {
                key(f, forbiddenMods[j] | locks[i], SDL_KEYDOWN, 0);
                key(f, forbiddenMods[j] | locks[i], SDL_KEYUP, 0);
            }
        }
    }
    assert(saveCalls == saves && loadCalls == loads);
    // After the close request, a queued plain F4 must be ignored too.
    active = false;
    key(SDLK_F4, 0, SDL_KEYDOWN, 0);
    key(SDLK_F4, KMOD_SHIFT, SDL_KEYDOWN, 0);
    key(SDLK_F12, 0, SDL_KEYDOWN, 0);
    key(SDLK_TAB, 0, SDL_KEYDOWN, 0);
    key(SDLK_F10, 0, SDL_KEYDOWN, 0);
    assert(saveCalls == saves && loadCalls == loads && screenshots == 0);
    assert(!player.runtime.fastForward && !rewinding);
    active = true;
    failFullscreen = -1;
    key(SDLK_f, KMOD_CTRL, SDL_KEYDOWN, 0);
    assert(!player.fullscreen);
    failFullscreen = 0;
    int count = fullscreenCalls;
    key(SDLK_f, KMOD_CTRL | KMOD_ALT, SDL_KEYDOWN, 0);
    assert(fullscreenCalls == count);
    key(SDLK_TAB, 0, SDL_KEYDOWN, 0); assert(player.runtime.fastForward);
    key(SDLK_TAB, 0, SDL_KEYDOWN, 1); assert(player.runtime.fastForward);
    key(SDLK_TAB, 0, SDL_KEYUP, 0); assert(!player.runtime.fastForward);
    int audioUpdates = audioSettingsUpdates;
    key(SDLK_F10, 0, SDL_KEYDOWN, 0); assert(rewinding && player.runtime.rewinding);
    key(SDLK_F10, 0, SDL_KEYDOWN, 1); assert(audioSettingsUpdates == audioUpdates);
    key(SDLK_F10, 0, SDL_KEYUP, 0); assert(!rewinding && !player.runtime.rewinding);
    assert(audioSettingsUpdates == audioUpdates && !mutedByRewind); // disabled by default
    player.runtime.muteOnRewind = true;
    key(SDLK_F10, 0, SDL_KEYDOWN, 0); assert(rewinding && mutedByRewind);
    key(SDLK_F10, 0, SDL_KEYDOWN, 1); assert(audioSettingsUpdates == audioUpdates + 1);
    key(SDLK_F10, 0, SDL_KEYUP, 0); assert(!rewinding && !mutedByRewind);
    assert(audioSettingsUpdates == audioUpdates + 2);
    player.runtime.muteOnRewind = false;
    key(SDLK_BACKSLASH, 0, SDL_KEYDOWN, 0);
    assert(thread.frameCallback);
    thread.frameCallback(&thread); assert(paused);
    key(SDLK_p, KMOD_CTRL | KMOD_NUM, SDL_KEYDOWN, 0); assert(!paused);
    key(SDLK_F12, 0, SDL_KEYDOWN, 0);
    key(SDLK_F12, 0, SDL_KEYDOWN, 1); assert(screenshots == 1);
    key(SDLK_r, KMOD_CTRL, SDL_KEYDOWN, 0); assert(resets == 1);
    puts("SDL2 shortcut dispatch PASS (FPS toggle, rewind mute, lock modifiers, holds, repeat, pause/step, fullscreen failure, states, Alt+F4, queued keys after close)");
}
'''
with tempfile.TemporaryDirectory() as directory:
    cfile = Path(directory) / 'shortcuts.c'
    binary = Path(directory) / 'shortcuts'
    cfile.write_text(preamble + enum + rewind_setter + handler + tests)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror', str(cfile), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
