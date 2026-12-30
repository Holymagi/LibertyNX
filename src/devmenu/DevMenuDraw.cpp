#include "common.h"

#ifdef DEV_MENU

#include "nx_platform.h"

#include "DevMenu.h"
#include "DevDraw.h"
#include "FrameStats.h"
#include "FreeCam.h"
#include "Camera.h"
#include "Clock.h"
#include "Font.h"
#include "GitSHA1.h"
#include "Frontend.h"
#include "World.h"

// The panel, in the 1280 by 720 of DevDraw
#define PANEL_X 16.0f
#define PANEL_Y 14.0f
#define PANEL_WIDTH 888.0f
#define PANEL_HEIGHT 692.0f
#define PADDING 12.0f
#define TOP_LINE 3.0f
#define THIN_LINE 1.0f

#define HEADER_Y (PANEL_Y + 11.0f)
#define TITLE_HEIGHT 24.0f
#define TAG_HEIGHT 16.0f
#define TELEMETRY_Y (PANEL_Y + 43.0f)
#define TELEMETRY_PITCH 18.0f
#define SMALL_HEIGHT 15.0f

#define PANES_Y (PANEL_Y + 86.0f)
#define PANES_BOTTOM (PANEL_Y + PANEL_HEIGHT - 38.0f)
#define LEFT_X (PANEL_X + PADDING)
#define LEFT_WIDTH 214.0f
#define RIGHT_X (LEFT_X + LEFT_WIDTH + 8.0f)
#define RIGHT_WIDTH (PANEL_X + PANEL_WIDTH - PADDING - RIGHT_X)
#define ROW_PITCH 22.0f
#define ROW_HEIGHT 17.0f
#define ROW_TEXT_Y 2.0f
#define PANE_FOOT 28.0f	// room for the counter below the rows
#define VISIBLE_ROWS ((int32)((PANES_BOTTOM - PANES_Y - PANE_FOOT) / ROW_PITCH))

#define FOOTER_Y (PANES_BOTTOM + 11.0f)
#define KEY_HEIGHT 18.0f
#define KEY_PADDING 5.0f

#define STATUS_INTERVAL_MS 1000.0

static const CRGBA PANEL_COLOUR(8, 13, 22, 222);
static const CRGBA LEFT_COLOUR(14, 23, 34, 150);
static const CRGBA RIGHT_COLOUR(4, 8, 14, 150);
static const CRGBA ACCENT(38, 200, 186, 255);
static const CRGBA ACCENT_THIN(38, 200, 186, 110);
static const CRGBA SELECTED(26, 158, 148, 255);
static const CRGBA SELECTED_DIM(20, 84, 86, 255);
static const CRGBA KEY_COLOUR(52, 72, 86, 255);
static const CRGBA TEXT_WHITE(240, 246, 246, 255);
static const CRGBA TEXT_GREY(158, 172, 180, 255);
static const CRGBA TEXT_MINT(168, 232, 210, 255);
static const CRGBA TEXT_ACCENT(70, 224, 208, 255);
static const CRGBA TEXT_SECTION(246, 186, 62, 255);
static const CRGBA TEXT_WARNING(250, 126, 96, 255);

static float
Text(float x, float y, float height, const CRGBA &colour, const char *text, eDevAlign align = DEVALIGN_LEFT)
{
	return DevDraw::Text(x, y, height, FONT_BANK, colour, text, align);
}

// A key and what it does. The keys are drawn as boxes, for the fonts have no pad symbols
struct CKeyHint
{
	const char *key;
	const char *text;
};

static float
KeyHintWidth(const CKeyHint &hint)
{
	return DevDraw::TextWidth(SMALL_HEIGHT, FONT_BANK, hint.key) + 2.0f * KEY_PADDING + 6.0f +
		DevDraw::TextWidth(SMALL_HEIGHT, FONT_BANK, hint.text) + 16.0f;
}

