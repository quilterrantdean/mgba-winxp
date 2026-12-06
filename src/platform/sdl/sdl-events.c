/* Copyright (c) 2013-2014 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#include "sdl-events.h"

#include <mgba/core/core.h>
#include <mgba/core/input.h>
#include <mgba/core/serialize.h>
#include <mgba/core/sync.h>
#include <mgba/core/thread.h>
#include <mgba/debugger/debugger.h>
#include <mgba/internal/gba/input.h>
#include <mgba-util/configuration.h>
#include <mgba-util/formatting.h>
#include <mgba-util/vfs.h>

#if SDL_VERSION_ATLEAST(2, 0, 0) && defined(__APPLE__)
#define GUI_MOD KMOD_GUI
#else
#define GUI_MOD KMOD_CTRL
#endif

#define GYRO_STEPS 100
#define RUMBLE_THRESHOLD 1.f / 128.f

mLOG_DEFINE_CATEGORY(SDL_EVENTS, "SDL Events", "platform.sdl.events");

DEFINE_VECTOR(SDL_JoystickList, struct SDL_JoystickCombo);

#if SDL_VERSION_ATLEAST(2, 0, 0)
static void _mSDLSetRumble(struct mRumbleIntegrator* rumble, float level);
#endif
static int32_t _mSDLReadTiltX(struct mRotationSource* rumble);
static int32_t _mSDLReadTiltY(struct mRotationSource* rumble);
static int32_t _mSDLReadGyroZ(struct mRotationSource* rumble);
static void _mSDLRotationSample(struct mRotationSource* source);

static struct SDL_JoystickCombo* _mSDLOpenJoystick(struct mSDLEvents* events, int i) {
	SDL_Joystick* sdlJoystick = SDL_JoystickOpen(i);
	if (!sdlJoystick) {
		return NULL;
	}

#if SDL_VERSION_ATLEAST(2, 0, 0)
	size_t j;
	for (j = 0; j < SDL_JoystickListSize(&events->joysticks); ++j) {
		struct SDL_JoystickCombo* joystick = SDL_JoystickListGetPointer(&events->joysticks, j);
		if (joystick->id == SDL_JoystickInstanceID(sdlJoystick)) {
			return joystick;
		}
	}
#endif
	struct SDL_JoystickCombo* joystick = SDL_JoystickListAppend(&events->joysticks);
	joystick->index = SDL_JoystickListSize(&events->joysticks) - 1;
	joystick->joystick = sdlJoystick;
#if SDL_VERSION_ATLEAST(2, 0, 0)
	joystick->id = SDL_JoystickInstanceID(joystick->joystick);
#if !SDL_VERSION_ATLEAST(2, 0, 9)
	joystick->haptic = SDL_HapticOpenFromJoystick(joystick->joystick);
#endif
	joystick->controller = SDL_GameControllerOpen(i);
#if SDL_VERSION_ATLEAST(2, 0, 14)
	if (joystick->controller) {
		if (SDL_GameControllerHasSensor(joystick->controller, SDL_SENSOR_GYRO) && !SDL_GameControllerIsSensorEnabled(joystick->controller, SDL_SENSOR_GYRO)) {
			SDL_GameControllerSetSensorEnabled(joystick->controller, SDL_SENSOR_GYRO, SDL_TRUE);
		}
		if (SDL_GameControllerHasSensor(joystick->controller, SDL_SENSOR_ACCEL) && !SDL_GameControllerIsSensorEnabled(joystick->controller, SDL_SENSOR_ACCEL)) {
			SDL_GameControllerSetSensorEnabled(joystick->controller, SDL_SENSOR_ACCEL, SDL_TRUE);
		}
	}
#endif
#else
	joystick->id = SDL_JoystickIndex(joystick->joystick);
#endif
	return joystick;
}

bool mSDLInitEvents(struct mSDLEvents* context) {
#if SDL_VERSION_ATLEAST(2, 0, 2)
	char path[PATH_MAX + 1];
	mCoreConfigDirectory(path, PATH_MAX);
	strncat(path, PATH_SEP "gamecontrollerdb.txt", PATH_MAX - strlen(path));

#if SDL_VERSION_ATLEAST(3, 0, 0)
	int result = SDL_AddGamepadMappingsFromFile(path);
#else
	int result = SDL_GameControllerAddMappingsFromFile(path);
#endif

	if (result < 0) {
		mLOG(SDL_EVENTS, DEBUG, "SDL failed to load optional game controller mappings from %s: %s", path, SDL_GetError());
	} else {
		mLOG(SDL_EVENTS, INFO, "Loaded %d gamepad mappings from %s", result, path);
	}
#endif

#if SDL_VERSION_ATLEAST(2, 0, 4)
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#endif
	if (!SDL_OK(SDL_InitSubSystem(SDL_INIT_JOYSTICK))) {
		mLOG(SDL_EVENTS, ERROR, "SDL joystick initialization failed: %s", SDL_GetError());
	}

#if SDL_VERSION_ATLEAST(2, 0, 0)
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#if !SDL_VERSION_ATLEAST(2, 0, 9)
	if (!SDL_OK(SDL_InitSubSystem(SDL_INIT_HAPTIC))) {
		mLOG(SDL_EVENTS, ERROR, "SDL haptic initialization failed: %s", SDL_GetError());
	}
#endif
	if (!SDL_OK(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER))) {
		mLOG(SDL_EVENTS, ERROR, "SDL game controller initialization failed: %s", SDL_GetError());
	}
	if (!SDL_OK(SDL_InitSubSystem(SDL_INIT_VIDEO))) {
		mLOG(SDL_EVENTS, ERROR, "SDL video initialization failed: %s", SDL_GetError());
	}
#endif

	SDL_JoystickListInit(&context->joysticks, 0);
#if SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_SetJoystickEventsEnabled(true);
	mSDLUpdateJoysticks(context, NULL);
	int nJoysticks;
	SDL_JoystickID* ids = SDL_GetJoysticks(&nJoysticks);
	if (nJoysticks > 0) {
		int i;
		for (i = 0; i < nJoysticks; ++i) {
			_mSDLOpenJoystick(context, ids[i]);
		}
	}
	SDL_free(ids);
#else
	SDL_JoystickEventState(SDL_ENABLE);
	mSDLUpdateJoysticks(context, NULL);
	int nJoysticks = SDL_NumJoysticks();
	if (nJoysticks > 0) {
		int i;
		for (i = 0; i < nJoysticks; ++i) {
			_mSDLOpenJoystick(context, i);
		}
	}
#endif

	size_t i;
	for (i = 0; i < MAX_PLAYERS; ++i) {
		context->preferredJoysticks[i].type = NULL;
		context->preferredJoysticks[i].serial = NULL;
	}

#if !SDL_VERSION_ATLEAST(2, 0, 0)
	SDL_EnableKeyRepeat(SDL_DEFAULT_REPEAT_DELAY, SDL_DEFAULT_REPEAT_INTERVAL);
#else
	context->screensaverSuspendDepth = 0;
#endif
	return true;
}

#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
static void _mSDLSetCursorVisibility(struct mSDLPlayer* sdlContext, bool visible) {
	if (sdlContext->runtime.cursorHidden == !visible) {
		return;
	}
	if (SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE) >= 0) {
		sdlContext->runtime.cursorHidden = !visible;
	}
}

void mSDLPlayerCursorActivity(struct mSDLPlayer* sdlContext) {
	if (!sdlContext) {
		return;
	}
	sdlContext->runtime.cursorLastActivity = SDL_GetTicks();
	_mSDLSetCursorVisibility(sdlContext, true);
}

void mSDLPlayerUpdateCursor(struct mSDLPlayer* sdlContext) {
	if (!sdlContext) {
		return;
	}
	if (!sdlContext->fullscreen || !sdlContext->runtime.focused ||
	    sdlContext->runtime.minimized || sdlContext->runtime.cursorHideDelay <= 0) {
		_mSDLSetCursorVisibility(sdlContext, true);
		return;
	}

	Uint32 hideDelay = (Uint32) sdlContext->runtime.cursorHideDelay * 1000U;
	if (SDL_GetTicks() - sdlContext->runtime.cursorLastActivity >= hideDelay) {
		_mSDLSetCursorVisibility(sdlContext, false);
	}
}
#else
void mSDLPlayerCursorActivity(struct mSDLPlayer* sdlContext) {
	UNUSED(sdlContext);
}

void mSDLPlayerUpdateCursor(struct mSDLPlayer* sdlContext) {
	UNUSED(sdlContext);
}
#endif

void mSDLDeinitEvents(struct mSDLEvents* context) {
	size_t i;
	for (i = 0; i < SDL_JoystickListSize(&context->joysticks); ++i) {
		struct SDL_JoystickCombo* joystick = SDL_JoystickListGetPointer(&context->joysticks, i);
#if SDL_VERSION_ATLEAST(2, 0, 0)
		SDL_GameControllerClose(joystick->controller);
#if !SDL_VERSION_ATLEAST(2, 0, 9)
		SDL_HapticClose(joystick->haptic);
#endif
#endif
		SDL_JoystickClose(joystick->joystick);
	}
	SDL_JoystickListDeinit(&context->joysticks);
	SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}

void mSDLEventsLoadConfig(struct mSDLEvents* context, const struct Configuration* config) {
	int i;
	for (i = 0; i < MAX_PLAYERS; ++i) {
#if SDL_VERSION_ATLEAST(2, 0, 0)
		context->preferredJoysticks[i].type = mInputGetPreferredDeviceType(config, "gba", SDL_BINDING_CONTROLLER, i);
		context->preferredJoysticks[i].serial = mInputGetPreferredDeviceSerial(config, "gba", SDL_BINDING_CONTROLLER, i);
#else
		context->preferredJoysticks[i].type = mInputGetPreferredDeviceType(config, "gba", SDL_BINDING_BUTTON, i);
		context->preferredJoysticks[i].serial = mInputGetPreferredDeviceSerial(config, "gba", SDL_BINDING_BUTTON, i);
#endif
	}
}

void mSDLInitBindingsGBA(struct mInputMap* inputMap) {
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_x, GBA_KEY_A);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_z, GBA_KEY_B);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_a, GBA_KEY_L);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_s, GBA_KEY_R);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_RETURN, GBA_KEY_START);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_BACKSPACE, GBA_KEY_SELECT);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_UP, GBA_KEY_UP);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_DOWN, GBA_KEY_DOWN);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_LEFT, GBA_KEY_LEFT);
	mInputBindKey(inputMap, SDL_BINDING_KEY, SDLK_RIGHT, GBA_KEY_RIGHT);

#if SDL_VERSION_ATLEAST(2, 0, 0)
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_A, GBA_KEY_A);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_B, GBA_KEY_B);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, GBA_KEY_L);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, GBA_KEY_R);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_START, GBA_KEY_START);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_BACK, GBA_KEY_SELECT);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_DPAD_UP, GBA_KEY_UP);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_DPAD_DOWN, GBA_KEY_DOWN);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_DPAD_LEFT, GBA_KEY_LEFT);
	mInputBindKey(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, GBA_KEY_RIGHT);

	struct mInputAxis description = (struct mInputAxis) { GBA_KEY_RIGHT, GBA_KEY_LEFT, 0x4000, -0x4000 };
	mInputBindAxis(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_AXIS_LEFTX, &description);
	description = (struct mInputAxis) { GBA_KEY_DOWN, GBA_KEY_UP, 0x4000, -0x4000 };
	mInputBindAxis(inputMap, SDL_BINDING_CONTROLLER, SDL_CONTROLLER_AXIS_LEFTY, &description);
#else
	struct mInputAxis description = { GBA_KEY_RIGHT, GBA_KEY_LEFT, 0x4000, -0x4000 };
	mInputBindAxis(inputMap, SDL_BINDING_BUTTON, 0, &description);
	description = (struct mInputAxis) { GBA_KEY_DOWN, GBA_KEY_UP, 0x4000, -0x4000 };
	mInputBindAxis(inputMap, SDL_BINDING_BUTTON, 1, &description);

	mInputBindHat(inputMap, SDL_BINDING_BUTTON, 0, &GBAInputInfo.hat);
#endif
}

bool mSDLAttachPlayer(struct mSDLEvents* events, struct mSDLPlayer* player, int playerId) {
	player->joystick = 0;

	if (playerId < 0) {
		int i;
		for (i = 0; i < MAX_PLAYERS; ++i) {
			if (!events->players[i]) {
				playerId = i;
				break;
			}
		}
	} else if (playerId >= MAX_PLAYERS || events->players[playerId]) {
		return false;
	}

#if SDL_VERSION_ATLEAST(2, 0, 0)
	mRumbleIntegratorInit(&player->rumble.d);
	player->rumble.d.setRumble = _mSDLSetRumble;
	player->rumble.activeLevel = 0;
	player->rumble.p = player;
#endif

	player->rotation.d.readTiltX = _mSDLReadTiltX;
	player->rotation.d.readTiltY = _mSDLReadTiltY;
	player->rotation.d.readGyroZ = _mSDLReadGyroZ;
	player->rotation.d.sample = _mSDLRotationSample;
	player->rotation.axisX = 2;
	player->rotation.axisY = 3;
	player->rotation.gyroSensitivity = 2.2e9f;
	player->rotation.gyroX = 0;
	player->rotation.gyroY = 1;
	player->rotation.gyroZ = -1;
	player->rotation.zDelta = 0;
	mCircleBufferInit(&player->rotation.zHistory, sizeof(float) * GYRO_STEPS);
	player->rotation.p = player;

	player->playerId = playerId;
	events->players[player->playerId] = player;
	size_t firstUnclaimed = SIZE_MAX;
	size_t index = SIZE_MAX;

	size_t i;
	for (i = 0; i < SDL_JoystickListSize(&events->joysticks); ++i) {
		bool claimed = false;

		int p;
		for (p = 0; p < MAX_PLAYERS; ++p) {
			if (!events->players[p]) {
				continue;
			}
			if (events->players[p]->joystick == SDL_JoystickListGetPointer(&events->joysticks, i)) {
				claimed = true;
				break;
			}
		}
		if (claimed) {
			continue;
		}

		if (firstUnclaimed == SIZE_MAX) {
			firstUnclaimed = i;
		}

		struct SDL_JoystickCombo* joystick = SDL_JoystickListGetPointer(&events->joysticks, i);
#if SDL_VERSION_ATLEAST(2, 0, 0)
		char joystickName[34] = {0};
#if SDL_VERSION_ATLEAST(2, 24, 0)
		SDL_GUIDToString(SDL_JoystickGetGUID(joystick->joystick), joystickName, sizeof(joystickName));
#else
		SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joystick->joystick), joystickName, sizeof(joystickName));
#endif
#if SDL_VERSION_ATLEAST(2, 0, 14)
		const char* serial = SDL_JoystickGetSerial(joystick->joystick);
#endif
#else
		const char* joystickName = SDL_JoystickName(SDL_JoystickIndex(joystick->joystick));
		if (!joystickName) {
			continue;
		}
#endif

		if (!events->preferredJoysticks[player->playerId].type || strcmp(events->preferredJoysticks[player->playerId].type, joystickName) != 0) {
			continue;
		}

#if SDL_VERSION_ATLEAST(2, 0, 14)
		if (events->preferredJoysticks[player->playerId].serial && serial && strcmp(events->preferredJoysticks[player->playerId].serial, serial) != 0) {
			continue;
		}
#endif
		index = i;
		break;
	}

	if (index == SIZE_MAX && firstUnclaimed != SIZE_MAX) {
		index = firstUnclaimed;
	}

	if (index != SIZE_MAX) {
		player->joystick = SDL_JoystickListGetPointer(&events->joysticks, index);

#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(2, 0, 9)
		if (player->joystick->haptic) {
			SDL_HapticRumbleInit(player->joystick->haptic);
		}
#endif
	}

	return true;
}

void mSDLDetachPlayer(struct mSDLEvents* events, struct mSDLPlayer* player) {
	if (player != events->players[player->playerId]) {
		return;
	}
	events->players[player->playerId] = NULL;
	mCircleBufferDeinit(&player->rotation.zHistory);
}

#if SDL_VERSION_ATLEAST(2, 0, 0)
static bool _mSDLParseNamedBinding(uint32_t type, const char* value, int* binding) {
	char* end;
	long numeric = strtol(value, &end, 10);
	if (end != value && !*end) {
		*binding = numeric;
		return true;
	}

	if (type == SDL_BINDING_KEY) {
		SDL_Keycode key = SDL_GetKeyFromName(value);
		if (key == SDLK_UNKNOWN) {
			return false;
		}
		*binding = key;
		return true;
	}

	if (type == SDL_BINDING_CONTROLLER) {
		static const struct {
			const char* name;
			int button;
		} buttons[] = {
			{ "a", SDL_CONTROLLER_BUTTON_A },
			{ "b", SDL_CONTROLLER_BUTTON_B },
			{ "x", SDL_CONTROLLER_BUTTON_X },
			{ "y", SDL_CONTROLLER_BUTTON_Y },
			{ "back", SDL_CONTROLLER_BUTTON_BACK },
			{ "select", SDL_CONTROLLER_BUTTON_BACK },
			{ "start", SDL_CONTROLLER_BUTTON_START },
			{ "leftshoulder", SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
			{ "rightshoulder", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
			{ "dpup", SDL_CONTROLLER_BUTTON_DPAD_UP },
			{ "dpadup", SDL_CONTROLLER_BUTTON_DPAD_UP },
			{ "dpdown", SDL_CONTROLLER_BUTTON_DPAD_DOWN },
			{ "dpaddown", SDL_CONTROLLER_BUTTON_DPAD_DOWN },
			{ "dpleft", SDL_CONTROLLER_BUTTON_DPAD_LEFT },
			{ "dpadleft", SDL_CONTROLLER_BUTTON_DPAD_LEFT },
			{ "dpright", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
			{ "dpadright", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
		};
		size_t i;
		for (i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
			if (strcasecmp(value, buttons[i].name) == 0) {
				*binding = buttons[i].button;
				return true;
			}
		}
	}
	return false;
}

static void _mSDLLoadNamedBindings(struct mInputMap* map, uint32_t type, const struct Configuration* config, const char* section) {
	size_t i;
	for (i = 0; i < map->info->nKeys; ++i) {
		char key[48];
		snprintf(key, sizeof(key), "key%s", map->info->keyId[i]);
		const char* value = ConfigurationGetValue(config, section, key);
		if (!value) {
			continue;
		}
		int binding;
		if (_mSDLParseNamedBinding(type, value, &binding)) {
			mInputBindKey(map, type, binding, i);
		}
	}
}
#endif

static void mSDLJoystickLoad(struct mSDLPlayer* context, const struct Configuration* config, const char* name) {
	if (!context->joystick) {
		return;
	}
#if SDL_VERSION_ATLEAST(2, 0, 0)
	mInputMapLoad(context->bindings, SDL_BINDING_CONTROLLER, config);
	_mSDLLoadNamedBindings(context->bindings, SDL_BINDING_CONTROLLER, config, "gba.input.SDLC");
	mInputProfileLoad(context->bindings, SDL_BINDING_CONTROLLER, config, name);
	char profileSection[128];
	snprintf(profileSection, sizeof(profileSection), "gba.input-profile.%s", name);
	_mSDLLoadNamedBindings(context->bindings, SDL_BINDING_CONTROLLER, config, profileSection);
#else
	mInputMapLoad(context->bindings, SDL_BINDING_BUTTON, config);
	mInputProfileLoad(context->bindings, SDL_BINDING_BUTTON, config, name);
#endif

	const char* value;
	char* end;
	int numAxes = SDL_JoystickNumAxes(context->joystick->joystick);
	int axis;
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "tiltAxisX", name);
	if (value) {
		axis = strtol(value, &end, 0);
		if (axis >= 0 && axis < numAxes && end && !*end) {
			context->rotation.axisX = axis;
		}
	}
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "tiltAxisY", name);
	if (value) {
		axis = strtol(value, &end, 0);
		if (axis >= 0 && axis < numAxes && end && !*end) {
			context->rotation.axisY = axis;
		}
	}
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisX", name);
	if (value) {
		axis = strtol(value, &end, 0);
		if (axis >= 0 && axis < numAxes && end && !*end) {
			context->rotation.gyroX = axis;
		}
	}
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisY", name);
	if (value) {
		axis = strtol(value, &end, 0);
		if (axis >= 0 && axis < numAxes && end && !*end) {
			context->rotation.gyroY = axis;
		}
	}
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisZ", name);
	if (value) {
		axis = strtol(value, &end, 0);
		if (axis >= 0 && axis < numAxes && end && !*end) {
			context->rotation.gyroZ = axis;
		}
	}
	value = mInputGetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroSensitivity", name);
	if (value) {
		float sensitivity = strtof_u(value, &end);
		if (end && !*end) {
			context->rotation.gyroSensitivity = sensitivity;
		}
	}
}

void mSDLPlayerLoadConfig(struct mSDLPlayer* context, const struct Configuration* config) {
	mInputMapLoad(context->bindings, SDL_BINDING_KEY, config);
#if SDL_VERSION_ATLEAST(2, 0, 0)
	_mSDLLoadNamedBindings(context->bindings, SDL_BINDING_KEY, config, "gba.input.SDLK");
#endif
	if (context->joystick) {
#if SDL_VERSION_ATLEAST(2, 0, 0)
		char name[34] = {0};
#if SDL_VERSION_ATLEAST(2, 24, 0)
		SDL_GUIDToString(SDL_JoystickGetGUID(context->joystick->joystick), name, sizeof(name));
#else
		SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(context->joystick->joystick), name, sizeof(name));
#endif
#else
		const char* name = SDL_JoystickName(SDL_JoystickIndex(context->joystick->joystick));
		if (!name) {
			return;
		}
#endif
		mSDLJoystickLoad(context, config, name);
	}
}

void mSDLPlayerSaveConfig(const struct mSDLPlayer* context, struct Configuration* config) {
	if (context->joystick) {
#if SDL_VERSION_ATLEAST(2, 0, 0)
		char name[34] = {0};
#if SDL_VERSION_ATLEAST(2, 24, 0)
		SDL_GUIDToString(SDL_JoystickGetGUID(context->joystick->joystick), name, sizeof(name));
#else
		SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(context->joystick->joystick), name, sizeof(name));
#endif
#else
		const char* name = SDL_JoystickName(SDL_JoystickIndex(context->joystick->joystick));
		if (!name) {
			return;
		}
#endif
		char value[16];
		snprintf(value, sizeof(value), "%i", context->rotation.axisX);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "tiltAxisX", value, name);
		snprintf(value, sizeof(value), "%i", context->rotation.axisY);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "tiltAxisY", value, name);
		snprintf(value, sizeof(value), "%i", context->rotation.gyroX);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisX", value, name);
		snprintf(value, sizeof(value), "%i", context->rotation.gyroY);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisY", value, name);
		snprintf(value, sizeof(value), "%i", context->rotation.gyroZ);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroAxisZ", value, name);
		snprintf(value, sizeof(value), "%g", context->rotation.gyroSensitivity);
		mInputSetCustomValue(config, "gba", SDL_BINDING_BUTTON, "gyroSensitivity", value, name);
	}
}

void mSDLPlayerChangeJoystick(struct mSDLEvents* events, struct mSDLPlayer* player, size_t index) {
	if (player->playerId >= MAX_PLAYERS || index >= SDL_JoystickListSize(&events->joysticks)) {
		return;
	}
	player->joystick = SDL_JoystickListGetPointer(&events->joysticks, index);
}

void mSDLPlayerChangeId(struct mSDLEvents* events, struct mSDLPlayer* player, int id) {
	if (id >= MAX_PLAYERS) {
		return;
	}
	if (player != events->players[player->playerId]) {
		return;
	}
	events->players[player->playerId] = NULL;
	events->players[id] = player;
	player->playerId = id;
}

void mSDLUpdateJoysticks(struct mSDLEvents* events, const struct Configuration* config) {
#if SDL_VERSION_ATLEAST(2, 0, 0)
	// Most of what we want is in SDL_JoystickUpdate, but e.g. udev hotplug
	// is only pumped in SDL_PumpEvents proper
#ifdef _WIN32
	// XXX: The message loop can cause the Qt event loop to re-enter, which can
	// cause deadlocks in some circumstances. We don't care about the message
	// loop anyway, so we temporarily disable it.
#if SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_SetHintWithPriority(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP, "0", SDL_HINT_OVERRIDE);
#else
	const char* messageLoopHint = SDL_GetHint(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP);
	char* savedMessageLoopHint = messageLoopHint ? SDL_strdup(messageLoopHint) : NULL;
	bool canRestoreMessageLoopHint = !messageLoopHint || savedMessageLoopHint;
	if (canRestoreMessageLoopHint) {
		SDL_SetHintWithPriority(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP, "0", SDL_HINT_OVERRIDE);
	}
#endif
#endif
	SDL_PumpEvents();
#ifdef _WIN32
#if SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_ResetHint(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP);
#else
	if (canRestoreMessageLoopHint) {
		SDL_SetHintWithPriority(SDL_HINT_WINDOWS_ENABLE_MESSAGELOOP, savedMessageLoopHint ? savedMessageLoopHint : "1", SDL_HINT_OVERRIDE);
	}
	SDL_free(savedMessageLoopHint);
#endif
#endif
	SDL_Event event;
	while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_JOYDEVICEADDED, SDL_JOYDEVICEREMOVED) > 0) {
		if (event.type == SDL_JOYDEVICEADDED) {
			ssize_t joysticks[MAX_PLAYERS];
			ssize_t i;
			mLOG(SDL_EVENTS, DEBUG, "Joystick attached");
			// Pointers can get invalidated, so we'll need to refresh them
			for (i = 0; i < MAX_PLAYERS; ++i) {
				if (!events->players[i]) {
					joysticks[i] = -1;
					continue;
				}
				joysticks[i] = events->players[i]->joystick ? (ssize_t) events->players[i]->joystick->index : -1;
				events->players[i]->joystick = NULL;
			}
			struct SDL_JoystickCombo* joystick = _mSDLOpenJoystick(events, event.jdevice.which);
			if (!joystick) {
				mLOG(SDL_EVENTS, ERROR, "SDL joystick hotplug attach failed: %s", SDL_GetError());
				continue;
			}

			// First pass: refresh existing controller pointers
			for (i = 0; i < MAX_PLAYERS; ++i) {
				if (joysticks[i] != -1) {
					events->players[i]->joystick = SDL_JoystickListGetPointer(&events->joysticks, joysticks[i]);
				}
			}

			char joystickName[34] = {0};
			const char* serial = NULL;
#if SDL_VERSION_ATLEAST(2, 0, 14)
			serial = SDL_JoystickGetSerial(joystick->joystick);
#endif
#if SDL_VERSION_ATLEAST(2, 24, 0)
			SDL_GUIDToString(SDL_JoystickGetGUID(joystick->joystick), joystickName, sizeof(joystickName));
#else
			SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joystick->joystick), joystickName, sizeof(joystickName));
#endif
			// Second pass: see if new controller matches preferred one for any player missing a controller
			for (i = 0; i < MAX_PLAYERS; ++i) {
				if (!events->players[i] || events->players[i]->joystick) {
					continue;
				}
				if (!events->preferredJoysticks[i].type || strcmp(events->preferredJoysticks[i].type, joystickName) != 0) {
					continue;
				}
				if (serial && events->preferredJoysticks[i].serial && strcmp(events->preferredJoysticks[i].serial, serial) != 0) {
					continue;
				}
				mLOG(SDL_EVENTS, DEBUG, "Joystick matched player %" PRIz "i preferred device", i + 1);
				events->players[i]->joystick = joystick;
				if (config && joystickName[0]) {
					mSDLJoystickLoad(events->players[i], config, joystickName);
				}
				return;
			}

			// Third pass: if not, give it to the first player missing a controller
			for (i = 0; i < MAX_PLAYERS; ++i) {
				if (!events->players[i] || events->players[i]->joystick) {
					continue;
				}
				mLOG(SDL_EVENTS, DEBUG, "Unmatched joystick assigned to player %" PRIz "i", i + 1);
				events->players[i]->joystick = joystick;
				if (config && joystickName[0]) {
					mSDLJoystickLoad(events->players[i], config, joystickName);
				}
				break;
			}
		} else if (event.type == SDL_JOYDEVICEREMOVED) {
			SDL_JoystickID ids[MAX_PLAYERS] = { 0 };
			size_t i;
			int p;
			mLOG(SDL_EVENTS, INFO, "Joystick ID %i detached", event.jdevice.which);
			// Invalidate existing pointers in advance
			for (p = 0; p < MAX_PLAYERS; ++p) {
				if (events->players[p] && events->players[p]->joystick) {
					ids[p] = events->players[p]->joystick->id;
					events->players[p]->joystick = NULL;

					if (ids[p] == event.jdevice.which) {
						mLOG(SDL_EVENTS, DEBUG, "Removed joystick for player %i", p + 1);
					}
				} else {
					ids[p] = -1;
				}
			}

			// First pass: remove joystick from our list
			for (i = 0; i < SDL_JoystickListSize(&events->joysticks); ++i) {
				struct SDL_JoystickCombo* joystick = SDL_JoystickListGetPointer(&events->joysticks, i);
				if (joystick->id != event.jdevice.which) {
					continue;
				}
				SDL_JoystickListShift(&events->joysticks, i, 1);
				break;
			}

			// Second pass: refresh existing controller pointers
			for (i = 0; i < SDL_JoystickListSize(&events->joysticks);) {
				struct SDL_JoystickCombo* joystick = SDL_JoystickListGetPointer(&events->joysticks, i);
				joystick->index = i;

				for (p = 0; p < MAX_PLAYERS; ++p) {
					if (joystick->id == ids[p]) {
						events->players[p]->joystick = SDL_JoystickListGetPointer(&events->joysticks, i);
						break;
					}
				}
				++i;
			}
		}
	}
#else
	// Pump SDL joystick events without eating the rest of the events
	SDL_JoystickUpdate();
#endif
}

static void _pauseAfterFrame(struct mCoreThread* context) {
	context->frameCallback = 0;
	mCoreThreadPauseFromThread(context);
}

static void _mSDLSetVideoSync(struct mCoreSync* sync, bool wait) {
	mCoreSyncSetVideoSync(sync, wait);
	if (!wait) {
		MutexLock(&sync->videoFrameMutex);
		ConditionWake(&sync->videoFrameRequiredCond);
		MutexUnlock(&sync->videoFrameMutex);
	}
}

static void _mSDLApplyAudioSettings(struct mCoreThread* context, struct mSDLPlayer* sdlContext) {
	bool wasPaused = mCoreThreadIsPaused(context);
	bool restoreVideoSync = !wasPaused && !sdlContext->runtime.fastForward && sdlContext->runtime.videoSync;
	if (restoreVideoSync) {
		_mSDLSetVideoSync(&context->impl->sync, false);
	}
	if (!wasPaused) {
		mCoreThreadInterrupt(context);
	}
	context->core->opts.volume = sdlContext->runtime.fastForward && sdlContext->runtime.fastForwardVolume >= 0 ?
		sdlContext->runtime.fastForwardVolume : sdlContext->runtime.volume;
	context->core->opts.mute = sdlContext->runtime.mute || sdlContext->runtime.mutedByWindow ||
		(sdlContext->runtime.fastForward && sdlContext->runtime.fastForwardMute) ||
		(sdlContext->runtime.rewinding && sdlContext->runtime.muteOnRewind);
	context->core->reloadConfigOption(context->core, NULL, NULL);
	if (!wasPaused) {
		if (restoreVideoSync) {
			_mSDLSetVideoSync(&context->impl->sync, true);
		}
		mCoreThreadContinue(context);
	}
}

static void _mSDLSetRewinding(struct mCoreThread* context, struct mSDLPlayer* sdlContext, bool enable) {
	if (sdlContext->runtime.rewinding == enable) {
		return;
	}
	sdlContext->runtime.rewinding = enable;
	mCoreThreadSetRewinding(context, enable);
	if (sdlContext->runtime.muteOnRewind) {
		_mSDLApplyAudioSettings(context, sdlContext);
	}
}

static void _mSDLSetFastForward(struct mCoreThread* context, struct mSDLPlayer* sdlContext, bool enable) {
	if (sdlContext->runtime.fastForward == enable) {
		return;
	}
	if (enable) {
		_mSDLSetVideoSync(&context->impl->sync, false);
	}
	bool wasPaused = mCoreThreadIsPaused(context);
	if (!wasPaused) {
		mCoreThreadInterrupt(context);
	}
	sdlContext->runtime.fastForward = enable;
	if (enable) {
		if (sdlContext->runtime.fastForwardHeldRatio > 0) {
			context->impl->sync.fpsTarget = sdlContext->runtime.fpsTarget * sdlContext->runtime.fastForwardHeldRatio;
			context->impl->sync.audioWait = true;
		} else {
			context->impl->sync.fpsTarget = sdlContext->runtime.fpsTarget;
			context->impl->sync.audioWait = false;
		}
	} else {
		context->impl->sync.fpsTarget = sdlContext->runtime.fpsTarget;
		context->impl->sync.audioWait = sdlContext->runtime.audioSync;
		_mSDLSetVideoSync(&context->impl->sync, sdlContext->runtime.videoSync);
	}
	context->core->opts.volume = sdlContext->runtime.fastForward && sdlContext->runtime.fastForwardVolume >= 0 ?
		sdlContext->runtime.fastForwardVolume : sdlContext->runtime.volume;
	context->core->opts.mute = sdlContext->runtime.mute || sdlContext->runtime.mutedByWindow ||
		(sdlContext->runtime.fastForward && sdlContext->runtime.fastForwardMute) ||
		(sdlContext->runtime.rewinding && sdlContext->runtime.muteOnRewind);
	context->core->reloadConfigOption(context->core, NULL, NULL);
	if (!wasPaused) {
		mCoreThreadContinue(context);
	}
}

#if SDL_VERSION_ATLEAST(2, 0, 0)
static void _mSDLUpdateWindowBehavior(struct mCoreThread* context, struct mSDLPlayer* sdlContext) {
	if ((!sdlContext->runtime.focused || sdlContext->runtime.minimized) && sdlContext->runtime.fastForward) {
		_mSDLSetFastForward(context, sdlContext, false);
	}
	if (!sdlContext->runtime.focused || sdlContext->runtime.minimized) {
		_mSDLSetRewinding(context, sdlContext, false);
	}
	bool shouldPause = (!sdlContext->runtime.focused && sdlContext->runtime.pauseOnFocusLost) ||
		(sdlContext->runtime.minimized && sdlContext->runtime.pauseOnMinimize);
	if (shouldPause && !sdlContext->runtime.pausedByWindow) {
		if (!mCoreThreadIsPaused(context)) {
			if (sdlContext->runtime.videoSync) {
				_mSDLSetVideoSync(&context->impl->sync, false);
				sdlContext->runtime.videoSyncSuspendedForPause = true;
			}
			mCoreThreadPause(context);
			sdlContext->runtime.pausedByWindow = true;
		}
	} else if (!shouldPause && sdlContext->runtime.pausedByWindow) {
		if (sdlContext->runtime.videoSyncSuspendedForPause) {
			_mSDLSetVideoSync(&context->impl->sync, true);
			sdlContext->runtime.videoSyncSuspendedForPause = false;
		}
		mCoreThreadUnpause(context);
		sdlContext->runtime.pausedByWindow = false;
	}

	bool shouldMute = (!sdlContext->runtime.focused && sdlContext->runtime.muteOnFocusLost) ||
		(sdlContext->runtime.minimized && sdlContext->runtime.muteOnMinimize);
	if (shouldMute != sdlContext->runtime.mutedByWindow) {
		sdlContext->runtime.mutedByWindow = shouldMute;
		_mSDLApplyAudioSettings(context, sdlContext);
	}
}
#endif

static void _mSDLHandleKeypress(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_KeyboardEvent* event) {
	// SDL may still have keyboard events queued after SDL_QUIT.
	if (!mCoreThreadIsActive(context)) {
		return;
	}
	int key = -1;
#if SDL_VERSION_ATLEAST(3, 0, 0)
	SDL_Keycode keycode = event->key;
	uint16_t modifiers = event->mod;
#else
	SDL_Keycode keycode = event->keysym.sym;
	uint16_t modifiers = event->keysym.mod;
#endif
	if (!(modifiers & ~(KMOD_NUM | KMOD_CAPS))) {
		key = mInputMapKey(sdlContext->bindings, SDL_BINDING_KEY, keycode);
	}
	if (key != -1) {
		mCoreThreadInterrupt(context);
		if (event->type == SDL_KEYDOWN) {
			context->core->addKeys(context->core, 1 << key);
		} else {
			context->core->clearKeys(context->core, 1 << key);
		}
		mCoreThreadContinue(context);
		return;
	}
#if SDL_VERSION_ATLEAST(2, 0, 0)
	uint16_t shortcutModifiers = modifiers & ~(KMOD_NUM | KMOD_CAPS);
	if (keycode == sdlContext->runtime.fpsCounterKey &&
	    (shortcutModifiers & GUI_MOD) && (shortcutModifiers & GUI_MOD) == shortcutModifiers) {
		if (event->type == SDL_KEYDOWN && !event->repeat) {
			sdlContext->runtime.fpsCounterEnabled = !sdlContext->runtime.fpsCounterEnabled;
		}
		return;
	}
#endif
	if (keycode == SDLK_TAB) {
		_mSDLSetFastForward(context, sdlContext, event->type == SDL_KEYDOWN);
		return;
	}
	if (keycode == sdlContext->runtime.rewindKey) {
		_mSDLSetRewinding(context, sdlContext, event->type == SDL_KEYDOWN);
		return;
	}
#if SDL_VERSION_ATLEAST(2, 0, 0)
	// Held actions above need keyup; one-shot commands must not auto-repeat.
	if (event->repeat) {
		return;
	}
#endif
	// Lock keys are state, not shortcut modifiers (Num Lock is common on XP).
	modifiers &= ~(KMOD_NUM | KMOD_CAPS);
	if (event->type == SDL_KEYDOWN) {
		switch (keycode) {
#ifdef ENABLE_DEBUGGERS
		case SDLK_F11:
			if (context->core->debugger) {
				mDebuggerEnter(context->core->debugger, DEBUGGER_ENTER_MANUAL, NULL);
			}
			return;
#endif
#ifdef USE_PNG
		case SDLK_F12:
			mCoreTakeScreenshot(context->core);
			return;
#endif
		case SDLK_BACKSLASH:
			mCoreThreadPause(context);
			context->frameCallback = _pauseAfterFrame;
			mCoreThreadUnpause(context);
			return;
		default:
			if ((modifiers & GUI_MOD) && (modifiers & GUI_MOD) == modifiers) {
				switch (keycode) {
#if SDL_VERSION_ATLEAST(3, 0, 0)
				case SDLK_F:
					sdlContext->fullscreen = !sdlContext->fullscreen;
					SDL_SetWindowFullscreen(sdlContext->window, sdlContext->fullscreen);
					sdlContext->windowUpdated = 1;
					break;
#elif SDL_VERSION_ATLEAST(2, 0, 0)
				case SDLK_f:
					if (SDL_SetWindowFullscreen(sdlContext->window, sdlContext->fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) == 0) {
						sdlContext->fullscreen = !sdlContext->fullscreen;
						sdlContext->windowUpdated = 1;
						mSDLPlayerCursorActivity(sdlContext);
					} else {
						mLOG(SDL_EVENTS, WARN, "Fullscreen failed: %s", SDL_GetError());
					}
					break;
#endif
				case SDLK_p:
					context->frameCallback = NULL;
					mCoreThreadTogglePause(context);
					break;
				case SDLK_n:
					mCoreThreadPause(context);
					context->frameCallback = _pauseAfterFrame;
					mCoreThreadUnpause(context);
					break;
				case SDLK_r:
					mCoreThreadReset(context);
					break;
				default:
					break;
				}
			}
			// State shortcuts are F1-F9 or Shift+F1-F9 only. In particular,
			// Alt+F4 is an OS close command, never a request to load slot 4.
			if (modifiers & ~KMOD_SHIFT) {
				return;
			}
			if (modifiers & KMOD_SHIFT) {
				switch (keycode) {
				case SDLK_F1:
				case SDLK_F2:
				case SDLK_F3:
				case SDLK_F4:
				case SDLK_F5:
				case SDLK_F6:
				case SDLK_F7:
				case SDLK_F8:
				case SDLK_F9:
					mCoreThreadInterrupt(context);
					mCoreSaveState(context->core, keycode - SDLK_F1 + 1, sdlContext->runtime.saveStateFlags);
					mCoreThreadContinue(context);
					break;
				default:
					break;
				}
			} else {
				switch (keycode) {
				case SDLK_F1:
				case SDLK_F2:
				case SDLK_F3:
				case SDLK_F4:
				case SDLK_F5:
				case SDLK_F6:
				case SDLK_F7:
				case SDLK_F8:
				case SDLK_F9:
					mCoreThreadInterrupt(context);
					mCoreLoadState(context->core, keycode - SDLK_F1 + 1, sdlContext->runtime.loadStateFlags);
					mCoreThreadContinue(context);
					break;
				default:
					break;
				}
			}
			return;
		}
	}
}

#if SDL_VERSION_ATLEAST(2, 0, 0)
static void _mSDLHandleControllerButton(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_ControllerButtonEvent* event) {
	int key = 0;
	key = mInputMapKey(sdlContext->bindings, SDL_BINDING_CONTROLLER, event->button);
	if (key == -1) {
		return;
	}

	mCoreThreadInterrupt(context);
	if (event->type == SDL_CONTROLLERBUTTONDOWN) {
		context->core->addKeys(context->core, 1 << key);
	} else {
		context->core->clearKeys(context->core, 1 << key);
	}
	mCoreThreadContinue(context);
}

static void _mSDLHandleControllerAxis(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_ControllerAxisEvent* event) {
	int clearKeys = ~mInputClearAxis(sdlContext->bindings, SDL_BINDING_CONTROLLER, event->axis, -1);
	int newKeys = 0;
	int key = mInputMapAxis(sdlContext->bindings, SDL_BINDING_CONTROLLER, event->axis, event->value);
	if (key != -1) {
		newKeys |= 1 << key;
	}
	clearKeys &= ~newKeys;
	mCoreThreadInterrupt(context);
	context->core->clearKeys(context->core, clearKeys);
	context->core->addKeys(context->core, newKeys);
	mCoreThreadContinue(context);
}

#if !SDL_VERSION_ATLEAST(3, 0, 0)
static void _mSDLHandleWindowEvent(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_WindowEvent* event) {
	switch (event->event) {
	case SDL_WINDOWEVENT_SIZE_CHANGED:
		sdlContext->windowUpdated = 1;
		break;
	case SDL_WINDOWEVENT_FOCUS_LOST:
		sdlContext->runtime.focused = false;
		mSDLPlayerCursorActivity(sdlContext);
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_WINDOWEVENT_FOCUS_GAINED:
		sdlContext->runtime.focused = true;
		mSDLPlayerCursorActivity(sdlContext);
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_WINDOWEVENT_MINIMIZED:
		sdlContext->runtime.minimized = true;
		mSDLPlayerCursorActivity(sdlContext);
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_WINDOWEVENT_MAXIMIZED:
	case SDL_WINDOWEVENT_RESTORED:
		sdlContext->runtime.minimized = false;
		mSDLPlayerCursorActivity(sdlContext);
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	}
}
#endif
#else
static void _mSDLHandleJoyButton(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_JoyButtonEvent* event) {
	int key = 0;
	key = mInputMapKey(sdlContext->bindings, SDL_BINDING_BUTTON, event->button);
	if (key == -1) {
		return;
	}

	mCoreThreadInterrupt(context);
	if (event->type == SDL_JOYBUTTONDOWN) {
		context->core->addKeys(context->core, 1 << key);
	} else {
		context->core->clearKeys(context->core, 1 << key);
	}
	mCoreThreadContinue(context);
}

static void _mSDLHandleJoyHat(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_JoyHatEvent* event) {
	int allKeys = mInputMapHat(sdlContext->bindings, SDL_BINDING_BUTTON, event->hat, -1);
	if (allKeys == 0) {
		return;
	}

	int keys = mInputMapHat(sdlContext->bindings, SDL_BINDING_BUTTON, event->hat, event->value);

	mCoreThreadInterrupt(context);
	context->core->clearKeys(context->core, allKeys ^ keys);
	context->core->addKeys(context->core, keys);
	mCoreThreadContinue(context);
}

static void _mSDLHandleJoyAxis(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const struct SDL_JoyAxisEvent* event) {
	int clearKeys = ~mInputClearAxis(sdlContext->bindings, SDL_BINDING_BUTTON, event->axis, -1);
	int newKeys = 0;
	int key = mInputMapAxis(sdlContext->bindings, SDL_BINDING_BUTTON, event->axis, event->value);
	if (key != -1) {
		newKeys |= 1 << key;
	}
	clearKeys &= ~newKeys;
	mCoreThreadInterrupt(context);
	context->core->clearKeys(context->core, clearKeys);
	context->core->addKeys(context->core, newKeys);
	mCoreThreadContinue(context);
}
#endif

void mSDLHandleEvent(struct mCoreThread* context, struct mSDLPlayer* sdlContext, const union SDL_Event* event) {
	switch (event->type) {
	case SDL_QUIT:
		mCoreThreadEnd(context);
		break;
#if SDL_VERSION_ATLEAST(3, 0, 0)
	case SDL_EVENT_WINDOW_RESIZED:
		sdlContext->windowUpdated = 1;
		break;
	case SDL_EVENT_WINDOW_FOCUS_LOST:
		sdlContext->runtime.focused = false;
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_EVENT_WINDOW_FOCUS_GAINED:
		sdlContext->runtime.focused = true;
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_EVENT_WINDOW_MINIMIZED:
		sdlContext->runtime.minimized = true;
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_EVENT_WINDOW_MAXIMIZED:
	case SDL_EVENT_WINDOW_RESTORED:
		sdlContext->runtime.minimized = false;
		_mSDLUpdateWindowBehavior(context, sdlContext);
		break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
	case SDL_EVENT_GAMEPAD_BUTTON_UP:
		_mSDLHandleControllerButton(context, sdlContext, &event->gbutton);
		break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		_mSDLHandleControllerAxis(context, sdlContext, &event->gaxis);
		break;
#elif SDL_VERSION_ATLEAST(2, 0, 0)
	case SDL_WINDOWEVENT:
		_mSDLHandleWindowEvent(context, sdlContext, &event->window);
		break;
	case SDL_CONTROLLERBUTTONDOWN:
	case SDL_CONTROLLERBUTTONUP:
		_mSDLHandleControllerButton(context, sdlContext, &event->cbutton);
		break;
	case SDL_CONTROLLERAXISMOTION:
		_mSDLHandleControllerAxis(context, sdlContext, &event->caxis);
		break;
#else
	case SDL_VIDEORESIZE:
		sdlContext->newWidth = event->resize.w;
		sdlContext->newHeight = event->resize.h;
		sdlContext->windowUpdated = 1;
		break;
	case SDL_JOYBUTTONDOWN:
	case SDL_JOYBUTTONUP:
		_mSDLHandleJoyButton(context, sdlContext, &event->jbutton);
		break;
	case SDL_JOYHATMOTION:
		_mSDLHandleJoyHat(context, sdlContext, &event->jhat);
		break;
	case SDL_JOYAXISMOTION:
		_mSDLHandleJoyAxis(context, sdlContext, &event->jaxis);
		break;
#endif
#if SDL_VERSION_ATLEAST(2, 0, 0) && !SDL_VERSION_ATLEAST(3, 0, 0)
	case SDL_MOUSEMOTION:
	case SDL_MOUSEBUTTONDOWN:
	case SDL_MOUSEBUTTONUP:
	case SDL_MOUSEWHEEL:
		mSDLPlayerCursorActivity(sdlContext);
		break;
#endif
	case SDL_KEYDOWN:
	case SDL_KEYUP:
		_mSDLHandleKeypress(context, sdlContext, &event->key);
		break;
	}
}

#if SDL_VERSION_ATLEAST(2, 0, 0)
static void _mSDLSetRumble(struct mRumbleIntegrator* rumble, float level) {
	struct mSDLRumble* sdlRumble = (struct mSDLRumble*) rumble;
	if (!sdlRumble->p->joystick) {
		return;
	}

#if !SDL_VERSION_ATLEAST(2, 0, 9)
	if (!sdlRumble->p->joystick->haptic || !SDL_HapticRumbleSupported(sdlRumble->p->joystick->haptic)) {
		return;
	}
#endif

#if SDL_VERSION_ATLEAST(3, 0, 0)
	if (!sdlRumble->p->joystick->controller || !SDL_GetBooleanProperty(SDL_GetGamepadProperties(sdlRumble->p->joystick->controller), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false)) {
		return;
	}
#elif SDL_VERSION_ATLEAST(2, 0, 18)
	if (!sdlRumble->p->joystick->controller || !SDL_GameControllerHasRumble(sdlRumble->p->joystick->controller)) {
		return;
	}
#endif

#if SDL_VERSION_ATLEAST(2, 0, 9)
	if (sdlRumble->activeLevel > RUMBLE_THRESHOLD || level > RUMBLE_THRESHOLD) {
		if (sdlRumble->p->joystick->controller) {
			SDL_GameControllerRumble(sdlRumble->p->joystick->controller, level * 0xFFFF, level * 0xFFFF, 67);
		} else {
			SDL_JoystickRumble(sdlRumble->p->joystick->joystick, level * 0xFFFF, level * 0xFFFF, 67);
		}
	}
#else
	if (sdlRumble->activeLevel > RUMBLE_THRESHOLD || level > RUMBLE_THRESHOLD) {
		SDL_HapticRumbleStop(sdlRumble->p->joystick->haptic);
		SDL_HapticRumblePlay(sdlRumble->p->joystick->haptic, level, 500);
	} else {
		SDL_HapticRumbleStop(sdlRumble->p->joystick->haptic);
	}
#endif
	sdlRumble->activeLevel = level;
}
#endif

static int32_t _readTilt(struct mSDLPlayer* player, int axis) {
	if (!player->joystick) {
		return 0;
	}
	return SDL_JoystickGetAxis(player->joystick->joystick, axis) * 0x3800;
}

static int32_t _mSDLReadTiltX(struct mRotationSource* source) {
	struct mSDLRotation* rotation = (struct mSDLRotation*) source;
	if (rotation->axisX < 0) {
		return rotation->accelX * -0x2000000;
	}
	return _readTilt(rotation->p, rotation->axisX);
}

static int32_t _mSDLReadTiltY(struct mRotationSource* source) {
	struct mSDLRotation* rotation = (struct mSDLRotation*) source;
	if (rotation->axisY < 0) {
		return rotation->accelY * -0x2000000;
	}
	return _readTilt(rotation->p, rotation->axisY);
}

static int32_t _mSDLReadGyroZ(struct mRotationSource* source) {
	struct mSDLRotation* rotation = (struct mSDLRotation*) source;
	float z = rotation->zDelta;
	return z * rotation->gyroSensitivity;
}

static void _mSDLRotationSample(struct mRotationSource* source) {
	struct mSDLRotation* rotation = (struct mSDLRotation*) source;
	SDL_JoystickUpdate();
	if (!rotation->p->joystick) {
		return;
	}

#if SDL_VERSION_ATLEAST(2, 0, 14)
	if (rotation->p->joystick->controller) {
		SDL_GameController* controller = rotation->p->joystick->controller;
		if (SDL_GameControllerHasSensor(controller, SDL_SENSOR_ACCEL)) {
			float accel[3];
			int count = SDL_GameControllerGetSensorData(controller, SDL_SENSOR_ACCEL, accel, 3);
			if (count >= 0) {
				rotation->accelX = accel[0];
				rotation->accelY = accel[2];
				rotation->axisX = -1;
				rotation->axisY = -1;
			}
		}
		if (SDL_GameControllerHasSensor(controller, SDL_SENSOR_GYRO)) {
			float theta[3];
			int count = SDL_GameControllerGetSensorData(controller, SDL_SENSOR_GYRO, theta, 3);
			if (count >= 0) {
				rotation->zDelta = theta[1] / -20.f;
			}
			return;
		}
	}
#endif
	if (rotation->gyroZ >= 0) {
		rotation->zDelta = SDL_JoystickGetAxis(rotation->p->joystick->joystick, rotation->gyroZ) / 2.e5f;
		return;
	}

	int x = SDL_JoystickGetAxis(rotation->p->joystick->joystick, rotation->gyroX);
	int y = SDL_JoystickGetAxis(rotation->p->joystick->joystick, rotation->gyroY);
	union {
		float f;
		int32_t i;
	} theta = { .f = atan2f(y, x) - atan2f(rotation->oldY, rotation->oldX) };
	if (isnan(theta.f)) {
		theta.f = 0.0f;
	} else if (theta.f > M_PI) {
		theta.f -= 2.0f * M_PI;
	} else if (theta.f < -M_PI) {
		theta.f += 2.0f * M_PI;
	}
	rotation->oldX = x;
	rotation->oldY = y;

	float oldZ = 0;
	if (mCircleBufferSize(&rotation->zHistory) == GYRO_STEPS * sizeof(float)) {
		mCircleBufferRead32(&rotation->zHistory, (int32_t*) &oldZ);
	}
	mCircleBufferWrite32(&rotation->zHistory, theta.i);
	rotation->zDelta += theta.f - oldZ;
}

#if SDL_VERSION_ATLEAST(2, 0, 0)
void mSDLSuspendScreensaver(struct mSDLEvents* events) {
	if (events->screensaverSuspendDepth == 0 && events->screensaverSuspendable) {
		SDL_DisableScreenSaver();
	}
	++events->screensaverSuspendDepth;
}

void mSDLResumeScreensaver(struct mSDLEvents* events) {
	--events->screensaverSuspendDepth;
	if (events->screensaverSuspendDepth == 0 && events->screensaverSuspendable) {
		SDL_EnableScreenSaver();
	}
}

void mSDLSetScreensaverSuspendable(struct mSDLEvents* events, bool suspendable) {
	bool wasSuspendable = events->screensaverSuspendable;
	events->screensaverSuspendable = suspendable;
	if (events->screensaverSuspendDepth > 0) {
		if (suspendable && !wasSuspendable) {
			SDL_DisableScreenSaver();
		} else if (!suspendable && wasSuspendable) {
			SDL_EnableScreenSaver();
		}
	} else {
		SDL_EnableScreenSaver();
	}
}

static const char* const buttonNamesXbox360[SDL_CONTROLLER_BUTTON_MAX] = {
	[SDL_CONTROLLER_BUTTON_A] = "A",
	[SDL_CONTROLLER_BUTTON_B] = "B",
	[SDL_CONTROLLER_BUTTON_X] = "X",
	[SDL_CONTROLLER_BUTTON_Y] = "Y",
	[SDL_CONTROLLER_BUTTON_BACK] = "Back",
	[SDL_CONTROLLER_BUTTON_GUIDE] = "Xbox",
	[SDL_CONTROLLER_BUTTON_START] = "Start",
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = "LS",
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = "RS",
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = "LB",
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "RB",
#if SDL_VERSION_ATLEAST(2, 0, 14)
	[SDL_CONTROLLER_BUTTON_MISC1] = "Misc",
	[SDL_CONTROLLER_BUTTON_PADDLE1] = "P1",
	[SDL_CONTROLLER_BUTTON_PADDLE2] = "P2",
	[SDL_CONTROLLER_BUTTON_PADDLE3] = "P3",
	[SDL_CONTROLLER_BUTTON_PADDLE4] = "P4",
	[SDL_CONTROLLER_BUTTON_TOUCHPAD] = "Touch",
#endif
};

#if SDL_VERSION_ATLEAST(2, 0, 12)
static const char* const buttonNamesXboxOne[SDL_CONTROLLER_BUTTON_MAX] = {
	[SDL_CONTROLLER_BUTTON_A] = "A",
	[SDL_CONTROLLER_BUTTON_B] = "B",
	[SDL_CONTROLLER_BUTTON_X] = "X",
	[SDL_CONTROLLER_BUTTON_Y] = "Y",
	[SDL_CONTROLLER_BUTTON_BACK] = "View",
	[SDL_CONTROLLER_BUTTON_GUIDE] = "Xbox",
	[SDL_CONTROLLER_BUTTON_START] = "Menu",
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = "LS",
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = "RS",
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = "LB",
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "RB",
#if SDL_VERSION_ATLEAST(2, 0, 14)
	[SDL_CONTROLLER_BUTTON_MISC1] = "Share",
	[SDL_CONTROLLER_BUTTON_PADDLE1] = "P1",
	[SDL_CONTROLLER_BUTTON_PADDLE2] = "P2",
	[SDL_CONTROLLER_BUTTON_PADDLE3] = "P3",
	[SDL_CONTROLLER_BUTTON_PADDLE4] = "P4",
	[SDL_CONTROLLER_BUTTON_TOUCHPAD] = "Touch",
#endif
};

static const char* const buttonNamesPlayStation[SDL_CONTROLLER_BUTTON_MAX] = {
	[SDL_CONTROLLER_BUTTON_A] = "×",
	[SDL_CONTROLLER_BUTTON_B] = "○",
	[SDL_CONTROLLER_BUTTON_X] = "□",
	[SDL_CONTROLLER_BUTTON_Y] = "△",
	[SDL_CONTROLLER_BUTTON_BACK] = "Share",
	[SDL_CONTROLLER_BUTTON_GUIDE] = "PS",
	[SDL_CONTROLLER_BUTTON_START] = "Options",
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = "L3",
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = "R3",
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = "L1",
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "R1",
#if SDL_VERSION_ATLEAST(2, 0, 14)
	[SDL_CONTROLLER_BUTTON_MISC1] = "Misc",
	[SDL_CONTROLLER_BUTTON_PADDLE1] = "P1",
	[SDL_CONTROLLER_BUTTON_PADDLE2] = "P2",
	[SDL_CONTROLLER_BUTTON_PADDLE3] = "P3",
	[SDL_CONTROLLER_BUTTON_PADDLE4] = "P4",
	[SDL_CONTROLLER_BUTTON_TOUCHPAD] = "Touch",
#endif
};

static const char* const buttonNamesNintedo[SDL_CONTROLLER_BUTTON_MAX] = {
#if SDL_VERSION_ATLEAST(3, 0, 0)
	[SDL_GAMEPAD_BUTTON_EAST] = "A",
	[SDL_GAMEPAD_BUTTON_SOUTH] = "B",
	[SDL_GAMEPAD_BUTTON_NORTH] = "X",
	[SDL_GAMEPAD_BUTTON_WEST] = "Y",
#else
	[SDL_CONTROLLER_BUTTON_A] = "A",
	[SDL_CONTROLLER_BUTTON_B] = "B",
	[SDL_CONTROLLER_BUTTON_X] = "X",
	[SDL_CONTROLLER_BUTTON_Y] = "Y",
#endif
	[SDL_CONTROLLER_BUTTON_BACK] = "-",
	[SDL_CONTROLLER_BUTTON_GUIDE] = "Home",
	[SDL_CONTROLLER_BUTTON_START] = "+",
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = "LS",
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = "RS",
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = "L",
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "R",
#if SDL_VERSION_ATLEAST(2, 0, 14)
	[SDL_CONTROLLER_BUTTON_MISC1] = "Share",
	[SDL_CONTROLLER_BUTTON_PADDLE1] = "P1",
	[SDL_CONTROLLER_BUTTON_PADDLE2] = "P2",
	[SDL_CONTROLLER_BUTTON_PADDLE3] = "P3",
	[SDL_CONTROLLER_BUTTON_PADDLE4] = "P4",
	[SDL_CONTROLLER_BUTTON_TOUCHPAD] = "Touch",
#endif
};

static const char* const buttonNamesGeneric[SDL_CONTROLLER_BUTTON_MAX] = {
	[SDL_CONTROLLER_BUTTON_A] = "A",
	[SDL_CONTROLLER_BUTTON_B] = "B",
	[SDL_CONTROLLER_BUTTON_X] = "X",
	[SDL_CONTROLLER_BUTTON_Y] = "Y",
	[SDL_CONTROLLER_BUTTON_BACK] = "Select",
	[SDL_CONTROLLER_BUTTON_GUIDE] = "Guide",
	[SDL_CONTROLLER_BUTTON_START] = "Start",
	[SDL_CONTROLLER_BUTTON_LEFTSTICK] = "LS",
	[SDL_CONTROLLER_BUTTON_RIGHTSTICK] = "RS",
	[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = "LB",
	[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = "RB",
#if SDL_VERSION_ATLEAST(2, 0, 14)
	[SDL_CONTROLLER_BUTTON_MISC1] = "Misc",
	[SDL_CONTROLLER_BUTTON_PADDLE1] = "P1",
	[SDL_CONTROLLER_BUTTON_PADDLE2] = "P2",
	[SDL_CONTROLLER_BUTTON_PADDLE3] = "P3",
	[SDL_CONTROLLER_BUTTON_PADDLE4] = "P4",
	[SDL_CONTROLLER_BUTTON_TOUCHPAD] = "Touch",
#endif
};
#endif

const char* mSDLButtonName(SDL_GameController* controller, SDL_GameControllerButton button) {
	const char* const* buttonNames = buttonNamesXbox360;

#if SDL_VERSION_ATLEAST(2, 0, 12)
	switch (SDL_GameControllerGetType(controller)) {
	case SDL_CONTROLLER_TYPE_XBOX360:
		buttonNames = buttonNamesXbox360;
		break;
	case SDL_CONTROLLER_TYPE_XBOXONE:
		buttonNames = buttonNamesXboxOne;
		break;
	case SDL_CONTROLLER_TYPE_PS3:
	case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
	case SDL_CONTROLLER_TYPE_PS5:
#endif
		buttonNames = buttonNamesPlayStation;
		break;
	case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
		buttonNames = buttonNamesNintedo;
		break;
	default:
		buttonNames = buttonNamesGeneric;
		break;
	}
#endif

	switch (button) {
	case SDL_CONTROLLER_BUTTON_DPAD_UP:
		return "D↑";
	case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
		return "D↓";
	case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
		return "D←";
	case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
		return "D→";
	default:
		return buttonNames[button];
	case SDL_CONTROLLER_BUTTON_INVALID:
	case SDL_CONTROLLER_BUTTON_MAX:
		break;
	}
	return NULL;
}

static const char* const axisNamesXbox[SDL_CONTROLLER_AXIS_MAX] = {
	[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = "LT",
	[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = "RT",
};

#if SDL_VERSION_ATLEAST(2, 0, 12)
static const char* const axisNamesPlayStation[SDL_CONTROLLER_AXIS_MAX] = {
	[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = "L3",
	[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = "R3",
};

static const char* const axisNamesNintendo[SDL_CONTROLLER_AXIS_MAX] = {
	[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = "ZL",
	[SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = "ZR",
};
#endif

const char* mSDLAxisName(SDL_GameController* controller, SDL_GameControllerAxis axis) {
	const char* const* axisNames = axisNamesXbox;

#if SDL_VERSION_ATLEAST(2, 0, 12)
	switch (SDL_GameControllerGetType(controller)) {
	case SDL_CONTROLLER_TYPE_XBOX360:
	case SDL_CONTROLLER_TYPE_XBOXONE:
	default:
		axisNames = axisNamesXbox;
		break;
	case SDL_CONTROLLER_TYPE_PS3:
	case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
	case SDL_CONTROLLER_TYPE_PS5:
#endif
		axisNames = axisNamesPlayStation;
		break;
	case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
		axisNames = axisNamesNintendo;
		break;
	}
#endif

	switch (axis) {
	case SDL_CONTROLLER_AXIS_LEFTX:
		return "X";
	case SDL_CONTROLLER_AXIS_LEFTY:
		return "Y";
	case SDL_CONTROLLER_AXIS_RIGHTX:
		return "RX";
	case SDL_CONTROLLER_AXIS_RIGHTY:
		return "RY";
	case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
	case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
		return axisNames[axis];
	case SDL_CONTROLLER_AXIS_INVALID:
	case SDL_CONTROLLER_AXIS_MAX:
		break;
	}
	return NULL;
}

#endif
