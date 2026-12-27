#pragma once
// Drawing a part of a buffer stretched into another one (RVA 1.18.0.187). The HTML window's images and three other
// callers (0x6f913e, 0x6f9a6d, 0xb71620) use it.
#include "gz/cIGZBuffer.h"

// 0x92c6b0 (__cdecl): the nearest pixels of `source`, each through the colours of both buffers. A buffer over a draw
// context (cIGZDrawContextAsBuffer) has the context draw the texture instead. `clip`, in the destination's coordinates, may
// be null. False when a rectangle is empty or `sourceRect` is not all inside the source.
bool __cdecl StretchBlit(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *sourceRect,
                         const cGZRect *destinationRect, const cGZRect *clip);
