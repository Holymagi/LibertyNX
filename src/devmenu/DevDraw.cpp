#include "common.h"

#ifdef FRAME_STATS

#include "DevDraw.h"
#include "Font.h"
#include "Sprite2d.h"

// a font cell is 32 wide and 20 high at a scale of 1
#define FONT_CELL_HEIGHT 20.0f
#define FONT_WIDTH_RATIO 0.5f

static float
Scale(void)
{
	return Min(SCREEN_WIDTH / DEVDRAW_WIDTH, SCREEN_HEIGHT / DEVDRAW_HEIGHT);
}

static void
SetFont(float height, int16 style)
{
	float scale = height * Scale() / FONT_CELL_HEIGHT;
	CFont::SetFontStyle(style);
	CFont::SetScale(scale * FONT_WIDTH_RATIO, scale);
	CFont::SetPropOn();
	CFont::SetSlant(0.0f);
}

static wchar
FontCharacter(char c)
{
	return (c < ' ' ? ' ' : c) - ' ';
}

// The game leaves a wide gap after these two, and the tools use them between words and numbers
static float
CharacterAdvance(char c)
{
	return CFont::GetCharacterSize(FontCharacter(c)) * (c == '/' || c == '+' ? 0.6f : 1.0f);
}

void
DevDraw::Rect(float x, float y, float width, float height, const CRGBA &colour)
{
	float scale = Scale();
	CSprite2d::DrawRect(CRect(Floor(x * scale), Floor(y * scale), Floor((x + width) * scale), Floor((y + height) * scale)), colour);
}

float
DevDraw::TextWidth(float height, int16 style, const char *text)
{
	SetFont(height, style);
	float width = 0.0f;
	for (; *text; text++)
		width += CharacterAdvance(*text);
	return width / Scale();
}

float
DevDraw::Text(float x, float y, float height, int16 style, const CRGBA &colour, const char *text, eDevAlign align)
{
	float width = TextWidth(height, style, text);
	if (align == DEVALIGN_CENTRE)
		x -= width / 2.0f;
	else if (align == DEVALIGN_RIGHT)
		x -= width;

	float scale = Scale();
	float screenX = Floor(x * scale);
	float screenY = Floor(y * scale);
	CFont::SetColor(CRGBA(colour.r, colour.g, colour.b, colour.a));
	CFont::SetDropColor(CRGBA(0, 0, 0, colour.a));
	CFont::SetDropShadowPosition(1);
	for (; *text; text++) {
		CFont::PrintChar(screenX, screenY, FontCharacter(*text));
		screenX += CharacterAdvance(*text);
	}
	return width;
}

void
DevDraw::Flush(void)
{
	CFont::DrawFonts();
	CFont::SetDropShadowPosition(0);
}

#endif
