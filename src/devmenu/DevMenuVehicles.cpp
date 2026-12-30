#include "common.h"

#ifdef DEV_MENU

// VEHICLES and SPAWNER

#include "DevMenu.h"
#include "Automobile.h"
#include "ModelIndices.h"
#include "ModelInfo.h"
#include "PathFind.h"
#include "Pools.h"
#include "startoptions.h"
#include "Text.h"
#include "VehicleModelInfo.h"
#include "World.h"

#define FULL_HEALTH 1000.0f
#define NUM_COLOURS 95	// in carcols.dat
#define BOOST 0.6f	// 108 km/h, a speed of 1 is 50 metres per second
#define SPAWN_CLEAR_RADIUS 6.0f
#define FREE_VEHICLES_NEEDED 10	// the game wants some for its own traffic
#define VEHICLE_CHEAT (DEVITEM_IS_CHEAT | DEVITEM_NEEDS_VEHICLE)

static CVehicle *
GetVehicle(void)
{
	return CDevMenu::IsInGame() ? FindPlayerVehicle() : nil;
}

static const char *
GetVehicleName(int32 id)
{
	CVehicleModelInfo *info = (CVehicleModelInfo*)CModelInfo::GetModelInfo(id);
	return DevText("%s", UnicodeToAscii(TheText.Get(info->m_gameName)));
}

static const char *
GetCurrentName(void)
{
	return GetVehicle() ? GetVehicleName(GetVehicle()->GetModelIndex()) : "--";
}

static const char *
GetCurrentHealth(void)
{
	return GetVehicle() ? DevText("%.0f", (double)GetVehicle()->m_fHealth) : "--";
}

static void
Repair(void)
{
	CVehicle *vehicle = GetVehicle();
	vehicle->m_fHealth = FULL_HEALTH;
	if (vehicle->IsCar()) {
		((CAutomobile*)vehicle)->Damage.SetEngineStatus(0);
		((CAutomobile*)vehicle)->Fix();
	}
	CDevMenu::SetMessage("Repaired");
}

static void
Flip(void)
{
	CVehicle *vehicle = GetVehicle();
	CVector forward = vehicle->GetForward();
	CVector position = vehicle->GetPosition();
	position.z += 1.0f;
	vehicle->SetOrientation(0.0f, 0.0f, Atan2(-forward.x, forward.y));
	vehicle->SetPosition(position);
	vehicle->SetMoveSpeed(0.0f, 0.0f, 0.0f);
	vehicle->SetTurnSpeed(0.0f, 0.0f, 0.0f);
	CDevMenu::SetMessage("Back on its wheels");
}

static void
PlaceOnRoad(void)
{
	if (!GetVehicle()->IsCar()) {
		CDevMenu::SetMessage("Only a car can go on the road");
		return;
	}
	((CAutomobile*)GetVehicle())->PlaceOnRoadProperly();
}

static void
Boost(void)
{
	CVehicle *vehicle = GetVehicle();
	vehicle->SetMoveSpeed(vehicle->GetForward() * BOOST);
}

static void
Stop(void)
{
	GetVehicle()->SetMoveSpeed(0.0f, 0.0f, 0.0f);
	GetVehicle()->SetTurnSpeed(0.0f, 0.0f, 0.0f);
}

static void
BlowUp(void)
{
	GetVehicle()->BlowUpCar(nil);
}

static bool
IsInvincible(void)
{
	CVehicle *vehicle = GetVehicle();
	return vehicle && vehicle->bBulletProof && vehicle->bFireProof && vehicle->bCollisionProof && vehicle->bMeleeProof &&
		vehicle->bExplosionProof;
}

static void
ToggleInvincible(void)
{
	CVehicle *vehicle = GetVehicle();
	bool isInvincible = !IsInvincible();
	vehicle->bBulletProof = isInvincible;
	vehicle->bFireProof = isInvincible;
	vehicle->bCollisionProof = isInvincible;
	vehicle->bMeleeProof = isInvincible;
	vehicle->bExplosionProof = isInvincible;
}

static bool HasCollision(void) { return !GetVehicle() || GetVehicle()->bUsesCollision; }
static bool HasComedyControls(void) { return GetVehicle() && GetVehicle()->bComedyControls; }

static const char *GetColour1(void) { return GetVehicle() ? DevText("%d", GetVehicle()->m_currentColour1) : "--"; }
static const char *GetColour2(void) { return GetVehicle() ? DevText("%d", GetVehicle()->m_currentColour2) : "--"; }

static void
ChangeColour(uint8 &colour, int32 direction)
{
	colour = (colour + direction + NUM_COLOURS) % NUM_COLOURS;
}

