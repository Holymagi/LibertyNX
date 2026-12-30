#include "common.h"

#ifdef FRAME_STATS

#include "nx_platform.h"

#include "FrameStats.h"
#include "DevDraw.h"
#include "Font.h"

#define MARGIN 8.0f
#define PADDING 6.0f
#define LINE_HEIGHT 18.0f
#define TEXT_HEIGHT 16.0f
#define STATUS_INTERVAL_MS 1000.0
#define MAX_LINES 8
#define MAX_LINE_LENGTH 128

static const CRGBA BACKGROUND(8, 20, 26, 170);
static const CRGBA TEXT_NORMAL(225, 235, 235, 255);
static const CRGBA TEXT_GOOD(120, 230, 150, 255);
static const CRGBA TEXT_SLOW(250, 200, 80, 255);
static const CRGBA TEXT_BAD(250, 100, 90, 255);

static const CRGBA &
FpsColour(double fps)
{
	return fps >= 55.0 ? TEXT_GOOD : fps >= 28.0 ? TEXT_SLOW : TEXT_BAD;
}

static const char *
OrDashes(int value, const char *unit)
{
	static char texts[4][16];
	static int next;
	char *text = texts[next++ % ARRAY_SIZE(texts)];
	if (value == NX_STATUS_UNKNOWN)
		return "--";
	snprintf(text, sizeof(texts[0]), "%d%s", value, unit);
	return text;
}

void
CFrameStats::DrawOverlay(void)
{
	if (ms_overlay == FRAMEOVERLAY_OFF)
		return;

	char lines[MAX_LINES][MAX_LINE_LENGTH];
	int32 numLines = 0;
	snprintf(lines[numLines++], MAX_LINE_LENGTH, "FPS %.0f  %.1f MS  1%% LOW %.0f", GetFps(), GetFrameMs(), GetLowFps());

	if (ms_overlay == FRAMEOVERLAY_DETAILS) {
		static NxStatus status;
		static double lastTime;
		double now = NxPlatform_GetTime();
		if (lastTime == 0.0 || now - lastTime > STATUS_INTERVAL_MS) {
			NxPlatform_GetStatus(&status);
			lastTime = now;
		}
		snprintf(lines[numLines++], MAX_LINE_LENGTH, "GAME %.1f  STREAM %.1f  CARD %.1f  AUDIO %.1f", GetPartMs(FRAMEPART_GAME),
			GetPartMs(FRAMEPART_STREAMING), GetPartMs(FRAMEPART_CARD), GetPartMs(FRAMEPART_AUDIO));
		snprintf(lines[numLines++], MAX_LINE_LENGTH, "RENDER %.1f  SWAP %.1f  WAIT %.1f  HITCHES %u", GetPartMs(FRAMEPART_RENDER),
			GetPartMs(FRAMEPART_SWAP), GetPartMs(FRAMEPART_WAIT), GetHitches());
		snprintf(lines[numLines++], MAX_LINE_LENGTH, "CPU %s  GPU %s  TEMP %s  RAM %d MB", OrDashes(status.cpuMHz, ""),
			OrDashes(status.gpuMHz, ""), OrDashes(status.temperature, " C"), (int)(status.usedMemory >> 20));
	}
	if (ms_bLoadProfiler)
		for (int32 i = 0; i < NUM_SLOW_LOADS_KEPT && numLines < MAX_LINES; i++) {
			const char *load = GetSlowLoad(i);
			if (load == nil)
				break;
			snprintf(lines[numLines++], MAX_LINE_LENGTH, "%s", load);
		}

	float width = 0.0f;
	for (int32 i = 0; i < numLines; i++)
		width = Max(width, DevDraw::TextWidth(TEXT_HEIGHT, FONT_BANK, lines[i]));

	DevDraw::Rect(MARGIN, MARGIN, width + 2 * PADDING, numLines * LINE_HEIGHT + PADDING, BACKGROUND);
	for (int32 i = 0; i < numLines; i++)
		DevDraw::Text(MARGIN + PADDING, MARGIN + PADDING / 2 + i * LINE_HEIGHT, TEXT_HEIGHT, FONT_BANK,
			i == 0 ? FpsColour(GetFps()) : TEXT_NORMAL, lines[i]);
	DevDraw::Flush();
}

#endif
