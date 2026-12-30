#if defined RW_GL3 && defined LIBRW_SDL2

// The SDL2 counterpart of skel/glfw/glfw.cpp. It has no keyboard and no mouse, and asks
// platform/switch for the screen size, so for now it only serves the Switch.
#ifndef __SWITCH__
#error The SDL2 skeleton only supports the Nintendo Switch
#endif

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#include "common.h"
#include "rwcore.h"
#include "skeleton.h"
#include "platform.h"
#include "crossplatform.h"
#include "nx_platform.h"
#include "nx_gpu_buffers.h"
#include "nx_log.h"
#include "AssetCheck.h"

#include "main.h"
#include "FileMgr.h"
#include "Text.h"
#include "Pad.h"
#include "Timer.h"
#include "DMAudio.h"
#include "ControllerConfig.h"
#include "Frontend.h"
#include "IntroMovie.h"
#include "Game.h"
#include "PCSave.h"
#include "AnimViewer.h"
#include "MemoryMgr.h"
#include "FrameStats.h"
#include "DevMenu.h"

long _dwOperatingSystemVersion;
size_t _dwMemAvailPhys;
RwUInt32 gGameState;

static rw::EngineOpenParams openParams;
static psGlobalType PsGlobal;
static RwBool ForegroundApp = TRUE;
static RwChar **_VMList;

static SDL_GameController *Controllers[MAX_PADS];
static uint8 ControllerButtons[MAX_PADS][MAX_BUTTONS];

/*
 *****************************************************************************
 * librw takes the first GL profile that SDL can open a window for, and only then asks for the
 * context. A driver without that profile still gives a window, so librw would never get to the
 * GLES profiles at the end of its list. The linker sends its calls here (--wrap in
 * src/CMakeLists.txt): a window whose context is missing or too old is refused, and librw goes on
 * to the next profile.
 */
static SDL_Window *ProbedWindow;
static SDL_GLContext ProbedContext;

static bool
ContextMatchesRequest(void)
{
	static const char ES_PREFIX[] = "OpenGL ES ";

	int profile, wantedMajor, wantedMinor;
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &wantedMajor);
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &wantedMinor);

	// librw loads the GL functions later
	PFNGLGETSTRINGPROC getString = (PFNGLGETSTRINGPROC)SDL_GL_GetProcAddress("glGetString");
	const char *version = getString ? (const char*)getString(GL_VERSION) : nil;
	if (version == nil)
		return false;

	bool isES = strncmp(version, ES_PREFIX, sizeof(ES_PREFIX) - 1) == 0;
	const char *number = isES ? version + sizeof(ES_PREFIX) - 1 : version;
	int major, minor;
	if (sscanf(number, "%d.%d", &major, &minor) != 2)
		return false;

	bool matches = isES == (profile == SDL_GL_CONTEXT_PROFILE_ES) &&
		(major > wantedMajor || (major == wantedMajor && minor >= wantedMinor));
	printf("GL %d.%d%s asked for, got \"%s\" on \"%s\": %s\n", wantedMajor, wantedMinor,
		profile == SDL_GL_CONTEXT_PROFILE_ES ? " ES" : "", version, (const char*)getString(GL_RENDERER),
		matches ? "taken" : "refused");
	return matches;
}

// librw goes on without a window when no profile is left, and crashes at its first GL call
static void
ExitWithoutGL(void)
{
	SDL_Quit();
	NxLog_Close();
	NxPlatform_ShowFatalError("The renderer could not start: no usable OpenGL context.\n"
		"  libertynx.log says more.");
	NxPlatform_UnlockExit();
	exit(0);
}

static SDL_Window *
RefuseProfile(void)
{
	int profile, major;
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
	SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
	if (profile == SDL_GL_CONTEXT_PROFILE_ES && major == 2) // the last one in librw's list
		ExitWithoutGL();
	return nil;
}

extern "C" {
SDL_Window *__real_SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags);
SDL_GLContext __real_SDL_GL_CreateContext(SDL_Window *window);

