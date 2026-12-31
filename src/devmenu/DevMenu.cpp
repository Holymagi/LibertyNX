#include "common.h"

#ifdef DEV_MENU

#include <stdarg.h>

#include "rwcore.h"
#include "crossplatform.h"
#include "nx_platform.h"

#include "DevMenu.h"
#include "FrameStats.h"
#include "FreeCam.h"
#include "Camera.h"
#include "CutsceneMgr.h"
#include "Font.h"
#include "Frontend.h"
#include "Hud.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "World.h"

#define CHORD_HOLD_MS 80.0
#define REPEAT_DELAY_MS 350.0
#define REPEAT_INTERVAL_MS 80.0
#define PAGE_ROWS 10
#define STICK_THRESHOLD 0.5f
#define MESSAGE_MS 4000.0
#define MAX_MESSAGE_LENGTH 160

static const CDevCategory *const categories[] = {
	&devCategoryPlayer, &devCategorySkin, &devCategoryWanted, &devCategoryWeapons, &devCategoryVehicles,
	&devCategoryWorld, &devCategoryTraffic, &devCategoryTeleport, &devCategorySettings, &devCategoryAudio,
	&devCategorySpawner, &devCategoryMissions, &devCategoryFreeCam, &devCategoryCredits
};

static bool isOpen;
static bool isInItems;
static bool areSettingsUnsaved;
static int32 selectedCategory;
static int32 selectedRows[ARRAY_SIZE(categories)];

// what was selected, until Process does it
static bool isWaiting;
static CDevRow waitingRow;
static int32 waitingDirection;

static char message[MAX_MESSAGE_LENGTH];
static double messageTime;

/*
 * Rows
 */
static int32
GetListSize(const CDevCategory &category)
{
	return category.listName ? category.getListSize() : 0;
}

int32
CDevMenu::GetNumRows(const CDevCategory &category)
{
	return category.numItems + (category.listName ? 1 : 0) + GetListSize(category);
}

CDevRow
CDevMenu::GetRow(const CDevCategory &category, int32 i)
{
	CDevRow row;
	row.listEntry = -1;
	if (i < category.numItems) {
		row.item = category.items[i];
		return row;
	}

	CDevItem section = DEV_SECTION(category.listName);
	row.item = section;
	if (i > category.numItems) {
		row.listEntry = i - category.numItems - 1;
		row.item.type = DEVITEM_ACTION;
		row.item.name = category.getListEntry(row.listEntry);
		row.item.flags = category.listFlags;
	}
	return row;
}

static bool
CanSelect(const CDevCategory &category, int32 i)
{
	return CDevMenu::GetRow(category, i).item.type != DEVITEM_SECTION;
}

// The headings are skipped, and the end goes on at the start
static void
MoveRow(int32 rows)
{
	const CDevCategory &category = *categories[selectedCategory];
	int32 numRows = CDevMenu::GetNumRows(category);
	int32 &row = selectedRows[selectedCategory];
	int32 direction = rows < 0 ? -1 : 1;

	// a page stops at the ends
	if (rows != direction)
		row = Clamp(row + rows, 0, numRows - 1);
	else
		row = (row + rows + numRows) % numRows;
	for (int32 i = 0; i < numRows && !CanSelect(category, row); i++)
		row = (row + direction + numRows) % numRows;
}

static void
MoveCategory(int32 direction)
{
	selectedCategory = (selectedCategory + direction + ARRAY_SIZE(categories)) % ARRAY_SIZE(categories);
	// lists can get shorter, and the first row is always a heading
	int32 &row = selectedRows[selectedCategory];
	row = Min(row, CDevMenu::GetNumRows(*categories[selectedCategory]) - 1);
	if (!CanSelect(*categories[selectedCategory], row))
		MoveRow(1);
}

