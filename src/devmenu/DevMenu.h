#pragma once

// The developer menu: L3 + R3 opens it, over the game or over the main menu.
// The game goes on behind it, but gets no input until it closes.
//
// DevMenu.cpp has the input and the state, DevMenuDraw.cpp the looks, and each DevMenu<Name>.cpp the
// categories of one subject. A new category is a CDevCategory that DevMenu.cpp lists.

#ifdef DEV_MENU

class CStandardPadState;

enum eDevItemType
{
	DEVITEM_SECTION,	// a heading, can't be selected
	DEVITEM_INFO,	// shows a value, can't be changed
	DEVITEM_ACTION,
	DEVITEM_TOGGLE,
	DEVITEM_VALUE	// left and right change it
};

enum eDevItemFlags
{
	DEVITEM_NEEDS_PLAYER = 1,	// only while the player can control himself
	DEVITEM_NEEDS_VEHICLE = 2,	// the player has to be in one, implies DEVITEM_NEEDS_PLAYER
	DEVITEM_IS_CHEAT = 4,	// locks saving. A toggle goes off again when a game starts or loads
	DEVITEM_CLOSES_MENU = 8,
	DEVITEM_IS_SLOW = 16	// loads something, so its frame doesn't count in the statistics
};

struct CDevItem
{
	eDevItemType type;
	const char *name;
	uint8 flags;
	void (*select)(void);	// DEVITEM_ACTION and DEVITEM_TOGGLE
	bool (*isOn)(void);	// DEVITEM_TOGGLE
	void (*change)(int32 direction);	// DEVITEM_VALUE, direction is -1 or 1
	const char *(*getValue)(void);	// DEVITEM_VALUE and DEVITEM_INFO
};

#define DEV_SECTION(name) { DEVITEM_SECTION, name, 0, nil, nil, nil, nil }
#define DEV_INFO(name, getValue) { DEVITEM_INFO, name, 0, nil, nil, nil, getValue }
#define DEV_ACTION(name, flags, select) { DEVITEM_ACTION, name, flags, select, nil, nil, nil }
#define DEV_TOGGLE(name, flags, isOn, select) { DEVITEM_TOGGLE, name, flags, select, isOn, nil, nil }
#define DEV_VALUE(name, flags, getValue, change) { DEVITEM_VALUE, name, flags, nil, nil, change, getValue }
// for a bool that is all there is to a toggle
#define DEV_BOOL(name, flags, variable) \
	DEV_TOGGLE(name, flags, []() -> bool { return variable; }, []() { variable = !variable; })

struct CDevCategory
{
	const char *name;
	const CDevItem *items;
	int32 numItems;

	// a list of actions of one kind below the items, such as all vehicles
	const char *listName;
	uint8 listFlags;	// eDevItemFlags
	int32 (*getListSize)(void);
	const char *(*getListEntry)(int32 i);
	void (*selectListEntry)(int32 i);
};

struct CDevRow
{
	CDevItem item;
	int32 listEntry;	// -1 when the item is one of its own
};

extern const CDevCategory devCategoryPlayer;
extern const CDevCategory devCategorySkin;
extern const CDevCategory devCategoryWanted;
extern const CDevCategory devCategoryWeapons;
extern const CDevCategory devCategoryVehicles;
extern const CDevCategory devCategoryWorld;
extern const CDevCategory devCategoryTraffic;
extern const CDevCategory devCategoryTeleport;
extern const CDevCategory devCategorySettings;
extern const CDevCategory devCategoryAudio;
extern const CDevCategory devCategorySpawner;
extern const CDevCategory devCategoryMissions;
extern const CDevCategory devCategoryFreeCam;
extern const CDevCategory devCategoryCredits;

class CDevMenu
{
public:
	// takes the buttons that are the menu's out of the pad and out of buttons, the raw state of the same
	// pad for the controls menu. The entries leftStick and rightStick of it are the stick clicks
	static void FilterPad(CStandardPadState &pad, uint8 *buttons, int32 numButtons, int32 leftStick, int32 rightStick);
	// does what was selected, at a point where that is safe. Once per logical frame, or per frame in the main menu
	static void Process(void);
	static void Draw(void);
	// when a new game starts or a save loads. Saving stays locked if that is the save of a mission retry
	static void GameRestarted(bool isMissionRetry);

	static bool IsOpen(void);
	static void Close(void);

	static int32 GetNumCategories(void);
	static const CDevCategory &GetCategory(int32 i);
	static int32 GetNumRows(const CDevCategory &category);
	static CDevRow GetRow(const CDevCategory &category, int32 i);

	static int32 GetSelectedCategory(void);
	static int32 GetSelectedRow(void);	// in the selected category
	static bool IsInItems(void);	// the right pane, not the left one

	// shown at the bottom of the menu for a moment, or as the game's own help text if the menu is closed
	static void SetMessage(const char *format, ...);
	static const char *GetMessage(void);	// nil when there is none

	static bool IsInGame(void);	// not in the main menu, so there is a player
	static bool IsPlayerInControl(void);
	// the ini file is written once, when the menu closes
	static void SettingsChanged(void);
};

// Saving stays locked after a cheat until a game starts or loads, so that no cheat ends up in a save.
// A mission retry has its own save, which is made and loaded while saving is locked and can contain cheats
class CSaveGuard
{
public:
	static bool ms_bLockAfterCheats;

	static bool IsLocked(void);
	static void Lock(void);
	static void Unlock(void);
	static void CheatUsed(void);
	// for what is about to save. Tells the player when the answer is no
	static bool CanSave(void);
};

// a text for getValue, valid until a few more are made
const char *DevText(const char *format, ...);

// on the nearest road. Says why when it returns nil
class CVehicle *DevSpawnVehicle(int32 id);

#endif
