#include "common.h"

#ifdef FRAME_STATS

#include <algorithm>

#include "rwcore.h"
#include "crossplatform.h"
#include "nx_gpu_buffers.h"
#include "nx_platform.h"

#include "FrameStats.h"
#include "Camera.h"
#include "Clock.h"
#include "Frontend.h"
#include "Streaming.h"
#include "Timer.h"
#include "World.h"

#define SUMMARY_SECONDS 60.0
#define SLOW_LOAD_MS 5.0
#define MAX_LOGGED_HITCHES 40	// in one summary, so that a slow stretch doesn't flood the log
#define LOW_PERCENT 1

#define BUCKETS_PER_MS 10
#define NUM_BUCKETS (200 * BUCKETS_PER_MS)

#define NUM_RECENT_FRAMES 1000
#define READOUT_MS 500.0
#define SLOW_LOAD_LENGTH 96

struct CFrameTotals
{
	uint32 frames;
	double ms;
	double worstMs;
	uint32 hitches;
	double partMs[NUM_FRAMEPARTS];
	CLoadCosts loadsAtStart;
	CLoadCosts loads;
	uint32 buckets[NUM_BUCKETS];
	uint32 longFrames;	// too long for the buckets
	double longFramesMs;

	void Restart(void);
	void AddFrame(double ms, const double *partMs);
	double GetLowFps(void) const;
	void Log(const char *name) const;
};

eFramePart CFrameStats::ms_part = FRAMEPART_WAIT;
int8 CFrameStats::ms_overlay = FRAMEOVERLAY_OFF;
bool CFrameStats::ms_bLoadProfiler = false;

static double partStart;
static double partMs[NUM_FRAMEPARTS];
static double frameStart;
static int32 swapsInFrame;
static bool isFrameSkipped;
static bool wasPlaying;
static bool isBufferPoolOn = true;	// as nx_gpu_buffers.c starts
static CLoadCosts costsAtFrameStart;

static CLoadCosts costs;
static double loadStart;
static CLoadCosts costsAtLoadStart;
static char slowLoads[NUM_SLOW_LOADS_KEPT][SLOW_LOAD_LENGTH];
static uint32 numSlowLoads;
static char worstLoadName[MAX_PATH];
static double worstLoadMs;

static CFrameTotals minute;
static CFrameTotals session;

static double recentFrames[NUM_RECENT_FRAMES];
static uint32 numRecentFrames;
static uint32 readoutFrames;
static double readoutMs;
static double readoutPartMs[NUM_FRAMEPARTS];
static double shownFrameMs;
static double shownLowFps;
static double shownPartMs[NUM_FRAMEPARTS];

static const char *partNames[NUM_FRAMEPARTS] = { "wait", "game", "streaming", "card", "audio", "render", "swap" };

CLoadCosts
CLoadCosts::Since(const CLoadCosts &start) const
{
	CLoadCosts difference;
	difference.txds = txds - start.txds;
	difference.models = models - start.models;
	difference.txdMs = txdMs - start.txdMs;
	difference.modelMs = modelMs - start.modelMs;
	difference.textures = textures - start.textures;
	difference.textureBytes = textureBytes - start.textureBytes;
	difference.textureCreateMs = textureCreateMs - start.textureCreateMs;
	difference.textureUploadMs = textureUploadMs - start.textureUploadMs;
	difference.mipmapMs = mipmapMs - start.mipmapMs;
	difference.meshMs = meshMs - start.meshMs;
	difference.buffersCreated = buffersCreated - start.buffersCreated;
	difference.buffersFreed = buffersFreed - start.buffersFreed;
	difference.buffersReused = buffersReused - start.buffersReused;
	difference.bufferCreateMs = bufferCreateMs - start.bufferCreateMs;
	difference.bufferFreeMs = bufferFreeMs - start.bufferFreeMs;
	return difference;
}

static const CLoadCosts &
GetCosts(void)
{
	const NxBufferStats *buffers = NxGpuBuffers_GetStats();
	costs.buffersCreated = buffers->created;
	costs.buffersFreed = buffers->freed;
	costs.buffersReused = buffers->reused;
	costs.bufferCreateMs = buffers->createMs;
	costs.bufferFreeMs = buffers->freeMs;
	return costs;
}

/*
 * GL calls. This is the time that the driver holds the CPU, what the GPU does later isn't in it.
 */
static PFNGLTEXIMAGE2DPROC realTexImage2D;
static PFNGLCOMPRESSEDTEXIMAGE2DPROC realCompressedTexImage2D;
static PFNGLGENERATEMIPMAPPROC realGenerateMipmap;
static PFNGLBUFFERDATAPROC realBufferData;