int32 CDevMenu::GetNumCategories(void) { return ARRAY_SIZE(categories); }
const CDevCategory &CDevMenu::GetCategory(int32 i) { return *categories[i]; }
int32 CDevMenu::GetSelectedCategory(void) { return selectedCategory; }
int32 CDevMenu::GetSelectedRow(void) { return selectedRows[selectedCategory]; }
bool CDevMenu::IsInItems(void) { return isInItems; }
bool CDevMenu::IsOpen(void) { return isOpen; }

/*
 * Input
 */
struct CMenuButton
{
	bool isDown;
	double repeatTime;

	// true when the button goes down, and again and again while it stays down if repeats is set
	bool Update(bool down, double now, bool repeats)
	{
		bool acts = false;
		if (down && !isDown) {
			acts = true;
			repeatTime = now + REPEAT_DELAY_MS;
		} else if (down && repeats && now >= repeatTime) {
			acts = true;
			repeatTime = now + REPEAT_INTERVAL_MS;
		}
		isDown = down;
		return acts;
	}
};

static CMenuButton buttonUp, buttonDown, buttonLeft, buttonRight, buttonSelect, buttonClose;
static CMenuButton buttonPreviousCategory, buttonNextCategory, buttonPageUp, buttonPageDown;

static bool
IsAnythingPressed(const CStandardPadState &pad)
{
	return pad.A || pad.B || pad.X || pad.Y || pad.LeftBumper || pad.RightBumper || pad.Back || pad.Start ||
		pad.LeftThumb || pad.RightThumb || pad.DPadUp || pad.DPadDown || pad.DPadLeft || pad.DPadRight ||
		pad.LeftTrigger > STICK_THRESHOLD || pad.RightTrigger > STICK_THRESHOLD;
}

static void
Open(void)
{
	isOpen = true;
	isWaiting = false;
	MoveCategory(0);
}

void
CDevMenu::Close(void)
{
	isOpen = false;
}

static void
SelectRow(int32 direction)
{
	waitingRow = CDevMenu::GetRow(*categories[selectedCategory], selectedRows[selectedCategory]);
	waitingDirection = direction;
	isWaiting = true;
}

// The names on the pad are those of an Xbox pad, where A and B, and X and Y, sit the other way around
static void
Navigate(const CStandardPadState &pad)
{
	double now = NxPlatform_GetTime();
	bool up = buttonUp.Update(pad.DPadUp || pad.LeftY < -STICK_THRESHOLD, now, true);
	bool down = buttonDown.Update(pad.DPadDown || pad.LeftY > STICK_THRESHOLD, now, true);
	bool left = buttonLeft.Update(pad.DPadLeft || pad.LeftX < -STICK_THRESHOLD, now, true);
	bool right = buttonRight.Update(pad.DPadRight || pad.LeftX > STICK_THRESHOLD, now, true);
	bool select = buttonSelect.Update(pad.B, now, false);
	bool close = buttonClose.Update(pad.A, now, false);
	bool previousCategory = buttonPreviousCategory.Update(pad.LeftBumper, now, true);
	bool nextCategory = buttonNextCategory.Update(pad.RightBumper, now, true);
	bool pageUp = buttonPageUp.Update(pad.LeftTrigger > STICK_THRESHOLD, now, true);
	bool pageDown = buttonPageDown.Update(pad.RightTrigger > STICK_THRESHOLD, now, true);

	if (close) {
		CDevMenu::Close();
		return;
	}
	if (previousCategory != nextCategory)
		MoveCategory(nextCategory ? 1 : -1);

	if (!isInItems) {
		if (up != down)
			MoveCategory(down ? 1 : -1);
		if (select || right)
			isInItems = true;
		return;
	}

	if (up != down)
		MoveRow(down ? 1 : -1);
	else if (pageUp != pageDown)
		MoveRow(pageDown ? PAGE_ROWS : -PAGE_ROWS);

	eDevItemType type = CDevMenu::GetRow(*categories[selectedCategory], selectedRows[selectedCategory]).item.type;
	if (left != right) {
		if (type == DEVITEM_VALUE)
			SelectRow(right ? 1 : -1);
		else if (left)
			isInItems = false;
	} else if (select && type != DEVITEM_INFO)
		SelectRow(1);
}

