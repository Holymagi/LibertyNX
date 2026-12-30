#pragma once

// Where the time of each frame goes, for the overlay and libertynx.log.
// Everything here runs on the main thread, which is also the GL thread.

#ifdef FRAME_STATS

enum eFramePart
{
	FRAMEPART_WAIT,	// frame limiter, events and anything that no other part claims
	FRAMEPART_GAME,
	FRAMEPART_STREAMING,
	FRAMEPART_CARD,	// waiting for the SD card
	FRAMEPART_AUDIO,
	FRAMEPART_RENDER,
	FRAMEPART_SWAP,
	NUM_FRAMEPARTS
};

enum eFrameOverlay
{
	FRAMEOVERLAY_OFF,
	FRAMEOVERLAY_FPS,
	FRAMEOVERLAY_DETAILS,
	NUM_FRAMEOVERLAYS
};

#define HITCH_MS 50.0
#define NUM_SLOW_LOADS_KEPT 4

// What loading cost. The counts only go up, two of them are subtracted to look at a stretch of time
struct CLoadCosts
{
	uint32 txds;
	uint32 models;
	double txdMs;
	double modelMs;
	uint32 textures;
	uint32 textureBytes;
	double textureCreateMs;	// glTexImage2D without pixels
	double textureUploadMs;	// glTexImage2D with pixels
	double mipmapMs;
	double meshMs;	// glBufferData
	uint32 buffersCreated;	// buffer objects of the driver, part of the times above
	uint32 buffersFreed;
	uint32 buffersReused;	// uploads that needed no new one, thanks to the pool
	double bufferCreateMs;
	double bufferFreeMs;

	CLoadCosts Since(const CLoadCosts &start) const;
	double GetGLMs(void) const { return textureCreateMs + textureUploadMs + mipmapMs + meshMs; }
};

class CFrameStats
{
	static eFramePart ms_part;

public:
	static int8 ms_overlay;	// eFrameOverlay
	static bool ms_bLoadProfiler;	// logs each TXD and shows the slow ones, not just the ones over 5 ms in the log

	// librw loads its GL functions each time the renderer starts, so this has to follow it
	static void TimeGLCalls(void);

	// makes part the one that time goes to and returns the one before
	static eFramePart SwitchPart(eFramePart part);
	static void FrameShown(void);
	static void EndFrame(void);
	// leaves the frame that is running out of the numbers, for loads that the player asked for
	static void SkipFrame(void);

	static void StartLoad(void);
	static void EndLoad(const char *type, const char *name, bool isTxd);

	static void Restart(void);
	static void LogSession(void);

	// The pool of upload buffers, see nx_gpu_buffers.h. The numbers start again when it changes, to compare the two
	static bool IsBufferPoolOn(void);
	static void SetBufferPool(bool isOn);

	static double GetFps(void);
	static double GetFrameMs(void);
	static double GetLowFps(void);	// of the slowest 1% of the last frames
	static double GetPartMs(eFramePart part);
	static uint32 GetHitches(void);
	static const char *GetPartName(eFramePart part);
	static const char *GetSlowLoad(int32 i);	// 0 is the latest, nil when there is none

	static void DrawOverlay(void);
};

class CFramePartTimer
{
	eFramePart m_previous;

public:
	CFramePartTimer(eFramePart part) : m_previous(CFrameStats::SwitchPart(part)) {}
	~CFramePartTimer(void) { CFrameStats::SwitchPart(m_previous); }
};

// the time until the end of the scope goes to part, except for what scopes inside it claim
#define FRAME_PART_JOIN(name, line) name##line
#define FRAME_PART_NAME(name, line) FRAME_PART_JOIN(name, line)
#define FRAME_PART(part) CFramePartTimer FRAME_PART_NAME(framePartTimer, __LINE__)(part)

#else

#define FRAME_PART(part)

#endif
