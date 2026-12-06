/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include <assert.h>
#include <stdint.h>

#include "../../src/platform/sdl/sdl-osd.h"

int main(void) {
	double fps, speedPercent;
	assert(mSDLOSDSample(30, 500, 60.0, &fps, &speedPercent));
	assert(fps > 59.99 && fps < 60.01);
	assert(speedPercent > 99.99 && speedPercent < 100.01);

	assert(mSDLOSDSample(15, 500, 60.0, &fps, &speedPercent));
	assert(fps > 29.99 && fps < 30.01);
	assert(speedPercent > 49.99 && speedPercent < 50.01);

	assert(mSDLOSDSample(60, 500, 60.0, &fps, &speedPercent));
	assert(fps > 119.99 && fps < 120.01);
	assert(speedPercent > 199.99 && speedPercent < 200.01);

	assert(mSDLOSDSample(30, 500, 59.7275, &fps, &speedPercent));
	assert(fps > 59.99 && fps < 60.01);
	assert(speedPercent > 100.4 && speedPercent < 100.6);

	assert(!mSDLOSDSample(60, 0, 60.0, &fps, &speedPercent));
	assert(!mSDLOSDSample(60, 500, 0.0, &fps, &speedPercent));
	assert(!mSDLOSDSample(UINT32_MAX, 500, 60.0, &fps, &speedPercent));
	return 0;
}
