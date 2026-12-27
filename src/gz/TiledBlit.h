#pragma once
// Drawing a part of a buffer repeated over a rectangle of another one, and frames made of such parts (RVAs are
// 1.18.0.187). The HTML window, its tables, the callout boxes and the live mode job panel use them.
#include "gz/cIGZBuffer.h"

#include <cstdint>

// 0x92c990 (__cdecl): `destinationRect` covered with copies of `sourceRect`. The first copy starts at the rectangle's
// corner moved by the offsets, taken modulo the size of a copy. A buffer over a draw context (cIGZDrawContextAsBuffer)
// has the context draw the texture instead. `clip`, in the destination's coordinates, may be null. False only for a
// single source pixel that is outside the source or cannot be filled with.
bool __cdecl TileBlit(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *sourceRect,
                      const cGZRect *destinationRect, int32_t offsetX, int32_t offsetY, const cGZRect *clip);

// 0x92c370 (__cdecl): `destinationRect` framed with the nine pieces of `source`, three rows of three, that start at
// `piece` (the top left one) and are its size: the corners once each, the edges and, with `drawMiddle`, the middle
// tiled. Always true.
bool __cdecl BlitNinePieces(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *piece,
                            const cGZRect *destinationRect, bool drawMiddle);
