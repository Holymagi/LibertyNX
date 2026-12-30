#include "common.h"

#ifdef DEV_MENU

// SETTINGS, MISSIONS, FREECAM and CREDITS

#include "nx_gpu_buffers.h"

#include "DevMenu.h"
#include "FrameStats.h"
#include "FreeCam.h"
#include "Hud.h"
#include "ModelIndices.h"
#include "PathFind.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "Renderer.h"
#include "Script.h"
#include "Streaming.h"
#include "startoptions.h"
#include "Vehicle.h"
#include "World.h"

/*
 * SETTINGS
 */
static const char *
GetOverlay(void)
{
	static const char *names[NUM_FRAMEOVERLAYS] = { "OFF", "FPS", "DETAILS" };
	return names[CFrameStats::ms_overlay];
}

static void
ChangeOverlay(int32 direction)
{
	CFrameStats::ms_overlay = (CFrameStats::ms_overlay + direction + NUM_FRAMEOVERLAYS) % NUM_FRAMEOVERLAYS;
	CDevMenu::SettingsChanged();
}

static void
ToggleLoadProfiler(void)
{
	CFrameStats::ms_bLoadProfiler = !CFrameStats::ms_bLoadProfiler;
	CDevMenu::SettingsChanged();
}

static void
ToggleBufferPool(void)
{
	CFrameStats::SetBufferPool(!CFrameStats::IsBufferPoolOn());
	CDevMenu::SettingsChanged();
	CDevMenu::SetMessage("BO pool %s, the statistics start over", CFrameStats::IsBufferPoolOn() ? "on" : "off");
}

static void
ToggleSplitLoads(void)
{
	CFrameStats::LogSession();
	CStreaming::ms_bSplitTxdLoads = !CStreaming::ms_bSplitTxdLoads;
	CFrameStats::Restart();
	CDevMenu::SettingsChanged();
	CDevMenu::SetMessage("Split TXD loads %s, the statistics start over", CStreaming::ms_bSplitTxdLoads ? "on" : "off");
}

static void
LogStatistics(void)
{
	CFrameStats::LogSession();
	CDevMenu::SetMessage("Written to libertynx.log");
}

static void
RestartStatistics(void)
{
	CFrameStats::LogSession();
	CFrameStats::Restart();
	CDevMenu::SetMessage("The statistics start over");
}

static void
ToggleSaveLock(void)
{
	if (CSaveGuard::IsLocked()) {
		CSaveGuard::Unlock();
		CDevMenu::SetMessage("Careful: a save now keeps what the menu changed");
	} else
		CSaveGuard::Lock();
}

static const CDevItem settingsItems[] = {
	DEV_SECTION("PERFORMANCE"),
	DEV_VALUE("FPS / Frametime Overlay", 0, GetOverlay, ChangeOverlay),
	DEV_TOGGLE("TXD Profiler", 0, []() -> bool { return CFrameStats::ms_bLoadProfiler; }, ToggleLoadProfiler),
	DEV_TOGGLE("BO Pool (Texture Uploads)", DEVITEM_IS_SLOW, CFrameStats::IsBufferPoolOn, ToggleBufferPool),
	DEV_TOGGLE("Split TXD Loads (8 ms / Frame)", 0, []() -> bool { return CStreaming::ms_bSplitTxdLoads; }, ToggleSplitLoads),
	DEV_INFO("BO Pool Size", []() { return DevText("%zu KB", NxGpuBuffers_GetPoolSize() >> 10); }),
	DEV_INFO("GPU Buffers In Use / Failed", []() {
		const NxBufferStats *buffers = NxGpuBuffers_GetStats();
		return DevText("%u / %u", buffers->created - buffers->freed, buffers->failed);
	}),
	DEV_INFO("1% Low", []() { return DevText("%.0f FPS", CFrameStats::GetLowFps()); }),
	DEV_INFO("Hitches Over 50 ms", []() { return DevText("%u", CFrameStats::GetHitches()); }),
	DEV_ACTION("Write Statistics To The Log", 0, LogStatistics),
	DEV_ACTION("Restart Statistics", 0, RestartStatistics),
	DEV_SECTION("SAVE LOCK"),
	DEV_TOGGLE("Saving Locked", 0, CSaveGuard::IsLocked, ToggleSaveLock),
	DEV_BOOL("Lock Saving After Cheats", 0, CSaveGuard::ms_bLockAfterCheats),
	DEV_SECTION("DISPLAY"),
	DEV_BOOL("Show HUD", 0, CHud::m_Wants_To_Draw_Hud),
	DEV_BOOL("Show Ped Paths", 0, gbShowPedPaths),
	DEV_BOOL("Show Car Paths", 0, gbShowCarPaths),
	DEV_BOOL("Show Collision Lines", 0, gbShowCollisionLines),
	DEV_BOOL("Hide Buildings", 0, gbDontRenderBuildings),
	DEV_BOOL("Hide Peds", 0, gbDontRenderPeds),
	DEV_BOOL("Hide Vehicles", 0, gbDontRenderVehicles),
	DEV_SECTION("HARDWARE"),
	DEV_ACTION("Test Rumble", DEVITEM_NEEDS_PLAYER, []() { CPad::GetPad(0)->StartShake(500, 200); })
};