SDL_Window *
__wrap_SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags)
{
	SDL_Window *window = __real_SDL_CreateWindow(title, x, y, w, h, flags);
	if (!(flags & SDL_WINDOW_OPENGL))
		return window;
	if (window == nil) {
		printf("No %dx%d window: %s\n", w, h, SDL_GetError());
		return RefuseProfile();
	}

	SDL_GLContext context = __real_SDL_GL_CreateContext(window);
	if (context && ContextMatchesRequest()) {
		ProbedWindow = window;
		ProbedContext = context;
		return window;
	}

	if (context)
		SDL_GL_DeleteContext(context);
	else
		printf("No GL context: %s\n", SDL_GetError());
	SDL_DestroyWindow(window);
	return RefuseProfile();
}

SDL_GLContext
__wrap_SDL_GL_CreateContext(SDL_Window *window)
{
	if (ProbedContext == nil || window != ProbedWindow)
		return __real_SDL_GL_CreateContext(window);

	SDL_GLContext context = ProbedContext;
	ProbedWindow = nil;
	ProbedContext = nil;
	return context;
}

// OpenAL opens SDL's device at 44100 Hz whatever rate the game asks for. The console itself runs at
// 48000 Hz, and would resample the finished mix once more.
SDL_AudioDeviceID __real_SDL_OpenAudioDevice(const char *device, int isCapture, const SDL_AudioSpec *desired,
	SDL_AudioSpec *obtained, int allowedChanges);

SDL_AudioDeviceID
__wrap_SDL_OpenAudioDevice(const char *device, int isCapture, const SDL_AudioSpec *desired, SDL_AudioSpec *obtained,
	int allowedChanges)
{
	static const int CONSOLE_RATE = 48000;
	SDL_AudioSpec spec = *desired;
	if (allowedChanges & SDL_AUDIO_ALLOW_FREQUENCY_CHANGE)
		spec.freq = CONSOLE_RATE;
	return __real_SDL_OpenAudioDevice(device, isCapture, &spec, obtained, allowedChanges);
}
}

/*
 *****************************************************************************
 */
void _psCreateFolder(const char *path)
{
	if (mkdir(path, 0755) != 0 && errno != EEXIST)
		printf("Couldn't create the folder %s: %s\n", path, strerror(errno));
}

const char *_psGetUserFilesFolder()
{
	static const char USER_FILES[] = "userfiles";
	_psCreateFolder(USER_FILES);
	return USER_FILES;
}

/*
 *****************************************************************************
 */
RwBool
psCameraBeginUpdate(RwCamera *camera)
{
	if (!RwCameraBeginUpdate(camera)) {
		ForegroundApp = FALSE;
		RsEventHandler(rsACTIVATE, (void *)FALSE);
		return FALSE;
	}

	return TRUE;
}

void
psCameraShowRaster(RwCamera *camera)
{
	RwCameraShowRaster(camera, PSGLOBAL(window), CMenuManager::m_PrefsVsync ? rwRASTERFLIPWAITVSYNC : rwRASTERFLIPDONTWAIT);
}

RwImage *
psGrabScreen(RwCamera *camera)
{
	rw::Image *image = RwCameraGetRaster(camera)->toImage();
	if (image)
		image->removeMask();
	return image;
}

double
psTimer(void)
{
	return SDL_GetPerformanceCounter() * 1000.0 / SDL_GetPerformanceFrequency();
}

void
psMouseSetPos(RwV2d *pos)
{
	PSGLOBAL(lastMousePos) = *pos;
}

RwMemoryFunctions*
psGetMemoryFunctions(void)
{
#ifdef USE_CUSTOM_ALLOCATOR
	return &memFuncs;
#else
	return nil;
#endif
}

RwBool
psInstallFileSystem(void)
{
	return TRUE;
}

RwBool
psNativeTextureSupport(void)
{
	return TRUE;
}

/*
 *****************************************************************************
 */
