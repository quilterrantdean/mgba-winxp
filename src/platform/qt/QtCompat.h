/* Copyright (c) 2026 mGBA contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#pragma once

#include <QtGlobal>

#if QT_VERSION < QT_VERSION_CHECK(5, 7, 0)
template<typename... Args>
struct QGBAOverload {
	template<typename R, typename T>
	constexpr auto operator()(R (T::*ptr)(Args...)) const noexcept -> decltype(ptr) {
		return ptr;
	}

	template<typename R, typename T>
	constexpr auto operator()(R (T::*ptr)(Args...) const) const noexcept -> decltype(ptr) {
		return ptr;
	}
};

template<typename... Args>
constexpr QGBAOverload<Args...> qOverload = {};
#endif