const CDevCategory devCategorySettings = { "SETTINGS", settingsItems, ARRAY_SIZE(settingsItems), nil, 0, nil, nil, nil };

/*
 * MISSIONS
 */
// The scripts of main.scm in its order. The first three are the intro and two scenes that don't stand on their own
#define FIRST_MISSION 3

static const char *const missionNames[] = {
	"RC Diablo Destruction", "RC Mafia Massacre", "RC Rumpo Rampage", "RC Casino Calamity",
	"Patriot Playground", "A Ride In The Park", "Gripped!", "Multistorey Mayhem",
	"Paramedic", "Firefighter", "Vigilante", "Taxi Driver",
	"The Crook", "The Thieves", "The Wife", "Her Lover",
	"Give Me Liberty / Luigi's Girls", "Don't Spank My Bitch Up", "Drive Misty For Me", "Pump-Action Pimp", "The Fuzz Ball",
	"Mike Lips Last Lunch", "Farewell 'Chunky' Lee Chong", "Van Heist", "Cipriani's Chauffeur", "Dead Skunk In The Trunk",
	"The Getaway", "Taking Out The Laundry", "The Pick-Up", "Salvatore's Called A Meeting", "Triads And Tribulations",
	"Blow Fish", "Chaperone", "Cutting The Grass", "Bomb Da Base: Act I", "Bomb Da Base: Act II", "Last Requests",
	"Turismo", "I Scream, You Scream", "Trial By Fire", "Big'N'Veiny", "Sayonara Salvatore", "Under Surveillance",
	"Paparazzi Purge", "Payday For Ray", "Two-Faced Tanner", "Kanbu Bust-Out", "Grand Theft Auto", "Deal Steal", "Shima",
	"Smack Down", "Silence The Sneak", "Arms Shortage", "Evidence Dash", "Gone Fishing", "Plaster Blaster", "Marked Man",
	"Liberator", "Waka-Gashira Wipeout!", "A Drop In The Ocean", "Bling-Bling Scramble", "Uzi Rider", "Gangcar Round-Up",
	"Kingdom Come", "Grand Theft Aero", "Escort Service", "Decoy", "Love's Disappearance", "Bait", "Espresso-2-Go!",
	"S.A.M.", "Uzi Money", "Toyminator", "Rigged To Blow", "Bullion Run", "Rumble", "The Exchange"
};

// The first missions start from inside one of these, and their scripts break down without a vehicle
static const int32 missionVehicles[] = {
	MI_TOYZ, MI_TOYZ, MI_TOYZ, MI_TOYZ,
	MI_PATRIOT, MI_LANDSTAL, MI_PATRIOT, MI_STALLION,
	MI_AMBULAN, MI_FIRETRUCK, MI_POLICE, MI_TAXI
};

static int32 GetNumMissions(void) { return ARRAY_SIZE(missionNames); }
static const char *GetMissionName(int32 i) { return missionNames[i]; }

static void
StartMission(int32 i)
{
	if (CTheScripts::IsPlayerOnAMission() || CTheScripts::bAlreadyRunningAMissionScript) {
		CDevMenu::SetMessage("Finish or fail the current mission first");
		return;
	}
	if (FindPlayerPed()->bInVehicle) {
		CDevMenu::SetMessage("Get out of the vehicle first");
		return;
	}
	if (i < (int32)ARRAY_SIZE(missionVehicles)) {
		CVehicle *vehicle = DevSpawnVehicle(missionVehicles[i]);
		if (vehicle == nil)
			return;
		PutPlayerInCar(vehicle);
	}
	debug("[devmenu] Mission %d: %s\n", i + FIRST_MISSION, missionNames[i]);
	CTheScripts::SwitchToMission(i + FIRST_MISSION);
}

