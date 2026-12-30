#pragma once

// A camera that flies on its own. The game goes on, but the pad moves the camera instead of the player

#ifdef DEV_MENU

class CStandardPadState;

class CFreeCam
{
public:
	static float ms_speed;	// metres per second
	static float ms_fov;

	static bool IsOn(void);
	static void TurnOn(void);
	static void TurnOff(void);
	static const CVector &GetPosition(void);

	static void SetInput(const CStandardPadState &pad);
	// moves on by one rendered frame and puts the camera there
	static void Process(CVector &source, CVector &front, CVector &up, float &fov);
};

#endif
