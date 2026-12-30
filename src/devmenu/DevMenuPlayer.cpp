#include "common.h"

#ifdef DEV_MENU

// PLAYER, SKIN / PED MODEL, WANTED and WEAPONS

#include <ctype.h>

#include "nx_platform.h"

#include "DevMenu.h"
#include "ModelInfo.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "Stats.h"
#include "Streaming.h"
#include "Vehicle.h"
#include "Wanted.h"
#include "WeaponInfo.h"
#include "World.h"

#define FULL_HEALTH 100.0f
#define FULL_ARMOUR 100.0f
#define MONEY_STEP 250000
#define MAX_CHEAT_LENGTH 32
#define MAX_WANTED_LEVEL 6
#define AMMO_GIVEN 500
#define MAX_AMMO 9999

static CPlayerInfo &
Player(void)
{
	return CWorld::Players[CWorld::PlayerInFocus];
}

/*
 * PLAYER
 */
static void
TypeCheat(void)
{
	char cheat[MAX_CHEAT_LENGTH + 1];
	if (!NxPlatform_AskText("PC cheat code", "GUNSGUNSGUNS", cheat, sizeof(cheat))) {
		CDevMenu::SetMessage("No cheat code was entered");
		return;
	}
	for (char *c = cheat; *c; c++)
		if (isalpha((unsigned char)*c)) {
			*c = toupper((unsigned char)*c);
			CPad::GetPad(0)->AddToPCCheatString(*c);
		}
	CDevMenu::SetMessage("Typed %s", cheat);
}

static void
Heal(void)
{
	FindPlayerPed()->m_fHealth = FULL_HEALTH;
	CDevMenu::SetMessage("Health restored");
}

static void
GiveArmour(void)
{
	FindPlayerPed()->m_fArmour = FULL_ARMOUR;
	CDevMenu::SetMessage("Armor given");
}

static void
GiveMoney(void)
{
	Player().m_nMoney += MONEY_STEP;
	CDevMenu::SetMessage("Money: $%d", Player().m_nMoney);
}

static void
GiveAll(void)
{
	Heal();
	GiveArmour();
	GiveMoney();
	CDevMenu::SetMessage("Health, armor and $%dK given", MONEY_STEP / 1000);
}

static void
TakeMoney(void)
{
	Player().m_nMoney = 0;
	CDevMenu::SetMessage("Money: $0");
}

static void
Suicide(void)
{
	CPlayerPed *player = FindPlayerPed();
	CPlayerPed::bGodMode = false;
	player->m_fArmour = 0.0f;
	if (player->bInVehicle)
		player->m_pMyVehicle->BlowUpCar(nil);
	else
		player->InflictDamage(nil, WEAPONTYPE_UNIDENTIFIED, 10.0f * FULL_HEALTH, PEDPIECE_TORSO, 0);
}

static const char *
GetHealth(void)
{
	CPlayerPed *player = CDevMenu::IsInGame() ? FindPlayerPed() : nil;
	return player ? DevText("%.0f / %.0f", (double)player->m_fHealth, (double)player->m_fArmour) : "--";
}

static const char *GetMoney(void) { return DevText("$%d", Player().m_nMoney); }
static const char *GetMissions(void) { return DevText("%d", CStats::MissionsPassed); }
static const char *GetKills(void) { return DevText("%d", CStats::PeopleKilledByPlayer); }
static const char *GetPackages(void) { return DevText("%d / %d", Player().m_nCollectedPackages, Player().m_nTotalPackages); }

#define CHEAT (DEVITEM_IS_CHEAT | DEVITEM_NEEDS_PLAYER)

static const CDevItem playerItems[] = {
	DEV_SECTION("PC CHEAT CODE"),
	DEV_ACTION("Enter PC Cheat Code (Keyboard)", CHEAT | DEVITEM_IS_SLOW, TypeCheat),
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Health + Armor + $250K", CHEAT, GiveAll),
	DEV_ACTION("Heal Full", CHEAT, Heal),
	DEV_ACTION("Full Armor", CHEAT, GiveArmour),
	DEV_ACTION("Give $250K", CHEAT, GiveMoney),
	DEV_ACTION("Set Money To $0", CHEAT, TakeMoney),
	DEV_ACTION("Suicide", CHEAT | DEVITEM_CLOSES_MENU, Suicide),
	DEV_SECTION("TOGGLES"),
	DEV_BOOL("God Mode (Invincible)", DEVITEM_IS_CHEAT, CPlayerPed::bGodMode),
	DEV_BOOL("Infinite Sprint", CHEAT, Player().m_bInfiniteSprint),
	DEV_BOOL("Fast Reload", CHEAT, Player().m_bFastReload),
	DEV_BOOL("Keep Weapons After Arrest", CHEAT, Player().m_bGetOutOfJailFree),
	DEV_BOOL("Keep Weapons After Death", CHEAT, Player().m_bGetOutOfHospitalFree),
	DEV_SECTION("STATS"),
	DEV_INFO("Health / Armor", GetHealth),
	DEV_INFO("Money", GetMoney),
	DEV_INFO("Missions Passed", GetMissions),
	DEV_INFO("People Killed", GetKills),
	DEV_INFO("Hidden Packages", GetPackages)
};

