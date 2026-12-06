/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include <assert.h>

#include "../../src/platform/sdl/sdl-scaling.h"

int main(void) {
	/* GBA-sized frames on common 4:3 and widescreen outputs. */
	assert(mSDLSWIntegerScaleFactor(640, 480, 240, 160) == 2);
	assert(mSDLSWIntegerScaleFactor(800, 600, 240, 160) == 3);
	assert(mSDLSWIntegerScaleFactor(1024, 768, 240, 160) == 4);
	assert(mSDLSWIntegerScaleFactor(1366, 768, 240, 160) == 4);
	assert(mSDLSWIntegerScaleFactor(1920, 1080, 240, 160) == 6);

	/* Other core dimensions use the same uniform-fit rule. */
	assert(mSDLSWIntegerScaleFactor(1024, 768, 160, 144) == 5);
	assert(mSDLSWIntegerScaleFactor(320, 288, 160, 144) == 2);

	/* A zero result requests proportional fractional downscaling. */
	assert(mSDLSWIntegerScaleFactor(239, 480, 240, 160) == 0);
	assert(mSDLSWIntegerScaleFactor(640, 159, 240, 160) == 0);
	assert(mSDLSWIntegerScaleFactor(0, 480, 240, 160) == 0);
	assert(mSDLSWIntegerScaleFactor(640, 480, 0, 160) == 0);
	return 0;
}