static const CDevItem missionItems[] = {
	DEV_SECTION("STATUS"),
	DEV_INFO("On A Mission", []() { return CDevMenu::IsInGame() && CTheScripts::IsPlayerOnAMission() ? "YES" : "NO"; })
};

const CDevCategory devCategoryMissions = { "MISSIONS", missionItems, ARRAY_SIZE(missionItems),
	"START MISSION", DEVITEM_IS_CHEAT | DEVITEM_NEEDS_PLAYER | DEVITEM_CLOSES_MENU | DEVITEM_IS_SLOW, GetNumMissions,
	GetMissionName, StartMission };

/*
 * FREECAM
 */
#define MIN_CAMERA_SPEED 2.5f
#define MAX_CAMERA_SPEED 160.0f
#define MIN_FOV 20.0f
#define MAX_FOV 110.0f

static void
ToggleFreeCam(void)
{
	if (CFreeCam::IsOn()) {
		CFreeCam::TurnOff();
		return;
	}
	CFreeCam::TurnOn();
	CDevMenu::Close();
}

static void
BringPlayer(void)
{
	CVehicle *vehicle = FindPlayerVehicle();
	if (!CFreeCam::IsOn()) {
		CDevMenu::SetMessage("Turn the free camera on first");
		return;
	}
	if (vehicle && !vehicle->IsCar()) {
		CDevMenu::SetMessage("Get out of the vehicle first");
		return;
	}
	CVector position = CFreeCam::GetPosition();
	bool isOverGround;
	CWorld::FindGroundZFor3DCoord(position.x, position.y, position.z, &isOverGround);
	if (!isOverGround) {
		CDevMenu::SetMessage("There is no ground below the camera");
		return;
	}
	CFreeCam::TurnOff();
	TeleportPlayer(position, true);
}

static const CDevItem freeCamItems[] = {
	DEV_SECTION("CAMERA"),
	DEV_TOGGLE("Free Camera", DEVITEM_NEEDS_PLAYER, CFreeCam::IsOn, ToggleFreeCam),
	DEV_VALUE("Speed", 0, []() { return DevText("%g M/S", (double)CFreeCam::ms_speed); },
		[](int32 direction) { CFreeCam::ms_speed = Clamp(CFreeCam::ms_speed * (direction > 0 ? 2.0f : 0.5f), MIN_CAMERA_SPEED, MAX_CAMERA_SPEED); }),
	DEV_VALUE("Field Of View", 0, []() { return DevText("%.0f", (double)CFreeCam::ms_fov); },
		[](int32 direction) { CFreeCam::ms_fov = Clamp(CFreeCam::ms_fov + 5.0f * direction, MIN_FOV, MAX_FOV); }),
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Bring The Player Here", DEVITEM_IS_CHEAT | DEVITEM_NEEDS_PLAYER | DEVITEM_IS_SLOW, BringPlayer),
	DEV_BOOL("Show HUD", 0, CHud::m_Wants_To_Draw_Hud)
};

const CDevCategory devCategoryFreeCam = { "FREECAM", freeCamItems, ARRAY_SIZE(freeCamItems), nil, 0, nil, nil, nil };

/*
 * CREDITS
 */
#define CREDIT(name, text) DEV_INFO(name, []() { return text; })

static const CDevItem creditsItems[] = {
	DEV_SECTION("LIBERTYNX"),
	CREDIT("Nintendo Switch Port", "Holymagi"),
	CREDIT("Based On hez-gta-re3", "Hezkore"),
	DEV_SECTION("ENGINE"),
	CREDIT("re3", "The re3 team"),
	CREDIT("librw", "aap and contributors"),
	DEV_SECTION("LIBRARIES"),
	CREDIT("devkitA64, libnx", "devkitPro, switchbrew"),
	CREDIT("SDL2", "Sam Lantinga and contributors"),
	CREDIT("Mesa / nouveau", "The Mesa project"),
	CREDIT("opus, opusfile, ogg", "Xiph.Org"),
	DEV_SECTION("THANKS"),
	CREDIT("Debug Menu Layout After", "CarlNX"),
	CREDIT("Grand Theft Auto III", "DMA Design / Rockstar Games")
};

const CDevCategory devCategoryCredits = { "CREDITS", creditsItems, ARRAY_SIZE(creditsItems), nil, 0, nil, nil, nil };

#endif
