/* Regression tests for the actual rewind, PatchFast and memory-VFS code.
 * Only save/load serialization is replaced with deterministic snapshots.
 * No ROM, SDL, Windows driver or emulated CPU is exercised here. */
#include <mgba/core/core.h>
#include <mgba/core/rewind.h>
#include <mgba/core/serialize.h>
#include <mgba-util/patch/fast.h>
#include <mgba-util/vfs.h>

static uint32_t snapshot[16];
static bool failLoad;
static bool variableSizes;

bool mCoreSaveStateNamed(struct mCore* core, struct VFile* vf, int flags) {
	UNUSED(core);
	UNUSED(flags);
	unsigned frame = snapshot[0] / 100;
	size_t tailSize = variableSizes ? frame % 17 : 0;
	uint8_t tail[16];
	for (size_t i = 0; i < tailSize; ++i) {
		tail[i] = frame + i;
	}
	vf->truncate(vf, sizeof(snapshot) + tailSize);
	vf->seek(vf, 0, SEEK_SET);
	return vf->write(vf, snapshot, sizeof(snapshot)) == sizeof(snapshot) &&
	       vf->write(vf, tail, tailSize) == (ssize_t) tailSize;
}

bool mCoreLoadStateNamed(struct mCore* core, struct VFile* vf, int flags) {
	UNUSED(core);
	UNUSED(flags);
	if (failLoad) {
		return false;
	}
	vf->seek(vf, 0, SEEK_SET);
	if (vf->read(vf, snapshot, sizeof(snapshot)) != sizeof(snapshot)) {
		return false;
	}
	unsigned frame = snapshot[0] / 100;
	size_t tailSize = variableSizes ? frame % 17 : 0;
	uint8_t tail[16];
	if (vf->read(vf, tail, tailSize) != (ssize_t) tailSize) {
		return false;
	}
	for (size_t i = 0; i < tailSize; ++i) {
		assert(tail[i] == (uint8_t) (frame + i));
	}
	return true;
}

static void setFrame(unsigned frame) {
	for (unsigned j = 0; j < 16; ++j) {
		snapshot[j] = frame * 100 + j;
	}
}

static void checkFrame(unsigned frame) {
	for (unsigned j = 0; j < 16; ++j) {
		if (snapshot[j] != frame * 100 + j) {
			fprintf(stderr, "Rewind corruption: expected frame %u word %u = %u, got %u\n",
			        frame, j, frame * 100 + j, snapshot[j]);
			abort();
		}
	}
}

/* Deterministically model the worker not being scheduled yet: use the real
 * mutex/condition and onThread path but do not launch a worker. ready work
 * must be finished by the next append/restore while holding the same mutex.
 * Separate tests below launch the real POSIX worker. */
static void deferWorker(struct mCoreRewindContext* context) {
	MutexInit(&context->mutex);
	ConditionInit(&context->cond);
	context->ready = false;
	context->onThread = true;
}

static void stopDeferredWorker(struct mCoreRewindContext* context) {
	context->onThread = false;
	ConditionDeinit(&context->cond);
	MutexDeinit(&context->mutex);
}

static void testHistory(unsigned frames, size_t capacity, int mode) {
	struct mCore core = {0};
	struct mCoreRewindContext context = {0};
	mCoreRewindContextInit(&context, capacity, mode == 2);
	if (mode == 1) {
		deferWorker(&context);
	}
	assert(!mCoreRewindRestore(&context, &core, 1));
	for (unsigned i = 0; i < frames; ++i) {
		setFrame(i);
		mCoreRewindAppend(&context, &core);
	}
	unsigned available = frames ? frames - 1 : 0;
	if (available > capacity) {
		available = capacity;
	}
	for (unsigned i = 0; i < available; ++i) {
		assert(mCoreRewindRestore(&context, &core, 1));
		checkFrame(frames - 2 - i);
	}
	for (unsigned i = 0; i < 20; ++i) {
		assert(!mCoreRewindRestore(&context, &core, 1));
		if (frames) {
			checkFrame(frames - 1 - available);
		}
	}
	// Releasing rewind and playing again must form a valid new branch.
	for (unsigned i = 0; i < 5; ++i) {
		setFrame(1000 + i);
		mCoreRewindAppend(&context, &core);
	}
	unsigned restores = capacity < 4 ? capacity : 4;
	for (unsigned i = 0; i < restores; ++i) {
		assert(mCoreRewindRestore(&context, &core, 1));
		checkFrame(1003 - i);
	}
	if (mode == 1) {
		stopDeferredWorker(&context);
	}
	mCoreRewindContextDeinit(&context);
}