// A stick click only reaches the game when the other stick doesn't follow within CHORD_HOLD_MS, or else
// opening the menu in a car would start a special mission. Returns what the game gets to see
struct CHeldBackClick
{
	bool wasDown;
	bool hasPassed;
	double downTime;

	bool Update(bool down, double now)
	{
		bool shown = false;
		if (down && !wasDown) {
			downTime = now;
			hasPassed = false;
		}
		if (down) {
			hasPassed = hasPassed || now - downTime >= CHORD_HOLD_MS;
			shown = hasPassed;
		} else if (wasDown && !hasPassed)
			shown = true;	// a click that was over sooner than that
		wasDown = down;
		return shown;
	}
};

void
CDevMenu::FilterPad(CStandardPadState &pad, uint8 *buttons, int32 numButtons, int32 leftStick, int32 rightStick)
{
	static CHeldBackClick leftClick, rightClick;
	static double chordTime;
	static bool isChord;
	static bool hasToggled;
	static bool waitsForRelease;

	double now = NxPlatform_GetTime();
	if (pad.LeftThumb && pad.RightThumb) {
		if (!isChord) {
			isChord = true;
			hasToggled = false;
			chordTime = now;
		}
		if (!hasToggled && now - chordTime >= CHORD_HOLD_MS) {
			hasToggled = true;
			if (isOpen)
				Close();
			else
				Open();
			waitsForRelease = true;
		}
	}

	bool leftShown = false;
	bool rightShown = false;
	if (isChord) {
		if (!pad.LeftThumb && !pad.RightThumb) {
			isChord = false;
			leftClick.wasDown = rightClick.wasDown = false;
		}
	} else {
		leftShown = leftClick.Update(pad.LeftThumb, now);
		rightShown = rightClick.Update(pad.RightThumb, now);
	}

	// neither the press that opened the menu nor the one that closed it means anything else
	if (waitsForRelease && !IsAnythingPressed(pad))
		waitsForRelease = false;

	bool isBlocked = isOpen || waitsForRelease;
	if (isOpen && !waitsForRelease) {
		Navigate(pad);
		if (!isOpen)
			waitsForRelease = true;
	} else if (CFreeCam::IsOn() && !FrontEndMenuManager.m_bMenuActive) {
		static const CStandardPadState noInput = {};
		CFreeCam::SetInput(isBlocked ? noInput : pad);
		isBlocked = true;
	}

	if (isBlocked) {
		memset(&pad, 0, sizeof(pad));
		memset(buttons, 0, numButtons);
		return;
	}
	pad.LeftThumb = leftShown;
	pad.RightThumb = rightShown;
	if (leftStick >= 0 && leftStick < numButtons)
		buttons[leftStick] = leftShown;
	if (rightStick >= 0 && rightStick < numButtons)
		buttons[rightStick] = rightShown;
}

/*
 * Actions
 */
bool
CDevMenu::IsInGame(void)
{
	return gGameState == GS_PLAYING_GAME && FindPlayerPed() != nil;
}

bool
CDevMenu::IsPlayerInControl(void)
{
	return IsInGame() && !FrontEndMenuManager.m_bMenuActive && !FindPlayerPed()->DyingOrDead() && !CPad::GetPad(0)->ArePlayerControlsDisabled() &&
		TheCamera.GetScreenFadeStatus() == FADE_0 && !CCutsceneMgr::IsRunning() &&
		CWorld::Players[CWorld::PlayerInFocus].m_WBState == WBSTATE_PLAYING;
}

static bool
CanRun(uint8 flags)
{
	if (flags & (DEVITEM_NEEDS_PLAYER | DEVITEM_NEEDS_VEHICLE) && !CDevMenu::IsPlayerInControl()) {
		CDevMenu::SetMessage("Not now: the player has to be in control");
		return false;
	}
	if (flags & DEVITEM_NEEDS_VEHICLE && FindPlayerVehicle() == nil) {
		CDevMenu::SetMessage("Get into a vehicle first");
		return false;
	}
	return true;
}

