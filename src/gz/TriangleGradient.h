#pragma once
#include <cstdint>

class cIGZDrawContext;

// 0x92f060 (cdecl): sets the draw context's gradient to the one that has the triangle's three ARGB colours at its three
// (x, y) corners. A triangle with next to no area gets its first corner's colour.
void __cdecl SetTriangleGradient(cIGZDrawContext *context, const float *points, const uint32_t *argbColors);
