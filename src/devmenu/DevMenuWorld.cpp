#include "common.h"

#ifdef DEV_MENU

// WORLD, PED / TRAFFIC, TELEPORT and AUDIO

#include "DevMenu.h"
#include "audio_enums.h"
#include "CarCtrl.h"
#include "Clock.h"
#include "DMAudio.h"
#include "FreeCam.h"
#include "Frontend.h"
#include "PathFind.h"
#include "PlayerPed.h"
#include "Pools.h"
#include "Population.h"
#include "Radar.h"
#include "startoptions.h"
#include "Streaming.h"
#include "Timer.h"
#include "Vehicle.h"
#include "Weather.h"
#include "World.h"

#define CHEAT (DEVITEM_IS_CHEAT | DEVITEM_NEEDS_PLAYER)
#define MIN_TIME_SCALE 0.125f
#define MAX_TIME_SCALE 4.0f
#define CLEAR_RADIUS 60.0f

extern bool gbFastTime;

// in Pad.cpp
void BlowUpCarsCheat();
void MayhemCheat();
void EverybodyAttacksPlayerCheat();

/*
 * WORLD
 */
static bool isClockFrozen;
static uint8 frozenHours, frozenMinutes;

void
ProcessFrozenClock(void)
{
	if (isClockFrozen)
		CClock::SetGameClock(frozenHours, frozenMinutes);
}

static void
SetClock(int32 hours, int32 minutes)
{
	frozenHours = (hours + 24) % 24;
	frozenMinutes = (minutes + 60) % 60;
	CClock::SetGameClock(frozenHours, frozenMinutes);
}

static void
FreezeClock(void)
{
	isClockFrozen = !isClockFrozen;
	frozenHours = CClock::GetHours();
	frozenMinutes = CClock::GetMinutes();
}

static const char *
GetWeather(void)
{
	static const char *names[CWeather::WEATHER_TOTAL] = { "SUNNY", "CLOUDY", "RAINY", "FOGGY" };
	int32 weather = CWeather::ForcedWeatherType;
	return weather >= 0 && weather < CWeather::WEATHER_TOTAL ? names[weather] : "NATURAL";
}

static void
ChangeWeather(int32 direction)
{
	// -1 is the natural weather
	int32 numChoices = CWeather::WEATHER_TOTAL + 1;
	int32 weather = (CWeather::ForcedWeatherType + 1 + direction + numChoices) % numChoices - 1;
	if (weather < 0)
		CWeather::ReleaseWeather();
	else
		CWeather::ForceWeatherNow(weather);
}

static void
ChangeSpeed(int32 direction)
{
	CTimer::SetTimeScale(Clamp(CTimer::GetTimeScale() * (direction > 0 ? 2.0f : 0.5f), MIN_TIME_SCALE, MAX_TIME_SCALE));
}

static void
ClearArea(void)
{
	CWorld::ClearExcitingStuffFromArea(FindPlayerCoors(), CLEAR_RADIUS, true);
	CDevMenu::SetMessage("Cleared vehicles, peds and fires nearby");
}

static const CDevItem worldItems[] = {
	DEV_SECTION("TIME"),
	DEV_VALUE("Hour", CHEAT, []() { return DevText("%02d", CClock::GetHours()); },
		[](int32 direction) { SetClock(CClock::GetHours() + direction, CClock::GetMinutes()); }),
	DEV_VALUE("Minute", CHEAT, []() { return DevText("%02d", CClock::GetMinutes()); },
		[](int32 direction) { SetClock(CClock::GetHours(), CClock::GetMinutes() + direction); }),
	DEV_ACTION("Morning (07:00)", CHEAT, []() { SetClock(7, 0); }),
	DEV_ACTION("Noon (12:00)", CHEAT, []() { SetClock(12, 0); }),
	DEV_ACTION("Evening (19:00)", CHEAT, []() { SetClock(19, 0); }),
	DEV_ACTION("Midnight (00:00)", CHEAT, []() { SetClock(0, 0); }),
	DEV_TOGGLE("Freeze Clock", CHEAT, []() -> bool { return isClockFrozen; }, FreezeClock),
	DEV_BOOL("Fast Clock", DEVITEM_IS_CHEAT, gbFastTime),
	DEV_SECTION("WEATHER"),
	DEV_VALUE("Weather", CHEAT, GetWeather, ChangeWeather),
	DEV_SECTION("SPEED"),
	DEV_VALUE("Game Speed", CHEAT, []() { return DevText("%gX", (double)CTimer::GetTimeScale()); }, ChangeSpeed),
	DEV_ACTION("Normal Speed", CHEAT, []() { CTimer::SetTimeScale(1.0f); }),
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Blow Up All Vehicles", CHEAT, BlowUpCarsCheat),
	DEV_ACTION("Clear The Area", CHEAT, ClearArea)
};

