/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#ifndef SDL_SCALING_H
#define SDL_SCALING_H

/* Return the requested uniform integer scale when it fits, otherwise the
 * largest scale that fits. A zero request means automatic maximum; zero result
 * means even 1x will not fit. The SDL renderer applies the actual scale. */
static inline unsigned mSDLSWIntegerScaleFactor(int outputWidth, int outputHeight,
		int sourceWidth, int sourceHeight, unsigned requestedScale) {
	if (outputWidth <= 0 || outputHeight <= 0 || sourceWidth <= 0 || sourceHeight <= 0) {
		return 0;
	}
	unsigned scaleX = (unsigned) outputWidth / (unsigned) sourceWidth;
	unsigned scaleY = (unsigned) outputHeight / (unsigned) sourceHeight;
	unsigned maximum = scaleX < scaleY ? scaleX : scaleY;
	if (requestedScale > 0 && requestedScale < maximum) {
		return requestedScale;
	}
	return maximum;
}

/* Calculate a centered destination rectangle using the selected integer scale.
 * A zero result means that even 1x does not fit. */
static inline unsigned mSDLSWIntegerScaleRect(int outputWidth, int outputHeight,
		int sourceWidth, int sourceHeight, unsigned requestedScale,
		int* x, int* y, int* width, int* height) {
	unsigned scale = mSDLSWIntegerScaleFactor(outputWidth, outputHeight,
		sourceWidth, sourceHeight, requestedScale);
	if (scale == 0) {
		return 0;
	}
	*width = sourceWidth * (int) scale;
	*height = sourceHeight * (int) scale;
	*x = (outputWidth - *width) / 2;
	*y = (outputHeight - *height) / 2;
	return scale;
}

#endif
