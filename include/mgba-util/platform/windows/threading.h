/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */
#ifndef WINDOWS_THREADING_H
#define WINDOWS_THREADING_H

#include <mgba-util/common.h>
#include <windows.h>

#define THREAD_ENTRY DWORD WINAPI
typedef THREAD_ENTRY ThreadEntry(LPVOID);
#define THREAD_EXIT(RES) return RES

typedef HANDLE Thread;
typedef CRITICAL_SECTION Mutex;
#if _WIN32_WINNT >= 0x0600
// Vista and later provide native condition variables.
typedef CONDITION_VARIABLE Condition;
#else
// Windows XP has no native condition variables. Each waiter uses an XP-era
// event, avoiding lost wakeups and semaphore tokens left behind by timeouts.
typedef struct mWindowsConditionWaiter {
	HANDLE event;
	struct mWindowsConditionWaiter* next;
	BOOL signaled;
} mWindowsConditionWaiter;
typedef struct {
	CRITICAL_SECTION waitersLock;
	mWindowsConditionWaiter* waiters;
} Condition;
#endif

typedef volatile LONG ThreadOnce;
#define THREAD_ONCE_INIT 0

static inline int ThreadOnceRun(ThreadOnce* once, void (*initializer)(void)) {
	if (InterlockedCompareExchange(once, 1, 0) == 0) {
		initializer();
		InterlockedExchange(once, 2);
		return 0;
	}
	while (InterlockedCompareExchange(once, 0, 0) != 2) {
		Sleep(0);
	}
	return 0;
}

static inline int MutexInit(Mutex* mutex) {
	InitializeCriticalSection(mutex);
	return 0;
}

static inline int MutexDeinit(Mutex* mutex) {
	DeleteCriticalSection(mutex);
	return 0;
}

static inline int MutexLock(Mutex* mutex) {
	EnterCriticalSection(mutex);
	return 0;
}

static inline int MutexTryLock(Mutex* mutex) {
	if (TryEnterCriticalSection(mutex)) {
		return 0;
	}
	return 1;
}

static inline int MutexUnlock(Mutex* mutex) {
	LeaveCriticalSection(mutex);
	return 0;
}

#if _WIN32_WINNT >= 0x0600
static inline int ConditionInit(Condition* cond) {
	InitializeConditionVariable(cond);
	return 0;
}

static inline int ConditionDeinit(Condition* cond) {
	// This is a no-op on Windows
	UNUSED(cond);
	return 0;
}

static inline int ConditionWait(Condition* cond, Mutex* mutex) {
	if (SleepConditionVariableCS(cond, mutex, INFINITE)) {
		return 0;
	}
	return (int) GetLastError();
}

static inline int ConditionWaitTimed(Condition* cond, Mutex* mutex, int32_t timeoutMs) {
	if (SleepConditionVariableCS(cond, mutex, timeoutMs < 0 ? INFINITE : (DWORD) timeoutMs)) {
		return 0;
	}
	return (int) GetLastError();
}

static inline int ConditionWake(Condition* cond) {
	WakeAllConditionVariable(cond);
	return 0;
}
#else
static inline int ConditionInit(Condition* cond) {
	InitializeCriticalSection(&cond->waitersLock);
	cond->waiters = NULL;
	return 0;
}

static inline int ConditionDeinit(Condition* cond) {
	DeleteCriticalSection(&cond->waitersLock);
	return 0;
}

static inline int _ConditionWait(Condition* cond, Mutex* mutex, DWORD timeout) {
	mWindowsConditionWaiter waiter;
	waiter.event = CreateEventW(NULL, FALSE, FALSE, NULL);
	if (!waiter.event) {
		return (int) GetLastError();
	}
	waiter.next = NULL;
	waiter.signaled = FALSE;

	EnterCriticalSection(&cond->waitersLock);
	waiter.next = cond->waiters;
	cond->waiters = &waiter;
	LeaveCriticalSection(mutex);
	LeaveCriticalSection(&cond->waitersLock);

	DWORD result = WaitForSingleObject(waiter.event, timeout);
	DWORD error = result == WAIT_FAILED ? GetLastError() : ERROR_SUCCESS;
	EnterCriticalSection(&cond->waitersLock);
	BOOL signaled = waiter.signaled;
	mWindowsConditionWaiter** current = &cond->waiters;
	while (*current && *current != &waiter) {
		current = &(*current)->next;
	}
	if (*current) {
		*current = waiter.next;
	} else if (!error) {
		error = ERROR_INVALID_DATA;
	}
	LeaveCriticalSection(&cond->waitersLock);

	EnterCriticalSection(mutex);
	CloseHandle(waiter.event);
	if (signaled) {
		return 0;
	}
	if (result == WAIT_TIMEOUT) {
		return ERROR_TIMEOUT;
	}
	return error ? (int) error : ERROR_INVALID_DATA;
}

static inline int ConditionWait(Condition* cond, Mutex* mutex) {
	return _ConditionWait(cond, mutex, INFINITE);
}

static inline int ConditionWaitTimed(Condition* cond, Mutex* mutex, int32_t timeoutMs) {
	return _ConditionWait(cond, mutex, timeoutMs < 0 ? INFINITE : (DWORD) timeoutMs);
}

static inline int ConditionWake(Condition* cond) {
	int result = 0;
	EnterCriticalSection(&cond->waitersLock);
	mWindowsConditionWaiter* waiter;
	for (waiter = cond->waiters; waiter; waiter = waiter->next) {
		if (!waiter->signaled) {
			if (SetEvent(waiter->event)) {
				waiter->signaled = TRUE;
			} else if (!result) {
				result = (int) GetLastError();
			}
		}
	}
	LeaveCriticalSection(&cond->waitersLock);
	return result;
}
#endif

static inline int ThreadCreate(Thread* thread, ThreadEntry entry, void* context) {
	*thread = CreateThread(NULL, 0, entry, context, 0, 0);
	if (!*thread) {
		return (int) GetLastError();
	}
	return 0;
}

static inline int ThreadJoin(Thread* thread) {
	DWORD error = WaitForSingleObject(*thread, INFINITE);
	if (error == WAIT_FAILED) {
		return GetLastError();
	}
	return 0;
}

static inline int ThreadSetName(const char* name) {
	UNUSED(name);
	return -1;
}

#if (__STDC_VERSION__ < 201112L) || (__STDC_NO_THREADS__ == 1)
typedef DWORD ThreadLocal;

static inline void ThreadLocalInitKey(ThreadLocal* key) {
	*key = TlsAlloc();
}

static inline void ThreadLocalSetKey(ThreadLocal key, void* value) {
	TlsSetValue(key, value);
}

static inline void* ThreadLocalGetValue(ThreadLocal key) {
	return TlsGetValue(key);
}
#endif

#endif
