#include "nx_gpu_buffers.h"

#include <stddef.h>
#include <nouveau.h>

#include "nx_platform.h"

// libdrm_nouveau's own struct starts with the public one, and the reference count comes right after it
typedef struct {
	struct nouveau_bo base;
	int refCount;
} CountedBuffer;

_Static_assert(offsetof(CountedBuffer, refCount) == 0x50, "nouveau_bo_ref of this libdrm_nouveau counts at 0x50");

static NxBufferStats stats;

int __real_nouveau_bo_new(struct nouveau_device *device, uint32_t flags, uint32_t align, uint64_t size,
	union nouveau_bo_config *config, struct nouveau_bo **buffer);
void __real_nouveau_bo_ref(struct nouveau_bo *buffer, struct nouveau_bo **reference);

static int
GetRefCount(struct nouveau_bo *buffer)
{
	return __atomic_load_n(&((CountedBuffer*)buffer)->refCount, __ATOMIC_ACQUIRE);
}

int
__wrap_nouveau_bo_new(struct nouveau_device *device, uint32_t flags, uint32_t align, uint64_t size,
	union nouveau_bo_config *config, struct nouveau_bo **buffer)
{
	double start = NxPlatform_GetTime();
	int result = __real_nouveau_bo_new(device, flags, align, size, config, buffer);
	stats.createMs += NxPlatform_GetTime() - start;
	stats.created++;
	return result;
}

// Points reference at buffer. The buffer that it pointed at before is freed if that was its last reference
void
__wrap_nouveau_bo_ref(struct nouveau_bo *buffer, struct nouveau_bo **reference)
{
	struct nouveau_bo *old = *reference;
	if (old == NULL || old == buffer || GetRefCount(old) != 1) {
		__real_nouveau_bo_ref(buffer, reference);
		return;
	}

	double start = NxPlatform_GetTime();
	__real_nouveau_bo_ref(buffer, reference);
	stats.freeMs += NxPlatform_GetTime() - start;
	stats.freed++;
}

const NxBufferStats *
NxGpuBuffers_GetStats(void)
{
	return &stats;
}
