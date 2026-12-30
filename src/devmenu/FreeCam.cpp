#include "common.h"

#ifdef DEV_MENU

#include "nx_platform.h"

#include "FreeCam.h"
#include "DevMenu.h"
#include "Camera.h"
#include "Pad.h"

#define STICK_DEADZONE 0.15f
#define TURN_SPEED DEGTORAD(110.0f)
#define MAX_PITCH DEGTORAD(88.0f)
#define FAST 5.0f
#define SLOW 0.2f
#define MAX_STEP_SECONDS 0.1f
// the map ends there, and streaming has no sectors beyond it
#define MAX_X 1950.0f
#define MAX_Y 1950.0f
#define MIN_Z -20.0f
#define MAX_Z 500.0f

float CFreeCam::ms_speed = 20.0f;
float CFreeCam::ms_fov = 70.0f;

static bool isOn;
static CVector position;
static float heading;
static float pitch;
static CStandardPadState input;
static double lastTime;

bool CFreeCam::IsOn(void) { return isOn; }
const CVector &CFreeCam::GetPosition(void) { return position; }

void
CFreeCam::TurnOn(void)
{
	CVector front = TheCamera.GetForward();
	position = TheCamera.GetPosition();
	heading = Atan2(front.y, front.x);
	pitch = Asin(Clamp(front.z, -1.0f, 1.0f));
	memset(&input, 0, sizeof(input));
	lastTime = NxPlatform_GetTime();
	isOn = true;
}

void
CFreeCam::TurnOff(void)
{
	isOn = false;
}

void
CFreeCam::SetInput(const CStandardPadState &pad)
{
	input = pad;
	if (pad.A) {	// B on a Switch pad
		TurnOff();
		CDevMenu::SetMessage("Free camera off");
	}
}

static float
WithoutDeadzone(float axis)
{
	float size = Abs(axis);
	if (size < STICK_DEADZONE)
		return 0.0f;
	return (axis < 0.0f ? -1.0f : 1.0f) * (size - STICK_DEADZONE) / (1.0f - STICK_DEADZONE);
}

void
CFreeCam::Process(CVector &source, CVector &front, CVector &up, float &fov)
{
	double now = NxPlatform_GetTime();
	float seconds = Min((float)(now - lastTime) / 1000.0f, MAX_STEP_SECONDS);
	lastTime = now;

	float turn = TURN_SPEED * seconds * ms_fov / 70.0f;
	heading -= WithoutDeadzone(input.RightX) * turn;
	pitch = Clamp(pitch - WithoutDeadzone(input.RightY) * turn, -MAX_PITCH, MAX_PITCH);

	front = CVector(Cos(pitch) * Cos(heading), Cos(pitch) * Sin(heading), Sin(pitch));
	CVector right(Sin(heading), -Cos(heading), 0.0f);
	up = CrossProduct(right, front);

	float distance = ms_speed * seconds * (input.RightBumper ? FAST : 1.0f) * (input.LeftBumper ? SLOW : 1.0f);
	position += front * (-WithoutDeadzone(input.LeftY) * distance);
	position += right * (WithoutDeadzone(input.LeftX) * distance);
	position.z += (input.RightTrigger - input.LeftTrigger) * distance;
	position.x = Clamp(position.x, -MAX_X, MAX_X);
	position.y = Clamp(position.y, -MAX_Y, MAX_Y);
	position.z = Clamp(position.z, MIN_Z, MAX_Z);

	source = position;
	fov = ms_fov;
}

#endif