RwBool
psInitialize(void)
{
	RsGlobal.ps = &PsGlobal;

	PsGlobal.lastMousePos.x = PsGlobal.lastMousePos.y = 0.0f;
	PsGlobal.fullScreen = FALSE;
	PsGlobal.cursorIsInWindow = false;
	PsGlobal.joy1id = -1;
	PsGlobal.joy2id = -1;

	CFileMgr::Initialise();
	C_PcSave::SetSaveDirectory(_psGetUserFilesFolder());
	InitialiseLanguage();

	gGameState = GS_START_UP;
	TRACE("gGameState = GS_START_UP");

	_dwOperatingSystemVersion = OS_WINXP; // To fool other classes

	FrontEndMenuManager.LoadSettings();

	_dwMemAvailPhys = NxPlatform_GetFreeMemory();
	debug("Available memory %zu\n", _dwMemAvailPhys);

	TheText.Unload();

	return TRUE;
}

void
psTerminate(void)
{
}

/*
 *****************************************************************************
 * Video modes
 */
RwInt32 _psGetNumVideModes()
{
	return RwEngineGetNumVideoModes();
}

RwBool _psFreeVideoModeList()
{
	if (_VMList == nil)
		return TRUE;

	for (RwInt32 i = 0; i < _psGetNumVideModes(); i++)
		RwFree(_VMList[i]);

	RwFree(_VMList);
	_VMList = nil;

	return TRUE;
}

RwChar **_psGetVideoModeList()
{
	if (_VMList != nil)
		return _VMList;

	RwInt32 numModes = RwEngineGetNumVideoModes();
	_VMList = (RwChar **)RwCalloc(numModes, sizeof(RwChar*));

	for (RwInt32 i = 0; i < numModes; i++) {
		RwVideoMode vm;
		RwEngineGetVideoModeInfo(&vm, i);

		if (vm.flags & rwVIDEOMODEEXCLUSIVE) {
			_VMList[i] = (RwChar*)RwCalloc(100, sizeof(RwChar));
			rwsprintf(_VMList[i], "%d X %d X %d", vm.width, vm.height, vm.depth);
		} else
			_VMList[i] = nil;
	}

	return _VMList;
}

void _psSelectScreenVM(RwInt32 videoMode)
{
	RwTexDictionarySetCurrent(nil);

	FrontEndMenuManager.UnloadTextures();

	if (!_psSetVideoMode(0, videoMode)) {
		RsGlobal.quit = TRUE;

		printf("ERROR: Failed to select new screen resolution\n");
	} else
		FrontEndMenuManager.LoadAllTextures();
}

RwBool IsForegroundApp()
{
	return !!ForegroundApp;
}

static void
SetScreenSize(int width, int height)
{
	RsGlobal.maximumWidth = width;
	RsGlobal.maximumHeight = height;
	FrontEndMenuManager.m_nPrefsWidth = width;
	FrontEndMenuManager.m_nPrefsHeight = height;
}

// The dock decides the size of the screen, not the settings. The mode must not be an exclusive one:
// SDL doesn't resize a fullscreen window when the console enters or leaves the dock.
// librw's SDL2 device knows no subsystems and says there are 0, so don't ask it for them.
RwBool
psSelectDevice()
{
	RwInt32 windowMode = -1;
	RwInt32 listedMode = 0;

	for (RwInt32 i = 0; i < RwEngineGetNumVideoModes(); i++) {
		RwVideoMode vm;
		RwEngineGetVideoModeInfo(&vm, i);

		if (!(vm.flags & rwVIDEOMODEEXCLUSIVE)) {
			windowMode = i;
			FrontEndMenuManager.m_nPrefsDepth = vm.depth;
		} else if (listedMode == 0 || (vm.width == openParams.width && vm.height == openParams.height))
			listedMode = i;
	}

	if (windowMode < 0 || !RwEngineSetVideoMode(windowMode)) {
		printf("WARNING: Cannot find a windowed video mode, selecting device cancelled\n");
		return FALSE;
	}

	// the menu can only name the modes in _psGetVideoModeList, which leaves the windowed one out
	FrontEndMenuManager.m_nPrefsVideoMode = listedMode;
	FrontEndMenuManager.m_nDisplayVideoMode = listedMode;
	FrontEndMenuManager.m_nPrefsSubsystem = 0;
	FrontEndMenuManager.m_nPrefsWindowed = 1;
	FrontEndMenuManager.m_nSelectedScreenMode = 1;
	FrontEndMenuManager.m_nCurrOption = 0;

	SetScreenSize(openParams.width, openParams.height);
	RsGlobal.width = openParams.width;
	RsGlobal.height = openParams.height;
	PSGLOBAL(fullScreen) = FALSE;

	return TRUE;
}