static void
DrawKeyHints(float x, float y, const CKeyHint *hints, int32 numHints)
{
	for (int32 i = 0; i < numHints; i++) {
		float keyWidth = DevDraw::TextWidth(SMALL_HEIGHT, FONT_BANK, hints[i].key) + 2.0f * KEY_PADDING;
		DevDraw::Rect(x, y - 1.0f, keyWidth, KEY_HEIGHT, KEY_COLOUR);
		Text(x + KEY_PADDING, y, SMALL_HEIGHT, TEXT_WHITE, hints[i].key);
		Text(x + keyWidth + 6.0f, y, SMALL_HEIGHT, TEXT_GREY, hints[i].text);
		x += KeyHintWidth(hints[i]);
	}
}

static void
DrawHeader(void)
{
	float titleWidth = Text(LEFT_X, HEADER_Y, TITLE_HEIGHT, TEXT_WHITE, "DEBUG MENU");
	Text(LEFT_X + titleWidth + 14.0f, HEADER_Y + 6.0f, TAG_HEIGHT, TEXT_ACCENT, DevText("LIBERTYNX %.8s", g_GIT_SHA1));

	static const CKeyHint hints[] = { { "L3+R3", "/" }, { "B", "CLOSE" }, { "A", "SELECT" }, { "L/R", "PANE" } };
	float width = 0.0f;
	for (uint32 i = 0; i < ARRAY_SIZE(hints); i++)
		width += KeyHintWidth(hints[i]);
	DrawKeyHints(PANEL_X + PANEL_WIDTH - PADDING - width + 16.0f, HEADER_Y + 5.0f, hints, ARRAY_SIZE(hints));
}

static const char *
OrDashes(int value, const char *unit)
{
	return value == NX_STATUS_UNKNOWN ? "--" : DevText("%d%s", value, unit);
}

static void
DrawTelemetry(void)
{
	static NxStatus status;
	static double lastTime;
	double now = NxPlatform_GetTime();
	if (lastTime == 0.0 || now - lastTime > STATUS_INTERVAL_MS) {
		NxPlatform_GetStatus(&status);
		lastTime = now;
	}

	char line[160];
	snprintf(line, sizeof(line), "FPS %.0f (%.1f MS)   CPU %s   GPU %s   TEMP %s   BAT %s   %s", CFrameStats::GetFps(),
		CFrameStats::GetFrameMs(), OrDashes(status.cpuMHz, " MHZ"), OrDashes(status.gpuMHz, " MHZ"),
		OrDashes(status.temperature, "C"), OrDashes(status.batteryPercent, "%"), status.isDocked ? "DOCKED" : "HANDHELD");
	Text(LEFT_X, TELEMETRY_Y, SMALL_HEIGHT, TEXT_MINT, line);

	char place[80] = "POS --   TIME --";
	if (CDevMenu::IsInGame()) {
		CVector position = CFreeCam::IsOn() ? CFreeCam::GetPosition() : FindPlayerCoors();
		snprintf(place, sizeof(place), "%s %.1f %.1f %.1f   TIME %02d:%02d", CFreeCam::IsOn() ? "CAM" : "POS",
			(double)position.x, (double)position.y, (double)position.z, CClock::GetHours(), CClock::GetMinutes());
	}
	snprintf(line, sizeof(line), "%s   RAM %zu / %zu MB   FREE %zu MB", place, status.usedMemory >> 20,
		status.totalMemory >> 20, (status.totalMemory - status.usedMemory) >> 20);
	Text(LEFT_X, TELEMETRY_Y + TELEMETRY_PITCH, SMALL_HEIGHT, TEXT_MINT, line);
	if (CSaveGuard::IsLocked())
		Text(PANEL_X + PANEL_WIDTH - PADDING, TELEMETRY_Y + TELEMETRY_PITCH, SMALL_HEIGHT, TEXT_WARNING, "SAVING LOCKED",
			DEVALIGN_RIGHT);
}

