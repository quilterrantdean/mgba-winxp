/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include <assert.h>

#include "../../src/platform/sdl/sdl-scaling.h"

int main(void) {
	/* GBA-sized frames on common 4:3 and widescreen outputs. */
	assert(mSDLSWIntegerScaleFactor(640, 480, 240, 160, 0) == 2);
	assert(mSDLSWIntegerScaleFactor(800, 600, 240, 160, 0) == 3);
	assert(mSDLSWIntegerScaleFactor(1024, 768, 240, 160, 0) == 4);
	assert(mSDLSWIntegerScaleFactor(1366, 768, 240, 160, 0) == 4);
	assert(mSDLSWIntegerScaleFactor(1920, 1080, 240, 160, 0) == 6);

	/* Explicit command-line scales are honored when they fit. */
	assert(mSDLSWIntegerScaleFactor(1024, 768, 240, 160, 1) == 1);
	assert(mSDLSWIntegerScaleFactor(1024, 768, 240, 160, 3) == 3);
	assert(mSDLSWIntegerScaleFactor(1024, 768, 240, 160, 4) == 4);

	/* An oversized request is clamped to the largest scale that fits. */
	assert(mSDLSWIntegerScaleFactor(640, 480, 240, 160, 4) == 2);

	/* Explicit fullscreen sizes are centered in the output. */
	int x, y, width, height;
	assert(mSDLSWIntegerScaleRect(1024, 768, 240, 160, 1, &x, &y, &width, &height) == 1);
	assert(x == 392 && y == 304 && width == 240 && height == 160);
	assert(mSDLSWIntegerScaleRect(1024, 768, 240, 160, 3, &x, &y, &width, &height) == 3);
	assert(x == 152 && y == 144 && width == 720 && height == 480);
	assert(mSDLSWIntegerScaleRect(640, 480, 240, 160, 4, &x, &y, &width, &height) == 2);
	assert(x == 80 && y == 80 && width == 480 && height == 320);

	/* Fractional aspect-fit geometry supports widescreen screen-space OSDs. */
	assert(mSDLSWAspectRect(1280, 800, 240, 160, &x, &y, &width, &height));
	assert(x == 40 && y == 0 && width == 1200 && height == 800);
	assert(mSDLSWAspectRect(1024, 768, 240, 160, &x, &y, &width, &height));
	assert(x == 0 && y == 43 && width == 1024 && height == 682);
	assert(mSDLSWAspectRect(1280, 800, 160, 144, &x, &y, &width, &height));
	assert(x == 196 && y == 0 && width == 888 && height == 800);
	assert(!mSDLSWAspectRect(0, 800, 240, 160, &x, &y, &width, &height));

	/* Other core dimensions use the same uniform-fit rule. */
	assert(mSDLSWIntegerScaleFactor(1024, 768, 160, 144, 0) == 5);
	assert(mSDLSWIntegerScaleFactor(320, 288, 160, 144, 0) == 2);

	/* A zero result requests proportional fractional downscaling. */
	assert(mSDLSWIntegerScaleFactor(239, 480, 240, 160, 0) == 0);
	assert(mSDLSWIntegerScaleFactor(640, 159, 240, 160, 1) == 0);
	assert(mSDLSWIntegerScaleFactor(0, 480, 240, 160, 0) == 0);
	assert(mSDLSWIntegerScaleFactor(640, 480, 0, 160, 1) == 0);
	return 0;
}
