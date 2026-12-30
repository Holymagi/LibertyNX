#pragma once

// Text and boxes for the developer tools, measured in a screen of 1280 by 720 whatever the real one is.
// The game's own fonts are large enough to stay sharp in the dock.

#ifdef FRAME_STATS

#define DEVDRAW_WIDTH 1280.0f
#define DEVDRAW_HEIGHT 720.0f

enum eDevAlign
{
	DEVALIGN_LEFT,
	DEVALIGN_CENTRE,
	DEVALIGN_RIGHT
};

namespace DevDraw
{
	void Rect(float x, float y, float width, float height, const CRGBA &colour);
	// height is that of a line, style is one of the FONT_ values. Returns the width.
	// Boxes that are drawn later still end up behind the text, unless Flush comes first
	float Text(float x, float y, float height, int16 style, const CRGBA &colour, const char *text, eDevAlign align = DEVALIGN_LEFT);
	float TextWidth(float height, int16 style, const char *text);
	void Flush(void);
}

#endif