// keeps the selected row in view with some rows around it
static int32
FirstVisibleRow(int32 selected, int32 numRows)
{
	return Clamp(selected - VISIBLE_ROWS / 2, 0, Max(numRows - VISIBLE_ROWS, 0));
}

static void
DrawCategories(void)
{
	int32 numCategories = CDevMenu::GetNumCategories();
	int32 selected = CDevMenu::GetSelectedCategory();
	for (int32 i = 0; i < numCategories; i++) {
		float y = PANES_Y + 6.0f + i * ROW_PITCH;
		bool isSelected = i == selected;
		if (isSelected)
			DevDraw::Rect(LEFT_X, y, LEFT_WIDTH, ROW_PITCH - 1.0f, CDevMenu::IsInItems() ? SELECTED_DIM : SELECTED);
		Text(LEFT_X + 10.0f, y + ROW_TEXT_Y, ROW_HEIGHT, isSelected ? TEXT_WHITE : TEXT_GREY, CDevMenu::GetCategory(i).name);
	}
	Text(LEFT_X + LEFT_WIDTH - 8.0f, PANES_BOTTOM - 22.0f, SMALL_HEIGHT, TEXT_GREY, DevText("%d/%d", selected + 1, numCategories),
		DEVALIGN_RIGHT);
}

static const char *
GetValueText(const CDevItem &item)
{
	if (item.type == DEVITEM_TOGGLE)
		return item.isOn() ? "ON" : "OFF";
	return item.getValue ? item.getValue() : nil;
}

static void
DrawItems(void)
{
	const CDevCategory &category = CDevMenu::GetCategory(CDevMenu::GetSelectedCategory());
	int32 numRows = CDevMenu::GetNumRows(category);
	int32 selected = CDevMenu::GetSelectedRow();
	int32 first = FirstVisibleRow(selected, numRows);

	// the counter counts what can be selected
	int32 numItems = 0;
	int32 selectedItem = 0;
	for (int32 i = 0; i < numRows; i++) {
		CDevRow row = CDevMenu::GetRow(category, i);
		const CDevItem &item = row.item;
		if (item.type != DEVITEM_SECTION) {
			numItems++;
			if (i == selected)
				selectedItem = numItems;
		}
		if (i < first || i >= first + VISIBLE_ROWS)
			continue;

		float y = PANES_Y + 6.0f + (i - first) * ROW_PITCH;
		if (item.type == DEVITEM_SECTION) {
			Text(RIGHT_X + 10.0f, y + ROW_TEXT_Y + 1.0f, ROW_HEIGHT - 1.0f, TEXT_SECTION, item.name);
			continue;
		}

		bool isSelected = i == selected && CDevMenu::IsInItems();
		if (isSelected)
			DevDraw::Rect(RIGHT_X, y, RIGHT_WIDTH, ROW_PITCH - 1.0f, SELECTED);
		Text(RIGHT_X + 24.0f, y + ROW_TEXT_Y, ROW_HEIGHT, item.type == DEVITEM_INFO && !isSelected ? TEXT_GREY : TEXT_WHITE, item.name);

		const char *value = GetValueText(item);
		if (value == nil)
			continue;
		bool isOn = item.type == DEVITEM_TOGGLE && item.isOn();
		const CRGBA &colour = isSelected ? TEXT_WHITE : isOn ? TEXT_ACCENT : item.type == DEVITEM_TOGGLE ? TEXT_GREY : TEXT_MINT;
		Text(RIGHT_X + RIGHT_WIDTH - 14.0f, y + ROW_TEXT_Y, ROW_HEIGHT, colour,
			item.type == DEVITEM_VALUE && isSelected ? DevText("< %s >", value) : value, DEVALIGN_RIGHT);
	}

	if (numRows > VISIBLE_ROWS) {
		float height = VISIBLE_ROWS * ROW_PITCH;
		DevDraw::Rect(RIGHT_X + RIGHT_WIDTH - 4.0f, PANES_Y + 6.0f + height * first / numRows, 3.0f,
			height * VISIBLE_ROWS / numRows, ACCENT_THIN);
	}

	float footY = PANES_BOTTOM - 22.0f;
	const char *message = CDevMenu::GetMessage();
	Text(RIGHT_X + 10.0f, footY, SMALL_HEIGHT, message ? TEXT_SECTION : TEXT_ACCENT, message ? message : category.name);
	Text(RIGHT_X + RIGHT_WIDTH - 14.0f, footY, SMALL_HEIGHT, TEXT_GREY, DevText("%d/%d", selectedItem, numItems), DEVALIGN_RIGHT);
}