const CDevCategory devCategoryWorld = { "WORLD", worldItems, ARRAY_SIZE(worldItems), nil, 0, nil, nil, nil };

/*
 * PED / TRAFFIC
 */
static void
ChangeDensity(float &density, int32 direction)
{
	density = Clamp(density + 0.25f * direction, 0.0f, 3.0f);
}

static const char *GetPedDensity(void) { return DevText("%gX", (double)CPopulation::PedDensityMultiplier); }
static const char *GetCarDensity(void) { return DevText("%gX", (double)CCarCtrl::CarDensityMultiplier); }

static void
SetDensities(float density)
{
	CPopulation::PedDensityMultiplier = density;
	CCarCtrl::CarDensityMultiplier = density;
}

static const CDevItem trafficItems[] = {
	DEV_SECTION("DENSITY"),
	DEV_VALUE("Pedestrians", CHEAT, GetPedDensity,
		[](int32 direction) { ChangeDensity(CPopulation::PedDensityMultiplier, direction); }),
	DEV_VALUE("Traffic", CHEAT, GetCarDensity,
		[](int32 direction) { ChangeDensity(CCarCtrl::CarDensityMultiplier, direction); }),
	DEV_ACTION("Empty City", CHEAT, []() { SetDensities(0.0f); }),
	DEV_ACTION("Normal City", CHEAT, []() { SetDensities(1.0f); }),
	DEV_SECTION("BEHAVIOR"),
	DEV_BOOL("Weapons For Everyone", DEVITEM_IS_CHEAT, CPopulation::ms_bGivePedsWeapons),
	DEV_BOOL("Nasty Limbs", DEVITEM_IS_CHEAT, CPed::bNastyLimbsCheat),
	DEV_ACTION("Riot (Until The Next Load)", CHEAT, MayhemCheat),
	DEV_ACTION("Everyone Attacks You (Until The Next Load)", CHEAT, EverybodyAttacksPlayerCheat),
	DEV_SECTION("STATS"),
	DEV_INFO("Vehicles", []() { return CDevMenu::IsInGame() ? DevText("%d", CPools::GetVehiclePool()->GetNoOfUsedSpaces()) : "--"; }),
	DEV_INFO("Peds", []() { return CDevMenu::IsInGame() ? DevText("%d", CPools::GetPedPool()->GetNoOfUsedSpaces()) : "--"; })
};

const CDevCategory devCategoryTraffic = { "PED / TRAFFIC", trafficItems, ARRAY_SIZE(trafficItems), nil, 0, nil, nil, nil };

/*
 * TELEPORT
 */
struct CPlace
{
	const char *name;
	float x, y, z;
	bool isOnRoad;	// there is no pavement
};