static const CDevItem vehicleItems[] = {
	DEV_SECTION("CURRENT VEHICLE"),
	DEV_INFO("Model", GetCurrentName),
	DEV_INFO("Health", GetCurrentHealth),
	DEV_SECTION("ACTIONS"),
	DEV_ACTION("Repair", VEHICLE_CHEAT, Repair),
	DEV_ACTION("Flip Upright", VEHICLE_CHEAT, Flip),
	DEV_ACTION("Place On Road", VEHICLE_CHEAT, PlaceOnRoad),
	DEV_ACTION("Speed Boost", VEHICLE_CHEAT, Boost),
	DEV_ACTION("Stop At Once", VEHICLE_CHEAT, Stop),
	DEV_ACTION("Blow Up", VEHICLE_CHEAT | DEVITEM_CLOSES_MENU, BlowUp),
	DEV_VALUE("First Color", VEHICLE_CHEAT, GetColour1,
		[](int32 direction) { ChangeColour(GetVehicle()->m_currentColour1, direction); }),
	DEV_VALUE("Second Color", VEHICLE_CHEAT, GetColour2,
		[](int32 direction) { ChangeColour(GetVehicle()->m_currentColour2, direction); }),
	DEV_SECTION("TOGGLES FOR THIS VEHICLE"),
	DEV_TOGGLE("Invincible", VEHICLE_CHEAT, IsInvincible, ToggleInvincible),
	DEV_TOGGLE("No Collision", VEHICLE_CHEAT, []() { return !HasCollision(); },
		[]() { GetVehicle()->bUsesCollision = !HasCollision(); }),
	DEV_TOGGLE("Slippery Controls", VEHICLE_CHEAT, HasComedyControls,
		[]() { GetVehicle()->bComedyControls = !HasComedyControls(); }),
	DEV_SECTION("TOGGLES FOR ALL VEHICLES"),
	DEV_BOOL("Perfect Handling", DEVITEM_IS_CHEAT, CVehicle::bCheat3),
	DEV_BOOL("Flying Cars", DEVITEM_IS_CHEAT, CVehicle::bAllDodosCheat),
	DEV_BOOL("Only Wheels Visible", DEVITEM_IS_CHEAT, CVehicle::bWheelsOnlyCheat)
};

const CDevCategory devCategoryVehicles = { "VEHICLES", vehicleItems, ARRAY_SIZE(vehicleItems), nil, 0, nil, nil, nil };

/*
 * SPAWNER
 */
static int16 spawnModels[MI_GHOST - MI_LANDSTAL + 1];
static bool entersSpawned = true;

// Trains, helicopters and planes only follow their own routes
static int32
GetNumSpawnModels(void)
{
	static int32 number;
	if (number == 0 && CDevMenu::IsInGame())
		for (int32 id = MI_LANDSTAL; id <= MI_GHOST; id++) {
			CVehicleModelInfo *info = (CVehicleModelInfo*)CModelInfo::GetModelInfo(id);
			if (info && (info->m_vehicleType == VEHICLE_TYPE_CAR || info->m_vehicleType == VEHICLE_TYPE_BOAT))
				spawnModels[number++] = id;
		}
	return number;
}

static const char *
GetSpawnName(int32 i)
{
	return GetVehicleName(spawnModels[i]);
}

// The car appears on the nearest road node, where the one from before may still be. False if the player sits there
static bool
ClearSpawnPoint(void)
{
	int32 node = ThePaths.FindNodeClosestToCoors(FindPlayerCoors(), PATH_CAR, 100.0f, false, false);
	if (node < 0)
		return true;
	CVector spot = ThePaths.m_pathNodes[node].GetPosition();
	CVector size(SPAWN_CLEAR_RADIUS, SPAWN_CLEAR_RADIUS, SPAWN_CLEAR_RADIUS);
	if (FindPlayerVehicle())
		return (FindPlayerCoors() - spot).Magnitude() > SPAWN_CLEAR_RADIUS * 1.5f;
	CVector low = spot - size, high = spot + size;
	CWorld::ClearCarsFromArea(low.x, low.y, low.z, high.x, high.y, high.z);
	return true;
}

CVehicle *
DevSpawnVehicle(int32 id)
{
	if (!CModelInfo::IsBoatModel(id) && !ClearSpawnPoint()) {
		CDevMenu::SetMessage("Drive on a little first, your vehicle is in the way");
		return nil;
	}
	if (CPools::GetVehiclePool()->GetNoOfFreeSpaces() < FREE_VEHICLES_NEEDED) {
		CDevMenu::SetMessage("There are too many vehicles already");
		return nil;
	}
	CVehicle *vehicle = SpawnCarOnNearestRoad(id);
	if (vehicle == nil)
		CDevMenu::SetMessage("There is no road nearby");
	return vehicle;
}

static void
Spawn(int32 i)
{
	int32 id = spawnModels[i];
	CVehicle *vehicle = DevSpawnVehicle(id);
	if (vehicle == nil)
		return;
	// a boat lands in front of the camera, and the RC car is too small to sit in
	if (entersSpawned && vehicle->IsCar() && id != MI_RCBANDIT && !FindPlayerPed()->bInVehicle)
		PutPlayerInCar(vehicle);
	CDevMenu::SetMessage(id == MI_RCBANDIT ? "Spawned: %s. It is too small to get into" : "Spawned: %s", GetVehicleName(id));
}

static const CDevItem spawnerItems[] = {
	DEV_SECTION("OPTIONS"),
	DEV_BOOL("Get Into Spawned Cars", 0, entersSpawned)
};

const CDevCategory devCategorySpawner = { "SPAWNER", spawnerItems, ARRAY_SIZE(spawnerItems),
	"VEHICLES", DEVITEM_IS_CHEAT | DEVITEM_NEEDS_PLAYER | DEVITEM_IS_SLOW, GetNumSpawnModels, GetSpawnName, Spawn };

#endif
