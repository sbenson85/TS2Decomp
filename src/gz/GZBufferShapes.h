#pragma once
#include "gz/GZScanConvert.h"

#include <cstdint>
#include <vector>

class cIGZBuffer;

// Filled ellipses and circle outlines drawn into a 2D buffer (RVAs 1.18.0.187; docs/subsystems/ui-game.md,
// "cGZWinFileBrowser"). The file browser's CD drive icon is drawn with them: a disc in a black ring.

// 0x9ce840: the pixel rows of the ellipse in the rectangle (right and bottom exclusive), as GZScanConvertPolygon gives a
// polygon's: `spans` is cleared, then gets each row that covers a pixel's centre.
void ScanConvertEllipse(std::vector<PolygonSpan> *spans, float left, float top, float right, float bottom);

// 0x9ce080: fills the spans, cut to the buffer's bounds, in a native colour. Locks the buffer for it; nothing is drawn when
// that fails. The spans go down the buffer row by row.
void FillSpans(const std::vector<PolygonSpan> &spans, cIGZBuffer *buffer, uint32_t color);

// 0x9ce250: a filled ellipse in a native colour; right and bottom are the last column and row it touches.
void FillEllipse(cIGZBuffer *buffer, int32_t left, int32_t top, int32_t right, int32_t bottom, uint32_t color);

// 0x92cdb0: the outline of a circle, `thickness` pixels wide inwards, in a buffer of 16-bit pixels that the caller has
// locked. The circle is as high as it is wide: `bottom` is not used. A thickness of the radius or more fills the circle.
// False when nothing is drawn: no thickness, right before left, or an edge more than 0x1000 pixels from the origin.
bool DrawCircle(cIGZBuffer *buffer, int32_t left, int32_t top, int32_t right, int32_t bottom, uint32_t color,
                uint32_t thickness);

// The hooks' entry points of the two that take the spans in ecx.
struct GZBufferShapesAdapters {
    static void __fastcall ScanConvertEllipse(std::vector<PolygonSpan> *spans, void *, float left, float top, float right,
                                              float bottom);
    static void __fastcall FillSpans(const std::vector<PolygonSpan> *spans, void *, cIGZBuffer *buffer, uint32_t color);
};