static bool
InitialiseRenderWare(void)
{
	// librw opens the window with the size it is given here
	NxPlatform_GetScreenSize(&openParams.width, &openParams.height);
	openParams.windowtitle = RsGlobal.appName;
	openParams.window = &PSGLOBAL(window);
	openParams.fullscreen = FALSE;

	if (RsEventHandler(rsRWINITIALIZE, &openParams) == rsEVENTERROR)
		return false;

	CFrameStats::TimeGLCalls();
	return true;
}

static void
TerminateRenderWare(void)
{
	NxGpuBuffers_EmptyPool();
	RsEventHandler(rsRWTERMINATE, nil);
}

static void
ResizeCamera(void)
{
	RwRect r;

	r.x = 0;
	r.y = 0;
	r.w = RsGlobal.maximumWidth;
	r.h = RsGlobal.maximumHeight;

	RsEventHandler(rsCAMERASIZE, &r);
}

// SDL changes the size of the window as soon as it sees the console enter or leave the dock, and
// librw takes the viewport from the window. So the camera has to follow before anything else is
// drawn. The main loop calls this right after reading the events, never in the middle of a frame.
static void
FollowScreenSize(void)
{
	int width, height, windowWidth, windowHeight;
	NxPlatform_GetScreenSize(&width, &height);
	SDL_GetWindowSize(PSGLOBAL(window), &windowWidth, &windowHeight);

	// SDL misses a change that came before it had a window
	if (windowWidth != width || windowHeight != height)
		SDL_SetWindowSize(PSGLOBAL(window), width, height);

	if (RsGlobal.maximumWidth != width || RsGlobal.maximumHeight != height) {
		SetScreenSize(width, height);
		ResizeCamera();
	}
}

void psPostRWinit(void)
{
	_InputInitialiseJoys();
	_InputInitialiseMouse();

	// Make sure all buttons are released
	CPad::GetPad(0)->Clear(true);
	CPad::GetPad(1)->Clear(true);
}

// there is only the one mode that psSelectDevice picks, but MSAA needs a new window
RwBool _psSetVideoMode(RwInt32, RwInt32)
{
	TerminateRenderWare();

	if (!InitialiseRenderWare())
		return FALSE;

	ResizeCamera();

	psPostRWinit();

	return TRUE;
}

/*
 *****************************************************************************
 */
void InitialiseLanguage()
{
	// the console gives no locale to go by, so the game starts in American like it does on an unknown one
#ifdef NASTY_GAME
	CGame::nastyGame = true;
	CMenuManager::m_PrefsAllowNastyGame = true;
	CGame::noProstitutes = false;
#endif

	CMenuManager::OS_Language = LANG_OTHER;
	CMenuManager::m_PrefsLanguage = CMenuManager::LANGUAGE_AMERICAN;

	TheText.Unload();
	TheText.Load();
}

void HandleExit()
{
	// the main loop reads the quit event
}

/*
 *****************************************************************************
 * Pads
 */
static RwInt8 &
JoyId(RwInt32 padID)
{
	return padID == 0 ? PSGLOBAL(joy1id) : PSGLOBAL(joy2id);
}

static void
ConnectController(int deviceIndex)
{
	if (!SDL_IsGameController(deviceIndex))
		return;

	SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(deviceIndex);
	for (RwInt32 padID = 0; padID < MAX_PADS; padID++)
		if (Controllers[padID] && JoyId(padID) == id)
			return;

	for (RwInt32 padID = 0; padID < MAX_PADS; padID++) {
		if (Controllers[padID])
			continue;

		Controllers[padID] = SDL_GameControllerOpen(deviceIndex);
		if (Controllers[padID] == nil) {
			printf("Couldn't open pad %d: %s\n", deviceIndex, SDL_GetError());
			return;
		}
		JoyId(padID) = id;
		if (padID == 0)
			ControlsManager.InitDefaultControlConfigJoyPad(GetPadButtonCount(padID));
		return;
	}
}