const CDevCategory devCategoryPlayer = { "PLAYER", playerItems, ARRAY_SIZE(playerItems), nil, 0, nil, nil, nil };

/*
 * SKIN / PED MODEL
 */
// The four special models are whatever a mission loads into them, and taxi_d has no animations of its own
static bool
IsPedModel(int32 id)
{
	return id <= MI_CAS_WOM && !(id >= MI_SPECIAL01 && id <= MI_SPECIAL04) && id != MI_TAXI_D &&
		CModelInfo::GetModelInfo(id) != nil && CModelInfo::GetModelInfo(id)->GetModelType() == MITYPE_PED;
}

static int16 pedModels[MI_CAS_WOM + 1];

static int32
GetNumPedModels(void)
{
	static int32 number;
	// the main menu has no models yet
	if (number == 0 && CDevMenu::IsInGame())
		for (int32 id = MI_PLAYER + 1; id <= MI_CAS_WOM; id++)
			if (IsPedModel(id))
				pedModels[number++] = id;
	return number;
}

static void
SetPlayerModel(int32 id)
{
	CPlayerPed *player = FindPlayerPed();
	if (!player->IsPedInControl() || player->bInVehicle) {
		CDevMenu::SetMessage("Stand still outside of a vehicle first");
		return;
	}

	AssocGroupId animGroup = player->m_animGroup;
	bool wasKept = (CStreaming::ms_aInfoForModel[id].m_flags & STREAMFLAGS_DONT_REMOVE) != 0;
	// the weapon in his hand hangs on the old model
	int32 weapon = player->m_currentWeapon;
	player->SetCurrentWeapon(WEAPONTYPE_UNARMED);
	player->DeleteRwObject();
	CStreaming::RequestModel(id, STREAMFLAGS_DEPENDENCY | STREAMFLAGS_DONT_REMOVE);
	CStreaming::LoadAllRequestedModels(false);
	player->m_modelIndex = -1;
	player->SetModelIndex(id);
	player->m_animGroup = animGroup;
	player->SetCurrentWeapon(weapon);
	if (id != MI_PLAYER && !wasKept)
		CStreaming::SetModelIsDeletable(id);
	CDevMenu::SetMessage("Player model: %s", CModelInfo::GetModelInfo(id)->GetModelName());
}

static void ResetPlayerModel(void) { SetPlayerModel(MI_PLAYER); }

static const char *
GetPlayerModelName(void)
{
	CPlayerPed *player = CDevMenu::IsInGame() ? FindPlayerPed() : nil;
	return player ? CModelInfo::GetModelInfo(player->GetModelIndex())->GetModelName() : "--";
}

static const char *GetPedModelName(int32 i) { return CModelInfo::GetModelInfo(pedModels[i])->GetModelName(); }
static void SelectPedModel(int32 i) { SetPlayerModel(pedModels[i]); }

static const CDevItem skinItems[] = {
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Back To Claude", CHEAT | DEVITEM_IS_SLOW, ResetPlayerModel),
	DEV_INFO("Current Model", GetPlayerModelName)
};

const CDevCategory devCategorySkin = { "SKIN / PED MODEL", skinItems, ARRAY_SIZE(skinItems),
	"PED MODELS", CHEAT | DEVITEM_IS_SLOW, GetNumPedModels, GetPedModelName, SelectPedModel };

/*
 * WANTED
 */
static bool isNeverWanted;

void
ProcessNeverWanted(void)
{
	CPlayerPed *player = FindPlayerPed();
	if (isNeverWanted && player->m_pWanted->GetWantedLevel() != 0)
		player->SetWantedLevel(0);
}

static const char *
GetWantedLevel(void)
{
	CPlayerPed *player = CDevMenu::IsInGame() ? FindPlayerPed() : nil;
	return player ? DevText("%d", player->m_pWanted->GetWantedLevel()) : "--";
}

static void
SetWantedLevel(int32 level)
{
	if (level > 0)
		isNeverWanted = false;
	FindPlayerPed()->SetWantedLevel(Clamp(level, 0, MAX_WANTED_LEVEL));
	CDevMenu::SetMessage("Wanted level: %d", FindPlayerPed()->m_pWanted->GetWantedLevel());
}

static void
ChangeWantedLevel(int32 direction)
{
	SetWantedLevel(FindPlayerPed()->m_pWanted->GetWantedLevel() + direction);
}

// the two are bits, so they can't be a DEV_BOOL
static bool
IsIgnoredBy(bool everyone)
{
	CPlayerPed *player = CDevMenu::IsInGame() ? FindPlayerPed() : nil;
	return player && (everyone ? player->m_pWanted->m_bIgnoredByEveryone : player->m_pWanted->m_bIgnoredByCops);
}

