#ifndef NX_PLATFORM_H
#define NX_PLATFORM_H

// The engine reaches libnx only through this header, so <switch.h> stays out of the C++ sources.
// SDL2 owns the pads, the touch screen and the window, nothing here may set them up again.

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// false in an applet, such as the album, where too little memory is left for the game
bool NxPlatform_IsApplication(void);

// Shows a text screen until + is pressed. Only for when no window is open: it takes over the screen
void NxPlatform_ShowFatalError(const char *message);

// 1280x720 in handheld mode, 1920x1080 in the dock
void NxPlatform_GetScreenSize(int *width, int *height);

// What malloc can still hand out
size_t NxPlatform_GetFreeMemory(void);

// Milliseconds on a clock that never stops or jumps
double NxPlatform_GetTime(void);

#define NX_STATUS_UNKNOWN (-1)

typedef struct {
	int cpuMHz;	// each of these four is NX_STATUS_UNKNOWN when the system doesn't tell
	int gpuMHz;
	int temperature;	// of the main chip, in degrees Celsius
	int batteryPercent;
	bool isDocked;
	size_t usedMemory;	// what malloc took from the heap, with the free pieces in between
	size_t totalMemory;
} NxStatus;

// Starts the thread that asks the system for the clocks, the temperature and the battery once a second.
// It stops by itself at exit
void NxPlatform_StartStatus(void);
// Never waits: gives the last answers
void NxPlatform_GetStatus(NxStatus *status);

// Asks the system to wait when the player closes the game, so a save is never cut off
void NxPlatform_LockExit(void);
void NxPlatform_UnlockExit(void);

// Sets how strong the pads of the first player shake, from 0 to 1, until the next call
void NxPlatform_SetRumble(float amplitude);

// Opens the keyboard of the system and waits until it closes. false when nothing was entered
bool NxPlatform_AskText(const char *title, const char *example, char *text, size_t textSize);

#ifdef __cplusplus
}
#endif

#endif