static void
DisconnectController(SDL_JoystickID id)
{
	for (RwInt32 padID = 0; padID < MAX_PADS; padID++) {
		if (Controllers[padID] && JoyId(padID) == id) {
			SDL_GameControllerClose(Controllers[padID]);
			Controllers[padID] = nil;
			JoyId(padID) = -1;
			CPad::GetPad(padID)->Clear(true);
		}
	}
}

void _InputInitialiseJoys()
{
	// this sets up the pads through libnx, a second time does nothing
	if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
		printf("Couldn't initialise the pads: %s\n", SDL_GetError());
		return;
	}

	for (int i = 0; i < SDL_NumJoysticks(); i++)
		ConnectController(i);
}

long _InputInitialiseMouse()
{
	return 0;
}

// there is no keyboard, so shift is never down
void
_InputTranslateShiftKeyUpDown(RsKeyCodes *rs)
{
	RsKeyboardEventHandler(rsKEYUP, &(*rs = rsLSHIFT));
	RsKeyboardEventHandler(rsKEYUP, &(*rs = rsRSHIFT));
}

int GetPadButtonCount(RwInt32 padID)
{
	if (Controllers[padID] == nil)
		return 0;

	return SDL_JoystickNumButtons(SDL_GameControllerGetJoystick(Controllers[padID]));
}

// SDL names the buttons by their place on an Xbox pad, which is how the game wants them too: its
// mapping for the Switch already has the B button as A. The swap in crossplatform.h is only for GLFW.
static CStandardPadState
StandardPadFromSDL(SDL_GameController *controller)
{
#define BUTTON(name) (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_##name) != 0)
#define AXIS(name) ((float)SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_##name) / SDL_JOYSTICK_AXIS_MAX)
	CStandardPadState standard;
	standard.A = BUTTON(A);
	standard.B = BUTTON(B);
	standard.X = BUTTON(X);
	standard.Y = BUTTON(Y);
	standard.LeftBumper = BUTTON(LEFTSHOULDER);
	standard.RightBumper = BUTTON(RIGHTSHOULDER);
	standard.Back = BUTTON(BACK);
	standard.Start = BUTTON(START);
	standard.LeftThumb = BUTTON(LEFTSTICK);
	standard.RightThumb = BUTTON(RIGHTSTICK);
	standard.DPadUp = BUTTON(DPAD_UP);
	standard.DPadDown = BUTTON(DPAD_DOWN);
	standard.DPadLeft = BUTTON(DPAD_LEFT);
	standard.DPadRight = BUTTON(DPAD_RIGHT);
	standard.LeftTrigger = AXIS(TRIGGERLEFT);
	standard.RightTrigger = AXIS(TRIGGERRIGHT);
	standard.LeftX = AXIS(LEFTX);
	standard.LeftY = AXIS(LEFTY);
	standard.RightX = AXIS(RIGHTX);
	standard.RightY = AXIS(RIGHTY);
	return standard;
#undef BUTTON
#undef AXIS
}

#ifdef DEV_MENU
// the number of a button on the joystick below the controller, or -1
static int
JoystickButton(SDL_GameController *controller, SDL_GameControllerButton button)
{
	SDL_GameControllerButtonBind bind = SDL_GameControllerGetBindForButton(controller, button);
	return bind.bindType == SDL_CONTROLLER_BINDTYPE_BUTTON ? bind.value.button : -1;
}
#endif