// The player ends up on the pavement, or with his vehicle on the road, that is nearest to these
static const CPlace places[] = {
	{ "Portland: Safehouse", 883.0f, -309.0f, 8.0f, false },
	{ "Portland: Red Light District (Stutter)", 925.0f, -390.0f, 14.0f, false },
	{ "Portland: Saint Mark's, Little Italy (Stutter)", 1140.0f, -310.0f, 25.0f, false },
	{ "Portland: Hepburn Heights", 905.0f, -180.0f, 5.0f, false },
	{ "Portland: 8-Ball's Autoyard (Stutter)", 1270.0f, -80.0f, 14.0f, false },
	{ "Portland: Chinatown", 920.0f, -640.0f, 14.0f, false },
	{ "Portland: Trenton", 1190.0f, -870.0f, 14.0f, false },
	{ "Portland: Harbor", 1250.0f, -1110.0f, 12.0f, false },
	{ "Portland: Callahan Bridge (Stutter)", 760.0f, -935.0f, 38.0f, true },
	{ "Staunton: Safehouse", 103.0f, -480.0f, 15.0f, false },
	{ "Staunton: Bedford Point", 90.0f, -1360.0f, 25.0f, false },
	{ "Staunton: Torrington", 390.0f, -1300.0f, 25.0f, false },
	{ "Staunton: Newport", 400.0f, -740.0f, 25.0f, false },
	{ "Staunton: Belleville Park", 40.0f, -740.0f, 22.0f, false },
	{ "Staunton: Fort Staunton", 430.0f, -240.0f, 20.0f, false },
	{ "Staunton: Aspatria", -30.0f, -230.0f, 20.0f, false },
	{ "Staunton: Rockford Hospital", 180.0f, -20.0f, 16.0f, false },
	{ "Shoreside: Safehouse", -665.0f, -5.0f, 18.0f, false },
	{ "Shoreside: Francis Intl. Airport", -760.0f, -580.0f, 9.0f, false },
	{ "Shoreside: Wichita Gardens", -500.0f, -50.0f, 4.0f, false },
	{ "Shoreside: Pike Creek", -1110.0f, -60.0f, 38.0f, false },
	{ "Shoreside: Cedar Grove", -570.0f, 330.0f, 62.0f, false },
	{ "Shoreside: Cochrane Dam", -1080.0f, 330.0f, 38.0f, false }
};

static CVector savedPosition;
static bool hasSavedPosition;

static bool
CanTeleport(void)
{
	CVehicle *vehicle = FindPlayerVehicle();
	if (vehicle && !vehicle->IsCar()) {
		CDevMenu::SetMessage("Get out of the vehicle first");
		return false;
	}
	return true;
}

static void
TeleportTo(const CVector &position)
{
	CVehicle *vehicle = FindPlayerVehicle();
	if (vehicle) {
		vehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
		vehicle->SetTurnSpeed(0.0f, 0.0f, 0.0f);
	}
	TeleportPlayer(position, true);
}

// The path nodes of the whole map are always there, unlike its ground
static void
TeleportToPath(CVector position, bool isOnRoad, const char *name)
{
	if (!CanTeleport())
		return;
	int32 node = ThePaths.FindNodeClosestToCoors(position, isOnRoad || FindPlayerVehicle() ? PATH_CAR : PATH_PED, 999999.9f);
	if (node < 0) {
		CDevMenu::SetMessage("There is no path near it");
		return;
	}
	position = ThePaths.m_pathNodes[node].GetPosition();
	position.z += FindPlayerEntity()->GetDistanceFromCentreOfMassToBaseOfModel() + 0.2f;
	TeleportTo(position);
	CDevMenu::SetMessage("Teleported to %s", name);
}

static void
TeleportToWaypoint(void)
{
	if (CRadar::TargetMarkerId == -1) {
		CDevMenu::SetMessage("Set a waypoint on the map in the pause menu first");
		return;
	}
	// the marker has no height, and the city lies at about this one
	TeleportToPath(CVector(CRadar::TargetMarkerPos.x, CRadar::TargetMarkerPos.y, 20.0f), false, "the waypoint");
}

static void
SavePosition(void)
{
	savedPosition = FindPlayerCoors();
	hasSavedPosition = true;
	CDevMenu::SetMessage("Position kept: %.1f %.1f %.1f", (double)savedPosition.x, (double)savedPosition.y, (double)savedPosition.z);
}

static void
ReturnToPosition(void)
{
	if (!hasSavedPosition) {
		CDevMenu::SetMessage("No position was kept yet");
		return;
	}
	if (!CanTeleport())
		return;
	TeleportTo(savedPosition);
	CDevMenu::SetMessage("Back at the kept position");
}

static const char *
GetSavedPosition(void)
{
	return hasSavedPosition ? DevText("%.0f %.0f %.0f", (double)savedPosition.x, (double)savedPosition.y, (double)savedPosition.z) : "--";
}

static int32 GetNumPlaces(void) { return ARRAY_SIZE(places); }
static const char *GetPlaceName(int32 i) { return places[i].name; }

