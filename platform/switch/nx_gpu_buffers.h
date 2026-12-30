#ifndef NX_GPU_BUFFERS_H
#define NX_GPU_BUFFERS_H

// Watches the buffer objects that the graphics driver makes and frees. Each one costs several calls
// into the system, and the driver takes a new one for every texture and for every texture upload.
// The linker sends the driver's calls here, see src/CMakeLists.txt. Everything runs on the GL thread.
//
// The pool keeps the buffers that texture uploads go through, for the next uploads to use again.

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Counted since the game started
typedef struct {
	unsigned int created;
	unsigned int freed;
	unsigned int failed;	// the system had no room for another buffer
	unsigned int reused;	// uploads that the pool had a buffer for
	double createMs;
	double freeMs;
} NxBufferStats;

const NxBufferStats *NxGpuBuffers_GetStats(void);

void NxGpuBuffers_UsePool(bool use);
// Gives the buffers of the pool back, which has to happen before the GL context closes. The pool fills up again
void NxGpuBuffers_EmptyPool(void);
size_t NxGpuBuffers_GetPoolSize(void);	// in bytes

#ifdef __cplusplus
}
#endif

#endif
