#include "common.h"

#include "main.h"
#include "Lines.h"

// Even, a line takes two. librw has room for 10000 in one go
#define MAX_LINE_VERTICES 4096

static RwIm3DVertex lineVertices[MAX_LINE_VERTICES];
static int32 numLineVertices;

static void
AddVertex(float x, float y, float z, uint32 color)
{
	RwIm3DVertex *v = &lineVertices[numLineVertices++];
	RwIm3DVertexSetRGBA(v, color>>24, color>>16, color>>8, color);
	RwIm3DVertexSetPos(v, x, y, z);
}

// Only stores the line, call RenderLines after the last one and before a change of render states
void
CLines::RenderLineWithClipping(float x1, float y1, float z1, float x2, float y2, float z2, uint32 c1, uint32 c2)
{
	if(numLineVertices == MAX_LINE_VERTICES)
		RenderLines();
	AddVertex(x1, y1, z1, c1);
	AddVertex(x2, y2, z2, c2);
}

// Every RwIm3DTransform takes a new vertex buffer from the driver, however few vertices it has. The thousands
// of lines of the collision view made the driver of the Switch run out of them and crash, so they go in one
void
CLines::RenderLines(void)
{
	if(numLineVertices == 0)
		return;

	LittleTest();
	if(RwIm3DTransform(lineVertices, numLineVertices, nil, 0)){
		RwIm3DRenderPrimitive(rwPRIMTYPELINELIST);
		RwIm3DEnd();
	}
	numLineVertices = 0;
}