void CapturePad(RwInt32 padID)
{
	SDL_GameController *controller = Controllers[padID];
	if (controller == nil)
		return;

	SDL_Joystick *joystick = SDL_GameControllerGetJoystick(controller);
	int numButtons = Min(SDL_JoystickNumButtons(joystick), MAX_BUTTONS);
	for (int i = 0; i < numButtons; i++)
		ControllerButtons[padID][i] = SDL_JoystickGetButton(joystick, i);
	CStandardPadState pad = StandardPadFromSDL(controller);
#ifdef DEV_MENU
	if (padID == 0)
		CDevMenu::FilterPad(pad, ControllerButtons[padID], numButtons, JoystickButton(controller, SDL_CONTROLLER_BUTTON_LEFTSTICK),
			JoystickButton(controller, SDL_CONTROLLER_BUTTON_RIGHTSTICK));
#endif

	if (!ControlsManager.m_bFirstCapture)
		ControlsManager.m_OldState = ControlsManager.m_NewState;

	ControlsManager.m_NewState.buttons = ControllerButtons[padID];
	ControlsManager.m_NewState.numButtons = numButtons;
	ControlsManager.m_NewState.id = JoyId(padID);
	ControlsManager.m_NewState.isGamepad = true;

	if (ControlsManager.m_bFirstCapture) {
		ControlsManager.m_OldState = ControlsManager.m_NewState;
		ControlsManager.m_bFirstCapture = false;
	}

	CPad::GetPad(CPad::m_bMapPadOneToPadTwo ? 1 : padID)->AffectFromStandardPad(pad);
}

// The motors keep going until they are told to stop. So the shake only lives while the game itself
// runs, and everything else, such as the menu, a cutscene that starts or a lost pad, ends it.
static void
UpdateRumble(void)
{
	static float sentAmplitude;
	static uint32 lastTime;

	uint32 now = SDL_GetTicks();
	uint32 elapsed = now - lastTime;
	lastTime = now;

	CPad *pad = CPad::GetPad(0);
	bool canShake = CMenuManager::m_PrefsUseVibration && Controllers[0] && ForegroundApp && !RsGlobal.quit &&
		gGameState == GS_PLAYING_GAME && !FrontEndMenuManager.m_bMenuActive && !FrontEndMenuManager.m_bWantToRestart &&
		!CTimer::GetIsPaused();
	if (!canShake)
		pad->StopShaking(0);

	float amplitude = pad->ShakeDur > 0 ? pad->ShakeFreq / 255.0f : 0.0f;
	if (amplitude != sentAmplitude) {
		NxPlatform_SetRumble(amplitude);
		sentAmplitude = amplitude;
	}

	pad->ShakeDur = (uint32)Max(pad->ShakeDur, 0) > elapsed ? pad->ShakeDur - elapsed : 0;
}

/*
 *****************************************************************************
 */
static void
ReadEvents(void)
{
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		switch (event.type) {
			case SDL_QUIT:
				RsGlobal.quit = TRUE;
				return;

			case SDL_CONTROLLERDEVICEADDED:
				ConnectController(event.cdevice.which);
				break;

			case SDL_CONTROLLERDEVICEREMOVED:
				DisconnectController(event.cdevice.which);
				break;
		}
	}
}

static void
LoadControllerSettings(void)
{
	// At this point InitDefaultControlConfigJoyPad must have set all bindings to default and ms_padButtonsInited to number of detected buttons.
	// We will load stored bindings below, but let's cache ms_padButtonsInited before LoadINIControllerSettings and LoadSettings clears it,
	// so we can add new joy bindings **on top of** stored bindings.
	int connectedPadButtons = ControlsManager.ms_padButtonsInited;

	CFileMgr::SetDirMyDocuments();
	int32 gta3set = CFileMgr::OpenFile("gta3.set", "r");
	if (gta3set) {
		ControlsManager.LoadSettings(gta3set);
		CFileMgr::CloseFile(gta3set);
	}
	CFileMgr::SetDir("");

	LoadINIControllerSettings();
	if (connectedPadButtons != 0)
		ControlsManager.InitDefaultControlConfigJoyPad(connectedPadButtons); // add (connected-saved) amount of new button assignments on top of ours

	// these have 2 purposes: creating .ini at the start, and adding newly introduced settings to old .ini at the start
	SaveINISettings();
	SaveINIControllerSettings();
}

