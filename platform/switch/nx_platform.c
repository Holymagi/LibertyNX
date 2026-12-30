#include "nx_platform.h"

#include <malloc.h>
#include <stdio.h>
#include <switch.h>

#define HANDHELD_WIDTH 1280
#define HANDHELD_HEIGHT 720
#define DOCKED_WIDTH 1920
#define DOCKED_HEIGHT 1080

#define RUMBLE_FREQUENCY_LOW 160.0f
#define RUMBLE_FREQUENCY_HIGH 320.0f
#define MOTORS_PER_PAD 2

// libnx claims all memory the process may use as the heap when it starts, and sets these to its bounds
extern char *fake_heap_start;
extern char *fake_heap_end;

bool
NxPlatform_IsApplication(void)
{
	AppletType type = appletGetAppletType();
	return type == AppletType_Application || type == AppletType_SystemApplication;
}

void
NxPlatform_ShowFatalError(const char *message)
{
	PadState pad;

	consoleInit(NULL);
	padConfigureInput(1, HidNpadStyleSet_NpadStandard);
	padInitializeDefault(&pad);

	printf("\n  LibertyNX\n\n  %s\n\n  Press + to exit.\n", message);

	while (appletMainLoop()) {
		padUpdate(&pad);
		if (padGetButtonsDown(&pad) & HidNpadButton_Plus)
			break;
		consoleUpdate(NULL);
	}

	consoleExit(NULL);
}

void
NxPlatform_GetScreenSize(int *width, int *height)
{
	bool docked = appletGetOperationMode() == AppletOperationMode_Console;
	*width = docked ? DOCKED_WIDTH : HANDHELD_WIDTH;
	*height = docked ? DOCKED_HEIGHT : HANDHELD_HEIGHT;
}

size_t
NxPlatform_GetFreeMemory(void)
{
	size_t heapSize = (size_t)(fake_heap_end - fake_heap_start);
	return heapSize - mallinfo().uordblks;
}

double
NxPlatform_GetTime(void)
{
	return armTicksToNs(armGetSystemTick()) / 1000000.0;
}

static int
GetClockMHz(ClkrstSession *session, bool isOpen)
{
	u32 hz;
	if (!isOpen || R_FAILED(clkrstGetClockRate(session, &hz)) || hz == 0)
		return NX_STATUS_UNKNOWN;
	return hz / 1000000;
}

// The services stay open until the game ends, libnx and the system clean them up then
void
NxPlatform_GetStatus(NxStatus *status)
{
	static bool initialised, hasClocks, hasCpu, hasGpu, hasTemperature, hasBattery;
	static ClkrstSession cpu, gpu;
	static TsSession temperature;

	if (!initialised) {
		hasClocks = R_SUCCEEDED(clkrstInitialize());
		hasCpu = hasClocks && R_SUCCEEDED(clkrstOpenSession(&cpu, PcvModuleId_CpuBus, 3));
		hasGpu = hasClocks && R_SUCCEEDED(clkrstOpenSession(&gpu, PcvModuleId_GPU, 3));
		hasTemperature = R_SUCCEEDED(tsInitialize()) &&
			R_SUCCEEDED(tsOpenSession(&temperature, TsDeviceCode_LocationExternal));
		hasBattery = R_SUCCEEDED(psmInitialize());
		initialised = true;
	}

	status->cpuMHz = GetClockMHz(&cpu, hasCpu);
	status->gpuMHz = GetClockMHz(&gpu, hasGpu);

	float degrees;
	bool isWarm = hasTemperature && R_SUCCEEDED(tsSessionGetTemperature(&temperature, &degrees));
	status->temperature = isWarm ? (int)(degrees + 0.5f) : NX_STATUS_UNKNOWN;

	u32 percent;
	bool isCharged = hasBattery && R_SUCCEEDED(psmGetBatteryChargePercentage(&percent));
	status->batteryPercent = isCharged ? (int)percent : NX_STATUS_UNKNOWN;

	status->isDocked = appletGetOperationMode() == AppletOperationMode_Console;
	status->totalMemory = (size_t)(fake_heap_end - fake_heap_start);
	status->usedMemory = mallinfo().uordblks;
}

void
NxPlatform_LockExit(void)
{
	appletLockExit();
}

void
NxPlatform_UnlockExit(void)
{
	appletUnlockExit();
}

// Not SDL_GameControllerRumble: its Switch driver sends an amplitude of 320 however weak the shake is
void
NxPlatform_SetRumble(float amplitude)
{
	static const struct {
		HidNpadIdType id;
		HidNpadStyleTag style;
	} pads[] = {
		{ HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld },
		{ HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual },
		{ HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey },
	};
	enum { NUM_PADS = sizeof(pads) / sizeof(pads[0]) };
	static HidVibrationDeviceHandle motors[NUM_PADS][MOTORS_PER_PAD];
	static bool usable[NUM_PADS];
	static bool initialised;

	if (!initialised) {
		for (int i = 0; i < NUM_PADS; i++)
			usable[i] = R_SUCCEEDED(hidInitializeVibrationDevices(motors[i], MOTORS_PER_PAD, pads[i].id, pads[i].style));
		initialised = true;
	}

	if (!(amplitude > 0.0f))
		amplitude = 0.0f;
	else if (amplitude > 1.0f)
		amplitude = 1.0f;

	HidVibrationValue values[MOTORS_PER_PAD];
	for (int i = 0; i < MOTORS_PER_PAD; i++) {
		values[i].amp_low = amplitude;
		values[i].freq_low = RUMBLE_FREQUENCY_LOW;
		values[i].amp_high = amplitude;
		values[i].freq_high = RUMBLE_FREQUENCY_HIGH;
	}

	// a pad that was put down while it shook must stop too, so 0 goes to all of them
	for (int i = 0; i < NUM_PADS; i++)
		if (usable[i] && (amplitude == 0.0f || (hidGetNpadStyleSet(pads[i].id) & pads[i].style)))
			hidSendVibrationValues(motors[i], values, MOTORS_PER_PAD);
}

bool
NxPlatform_AskText(const char *title, const char *example, char *text, size_t textSize)
{
	SwkbdConfig keyboard;
	text[0] = '\0';
	if (R_FAILED(swkbdCreate(&keyboard, 0)))
		return false;

	swkbdConfigMakePresetDefault(&keyboard);
	swkbdConfigSetHeaderText(&keyboard, title);
	swkbdConfigSetGuideText(&keyboard, example);
	swkbdConfigSetStringLenMax(&keyboard, textSize - 1);
	Result result = swkbdShow(&keyboard, text, textSize);
	swkbdClose(&keyboard);
	return R_SUCCEEDED(result) && text[0] != '\0';
}
