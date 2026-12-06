/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include "main.h"
#include "sdl-scaling.h"
#include "sdl-osd.h"

#include <mgba/core/core.h>
#include <mgba/core/thread.h>
#include <mgba/core/version.h>

#include <stdio.h>
#include <string.h>

static bool mSDLSWInit(struct mSDLRenderer* renderer);
static void mSDLSWRunloop(struct mSDLRenderer* renderer, void* user);
static void mSDLSWDeinit(struct mSDLRenderer* renderer);

#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
#define SDL_FPS_OSD_GLYPH_WIDTH 5
#define SDL_FPS_OSD_GLYPH_HEIGHT 7
#define SDL_FPS_OSD_GLYPH_ADVANCE 6
#define SDL_FPS_OSD_MARGIN 3
#define SDL_FPS_OSD_MAX_WIDTH 192
#define SDL_FPS_OSD_HEIGHT (SDL_FPS_OSD_GLYPH_HEIGHT + SDL_FPS_OSD_MARGIN * 2)

static uint8_t mSDLSWOSDGlyphRow(unsigned char glyph, unsigned row) {
	static const uint8_t digits[10][SDL_FPS_OSD_GLYPH_HEIGHT] = {
		{ 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E },
		{ 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
		{ 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F },
		{ 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E },
		{ 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 },
		{ 0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E },
		{ 0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E },
		{ 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
		{ 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E },
		{ 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E },
	};
	if (row >= SDL_FPS_OSD_GLYPH_HEIGHT) {
		return 0;
	}
	if (glyph >= '0' && glyph <= '9') {
		return digits[glyph - '0'][row];
	}
	switch (glyph) {
	case 'F': {
		static const uint8_t rows[SDL_FPS_OSD_GLYPH_HEIGHT] = { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 };
		return rows[row];
	}
	case 'P': {
		static const uint8_t rows[SDL_FPS_OSD_GLYPH_HEIGHT] = { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 };
		return rows[row];
	}
	case 'S': {
		static const uint8_t rows[SDL_FPS_OSD_GLYPH_HEIGHT] = { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E };
		return rows[row];
	}
	case '.':
		return row == 6 ? 0x04 : 0;
	case '%': {
		static const uint8_t rows[SDL_FPS_OSD_GLYPH_HEIGHT] = { 0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13 };
		return rows[row];
	}
	default:
		return 0;
	}
}

static bool mSDLSWCreateFPSOverlay(struct mSDLRenderer* renderer) {
	if (renderer->fpsOverlay) {
		return true;
	}
	renderer->fpsOverlay = SDL_CreateTexture(renderer->sdlRenderer, SDL_PIXELFORMAT_ARGB8888,
		SDL_TEXTUREACCESS_STREAMING, SDL_FPS_OSD_MAX_WIDTH, SDL_FPS_OSD_HEIGHT);
	if (!renderer->fpsOverlay || SDL_SetTextureBlendMode(renderer->fpsOverlay, SDL_BLENDMODE_BLEND) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not initialize FPS overlay: %s", SDL_GetError());
		if (renderer->fpsOverlay) {
			SDL_DestroyTexture(renderer->fpsOverlay);
			renderer->fpsOverlay = NULL;
		}
		return false;
	}
	return true;
}

static void mSDLSWUpdateFPSOverlay(struct mSDLRenderer* renderer, double fps, double speedPercent) {
	if (!renderer->player.runtime.fpsCounterEnabled) {
		return;
	}
	if (fps < 0.0) {
		fps = 0.0;
	} else if (fps > 9999.9) {
		fps = 9999.9;
	}
	if (speedPercent < 0.0) {
		speedPercent = 0.0;
	} else if (speedPercent > 9999.0) {
		speedPercent = 9999.0;
	}

	char text[32];
	snprintf(text, sizeof(text), "%.1f FPS %.0f%%", fps, speedPercent);
	if (!renderer->player.fullscreen) {
		char title[96];
		snprintf(title, sizeof(title), "%s - %s", projectName, text);
		SDL_SetWindowTitle(renderer->window, title);
		return;
	}
	if (!mSDLSWCreateFPSOverlay(renderer)) {
		renderer->player.runtime.fpsCounterEnabled = false;
		return;
	}

	size_t length = strlen(text);
	size_t maxLength = (SDL_FPS_OSD_MAX_WIDTH - SDL_FPS_OSD_MARGIN * 2 + 1) / SDL_FPS_OSD_GLYPH_ADVANCE;
	if (length > maxLength) {
		length = maxLength;
		text[length] = '\0';
	}
	int width = SDL_FPS_OSD_MARGIN * 2 + (int) (length * SDL_FPS_OSD_GLYPH_ADVANCE) - 1;
	uint32_t pixels[SDL_FPS_OSD_MAX_WIDTH * SDL_FPS_OSD_HEIGHT];
	memset(pixels, 0, sizeof(pixels));
	for (int y = 0; y < SDL_FPS_OSD_HEIGHT; ++y) {
		for (int x = 0; x < width; ++x) {
			pixels[y * SDL_FPS_OSD_MAX_WIDTH + x] = 0xB0000000;
		}
	}
	for (size_t i = 0; i < length; ++i) {
		for (unsigned y = 0; y < SDL_FPS_OSD_GLYPH_HEIGHT; ++y) {
			uint8_t glyphRow = mSDLSWOSDGlyphRow((unsigned char) text[i], y);
			for (unsigned x = 0; x < SDL_FPS_OSD_GLYPH_WIDTH; ++x) {
				if (glyphRow & (1U << (SDL_FPS_OSD_GLYPH_WIDTH - x - 1))) {
					int pixelX = SDL_FPS_OSD_MARGIN + (int) (i * SDL_FPS_OSD_GLYPH_ADVANCE) + (int) x;
					int pixelY = SDL_FPS_OSD_MARGIN + (int) y;
					pixels[pixelY * SDL_FPS_OSD_MAX_WIDTH + pixelX] = 0xFFFFFFFF;
				}
			}
		}
	}

	SDL_Rect updateRect = { 0, 0, width, SDL_FPS_OSD_HEIGHT };
	if (SDL_UpdateTexture(renderer->fpsOverlay, &updateRect, pixels,
			SDL_FPS_OSD_MAX_WIDTH * (int) sizeof(uint32_t)) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not update FPS overlay texture: %s", SDL_GetError());
		return;
	}
	renderer->fpsOverlayWidth = width;
	renderer->fpsOverlayHeight = SDL_FPS_OSD_HEIGHT;
	renderer->fpsOverlayReady = true;
}

static void mSDLSWDrawFPSOverlay(struct mSDLRenderer* renderer) {
	if (!renderer->player.runtime.fpsCounterEnabled || !renderer->player.fullscreen || !renderer->fpsOverlay || !renderer->fpsOverlayReady) {
		return;
	}
	SDL_Rect source = { 0, 0, renderer->fpsOverlayWidth, renderer->fpsOverlayHeight };
	SDL_Rect destination = { SDL_FPS_OSD_MARGIN, SDL_FPS_OSD_MARGIN,
		renderer->fpsOverlayWidth, renderer->fpsOverlayHeight };
	SDL_RenderCopy(renderer->sdlRenderer, renderer->fpsOverlay, &source, &destination);
}
#endif

#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
static void mSDLSWUpdatePresentationRect(struct mSDLRenderer* renderer) {
	renderer->usePresentationRect = false;
	renderer->useSourceRect = false;

	int textureWidth, textureHeight;
	if (SDL_QueryTexture(renderer->sdlTex, NULL, NULL, &textureWidth, &textureHeight) != 0 ||
	    textureWidth <= 0 || textureHeight <= 0) {
		mLOG(SDL_EVENTS, WARN, "Could not query software renderer texture size: %s", SDL_GetError());
		return;
	}

	int sourceX, sourceY, sourceWidth, sourceHeight;
	if (!mSDLSWSourceRect(textureWidth, textureHeight, renderer->width, renderer->height,
			&sourceX, &sourceY, &sourceWidth, &sourceHeight)) {
		return;
	}
	renderer->sourceRect.x = sourceX;
	renderer->sourceRect.y = sourceY;
	renderer->sourceRect.w = sourceWidth;
	renderer->sourceRect.h = sourceHeight;
	renderer->useSourceRect = sourceWidth != textureWidth || sourceHeight != textureHeight;

	int outputWidth, outputHeight;
	if (SDL_GetRendererOutputSize(renderer->sdlRenderer, &outputWidth, &outputHeight) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not query software renderer output size: %s", SDL_GetError());
		SDL_GetWindowSize(renderer->window, &outputWidth, &outputHeight);
	}
	if (outputWidth <= 0 || outputHeight <= 0) {
		return;
	}
	renderer->rendererOutputWidth = outputWidth;
	renderer->rendererOutputHeight = outputHeight;

	bool requestedFullscreenScale = renderer->player.fullscreen && renderer->fullscreenScaleSpecified;
	unsigned requestedScale = requestedFullscreenScale ? (unsigned) renderer->fullscreenScale : 0;
	unsigned maximumScale = mSDLSWIntegerScaleFactor(outputWidth, outputHeight, sourceWidth, sourceHeight, 0);
	int x = 0, y = 0, width = 0, height = 0;
	bool hasRenderRect = false;

	// Explicit CLI scale is a fixed fullscreen size when it fits. If it is too
	// large, clamp to the maximum integer factor instead of cropping the frame.
	if (requestedFullscreenScale && maximumScale > 0) {
		unsigned scale = mSDLSWIntegerScaleRect(outputWidth, outputHeight, sourceWidth, sourceHeight,
			requestedScale, &x, &y, &width, &height);
		if (requestedScale > maximumScale) {
			mLOG(SDL_EVENTS, WARN, "Requested fullscreen scale %u does not fit; using %u", requestedScale, maximumScale);
		}
		hasRenderRect = scale > 0;
	} else {
		if (requestedFullscreenScale) {
			mLOG(SDL_EVENTS, WARN, "Requested fullscreen scale %u does not fit at 1x; using proportional downscale", requestedScale);
		}
		bool preserveAspect = renderer->lockAspectRatio || renderer->lockIntegerScaling || requestedFullscreenScale;
		if (preserveAspect && !requestedFullscreenScale && renderer->lockIntegerScaling && maximumScale > 0) {
			unsigned scale = mSDLSWIntegerScaleRect(outputWidth, outputHeight, sourceWidth, sourceHeight,
				0, &x, &y, &width, &height);
			hasRenderRect = scale > 0;
		} else if (preserveAspect) {
			hasRenderRect = mSDLSWAspectRect(outputWidth, outputHeight, sourceWidth, sourceHeight,
				&x, &y, &width, &height);
		}
	}

	if (hasRenderRect) {
		renderer->renderRect.x = x;
		renderer->renderRect.y = y;
		renderer->renderRect.w = width;
		renderer->renderRect.h = height;
		renderer->usePresentationRect = true;
	}

	// Use explicit output-pixel destinations so screen-space OSD placement does
	// not inherit SDL's logical-size viewport or integer scale.
	if (SDL_RenderSetIntegerScale(renderer->sdlRenderer, SDL_FALSE) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not disable integer scaling: %s", SDL_GetError());
		renderer->usePresentationRect = false;
		return;
	}
	if (SDL_RenderSetLogicalSize(renderer->sdlRenderer, 0, 0) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not disable logical scaling: %s", SDL_GetError());
		renderer->usePresentationRect = false;
	}
}

/* The frame copy covers the presentation rect; only touch letterbox pixels,
 * not the entire output surface, on each frame. */
static void mSDLSWFillPresentationBars(struct mSDLRenderer* renderer) {
	if (!renderer->usePresentationRect) {
		return;
	}
	SDL_Rect bars[4];
	int count = 0;
	int right = renderer->renderRect.x + renderer->renderRect.w;
	int bottom = renderer->renderRect.y + renderer->renderRect.h;
	if (renderer->renderRect.y > 0) {
		bars[count++] = (SDL_Rect) { 0, 0, renderer->rendererOutputWidth, renderer->renderRect.y };
	}
	if (bottom < renderer->rendererOutputHeight) {
		bars[count++] = (SDL_Rect) { 0, bottom, renderer->rendererOutputWidth, renderer->rendererOutputHeight - bottom };
	}
	if (renderer->renderRect.x > 0) {
		bars[count++] = (SDL_Rect) { 0, renderer->renderRect.y, renderer->renderRect.x, renderer->renderRect.h };
	}
	if (right < renderer->rendererOutputWidth) {
		bars[count++] = (SDL_Rect) { right, renderer->renderRect.y,
			renderer->rendererOutputWidth - right, renderer->renderRect.h };
	}
	if (count > 0 && SDL_RenderFillRects(renderer->sdlRenderer, bars, count) != 0) {
		// Preserve correct borders if a driver rejects rectangle fills.
		SDL_RenderClear(renderer->sdlRenderer);
	}
}
#endif

#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
static int _mSDLSWFindRendererDriver(enum mSDLRendererPreference preference) {
	int numDrivers = SDL_GetNumRenderDrivers();
	int i;
	for (i = 0; i < numDrivers; ++i) {
		SDL_RendererInfo info;
		if (SDL_GetRenderDriverInfo(i, &info) != 0 || !info.name) {
			continue;
		}
		if (preference == mSDL_RENDERER_PREFERENCE_SOFTWARE && strcmp(info.name, "software") == 0) {
			return i;
		}
		if (preference == mSDL_RENDERER_PREFERENCE_DIRECT3D &&
		    (strcmp(info.name, "direct3d") == 0 || strcmp(info.name, "direct3d11") == 0)) {
			return i;
		}
	}
	return -1;
}

static SDL_Renderer* _mSDLSWCreateRenderer(struct mSDLRenderer* renderer) {
	renderer->sdlVSyncActive = false;
	if (renderer->sdlRendererPreference == mSDL_RENDERER_PREFERENCE_AUTO) {
		SDL_Renderer* sdlRenderer = NULL;
		if (renderer->sdlVSyncEnabled) {
			sdlRenderer = SDL_CreateRenderer(renderer->window, -1,
				SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
			if (sdlRenderer) {
				renderer->sdlVSyncActive = true;
			} else {
				mLOG(SDL_EVENTS, WARN, "SDL auto renderer failed with VSync: %s; retrying without VSync",
					SDL_GetError());
			}
		}
		if (!sdlRenderer) {
			// Some XP-era drivers accelerate rendering but lack VSync support.
			sdlRenderer = SDL_CreateRenderer(renderer->window, -1, SDL_RENDERER_ACCELERATED);
		}
		if (!sdlRenderer) {
			// Keep the frontend usable even without an accelerated renderer.
			sdlRenderer = SDL_CreateRenderer(renderer->window, -1, SDL_RENDERER_SOFTWARE);
		}
		if (!sdlRenderer) {
			mLOG(SDL_EVENTS, ERROR, "Could not create an SDL renderer in auto mode: %s", SDL_GetError());
		}
		return sdlRenderer;
	}
	if (renderer->sdlRendererPreference != mSDL_RENDERER_PREFERENCE_DIRECT3D &&
	    renderer->sdlRendererPreference != mSDL_RENDERER_PREFERENCE_SOFTWARE) {
		mLOG(SDL_EVENTS, ERROR, "Invalid SDL renderer preference; refusing automatic fallback");
		return NULL;
	}

	const char* name = renderer->sdlRendererPreference == mSDL_RENDERER_PREFERENCE_DIRECT3D ? "direct3d" : "software";
	int driver = _mSDLSWFindRendererDriver(renderer->sdlRendererPreference);
	if (driver < 0) {
		mLOG(SDL_EVENTS, ERROR, "Requested SDL renderer '%s' is not available", name);
		return NULL;
	}

	SDL_Renderer* sdlRenderer = NULL;
	if (renderer->sdlRendererPreference == mSDL_RENDERER_PREFERENCE_DIRECT3D) {
		if (renderer->sdlVSyncEnabled) {
			sdlRenderer = SDL_CreateRenderer(renderer->window, driver,
				SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
			if (sdlRenderer) {
				renderer->sdlVSyncActive = true;
			} else {
				mLOG(SDL_EVENTS, WARN, "SDL renderer '%s' failed with VSync: %s; retrying without VSync",
					name, SDL_GetError());
			}
		}
		if (!sdlRenderer) {
			sdlRenderer = SDL_CreateRenderer(renderer->window, driver, SDL_RENDERER_ACCELERATED);
		}
	} else {
		sdlRenderer = SDL_CreateRenderer(renderer->window, driver, SDL_RENDERER_SOFTWARE);
	}

	if (!sdlRenderer) {
		mLOG(SDL_EVENTS, ERROR, "Could not create requested SDL renderer '%s': %s", name, SDL_GetError());
	}
	return sdlRenderer;
}
#endif

void mSDLSWCreate(struct mSDLRenderer* renderer) {
	renderer->init = mSDLSWInit;
	renderer->deinit = mSDLSWDeinit;
	renderer->runloop = mSDLSWRunloop;
}

bool mSDLSWInit(struct mSDLRenderer* renderer) {
	unsigned width, height;
	renderer->core->baseVideoSize(renderer->core, &width, &height);
#if SDL_VERSION_ATLEAST(3, 0, 0)
	renderer->window = SDL_CreateWindow(projectName, renderer->viewportWidth, renderer->viewportHeight, SDL_WINDOW_FULLSCREEN * renderer->player.fullscreen);
	renderer->sdlRenderer = SDL_CreateRenderer(renderer->window, NULL);
	SDL_SetRenderVSync(renderer->sdlRenderer, 1);
#else
	renderer->window = SDL_CreateWindow(projectName, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, renderer->viewportWidth, renderer->viewportHeight, SDL_WINDOW_FULLSCREEN_DESKTOP * renderer->player.fullscreen);
	if (!renderer->window) {
		return false;
	}
	renderer->sdlRenderer = _mSDLSWCreateRenderer(renderer);
	if (!renderer->sdlRenderer) {
		return false;
	}
#if SDL_VERSION_ATLEAST(2, 0, 0)
	SDL_RendererInfo rendererInfo;
	if (SDL_GetRendererInfo(renderer->sdlRenderer, &rendererInfo) == 0) {
		mLOG(SDL_EVENTS, INFO, "Using SDL video renderer %s (flags 0x%X; presentation VSync %s)",
			rendererInfo.name ? rendererInfo.name : "unknown", (unsigned) rendererInfo.flags,
			renderer->sdlVSyncActive ? "on" : "off");
	}
#endif
#endif
	SDL_GetWindowSize(renderer->window, &renderer->viewportWidth, &renderer->viewportHeight);
	renderer->player.window = renderer->window;
#ifdef COLOR_16_BIT
#ifdef COLOR_5_6_5
	renderer->sdlTex = SDL_CreateTexture(renderer->sdlRenderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, width, height);
#else
	renderer->sdlTex = SDL_CreateTexture(renderer->sdlRenderer, SDL_PIXELFORMAT_ABGR1555, SDL_TEXTUREACCESS_STREAMING, width, height);
#endif
#else
	renderer->sdlTex = SDL_CreateTexture(renderer->sdlRenderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, width, height);
#endif

	if (!renderer->sdlTex) {
		return false;
	}
	SDL_SetRenderDrawColor(renderer->sdlRenderer, 0, 0, 0, 255);
#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
	if (renderer->player.runtime.fpsCounterEnabled && renderer->player.fullscreen && !mSDLSWCreateFPSOverlay(renderer)) {
		renderer->player.runtime.fpsCounterEnabled = false;
	}
#endif
	int stride;
#if SDL_VERSION_ATLEAST(3, 0, 0)
	if (!SDL_LockTexture(renderer->sdlTex, 0, (void**) &renderer->outputBuffer, &stride)) {
		return false;
	}
#else
	if (SDL_LockTexture(renderer->sdlTex, 0, (void**) &renderer->outputBuffer, &stride) != 0) {
		return false;
	}
#endif
	renderer->core->setVideoBuffer(renderer->core, renderer->outputBuffer, stride / BYTES_PER_PIXEL);

	return true;
}

void mSDLSWRunloop(struct mSDLRenderer* renderer, void* user) {
	struct mCoreThread* context = user;
	SDL_Event event;
	bool fastForward = false;
#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
	// The core's active dimensions are known only after its ROM is loaded and
	// the emulation thread starts; refresh once before the first presentation.
	mSDLSWUpdatePresentationRect(renderer);
#endif
#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
	Uint32 fpsLastTicks = SDL_GetTicks();
	uint32_t fpsLastFrame = renderer->core->frameCounter ? renderer->core->frameCounter(renderer->core) : 0;
	bool fpsCounterWasEnabled = renderer->player.runtime.fpsCounterEnabled;
	double nativeFrameRate = 0.0;
	if (renderer->core->frameCounter && renderer->core->frameCycles && renderer->core->frequency) {
		int32_t frameCycles = renderer->core->frameCycles(renderer->core);
		int32_t frequency = renderer->core->frequency(renderer->core);
		if (frameCycles > 0 && frequency > 0) {
			nativeFrameRate = (double) frequency / frameCycles;
		}
	}
#endif
#if SDL_VERSION_ATLEAST(2, 0, 18) && !SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_RendererInfo rendererInfo;
	bool restoreVSync = renderer->sdlVSyncActive &&
		SDL_GetRendererInfo(renderer->sdlRenderer, &rendererInfo) == 0 &&
		(rendererInfo.flags & SDL_RENDERER_PRESENTVSYNC);
#endif

	while (mCoreThreadIsActive(context)) {
		while (SDL_PollEvent(&event)) {
			mSDLHandleEvent(context, &renderer->player, &event);
		}
		mSDLPlayerUpdateCursor(&renderer->player);
		if (renderer->player.windowUpdated) {
			renderer->player.windowUpdated = 0;
#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
			mSDLSWUpdatePresentationRect(renderer);
#endif
		}

#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
		if (fpsCounterWasEnabled != renderer->player.runtime.fpsCounterEnabled) {
			fpsCounterWasEnabled = renderer->player.runtime.fpsCounterEnabled;
			fpsLastTicks = SDL_GetTicks();
			fpsLastFrame = renderer->core->frameCounter ? renderer->core->frameCounter(renderer->core) : 0;
			renderer->fpsOverlayReady = false;
			if (!fpsCounterWasEnabled && !renderer->player.fullscreen) {
				SDL_SetWindowTitle(renderer->window, projectName);
			}
		}
		if (renderer->player.runtime.fpsCounterEnabled && nativeFrameRate > 0.0) {
			Uint32 currentTicks = SDL_GetTicks();
			Uint32 elapsed = currentTicks - fpsLastTicks;
			if (elapsed >= 500) {
				uint32_t currentFrame = renderer->core->frameCounter(renderer->core);
				double fps, speedPercent;
				if (!mSDLOSDSample(currentFrame - fpsLastFrame, elapsed, nativeFrameRate, &fps, &speedPercent)) {
					fps = 0.0;
					speedPercent = 0.0;
				}
				mSDLSWUpdateFPSOverlay(renderer, fps, speedPercent);
				fpsLastFrame = currentFrame;
				fpsLastTicks = currentTicks;
			}
		}
#endif

		// Core audio/video sync and SDL presentation VSync are independent.
		// Disable presentation throttling too while Tab is held.
		if (fastForward != renderer->player.runtime.fastForward) {
			fastForward = renderer->player.runtime.fastForward;
#if SDL_VERSION_ATLEAST(3, 0, 0)
			if (!SDL_SetRenderVSync(renderer->sdlRenderer, !fastForward)) {
				mLOG(SDL_EVENTS, WARN, "Could not change presentation VSync: %s", SDL_GetError());
			}
#elif SDL_VERSION_ATLEAST(2, 0, 18)
			if (restoreVSync) {
				if (SDL_RenderSetVSync(renderer->sdlRenderer, !fastForward) != 0) {
					mLOG(SDL_EVENTS, WARN, "Could not change presentation VSync: %s", SDL_GetError());
				} else {
					renderer->sdlVSyncActive = !fastForward;
				}
			}
#endif
		}

		if (mCoreSyncWaitFrameStart(&context->impl->sync)) {
			SDL_UnlockTexture(renderer->sdlTex);
#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
			mSDLSWFillPresentationBars(renderer);
#endif
			SDL_RenderCopy(renderer->sdlRenderer, renderer->sdlTex,
				renderer->useSourceRect ? &renderer->sourceRect : 0,
				renderer->usePresentationRect ? &renderer->renderRect : 0);
#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
			mSDLSWDrawFPSOverlay(renderer);
#endif
			SDL_RenderPresent(renderer->sdlRenderer);
			int stride;
			SDL_LockTexture(renderer->sdlTex, 0, (void**) &renderer->outputBuffer, &stride);
			renderer->core->setVideoBuffer(renderer->core, renderer->outputBuffer, stride / BYTES_PER_PIXEL);
		}
		mCoreSyncWaitFrameEnd(&context->impl->sync);
	}
}

void mSDLSWDeinit(struct mSDLRenderer* renderer) {
	// outputBuffer points into SDL's locked texture; SDL owns its memory.
	UNUSED(renderer);
}
