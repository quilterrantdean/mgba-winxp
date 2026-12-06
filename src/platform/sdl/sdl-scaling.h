/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#ifndef SDL_SCALING_H
#define SDL_SCALING_H

/* Return the largest uniform integer scale that fits, or zero if even 1x
 * would exceed the renderer output. The SDL renderer applies the actual scale. */
static inline unsigned mSDLSWIntegerScaleFactor(int outputWidth, int outputHeight,
		int sourceWidth, int sourceHeight) {
	if (outputWidth <= 0 || outputHeight <= 0 || sourceWidth <= 0 || sourceHeight <= 0) {
		return 0;
	}
	unsigned scaleX = (unsigned) outputWidth / (unsigned) sourceWidth;
	unsigned scaleY = (unsigned) outputHeight / (unsigned) sourceHeight;
	return scaleX < scaleY ? scaleX : scaleY;
}

#endif