static int32
GetPixelSize(GLenum format, GLenum type)
{
	if (type != GL_UNSIGNED_BYTE)
		return 2; // the packed 16 bit types are all that is left of what librw uses
	switch (format) {
		case GL_RGBA:
		case GL_BGRA: return 4;
		case GL_RGB:
		case GL_BGR: return 3;
		default: return 1;
	}
}

static void APIENTRY
TimedTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border,
	GLenum format, GLenum type, const void *pixels)
{
	double start = NxPlatform_GetTime();
	realTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
	double ms = NxPlatform_GetTime() - start;
	if (pixels == nil) {
		costs.textures++;
		costs.textureCreateMs += ms;
	} else {
		costs.textureBytes += width * height * GetPixelSize(format, type);
		costs.textureUploadMs += ms;
	}
}

static void APIENTRY
TimedCompressedTexImage2D(GLenum target, GLint level, GLenum internalFormat, GLsizei width, GLsizei height, GLint border,
	GLsizei imageSize, const void *data)
{
	double start = NxPlatform_GetTime();
	realCompressedTexImage2D(target, level, internalFormat, width, height, border, imageSize, data);
	costs.textureUploadMs += NxPlatform_GetTime() - start;
	costs.textureBytes += imageSize;
	if (level == 0)
		costs.textures++;
}

static void APIENTRY
TimedGenerateMipmap(GLenum target)
{
	double start = NxPlatform_GetTime();
	realGenerateMipmap(target);
	costs.mipmapMs += NxPlatform_GetTime() - start;
}

static void APIENTRY
TimedBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
{
	double start = NxPlatform_GetTime();
	realBufferData(target, size, data, usage);
	costs.meshMs += NxPlatform_GetTime() - start;
}

void
CFrameStats::TimeGLCalls(void)
{
	if (glad_glTexImage2D == nil || glad_glTexImage2D == TimedTexImage2D)
		return;

	realTexImage2D = glad_glTexImage2D;
	realCompressedTexImage2D = glad_glCompressedTexImage2D;
	realGenerateMipmap = glad_glGenerateMipmap;
	realBufferData = glad_glBufferData;
	glad_glTexImage2D = TimedTexImage2D;
	glad_glCompressedTexImage2D = TimedCompressedTexImage2D;
	glad_glGenerateMipmap = TimedGenerateMipmap;
	glad_glBufferData = TimedBufferData;
}

/*
 * Loads
 */
void
CFrameStats::StartLoad(void)
{
	costsAtLoadStart = GetCosts();
	loadStart = NxPlatform_GetTime();
}

void
CFrameStats::EndLoad(const char *type, const char *name, bool isTxd)
{
	double ms = NxPlatform_GetTime() - loadStart;
	CLoadCosts load = GetCosts().Since(costsAtLoadStart);
	if (isTxd) {
		costs.txds++;
		costs.txdMs += ms;
	} else {
		costs.models++;
		costs.modelMs += ms;
	}
	if (ms > worstLoadMs) {
		worstLoadMs = ms;
		snprintf(worstLoadName, sizeof(worstLoadName), "%s %s", type, name);
	}

	if (ms < SLOW_LOAD_MS && !(ms_bLoadProfiler && isTxd))
		return;

	double cpuMs = ms - load.GetGLMs();
	if (isTxd)
		debug("%s %s took %.1f ms: cpu %.1f, create %.1f, upload %.1f, mipmap %.1f; %u textures, %u KB; "
			"buffers %u new %.1f ms, %u freed %.1f ms, %u reused\n", type, name, ms, cpuMs, load.textureCreateMs,
			load.textureUploadMs, load.mipmapMs, load.textures, load.textureBytes / 1024,
			load.buffersCreated, load.bufferCreateMs, load.buffersFreed, load.bufferFreeMs, load.buffersReused);
	else
		debug("%s %s took %.1f ms: cpu %.1f, gl %.1f; buffers %u new %.1f ms, %u freed %.1f ms\n", type, name, ms, cpuMs,
			load.GetGLMs(), load.buffersCreated, load.bufferCreateMs, load.buffersFreed, load.bufferFreeMs);

	if (ms >= SLOW_LOAD_MS) {
		snprintf(slowLoads[numSlowLoads % NUM_SLOW_LOADS_KEPT], SLOW_LOAD_LENGTH, "%s %.1f MS  CPU %.1f  GL %.1f  TEX %u",
			name, ms, cpuMs, load.GetGLMs(), load.textures);
		numSlowLoads++;
	}
}

const char *
CFrameStats::GetSlowLoad(int32 i)
{
	if (i >= NUM_SLOW_LOADS_KEPT || (uint32)i >= numSlowLoads)
		return nil;
	return slowLoads[(numSlowLoads - 1 - i) % NUM_SLOW_LOADS_KEPT];
}

