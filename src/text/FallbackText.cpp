#include "common.h"

#include "FallbackText.h"

// The menu texts that re3 added. The GXT files of the original game don't have them.
static const struct
{
	const char *key;
	const char *text;
} FallbackTexts[] = {
	{ "FEA_FMN", "RADIO OFF" },
	{ "FEC_360", "XBOX 360 CONTROLLER" },
	{ "FEC_CF5", "GTA 4" },
	{ "FEC_CWE", "Cycle weapons" },
	{ "FEC_DS2", "DUALSHOCK 2" },
	{ "FEC_DS3", "DUALSHOCK 3" },
	{ "FEC_DS4", "DUALSHOCK 4" },
	{ "FEC_FRC", "FREE CAM" },
	{ "FEC_GDZ", "STICK DEADZONE" },
	{ "FEC_GLS", "LOOK SENSITIVITY" },
	{ "FEC_IVP", "INVERT PAD VERTICALLY" },
	{ "FEC_JDE", "Detected joystick" },
	{ "FEC_JOD", "DETECT JOYSTICK" },
	{ "FEC_JPR", "Press any key on the joystick of your choice that you want to use on the game, and it will be selected." },
	{ "FEC_NSW", "NINTENDO SWITCH CONTROLLER" },
	{ "FEC_ONE", "XBOX ONE CONTROLLER" },
	{ "FEC_TYP", "GAMEPAD TYPE" },
	{ "FEC_VCH", "VEHICLE CAMERA HEIGHT" },
	{ "FED_AAS", "ANTI ALIASING" },
	{ "FED_CLF", "COLOUR FILTER" },
	{ "FED_DRP", "DROPLETS" },
	{ "FED_FLS", "FULLSCREEN" },
	{ "FED_HUP", "HUD POSITION" },
	{ "FED_LCU", "LIGHT CUBES" },
	{ "FED_MBL", "MOTION BLUR" },
	{ "FED_MFX", "MATFX" },
	{ "FED_NEO", "NEO" },
	{ "FED_PRM", "PED RIM LIGHT" },
	{ "FED_RGL", "ROAD GLOSS" },
	{ "FED_VPL", "VEHICLE PIPELINE" },
	{ "FED_WLM", "WORLD LIGHTMAPS" },
	{ "FED_WND", "WINDOWED" },
	{ "FEL_JAP", "JAPANESE" },
	{ "FEL_POL", "POLISH" },
	{ "FEL_RUS", "RUSSIAN" },
	{ "FEM_120", "120" },
	{ "FEM_144", "144" },
	{ "FEM_165", "165" },
	{ "FEM_240", "240" },
	{ "FEM_2PR", "PS2 ALPHA TEST" },
	{ "FEM_30", "30" },
	{ "FEM_60", "60" },
	{ "FEM_75", "75" },
	{ "FEM_90", "90" },
	{ "FEM_AUT", "AUTO" },
	{ "FEM_CAR", "CAR DENSITY" },
	{ "FEM_CSB", "CUTSCENE BORDERS" },
	{ "FEM_EHU", "EXTEND HUD" },
	{ "FEM_FNT", "FAINT" },
	{ "FEM_HAC", "HIDE LARGE AMMO COUNT" },
	{ "FEM_HIG", "HIGH" },
	{ "FEM_ISL", "MAP MEMORY USAGE" },
	{ "FEM_LOW", "LOW" },
	{ "FEM_MED", "MEDIUM" },
	{ "FEM_MOB", "MOBILE" },
	{ "FEM_NON", "NONE" },
	{ "FEM_NRM", "NORMAL" },
	{ "FEM_PC", "PC" },
	{ "FEM_PED", "PED DENSITY" },
	{ "FEM_PS2", "PS2" },
	{ "FEM_SCF", "SCREEN FORMAT" },
	{ "FEM_SHP", "SHOW ALL SHOPS" },
	{ "FEM_SIM", "SIMPLE" },
	{ "FEM_SMA", "SMOOTH ANIMATIONS" },
	{ "FEM_STR", "STRONG" },
	{ "FEM_TWP", "Toggle Waypoint" },
	{ "FEM_XBX", "XBOX" },
	{ "FEM_XVG", "EXTRA-LESS VEHICLE GLITCH" },
	{ "FESZ_RM", "RETRY?" },
	{ "FET_AGS", "GAMEPAD SETTINGS" },
	{ "FET_ENH", "ENHANCEMENTS" },
};

#define MAX_FALLBACK_LENGTH 128

const wchar *
GetFallbackText(const char *key)
{
	// the menu holds on to several texts at once, so each needs its own place
	static wchar texts[ARRAY_SIZE(FallbackTexts)][MAX_FALLBACK_LENGTH];

	for (size_t i = 0; i < ARRAY_SIZE(FallbackTexts); i++) {
		if (strcmp(key, FallbackTexts[i].key) != 0)
			continue;
		const char *text = FallbackTexts[i].text;
		for (int j = 0; j < MAX_FALLBACK_LENGTH - 1 && text[j] != '\0'; j++)
			texts[i][j] = text[j];
		return texts[i];
	}
	return nil;
}