static void
RunGameState(void)
{
	switch (gGameState) {
		case GS_START_UP:
			gGameState = CIntroMovie::FirstState();
			break;

		case GS_INIT_LOGO_MPEG:
		case GS_LOGO_MPEG:
		case GS_INIT_INTRO_MPEG:
		case GS_INTRO_MPEG:
			CIntroMovie::RunState();
			break;

		case GS_INIT_ONCE:
			LoadingScreen(nil, nil, "loadsc0");
			if (!CGame::InitialiseOnceAfterRW())
				RsGlobal.quit = TRUE;
			gGameState = GS_INIT_FRONTEND;
			TRACE("gGameState = GS_INIT_FRONTEND;");
			break;

		case GS_INIT_FRONTEND:
			LoadingScreen(nil, nil, "loadsc0");
			FrontEndMenuManager.m_bGameNotLoaded = true;
			CMenuManager::m_bStartUpFrontEndRequested = true;
			gGameState = GS_FRONTEND;
			TRACE("gGameState = GS_FRONTEND;");
			break;

		case GS_FRONTEND:
			RsEventHandler(rsFRONTENDIDLE, nil);

			if (!FrontEndMenuManager.m_bMenuActive || FrontEndMenuManager.m_bWantToLoad) {
				gGameState = GS_INIT_PLAYING_GAME;
				TRACE("gGameState = GS_INIT_PLAYING_GAME;");
			}

			if (FrontEndMenuManager.m_bWantToLoad) {
				InitialiseGame();
				FrontEndMenuManager.m_bGameNotLoaded = false;
				gGameState = GS_PLAYING_GAME;
				TRACE("gGameState = GS_PLAYING_GAME;");
			}
			break;

		case GS_INIT_PLAYING_GAME:
			InitialiseGame();
			FrontEndMenuManager.m_bGameNotLoaded = false;
			gGameState = GS_PLAYING_GAME;
			TRACE("gGameState = GS_PLAYING_GAME;");
			break;

		case GS_PLAYING_GAME:
		{
			// at the logical frame rate each rendered frame is one logical frame, so wait for
			// one instead of for a fixed time, or the two drift and a frame gets none or two
			float ms = (float)CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond();
			int32 frameLimit = CMenuManager::GetFrameLimit();
			if (frameLimit == 0 || (frameLimit == LOGICAL_FRAME_RATE ? CTimer::IsLogicalFrameDue(ms) : (1000.0f / (float)frameLimit) < ms))
				RsEventHandler(rsIDLE, (void *)TRUE);
			break;
		}
	}
}

