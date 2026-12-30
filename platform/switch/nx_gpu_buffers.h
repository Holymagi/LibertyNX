#ifndef NX_GPU_BUFFERS_H
#define NX_GPU_BUFFERS_H

// Watches the buffer objects that the graphics driver makes and frees. Each one costs several calls
// into the system, and the driver takes a new one for every texture and for every texture upload.
// The linker sends the driver's calls here, see src/CMakeLists.txt. Everything runs on the GL thread.

#ifdef __cplusplus
extern "C" {
#endif

// Counted since the game started
typedef struct {
	unsigned int created;
	unsigned int freed;
	double createMs;
	double freeMs;
} NxBufferStats;

const NxBufferStats *NxGpuBuffers_GetStats(void);

#ifdef __cplusplus
}
#endif

#endif