static const CDevItem wantedItems[] = {
	DEV_SECTION("ACTIONS"),
	DEV_VALUE("Wanted Level", CHEAT, GetWantedLevel, ChangeWantedLevel),
	DEV_ACTION("Clear Wanted Level", CHEAT, []() { SetWantedLevel(0); }),
	DEV_ACTION("Six Stars", CHEAT, []() { SetWantedLevel(MAX_WANTED_LEVEL); }),
	DEV_SECTION("TOGGLES"),
	DEV_BOOL("Never Wanted", DEVITEM_IS_CHEAT, isNeverWanted),
	DEV_TOGGLE("Ignored By Cops", CHEAT, []() { return IsIgnoredBy(false); },
		[]() { FindPlayerPed()->m_pWanted->m_bIgnoredByCops = !IsIgnoredBy(false); }),
	DEV_TOGGLE("Ignored By Everyone", CHEAT, []() { return IsIgnoredBy(true); },
		[]() { FindPlayerPed()->m_pWanted->m_bIgnoredByEveryone = !IsIgnoredBy(true); })
};

const CDevCategory devCategoryWanted = { "WANTED", wantedItems, ARRAY_SIZE(wantedItems), nil, 0, nil, nil, nil };

/*
 * WEAPONS
 */
static bool hasInfiniteAmmo;

void
ProcessInfiniteAmmo(void)
{
	if (!hasInfiniteAmmo)
		return;
	CWeapon *weapon = FindPlayerPed()->GetWeapon();
	if (weapon->m_eWeaponType <= WEAPONTYPE_BASEBALLBAT || weapon->m_eWeaponType >= WEAPONTYPE_DETONATOR)
		return;
	// the clip counts as part of the total
	weapon->m_nAmmoInClip = weapon->GetInfo()->m_nAmountofAmmunition;
	weapon->m_nAmmoTotal = Max(weapon->m_nAmmoTotal, MAX_AMMO);
}

struct CWeaponName
{
	eWeaponType type;
	const char *name;
};

// The detonator comes with the car bomb, it does nothing on its own
static const CWeaponName weaponNames[] = {
	{ WEAPONTYPE_BASEBALLBAT, "Baseball Bat" },
	{ WEAPONTYPE_COLT45, "Pistol" },
	{ WEAPONTYPE_UZI, "Uzi" },
	{ WEAPONTYPE_SHOTGUN, "Shotgun" },
	{ WEAPONTYPE_AK47, "AK-47" },
	{ WEAPONTYPE_M16, "M16" },
	{ WEAPONTYPE_SNIPERRIFLE, "Sniper Rifle" },
	{ WEAPONTYPE_ROCKETLAUNCHER, "Rocket Launcher" },
	{ WEAPONTYPE_FLAMETHROWER, "Flamethrower" },
	{ WEAPONTYPE_MOLOTOV, "Molotov Cocktails" },
	{ WEAPONTYPE_GRENADE, "Grenades" }
};

static void
GiveWeapon(eWeaponType type)
{
	// the bat has no ammo
	FindPlayerPed()->GiveWeapon(type, type == WEAPONTYPE_BASEBALLBAT ? 0 : AMMO_GIVEN);
}

static void
GiveAllWeapons(void)
{
	for (uint32 i = 0; i < ARRAY_SIZE(weaponNames); i++)
		GiveWeapon(weaponNames[i].type);
	CDevMenu::SetMessage("All weapons given");
}

static void
RefillAmmo(void)
{
	for (uint32 i = 0; i < ARRAY_SIZE(weaponNames); i++)
		if (FindPlayerPed()->HasWeapon(weaponNames[i].type))
			GiveWeapon(weaponNames[i].type);
	CDevMenu::SetMessage("Ammo refilled");
}

static void
RemoveWeapons(void)
{
	FindPlayerPed()->ClearWeapons();
	CDevMenu::SetMessage("Weapons removed");
}

static int32 GetNumWeapons(void) { return ARRAY_SIZE(weaponNames); }
static const char *GetWeaponName(int32 i) { return weaponNames[i].name; }

static void
SelectWeapon(int32 i)
{
	GiveWeapon(weaponNames[i].type);
	if (!FindPlayerPed()->bInVehicle)
		FindPlayerPed()->SetCurrentWeapon(weaponNames[i].type);
	CDevMenu::SetMessage("Given: %s", weaponNames[i].name);
}

static const CDevItem weaponItems[] = {
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("All Weapons", CHEAT, GiveAllWeapons),
	DEV_ACTION("Refill Ammo", CHEAT, RefillAmmo),
	DEV_ACTION("Remove All Weapons", CHEAT, RemoveWeapons),
	DEV_SECTION("TOGGLES"),
	DEV_BOOL("Infinite Ammo", DEVITEM_IS_CHEAT, hasInfiniteAmmo)
};

const CDevCategory devCategoryWeapons = { "WEAPONS", weaponItems, ARRAY_SIZE(weaponItems),
	"GIVE WEAPON", CHEAT, GetNumWeapons, GetWeaponName, SelectWeapon };

#endif