int
main(int argc, char *argv[])
{
	RwV2d pos;
	RwInt32 i;

	// before anything else: an applet doesn't have the memory for the game
	if (!NxPlatform_IsApplication()) {
		NxPlatform_ShowFatalError("Applet Mode is not supported: it has too little memory.\n"
			"  Hold R while you start an installed game, then open LibertyNX.");
		return 0;
	}
	NxPlatform_LockExit();

	GoToGameFolder();
	NxLog_Open("libertynx.log", "libertynx.previous.log");

	static char missingFiles[1024];
	if (!FindGameFiles(missingFiles, sizeof(missingFiles))) {
		NxLog_Close();
		static char message[1280];
		snprintf(message, sizeof(message), "Files of the PC version of GTA III are missing in\n"
			"  sdmc:/switch/LibertyNX:\n\n%s", missingFiles);
		NxPlatform_ShowFatalError(message);
		NxPlatform_UnlockExit();
		return 0;
	}
	NxPlatform_StartStatus();

#ifdef USE_CUSTOM_ALLOCATOR
	InitMemoryMgr();
#endif

	/*
	 * Initialize the platform independent data.
	 * This will in turn initialize the platform specific data...
	 */
	if (RsEventHandler(rsINITIALIZE, nil) == rsEVENTERROR)
		return 0;

	for (i = 1; i < argc; i++)
		RsEventHandler(rsPREINITCOMMANDLINE, argv[i]);

	ControlsManager.MakeControllerActionsBlank();
	ControlsManager.InitDefaultControlConfiguration();

	/*
	 * Initialize the 3D (RenderWare) components of the app...
	 */
	if (!InitialiseRenderWare()) {
		RsEventHandler(rsTERMINATE, nil);
		ExitWithoutGL();
	}

	psPostRWinit();

	ControlsManager.InitDefaultControlConfigMouse(MousePointerStateHelper.GetMouseSetUp());

	/*
	 * Parse command line parameters (except program name) one at
	 * a time AFTER RenderWare initialization...
	 */
	for (i = 1; i < argc; i++)
		RsEventHandler(rsCOMMANDLINE, argv[i]);

	/*
	 * Force a camera resize event...
	 */
	ResizeCamera();

	LoadControllerSettings();

	while (TRUE) {
		/*
		* Set the initial mouse position...
		*/
		pos.x = RsGlobal.maximumWidth * 0.5f;
		pos.y = RsGlobal.maximumHeight * 0.5f;
		RsMouseSetPos(&pos);

#ifndef MASTER
		if (gbModelViewer) {
			// This is TheModelViewer in LCS, but not compiled on III Mobile.
			LoadingScreen("Loading the ModelViewer", NULL, GetRandomSplashScreen());
			CAnimViewer::Initialise();
			CTimer::Update();
			FrontEndMenuManager.m_bGameNotLoaded = false;
		}
#endif

		/*
		* Enter the message processing loop...
		*/
		while (!RsGlobal.quit && !FrontEndMenuManager.m_bWantToRestart) {
			ReadEvents();
			if (RsGlobal.quit)
				break;
			FollowScreenSize();

#ifndef MASTER
			if (gbModelViewer) {
				// This is TheModelViewerCore in LCS, but TheModelViewer on other state-machine III-VCs.
				TheModelViewer();
			} else
#endif
			if (ForegroundApp) {
				RunGameState();
			} else if (RwCameraBeginUpdate(Scene.camera)) {
				RwCameraEndUpdate(Scene.camera);
				ForegroundApp = TRUE;
				RsEventHandler(rsACTIVATE, (void *)TRUE);
			}
			UpdateRumble();
		}

		UpdateRumble();
		CIntroMovie::Close();
		FrontEndMenuManager.UnloadTextures();
		if (!FrontEndMenuManager.m_bWantToRestart)
			break;

		CPad::ResetCheats();
		CPad::StopPadsShaking();

		DMAudio.ChangeMusicMode(MUSICMODE_DISABLE);

		CTimer::Stop();

		if (FrontEndMenuManager.m_bWantToLoad) {
			CGame::ShutDownForRestart();
			CGame::InitialiseWhenRestarting();
			DMAudio.ChangeMusicMode(MUSICMODE_GAME);
			LoadSplash(GetLevelSplashScreen(CGame::currLevel));
			FrontEndMenuManager.m_bWantToLoad = false;
		} else {
#ifndef MASTER
			if (gbModelViewer)
				CAnimViewer::Shutdown();
			else
#endif
			if (gGameState == GS_PLAYING_GAME)
				CGame::ShutDown();

			CTimer::Stop();

			if (FrontEndMenuManager.m_bFirstTime == true) {
				gGameState = GS_INIT_FRONTEND;
				TRACE("gGameState = GS_INIT_FRONTEND;");
			} else {
				gGameState = GS_INIT_PLAYING_GAME;
				TRACE("gGameState = GS_INIT_PLAYING_GAME;");
			}
		}

		FrontEndMenuManager.m_bFirstTime = false;
		FrontEndMenuManager.m_bWantToRestart = false;
	}

#ifndef MASTER
	if (gbModelViewer)
		CAnimViewer::Shutdown();
	else
#endif
	if (gGameState == GS_PLAYING_GAME)
		CGame::ShutDown();

	DMAudio.Terminate();

	_psFreeVideoModeList();

	/*
	 * Tidy up the 3D (RenderWare) components of the application...
	 */
	TerminateRenderWare();

	/*
	 * Free the platform dependent data...
	 */
	RsEventHandler(rsTERMINATE, nil);

	for (i = 0; i < MAX_PADS; i++)
		if (Controllers[i])
			SDL_GameControllerClose(Controllers[i]);
	SDL_Quit();

	CFrameStats::LogSession();
	printf("Clean exit\n");
	NxLog_Close();
	NxPlatform_UnlockExit();

	return 0;
}

#endif
