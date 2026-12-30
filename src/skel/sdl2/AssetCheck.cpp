#if defined RW_GL3 && defined LIBRW_SDL2

#include <stdio.h>
#include <unistd.h>

#include "common.h"
#include "AssetCheck.h"

#define MAX_LISTED_FILES 12
#define MAX_LINE_LENGTH 256

// used when the .nro was started without its path, as emulators do
static const char DEFAULT_FOLDER[] = "sdmc:/switch/LibertyNX";

// opened by name in the code
static const char *RequiredFiles[] = {
	"models/gta3.img", "models/gta3.dir", "models/fonts.txd", "models/frontend.txd", "models/menu.txd",
	"models/hud.txd", "models/particle.txd", "models/coll/peds.col", "models/generic/arrow.dff",
	"models/generic/zonecylb.dff", "anim/ped.ifp", "anim/cuts.img", "anim/cuts.dir", "txd/loadsc0.txd",
	"text/american.gxt", "audio/sfx.raw", "audio/sfx.sdt", "data/main.scm", "data/carcols.dat",
	"data/cullzone.dat", "data/fistfite.dat", "data/handling.cfg", "data/object.dat", "data/particle.cfg",
	"data/ped.dat", "data/pedgrp.dat", "data/pedstats.dat", "data/surface.dat", "data/timecyc.dat",
	"data/water.dat", "data/waterpro.dat", "data/weapon.dat", "data/paths/flight.dat",
	"data/paths/flight2.dat", "data/paths/flight3.dat", "data/paths/flight4.dat", "data/paths/tracks.dat",
	"data/paths/tracks2.dat",
};

// these name the rest of the map's files
static const char *LevelFiles[] = { "data/default.dat", "data/gta3.dat" };
static const char *LevelFileKeywords[] = { "IDE", "IPL", "TEXDICTION", "MODELFILE", "HIERFILE", "COLFILE", "MAPZONE" };

static int NumMissing;

static bool
FileExists(const char *path)
{
	FILE *file = fopen(path, "rb"); // the card doesn't tell upper case from lower case
	if (file == nil)
		return false;
	fclose(file);
	return true;
}

static void
RequireFile(const char *path, char *message, size_t size)
{
	if (FileExists(path))
		return;

	printf("Missing game file: %s\n", path);
	size_t length = strlen(message);
	if (NumMissing < MAX_LISTED_FILES)
		snprintf(message + length, size - length, "    %s\n", path);
	else if (NumMissing == MAX_LISTED_FILES)
		snprintf(message + length, size - length, "    and more, see libertynx.log\n");
	NumMissing++;
}

static void
RequireFilesOfLevel(const char *levelFile, char *message, size_t size)
{
	FILE *file = fopen(levelFile, "r");
	if (file == nil) {
		RequireFile(levelFile, message, size);
		return;
	}

	char line[MAX_LINE_LENGTH];
	while (fgets(line, sizeof(line), file)) {
		const char *keyword = strtok(line, " \t\r\n");
		if (keyword == nil)
			continue;

		// the path comes last, COLFILE has a level number before it
		char *path = nil;
		while (char *word = strtok(nil, " \t\r\n"))
			path = word;
		if (path == nil)
			continue;
		for (char *c = path; *c != '\0'; c++)
			if (*c == '\\')
				*c = '/';

		for (size_t i = 0; i < ARRAY_SIZE(LevelFileKeywords); i++)
			if (strcmp(keyword, LevelFileKeywords[i]) == 0)
				RequireFile(path, message, size);
	}
	fclose(file);
}

bool
FindGameFiles(char *message, size_t size)
{
	message[0] = '\0';
	NumMissing = 0;

	for (size_t i = 0; i < ARRAY_SIZE(RequiredFiles); i++)
		RequireFile(RequiredFiles[i], message, size);
	for (size_t i = 0; i < ARRAY_SIZE(LevelFiles); i++)
		RequireFilesOfLevel(LevelFiles[i], message, size);

	printf("Game files: %d missing\n", NumMissing);
	return NumMissing == 0;
}

void
GoToGameFolder(void)
{
	if (!FileExists(RequiredFiles[0]))
		chdir(DEFAULT_FOLDER);
}

#endif
