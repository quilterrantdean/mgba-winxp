/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#ifndef SDL_OSD_H
#define SDL_OSD_H

#include <stdbool.h>
#include <stdint.h>

/* Convert a core frame count sample to real frame rate and percentage of the
 * system's native speed. Reject implausible deltas, e.g. after loading a state
 * that moved the core frame counter backwards. */
static inline bool mSDLOSDSample(uint32_t frameDelta, uint32_t elapsedMilliseconds,
		double nativeFrameRate, double* fps, double* speedPercent) {
	if (!elapsedMilliseconds || nativeFrameRate <= 0.0 || !fps || !speedPercent ||
	    (double) frameDelta > (double) elapsedMilliseconds * 10000.0) {
		return false;
	}
	*fps = (double) frameDelta * 1000.0 / elapsedMilliseconds;
	*speedPercent = *fps * 100.0 / nativeFrameRate;
	return true;
}

#endif
