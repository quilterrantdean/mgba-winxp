#!/usr/bin/env python3
"""Test SDL2 renderer selection, VSync policy and forced-driver fallback rules.

The production selection helpers are compiled with stub SDL driver APIs. This
checks policy and failures, not a real Direct3D/software driver or XP runtime.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'src/platform/sdl/sw-sdl2.c').read_text()
start = source.index('static int _mSDLSWFindRendererDriver(')
end = source.index('\n#endif\n\nvoid mSDLSWCreate', start)
helpers = source[start:end]

main_source = (root / 'src/platform/sdl/main.c').read_text()
for value in ('"auto"', '"direct3d"', '"software"', '"sdlVSync"'):
    assert value in main_source
config = (root / 'res/mgba-sdl-config.ini').read_text()
assert 'sdlRenderer=auto' in config
assert 'sdlVSync=0' in config
assert 'mCoreConfigSetDefaultIntValue(&renderer.core->config, "sdlVSync", false)' in main_source

preamble = r'''
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef unsigned int Uint32;
#define SDL_RENDERER_SOFTWARE 0x01U
#define SDL_RENDERER_ACCELERATED 0x02U
#define SDL_RENDERER_PRESENTVSYNC 0x04U
enum mSDLRendererPreference {
    mSDL_RENDERER_PREFERENCE_AUTO,
    mSDL_RENDERER_PREFERENCE_DIRECT3D,
    mSDL_RENDERER_PREFERENCE_SOFTWARE
};
struct SDL_Window { int unused; };
struct SDL_Renderer { int driver; Uint32 flags; };
typedef struct SDL_Renderer SDL_Renderer;
struct SDL_RendererInfo { const char* name; };
typedef struct SDL_RendererInfo SDL_RendererInfo;
struct mSDLRenderer {
    struct SDL_Window* window;
    enum mSDLRendererPreference sdlRendererPreference;
    bool sdlVSyncEnabled;
    bool sdlVSyncActive;
};
static const char* driverNames[4];
static int driverCount;
static struct { int driver; Uint32 flags; } createCalls[8];
static SDL_Renderer renderers[8];
static int numCreateCalls;
static bool failVSync;
static bool failAccelerated;
static bool failSoftware;
static char lastLog[256];
static const char* SDL_GetError(void) { return "stub SDL error"; }
static int SDL_GetNumRenderDrivers(void) { return driverCount; }
static int SDL_GetRenderDriverInfo(int index, struct SDL_RendererInfo* info) {
    if (index < 0 || index >= driverCount) return -1;
    info->name = driverNames[index];
    return 0;
}
static SDL_Renderer* SDL_CreateRenderer(struct SDL_Window* window, int driver, Uint32 flags) {
    (void) window;
    assert(numCreateCalls < 8);
    createCalls[numCreateCalls].driver = driver;
    createCalls[numCreateCalls].flags = flags;
    int call = numCreateCalls++;
    if ((flags & SDL_RENDERER_PRESENTVSYNC) && failVSync) return NULL;
    if ((flags & SDL_RENDERER_ACCELERATED) && failAccelerated) return NULL;
    if ((flags & SDL_RENDERER_SOFTWARE) && failSoftware) return NULL;
    renderers[call].driver = driver;
    renderers[call].flags = flags;
    return &renderers[call];
}
static void testLog(const char* format, ...) {
    (void) format;
    strcpy(lastLog, "logged");
}
#define mLOG(category, level, ...) testLog(__VA_ARGS__)
static void resetCalls(void) {
    numCreateCalls = 0;
    failVSync = false;
    failAccelerated = false;
    failSoftware = false;
    lastLog[0] = '\0';
}
'''

tests = r'''
int main(void) {
    struct SDL_Window window = {0};
    struct mSDLRenderer renderer = { .window = &window };
    SDL_Renderer* selected;

    renderer.sdlVSyncEnabled = true;

    // Auto retains the original preference/fallback sequence when VSync is enabled.
    renderer.sdlRendererPreference = mSDL_RENDERER_PREFERENCE_AUTO;
    driverNames[0] = "direct3d";
    driverNames[1] = "software";
    driverCount = 2;
    resetCalls();
    failVSync = true;
    failAccelerated = true;
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 3);
    assert(createCalls[0].driver == -1);
    assert(createCalls[0].flags == (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
    assert(createCalls[1].driver == -1 && createCalls[1].flags == SDL_RENDERER_ACCELERATED);
    assert(createCalls[2].driver == -1 && createCalls[2].flags == SDL_RENDERER_SOFTWARE);
    assert(!renderer.sdlVSyncActive);

    // VSync enabled uses the SDL presentation flag and records the active state.
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 1);
    assert(createCalls[0].flags == (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
    assert(renderer.sdlVSyncActive);

    // Disabling SDL VSync skips that attempt while keeping accelerated selection.
    renderer.sdlVSyncEnabled = false;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 1);
    assert(createCalls[0].flags == SDL_RENDERER_ACCELERATED);
    assert(!renderer.sdlVSyncActive);

    renderer.sdlVSyncEnabled = true;

    // Force Direct3D: retry without VSync on that driver, never software.
    renderer.sdlRendererPreference = mSDL_RENDERER_PREFERENCE_DIRECT3D;
    resetCalls();
    failVSync = true;
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 2);
    assert(createCalls[0].driver == 0);
    assert(createCalls[0].flags == (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
    assert(createCalls[1].driver == 0 && createCalls[1].flags == SDL_RENDERER_ACCELERATED);
    assert(!renderer.sdlVSyncActive);

    // Forced Direct3D with VSync disabled creates the same driver directly without the flag.
    renderer.sdlVSyncEnabled = false;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 1);
    assert(createCalls[0].driver == 0 && createCalls[0].flags == SDL_RENDERER_ACCELERATED);
    assert(!renderer.sdlVSyncActive);
    renderer.sdlVSyncEnabled = true;

    // The preference also recognizes Direct3D 11 on SDL builds that provide it.
    driverNames[0] = "software";
    driverNames[1] = "direct3d11";
    driverCount = 2;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 1 && createCalls[0].driver == 1);

    // Force software by name with no accelerated or automatic fallback.
    renderer.sdlRendererPreference = mSDL_RENDERER_PREFERENCE_SOFTWARE;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(selected && numCreateCalls == 1);
    assert(createCalls[0].driver == 0 && createCalls[0].flags == SDL_RENDERER_SOFTWARE);

    // Missing or failing forced drivers return an error; they do not fall back.
    renderer.sdlRendererPreference = mSDL_RENDERER_PREFERENCE_DIRECT3D;
    driverNames[0] = "software";
    driverCount = 1;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(!selected && numCreateCalls == 0 && lastLog[0]);

    driverNames[0] = "direct3d";
    driverNames[1] = "software";
    driverCount = 2;
    resetCalls();
    failVSync = true;
    failAccelerated = true;
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(!selected && numCreateCalls == 2);
    assert(createCalls[0].driver == 0 && createCalls[1].driver == 0);

    renderer.sdlRendererPreference = (enum mSDLRendererPreference) 99;
    resetCalls();
    selected = _mSDLSWCreateRenderer(&renderer);
    assert(!selected && numCreateCalls == 0 && lastLog[0]);

    puts("SDL2 renderer preference, VSync and fallback tests passed");
    return 0;
}
'''

with tempfile.TemporaryDirectory() as directory:
    cfile = Path(directory) / 'sdl-renderer.c'
    binary = Path(directory) / 'sdl-renderer'
    cfile.write_text(preamble + helpers + tests)
    subprocess.run([
        os.environ.get('CC', 'cc'), '-std=c99', '-Wall', '-Wextra', '-Werror',
        str(cfile), '-o', str(binary),
    ], check=True)
    subprocess.run([str(binary)], check=True)