/*
 * Totals over many frames
 */
void
CFrameTotals::Restart(void)
{
	memset(this, 0, sizeof(*this));
	loadsAtStart = GetCosts();
}

void
CFrameTotals::AddFrame(double frameMs, const double *framePartMs)
{
	frames++;
	ms += frameMs;
	worstMs = Max(worstMs, frameMs);
	if (frameMs > HITCH_MS)
		hitches++;
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++)
		partMs[i] += framePartMs[i];

	uint32 bucket = (uint32)(frameMs * BUCKETS_PER_MS);
	if (bucket < NUM_BUCKETS)
		buckets[bucket]++;
	else {
		longFrames++;
		longFramesMs += frameMs;
	}
}

double
CFrameTotals::GetLowFps(void) const
{
	uint32 wanted = Max(frames * LOW_PERCENT / 100, 1u);
	uint32 taken = longFrames;
	double takenMs = longFramesMs;
	for (int32 i = NUM_BUCKETS - 1; i >= 0 && taken < wanted; i--) {
		uint32 number = Min(buckets[i], wanted - taken);
		taken += number;
		takenMs += number * (i + 0.5) / BUCKETS_PER_MS;
	}
	return takenMs > 0.0 ? taken * 1000.0 / takenMs : 0.0;
}

void
CFrameTotals::Log(const char *name) const
{
	if (frames == 0)
		return;

	char parts[256];
	int32 length = 0;
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++)
		length += snprintf(parts + length, sizeof(parts) - length, "%s%s %.2f", i ? ", " : "", partNames[i], partMs[i] / frames);

	NxStatus status;
	NxPlatform_GetStatus(&status);

	debug("[stats] %s, %.0f s played: AVG FPS %.1f, 1%% low %.1f, worst frame %.1f ms, %u hitches over %.0f ms\n", name,
		ms / 1000.0, frames * 1000.0 / ms, GetLowFps(), worstMs, hitches, HITCH_MS);
	debug("[stats]   ms per frame: %s\n", parts);
	debug("[stats]   loads: %u txd parts %.0f ms, %u models %.0f ms, %u textures %u KB; textures created %.0f ms, uploaded %.0f ms; "
		"buffers %u new %.0f ms, %u freed %.0f ms, %u reused\n", loads.txds, loads.txdMs, loads.models, loads.modelMs, loads.textures,
		loads.textureBytes / 1024, loads.textureCreateMs, loads.textureUploadMs, loads.buffersCreated, loads.bufferCreateMs,
		loads.buffersFreed, loads.bufferFreeMs, loads.buffersReused);
	const NxBufferStats *buffers = NxGpuBuffers_GetStats();
	debug("[stats]   buffer pool %s, %zu KB; %u gpu buffers in use, %u failed since the start; split txd loads %s\n",
		isBufferPoolOn ? "on" : "off", NxGpuBuffers_GetPoolSize() >> 10, buffers->created - buffers->freed, buffers->failed,
		CStreaming::ms_bSplitTxdLoads ? "on" : "off");
	debug("[stats]   %s, %dx%d, cpu %d MHz, gpu %d MHz, %d C, battery %d%%, memory %zu of %zu MB (-1 is unknown)\n",
		status.isDocked ? "docked" : "handheld", RsGlobal.width, RsGlobal.height, status.cpuMHz, status.gpuMHz,
		status.temperature, status.batteryPercent, status.usedMemory >> 20, status.totalMemory >> 20);
}

void
CFrameStats::Restart(void)
{
	minute.Restart();
	session.Restart();
}

void
CFrameStats::LogSession(void)
{
	session.Log("whole session");
}

bool
CFrameStats::IsBufferPoolOn(void)
{
	return isBufferPoolOn;
}

void
CFrameStats::SetBufferPool(bool isOn)
{
	if (isOn == isBufferPoolOn)
		return;
	session.Log(isBufferPoolOn ? "until the buffer pool was turned off" : "until the buffer pool was turned on");
	NxGpuBuffers_UsePool(isOn);
	isBufferPoolOn = isOn;
	Restart();
}

/*
 * Frames
 */
eFramePart
CFrameStats::SwitchPart(eFramePart part)
{
	double now = NxPlatform_GetTime();
	partMs[ms_part] += now - partStart;
	partStart = now;

	eFramePart previous = ms_part;
	ms_part = part;
	return previous;
}

void
CFrameStats::FrameShown(void)
{
	swapsInFrame++;
}

void
CFrameStats::SkipFrame(void)
{
	isFrameSkipped = true;
}