static void testPendingRestore(void) {
	struct mCore core = {0};
	struct mCoreRewindContext context = {0};
	mCoreRewindContextInit(&context, 600, false);
	for (unsigned i = 0; i < 4; ++i) {
		setFrame(i);
		mCoreRewindAppend(&context, &core);
	}
	deferWorker(&context);
	setFrame(4);
	mCoreRewindAppend(&context, &core);
	for (unsigned i = 0; i < 4; ++i) {
		assert(mCoreRewindRestore(&context, &core, 1));
		checkFrame(3 - i);
	}
	assert(!mCoreRewindRestore(&context, &core, 1));
	checkFrame(0);
	stopDeferredWorker(&context);
	mCoreRewindContextDeinit(&context);
}

static void testPartialAndBatch(void) {
	struct mCore core = {0};
	struct mCoreRewindContext context = {0};
	mCoreRewindContextInit(&context, 8, true);
	for (unsigned i = 0; i < 8; ++i) {
		setFrame(i);
		mCoreRewindAppend(&context, &core);
	}
	assert(mCoreRewindRestore(&context, &core, 3));
	checkFrame(4);
	for (unsigned i = 100; i < 104; ++i) {
		setFrame(i);
		mCoreRewindAppend(&context, &core);
	}
	assert(mCoreRewindRestore(&context, &core, 3));
	checkFrame(100);
	assert(mCoreRewindRestore(&context, &core, 1));
	checkFrame(4);
	assert(mCoreRewindRestore(&context, &core, 100));
	checkFrame(0);
	assert(!mCoreRewindRestore(&context, &core, 1));
	mCoreRewindContextDeinit(&context);
}

static void testLoadFailure(void) {
	struct mCore core = {0};
	struct mCoreRewindContext context = {0};
	mCoreRewindContextInit(&context, 4, false);
	for (unsigned i = 0; i < 2; ++i) {
		setFrame(i);
		mCoreRewindAppend(&context, &core);
	}
	failLoad = true;
	assert(!mCoreRewindRestore(&context, &core, 1));
	failLoad = false;
	mCoreRewindContextDeinit(&context);
}

static void testPatchBytes(void) {
	// Exact allocations let ASan catch word reads/writes in byte tails.
	for (size_t size = 0; size <= 1055; ++size) {
		uint8_t* before = malloc(size ? size : 1);
		uint8_t* after = malloc(size ? size : 1);
		uint8_t* result = malloc(size ? size : 1);
		struct PatchFast patch;
		initPatchFast(&patch);
		for (unsigned pattern = 0; pattern < 4; ++pattern) {
			for (size_t j = 0; j < size; ++j) {
				before[j] = j * 37;
				after[j] = before[j];
				if (pattern == 1 || (pattern == 2 && (j & 1)) ||
				    (pattern == 3 && (j % 7) < 3)) {
					after[j] ^= 0x5a;
				}
			}
			assert(diffPatchFast(&patch, before, after, size));
			assert(patch.d.applyPatch(&patch.d, before, size, result, size));
			assert(!memcmp(result, after, size));
			assert(patch.d.applyPatch(&patch.d, after, size, result, size));
			assert(!memcmp(result, before, size));
		}
		deinitPatchFast(&patch);
		free(before);
		free(after);
		free(result);
	}
}

int main(int argc, char** argv) {
	if (argc > 1 && !strcmp(argv[1], "patch")) {
		testPatchBytes();
		puts("PatchFast byte tails PASS (0..1055 bytes, 4 patterns, forward/reverse)");
		return 0;
	}
	testPendingRestore();
	for (int mode = 0; mode < 3; ++mode) {
		testHistory(0, 600, mode);
		testHistory(1, 600, mode);
		testHistory(2, 600, mode);
		testHistory(60, 600, mode);
		testHistory(620, 600, mode);
		testHistory(30, 1, mode);
		for (unsigned i = 0; i < 30; ++i) {
			testHistory(100, 8, mode);
		}
	}
	variableSizes = true;
	for (int mode = 0; mode < 3; ++mode) {
		testHistory(60, 600, mode);
		testHistory(620, 600, mode);
		testHistory(100, 8, mode);
	}
	testPartialAndBatch();
	testLoadFailure();
	puts("Rewind PASS (empty/short/full/wrapped, pending worker, real worker, resume, variable sizes, batch, load failure)");
	return 0;
}
