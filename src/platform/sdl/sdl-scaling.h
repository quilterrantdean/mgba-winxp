/* Copyright (c) 2026 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#ifndef SDL_SCALING_H
#define SDL_SCALING_H

#include <stdbool.h>
#include <stdint.h>

/* Some cores allocate a maximum-size texture but output a smaller active
 * frame (for example, regular GB in the SGB-sized 256x224 buffer). Select the
 * active frame at the top-left when it fits; otherwise keep the full texture. */
static inline bool mSDLSWSourceRect(int textureWidth, int textureHeight,
		int currentWidth, int currentHeight,
		int* x, int* y, int* width, int* height) {
	if (!x || !y || !width || !height || textureWidth <= 0 || textureHeight <= 0) {
		return false;
	}
	*x = 0;
	*y = 0;
	*width = textureWidth;
	*height = textureHeight;
	if (currentWidth > 0 && currentHeight > 0 &&
	    currentWidth <= textureWidth && currentHeight <= textureHeight) {
		*width = currentWidth;
		*height = currentHeight;
	}
	return true;
}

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

/* Fit the source aspect ratio into the output, with integer pixel dimensions. */
static inline bool mSDLSWAspectRect(int outputWidth, int outputHeight,
		int sourceWidth, int sourceHeight, int* x, int* y, int* width, int* height) {
	if (outputWidth <= 0 || outputHeight <= 0 || sourceWidth <= 0 || sourceHeight <= 0 ||
	    !x || !y || !width || !height) {
		return false;
	}
	if ((int64_t) outputWidth * sourceHeight <= (int64_t) outputHeight * sourceWidth) {
		*width = outputWidth;
		*height = (int) ((int64_t) outputWidth * sourceHeight / sourceWidth);
	} else {
		*height = outputHeight;
		*width = (int) ((int64_t) outputHeight * sourceWidth / sourceHeight);
	}
	if (*width <= 0 || *height <= 0) {
		return false;
	}
	*x = (outputWidth - *width) / 2;
	*y = (outputHeight - *height) / 2;
	return true;
}

#endif