// Loading screens, menus and fades are not play, and neither is a pause
static bool
IsPlaying(void)
{
	return gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_bMenuActive && !CTimer::GetIsPaused() &&
		TheCamera.GetScreenFadeStatus() == FADE_0;
}

static void
UpdateReadout(double ms)
{
	recentFrames[numRecentFrames++ % NUM_RECENT_FRAMES] = ms;
	readoutFrames++;
	readoutMs += ms;
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++)
		readoutPartMs[i] += partMs[i];
	if (readoutMs < READOUT_MS)
		return;

	shownFrameMs = readoutMs / readoutFrames;
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++) {
		shownPartMs[i] = readoutPartMs[i] / readoutFrames;
		readoutPartMs[i] = 0.0;
	}
	readoutMs = 0.0;
	readoutFrames = 0;

	static double sorted[NUM_RECENT_FRAMES];
	int32 number = Min(numRecentFrames, (uint32)NUM_RECENT_FRAMES);
	int32 slowest = Max(number * LOW_PERCENT / 100, 1);
	std::copy(recentFrames, recentFrames + number, sorted);
	std::nth_element(sorted, sorted + number - slowest, sorted + number);
	double slowestMs = 0.0;
	for (int32 i = number - slowest; i < number; i++)
		slowestMs += sorted[i];
	shownLowFps = slowest * 1000.0 / slowestMs;
}

static void
LogHitch(double ms, const CLoadCosts &loads)
{
	char parts[256];
	int32 length = 0;
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++)
		length += snprintf(parts + length, sizeof(parts) - length, "%s%s %.1f", i ? ", " : "", partNames[i], partMs[i]);

	CVector position = FindPlayerCoors();
	debug("[hitch] %.1f ms: %s; at %d %d %d, %02d:%02d\n", ms, parts, (int)position.x, (int)position.y, (int)position.z,
		CClock::GetHours(), CClock::GetMinutes());
	if (loads.txds != 0 || loads.models != 0)
		debug("[hitch]   loads: %u txd parts %.1f ms, %u models %.1f ms, %u textures %u KB; textures created %.1f ms, "
			"uploaded %.1f ms; buffers %u new %.1f ms, %u freed %.1f ms, %u reused; longest %s %.1f ms\n", loads.txds, loads.txdMs,
			loads.models, loads.modelMs, loads.textures, loads.textureBytes / 1024, loads.textureCreateMs,
			loads.textureUploadMs, loads.buffersCreated, loads.bufferCreateMs, loads.buffersFreed, loads.bufferFreeMs,
			loads.buffersReused, worstLoadName, worstLoadMs);
}

void
CFrameStats::EndFrame(void)
{
	SwitchPart(ms_part);
	double now = partStart;
	double ms = now - frameStart;

	bool isPlaying = IsPlaying();
	// a second swap means that a loading screen was up
	bool isWhole = frameStart != 0.0 && swapsInFrame == 1 && !isFrameSkipped;
	CLoadCosts frameLoads = GetCosts().Since(costsAtFrameStart);

	if (isWhole)
		UpdateReadout(ms);
	if (isWhole && isPlaying && wasPlaying) {
		if (session.frames == 0)
			Restart();
		minute.AddFrame(ms, partMs);
		session.AddFrame(ms, partMs);
		if (ms > HITCH_MS && minute.hitches <= MAX_LOGGED_HITCHES)
			LogHitch(ms, frameLoads);
		if (minute.ms >= SUMMARY_SECONDS * 1000.0) {
			minute.loads = GetCosts().Since(minute.loadsAtStart);
			minute.Log("last minute");
			minute.Restart();
		}
	}
	session.loads = GetCosts().Since(session.loadsAtStart);

	// what the log cost doesn't count towards the next frame
	frameStart = partStart = NxPlatform_GetTime();
	for (int32 i = 0; i < NUM_FRAMEPARTS; i++)
		partMs[i] = 0.0;
	swapsInFrame = 0;
	isFrameSkipped = false;
	wasPlaying = isPlaying;
	worstLoadMs = 0.0;
	worstLoadName[0] = '\0';
	costsAtFrameStart = costs;
}

double CFrameStats::GetFps(void) { return shownFrameMs > 0.0 ? 1000.0 / shownFrameMs : 0.0; }
double CFrameStats::GetFrameMs(void) { return shownFrameMs; }
double CFrameStats::GetLowFps(void) { return shownLowFps; }
double CFrameStats::GetPartMs(eFramePart part) { return shownPartMs[part]; }
uint32 CFrameStats::GetHitches(void) { return session.hitches; }
const char *CFrameStats::GetPartName(eFramePart part) { return partNames[part]; }

#endif