static void
SelectPlace(int32 i)
{
	TeleportToPath(CVector(places[i].x, places[i].y, places[i].z), places[i].isOnRoad, places[i].name);
}

static const CDevItem teleportItems[] = {
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Go To The Map Waypoint", CHEAT | DEVITEM_IS_SLOW, TeleportToWaypoint),
	DEV_ACTION("Keep This Position", DEVITEM_NEEDS_PLAYER, SavePosition),
	DEV_ACTION("Go To The Kept Position", CHEAT | DEVITEM_IS_SLOW, ReturnToPosition),
	DEV_INFO("Kept Position", GetSavedPosition)
};

const CDevCategory devCategoryTeleport = { "TELEPORT", teleportItems, ARRAY_SIZE(teleportItems),
	"PLACES", CHEAT | DEVITEM_IS_SLOW, GetNumPlaces, GetPlaceName, SelectPlace };

/*
 * AUDIO
 */
#define MAX_VOLUME 127
#define VOLUME_STEP 8

static const char *
GetVolume(int32 volume)
{
	return DevText("%d%%", volume * 100 / MAX_VOLUME);
}

static void
ChangeEffectsVolume(int32 direction)
{
	int32 &volume = CMenuManager::m_PrefsSfxVolume;
	volume = Clamp(volume + direction * VOLUME_STEP, 0, MAX_VOLUME);
	DMAudio.SetEffectsMasterVolume(volume);
	DMAudio.PlayFrontEndSound(SOUND_FRONTEND_MENU_SETTING_CHANGE, 0);
	CDevMenu::SettingsChanged();
}

static void
ChangeMusicVolume(int32 direction)
{
	int32 &volume = CMenuManager::m_PrefsMusicVolume;
	volume = Clamp(volume + direction * VOLUME_STEP, 0, MAX_VOLUME);
	DMAudio.SetMusicMasterVolume(volume);
	CDevMenu::SettingsChanged();
}

static const char *
GetRadio(void)
{
	static const char *names[] = {
		"HEAD RADIO", "DOUBLE CLEF FM", "K-JAH", "RISE FM", "LIPS 106", "GAME RADIO", "MSX FM", "FLASHBACK 95.6",
		"CHATTERBOX", "MP3 PLAYER", "POLICE RADIO", "OFF"
	};
	uint8 radio = CDevMenu::IsInGame() && FindPlayerVehicle() ? DMAudio.GetRadioInCar() : (uint8)ARRAY_SIZE(names);
	return radio < ARRAY_SIZE(names) ? names[radio] : "--";
}

static void
ChangeRadio(int32 direction)
{
	// the stations and then off. The MP3 player is left out, it needs files of the user's
	int32 radio = DMAudio.GetRadioInCar();
	if (radio >= USERTRACK)
		radio = USERTRACK;
	radio = (radio + direction + USERTRACK + 1) % (USERTRACK + 1);
	DMAudio.SetRadioInCar(radio == USERTRACK ? RADIO_OFF : radio);
	DMAudio.PlayFrontEndSound(SOUND_FRONTEND_RADIO_CHANGE, 1);
}

static const CDevItem audioItems[] = {
	DEV_SECTION("VOLUME"),
	DEV_VALUE("Effects", 0, []() { return GetVolume(CMenuManager::m_PrefsSfxVolume); }, ChangeEffectsVolume),
	DEV_VALUE("Music", 0, []() { return GetVolume(CMenuManager::m_PrefsMusicVolume); }, ChangeMusicVolume),
	DEV_SECTION("RADIO"),
	DEV_VALUE("Station", DEVITEM_NEEDS_VEHICLE, GetRadio, ChangeRadio),
	DEV_SECTION("TESTS"),
	DEV_ACTION("Play A Sound", 0, []() { DMAudio.PlayFrontEndSound(SOUND_FRONTEND_MENU_STARTING, 0); }),
	DEV_ACTION("Play Mission Passed", DEVITEM_NEEDS_PLAYER, []() { DMAudio.PlayFrontEndTrack(STREAMED_SOUND_MISSION_COMPLETED, FALSE); })
};

const CDevCategory devCategoryAudio = { "AUDIO", audioItems, ARRAY_SIZE(audioItems), nil, 0, nil, nil, nil };

#endif
