/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include "main.h"
#include "sdl-scaling.h"

#include <mgba/core/core.h>
#include <mgba/core/thread.h>
#include <mgba/core/version.h>

static bool mSDLSWInit(struct mSDLRenderer* renderer);
static void mSDLSWRunloop(struct mSDLRenderer* renderer, void* user);
static void mSDLSWDeinit(struct mSDLRenderer* renderer);

#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
static void mSDLSWUpdateLogicalSize(struct mSDLRenderer* renderer) {
	renderer->useFullscreenScaleRect = false;

	int textureWidth, textureHeight;
	if (SDL_QueryTexture(renderer->sdlTex, NULL, NULL, &textureWidth, &textureHeight) != 0 ||
	    textureWidth <= 0 || textureHeight <= 0) {
		mLOG(SDL_EVENTS, WARN, "Could not query software renderer texture size: %s", SDL_GetError());
		return;
	}

	int outputWidth, outputHeight;
	if (SDL_GetRendererOutputSize(renderer->sdlRenderer, &outputWidth, &outputHeight) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not query software renderer output size: %s", SDL_GetError());
		SDL_GetWindowSize(renderer->window, &outputWidth, &outputHeight);
	}
	if (outputWidth <= 0 || outputHeight <= 0) {
		return;
	}

	bool requestedFullscreenScale = renderer->player.fullscreen && renderer->fullscreenScaleSpecified;
	unsigned requestedScale = requestedFullscreenScale ? (unsigned) renderer->fullscreenScale : 0;
	unsigned maximumScale = mSDLSWIntegerScaleFactor(outputWidth, outputHeight, textureWidth, textureHeight, 0);
	int scaleRectX = 0, scaleRectY = 0, scaleRectWidth = 0, scaleRectHeight = 0;
	unsigned integerScale = requestedFullscreenScale ?
		mSDLSWIntegerScaleRect(outputWidth, outputHeight, textureWidth, textureHeight, requestedScale,
			&scaleRectX, &scaleRectY, &scaleRectWidth, &scaleRectHeight) : maximumScale;

	// An explicit CLI scale is a fixed fullscreen size when it fits. If it is
	// too large, clamp to the largest integer factor that fits rather than crop.
	if (requestedFullscreenScale && maximumScale > 0) {
		if (requestedScale > maximumScale) {
			mLOG(SDL_EVENTS, WARN, "Requested fullscreen scale %u does not fit; using %u", requestedScale, maximumScale);
		}
		if (SDL_RenderSetIntegerScale(renderer->sdlRenderer, SDL_FALSE) != 0) {
			mLOG(SDL_EVENTS, WARN, "Could not disable integer scaling for explicit fullscreen scale: %s", SDL_GetError());
			return;
		}
		if (SDL_RenderSetLogicalSize(renderer->sdlRenderer, 0, 0) != 0) {
			mLOG(SDL_EVENTS, WARN, "Could not disable logical scaling for explicit fullscreen scale: %s", SDL_GetError());
			return;
		}
		renderer->fullscreenScaleRect.x = scaleRectX;
		renderer->fullscreenScaleRect.y = scaleRectY;
		renderer->fullscreenScaleRect.w = scaleRectWidth;
		renderer->fullscreenScaleRect.h = scaleRectHeight;
		renderer->useFullscreenScaleRect = true;
		return;
	}

	if (requestedFullscreenScale) {
		mLOG(SDL_EVENTS, WARN, "Requested fullscreen scale %u does not fit at 1x; using proportional downscale", requestedScale);
	}
	bool useLogicalSize = renderer->lockAspectRatio || renderer->lockIntegerScaling || requestedFullscreenScale;
	bool useIntegerScale = !requestedFullscreenScale && renderer->lockIntegerScaling && integerScale > 0;

	// Integer scaling requires a logical size. Turn it off before changing or
	// disabling the logical viewport; if less than 1x fits, SDL proportionally
	// downscales to keep the complete frame visible.
	if (SDL_RenderSetIntegerScale(renderer->sdlRenderer, SDL_FALSE) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not disable integer scaling: %s", SDL_GetError());
		SDL_RenderSetLogicalSize(renderer->sdlRenderer, 0, 0);
		return;
	}
	if (SDL_RenderSetLogicalSize(renderer->sdlRenderer,
			useLogicalSize ? textureWidth : 0,
			useLogicalSize ? textureHeight : 0) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not set software renderer logical size: %s", SDL_GetError());
		SDL_RenderSetLogicalSize(renderer->sdlRenderer, 0, 0);
		return;
	}
	if (useIntegerScale && SDL_RenderSetIntegerScale(renderer->sdlRenderer, SDL_TRUE) != 0) {
		mLOG(SDL_EVENTS, WARN, "Could not enable integer scaling: %s", SDL_GetError());
	}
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
	renderer->sdlRenderer = SDL_CreateRenderer(renderer->window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!renderer->sdlRenderer) {
		// Some XP-era drivers accelerate rendering but lack vsync support.
		renderer->sdlRenderer = SDL_CreateRenderer(renderer->window, -1, SDL_RENDERER_ACCELERATED);
	}
	if (!renderer->sdlRenderer) {
		// Keep the frontend usable even without an accelerated renderer.
		renderer->sdlRenderer = SDL_CreateRenderer(renderer->window, -1, SDL_RENDERER_SOFTWARE);
	}
	if (!renderer->sdlRenderer) {
		return false;
	}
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
#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
	mSDLSWUpdateLogicalSize(renderer);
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
#if SDL_VERSION_ATLEAST(2, 0, 18) && !SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_RendererInfo rendererInfo;
	bool restoreVSync = SDL_GetRendererInfo(renderer->sdlRenderer, &rendererInfo) == 0 &&
		(rendererInfo.flags & SDL_RENDERER_PRESENTVSYNC);
#endif

	while (mCoreThreadIsActive(context)) {
		while (SDL_PollEvent(&event)) {
			mSDLHandleEvent(context, &renderer->player, &event);
		}
		if (renderer->player.windowUpdated) {
			renderer->player.windowUpdated = 0;
#if SDL_VERSION_ATLEAST(2, 0, 5) && !SDL_VERSION_ATLEAST(3, 0, 0)
			mSDLSWUpdateLogicalSize(renderer);
#endif
		}

		// Core audio/video sync and SDL presentation VSync are independent.
		// Disable presentation throttling too while Tab is held.
		if (fastForward != renderer->player.runtime.fastForward) {
			fastForward = renderer->player.runtime.fastForward;
#if SDL_VERSION_ATLEAST(3, 0, 0)
			if (!SDL_SetRenderVSync(renderer->sdlRenderer, !fastForward)) {
				mLOG(SDL_EVENTS, WARN, "Could not change presentation VSync: %s", SDL_GetError());
			}
#elif SDL_VERSION_ATLEAST(2, 0, 18)
			if (restoreVSync && SDL_RenderSetVSync(renderer->sdlRenderer, !fastForward) != 0) {
				mLOG(SDL_EVENTS, WARN, "Could not change presentation VSync: %s", SDL_GetError());
			}
#endif
		}

		if (mCoreSyncWaitFrameStart(&context->impl->sync)) {
			SDL_UnlockTexture(renderer->sdlTex);
			SDL_RenderClear(renderer->sdlRenderer);
			SDL_RenderCopy(renderer->sdlRenderer, renderer->sdlTex, 0,
				renderer->useFullscreenScaleRect ? &renderer->fullscreenScaleRect : 0);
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