static void
RunWaitingRow(void)
{
	const CDevItem &item = waitingRow.item;
	if (!CanRun(item.flags))
		return;
	if (item.flags & DEVITEM_IS_CHEAT)
		CSaveGuard::CheatUsed();
	if (item.flags & DEVITEM_IS_SLOW)
		CFrameStats::SkipFrame();
	if (item.flags & DEVITEM_CLOSES_MENU)
		CDevMenu::Close();

	if (waitingRow.listEntry >= 0)
		categories[selectedCategory]->selectListEntry(waitingRow.listEntry);
	else if (item.type == DEVITEM_VALUE)
		item.change(waitingDirection);
	else
		item.select();
}

// the toggles that work on the game all the time, each in the file of its category
void ProcessInfiniteAmmo(void);
void ProcessNeverWanted(void);
void ProcessFrozenClock(void);

void
CDevMenu::SettingsChanged(void)
{
	areSettingsUnsaved = true;
}

void
CDevMenu::Process(void)
{
	if (isWaiting) {
		isWaiting = false;
		RunWaitingRow();
	}
	if (areSettingsUnsaved && !isOpen) {
		areSettingsUnsaved = false;
		CFrameStats::SkipFrame();
		FrontEndMenuManager.SaveSettings();
	}
	if (IsPlayerInControl()) {
		ProcessInfiniteAmmo();
		ProcessNeverWanted();
		ProcessFrozenClock();
	}
}

void
CDevMenu::GameRestarted(bool isMissionRetry)
{
	Close();
	CFreeCam::TurnOff();
	for (uint32 i = 0; i < ARRAY_SIZE(categories); i++)
		for (int32 j = 0; j < categories[i]->numItems; j++) {
			// those of the player and his vehicle went away with them
			const CDevItem &item = categories[i]->items[j];
			bool isForGood = !(item.flags & (DEVITEM_NEEDS_PLAYER | DEVITEM_NEEDS_VEHICLE));
			if (item.type == DEVITEM_TOGGLE && item.flags & DEVITEM_IS_CHEAT && isForGood && item.isOn())
				item.select();
		}
	if (!isMissionRetry)
		CSaveGuard::Unlock();
	else if (CSaveGuard::IsLocked())
		debug("[devmenu] Saving stays locked after the mission retry\n");
}

/*
 * Texts
 */
void
CDevMenu::SetMessage(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	messageTime = NxPlatform_GetTime();
	debug("[devmenu] %s\n", message);

	if (!isOpen && IsInGame()) {
		static wchar helpText[MAX_MESSAGE_LENGTH];
		AsciiToUnicode(message, helpText);
		CHud::SetHelpMessage(helpText, false);
	}
}

const char *
CDevMenu::GetMessage(void)
{
	return messageTime != 0.0 && NxPlatform_GetTime() - messageTime < MESSAGE_MS ? message : nil;
}

const char *
DevText(const char *format, ...)
{
	static char texts[8][64];
	static uint32 next;
	char *text = texts[next++ % ARRAY_SIZE(texts)];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(texts[0]), format, args);
	va_end(args);
	return text;
}

/*
 * Save guard
 */
bool CSaveGuard::ms_bLockAfterCheats = true;
static bool isSavingLocked;

bool CSaveGuard::IsLocked(void) { return isSavingLocked; }
void CSaveGuard::Lock(void) { isSavingLocked = true; }
void CSaveGuard::Unlock(void) { isSavingLocked = false; }

void
CSaveGuard::CheatUsed(void)
{
	if (!ms_bLockAfterCheats || isSavingLocked)
		return;
	Lock();
	debug("[devmenu] Saving is locked until a game starts or loads\n");
}

bool
CSaveGuard::CanSave(void)
{
	if (isSavingLocked)
		CDevMenu::SetMessage("Saving is locked because the debug menu changed the game. Load a save, or unlock it under SETTINGS.");
	return !isSavingLocked;
}

#endif
