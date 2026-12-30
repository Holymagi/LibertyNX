#include "nx_gpu_buffers.h"

#include <stddef.h>
#include <stdio.h>
#include <nouveau.h>

#include "nx_platform.h"

// libdrm_nouveau's own struct starts with the public one, and the reference count comes right after it
typedef struct {
	struct nouveau_bo base;
	int refCount;
} CountedBuffer;

_Static_assert(offsetof(CountedBuffer, refCount) == 0x50, "nouveau_bo_ref of this libdrm_nouveau counts at 0x50");

// what nvc0_miptree_transfer_map asks for: memory that the GPU can reach and the CPU can write to
#define UPLOAD_FLAGS (NOUVEAU_BO_GART | NOUVEAU_BO_MAP)
#define TRANSFER_READ 1	// PIPE_TRANSFER_READ

// The pool has buffers of 4 KB, 8 KB and so on up to 1 MB. Larger uploads are rare
#define MIN_SIZE_SHIFT 12
#define NUM_SIZES 9
#define MAX_BUFFERS 128
#define MAX_SIZE_BYTES (4 * 1024 * 1024)	// for all the buffers of one size

// The graphics service of the system keeps its records of the buffers in memory that libnx lends it, and turns
// new buffers down when that is full. With the 8 MB of libnx, a Switch V2 seems to get there at about 5000 of them.
// Textures stay empty then, and Mesa goes on with a vertex buffer that it doesn't have and writes all over the heap
uint32_t __nx_nv_transfermem_size = 16 * 1024 * 1024;

typedef struct {
	struct nouveau_bo *buffers[MAX_BUFFERS];
	int numBuffers;
	int next;	// where to look first, the buffers after the last one that was handed out
} BufferSize;

static NxBufferStats stats;
static BufferSize pool[NUM_SIZES];
static size_t poolSize;
static bool usePool = true;
static bool isUploading;

int __real_nouveau_bo_new(struct nouveau_device *device, uint32_t flags, uint32_t align, uint64_t size,
	union nouveau_bo_config *config, struct nouveau_bo **buffer);
void __real_nouveau_bo_ref(struct nouveau_bo *buffer, struct nouveau_bo **reference);

static int
GetRefCount(struct nouveau_bo *buffer)
{
	return __atomic_load_n(&((CountedBuffer*)buffer)->refCount, __ATOMIC_ACQUIRE);
}

static int
CreateBuffer(struct nouveau_device *device, uint32_t flags, uint32_t align, uint64_t size,
	union nouveau_bo_config *config, struct nouveau_bo **buffer)
{
	double start = NxPlatform_GetTime();
	int result = __real_nouveau_bo_new(device, flags, align, size, config, buffer);
	if (result != 0 && poolSize != 0) {
		// the buffers that wait in the pool count too
		NxGpuBuffers_EmptyPool();
		result = __real_nouveau_bo_new(device, flags, align, size, config, buffer);
	}
	stats.createMs += NxPlatform_GetTime() - start;
	if (result == 0)
		stats.created++;
	else if (stats.failed++ == 0)
		printf("No new GPU buffer of %llu KB beside %u others (0x%x)\n", (unsigned long long)(size >> 10),
			stats.created - stats.freed, (unsigned)-result);
	return result;
}

// The pool holds one reference to each of its buffers, and the driver drops its own when the GPU
// has passed the fence of the upload. So a buffer with one reference left is free.
static bool
TakeFromPool(struct nouveau_device *device, uint32_t align, uint64_t size, struct nouveau_bo **buffer)
{
	int i = 0;
	while (i < NUM_SIZES && size > (uint64_t)1 << (MIN_SIZE_SHIFT + i))
		i++;
	if (i == NUM_SIZES)
		return false;

	BufferSize *bufferSize = &pool[i];
	size_t bytes = (size_t)1 << (MIN_SIZE_SHIFT + i);
	struct nouveau_bo *found = NULL;
	for (int j = 0; j < bufferSize->numBuffers; j++) {
		int slot = (bufferSize->next + j) % bufferSize->numBuffers;
		if (GetRefCount(bufferSize->buffers[slot]) == 1) {
			found = bufferSize->buffers[slot];
			bufferSize->next = slot + 1;
			stats.reused++;
			break;
		}
	}

	if (found == NULL) {
		if (bufferSize->numBuffers == MAX_BUFFERS || (bufferSize->numBuffers + 1) * bytes > MAX_SIZE_BYTES)
			return false;
		if (CreateBuffer(device, UPLOAD_FLAGS, align, bytes, NULL, &found) != 0)
			return false;
		bufferSize->buffers[bufferSize->numBuffers++] = found;
		poolSize += bytes;
	}

	// the driver maps a buffer that has no address, and waits there if the GPU still uses it
	found->map = NULL;
	*buffer = NULL;
	__real_nouveau_bo_ref(found, buffer);
	return true;
}

int
__wrap_nouveau_bo_new(struct nouveau_device *device, uint32_t flags, uint32_t align, uint64_t size,
	union nouveau_bo_config *config, struct nouveau_bo **buffer)
{
	if (isUploading && flags == UPLOAD_FLAGS && align == 0 && config == NULL && TakeFromPool(device, align, size, buffer))
		return 0;
	return CreateBuffer(device, flags, align, size, config, buffer);
}

// The arguments are those of the Gallium driver, a pointer stands in for its structs
void *__real_nvc0_miptree_transfer_map(void *context, void *resource, unsigned level, unsigned usage,
	const void *box, void **transfer);

void *
__wrap_nvc0_miptree_transfer_map(void *context, void *resource, unsigned level, unsigned usage,
	const void *box, void **transfer)
{
	isUploading = usePool && !(usage & TRANSFER_READ);
	void *result = __real_nvc0_miptree_transfer_map(context, resource, level, usage, box, transfer);
	isUploading = false;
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

void
NxGpuBuffers_UsePool(bool use)
{
	usePool = use;
	if (!use)
		NxGpuBuffers_EmptyPool();
}

void
NxGpuBuffers_EmptyPool(void)
{
	for (int i = 0; i < NUM_SIZES; i++) {
		for (int j = 0; j < pool[i].numBuffers; j++)
			__wrap_nouveau_bo_ref(NULL, &pool[i].buffers[j]);
		pool[i].numBuffers = 0;
		pool[i].next = 0;
	}
	poolSize = 0;
}

size_t
NxGpuBuffers_GetPoolSize(void)
{
	return poolSize;
}