static void
DrawFooter(void)
{
	static const CKeyHint hints[] = {
		{ "D-PAD", "MOVE" }, { "LEFT/RIGHT", "PANE / VALUE" }, { "L/R", "CATEGORY" }, { "ZL/ZR", "PAGE" },
		{ "A", "SELECT" }, { "B", "CLOSE" }
	};
	DrawKeyHints(LEFT_X, FOOTER_Y, hints, ARRAY_SIZE(hints));
}

static void
DrawFreeCamHints(void)
{
	static const CKeyHint hints[] = {
		{ "L STICK", "MOVE" }, { "R STICK", "LOOK" }, { "ZL/ZR", "DOWN / UP" }, { "L/R", "SLOW / FAST" }, { "B", "LEAVE" }
	};
	float width = 0.0f;
	for (uint32 i = 0; i < ARRAY_SIZE(hints); i++)
		width += KeyHintWidth(hints[i]);
	float x = (DEVDRAW_WIDTH - width) / 2.0f;
	DevDraw::Rect(x - PADDING, DEVDRAW_HEIGHT - 44.0f, width + PADDING, 30.0f, PANEL_COLOUR);
	DrawKeyHints(x, DEVDRAW_HEIGHT - 37.0f, hints, ARRAY_SIZE(hints));
	DevDraw::Flush();
}

void
CDevMenu::Draw(void)
{
	if (!IsOpen()) {
		if (CFreeCam::IsOn() && !FrontEndMenuManager.m_bMenuActive && TheCamera.GetScreenFadeStatus() == FADE_0)
			DrawFreeCamHints();
		return;
	}

	DevDraw::Rect(PANEL_X, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT, PANEL_COLOUR);
	DevDraw::Rect(LEFT_X, PANES_Y, LEFT_WIDTH, PANES_BOTTOM - PANES_Y, LEFT_COLOUR);
	DevDraw::Rect(RIGHT_X, PANES_Y, RIGHT_WIDTH, PANES_BOTTOM - PANES_Y, RIGHT_COLOUR);

	DevDraw::Rect(PANEL_X, PANEL_Y, PANEL_WIDTH, TOP_LINE, ACCENT);
	DevDraw::Rect(PANEL_X, PANEL_Y + PANEL_HEIGHT - THIN_LINE, PANEL_WIDTH, THIN_LINE, ACCENT_THIN);
	DevDraw::Rect(PANEL_X, PANEL_Y + TOP_LINE, THIN_LINE, PANEL_HEIGHT - TOP_LINE, ACCENT_THIN);
	DevDraw::Rect(PANEL_X + PANEL_WIDTH - THIN_LINE, PANEL_Y + TOP_LINE, THIN_LINE, PANEL_HEIGHT - TOP_LINE, ACCENT_THIN);
	DevDraw::Rect(LEFT_X, PANES_BOTTOM + 5.0f, PANEL_WIDTH - 2.0f * PADDING, THIN_LINE, ACCENT_THIN);

	DrawHeader();
	DrawTelemetry();
	DrawCategories();
	DrawItems();
	DrawFooter();
	DevDraw::Flush();
}

#endif
