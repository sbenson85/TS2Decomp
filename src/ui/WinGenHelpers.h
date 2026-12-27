#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ui/cIGZWinGen.h"

#include <cstdint>

// Free helpers for windows that may be generic ones (cGZWinGen), and for window procedures and their windows, shared by the
// loading screen, the main menu and other window procedures. RVAs are 1.18.0.187; all __cdecl.

// 0xb6e560: `window` asked for its cIGZWinGen face, into `gen` (what that held is let go first). False without a window,
// which leaves `gen` alone, or without the face.
bool __cdecl QueryWinGen(cIGZUnknown *window, cRZAutoRefCount<cIGZWinGen> &gen);

// 0xb6e440: the flags `mask` (cIGZWinGen's) of a generic window set or cleared. False when it is not one.
bool __cdecl SetWinGenFlag(cIGZUnknown *window, uint32_t mask, bool on);

// 0xb6e4c0: the generic window's gutters, each kept within 0 and 255. False when it is not one.
bool __cdecl SetWinGenGutters(cIGZUnknown *window, int32_t x, int32_t y);

// 0xb6e330: `object` kept by the generic window under `id`; null lets go of the one that is there. False when the window is
// not generic.
bool __cdecl SetWinGenAttachment(cIGZUnknown *window, uint32_t id, cIGZUnknown *object);

// 0xb6e3b0: has a generic window lay out its client area again. False when it is not one.
bool __cdecl UpdateWinGenLayout(cIGZUnknown *window);

// 0xb6dac0: a window procedure of class `classId` made together with its default window, whose face `iid` goes into *window.
// False without the window procedure manager or when that cannot make them.
bool __cdecl CreateProcWithWindow(uint32_t classId, uint32_t iid, void **window);

// 0xb6db40: the same for a window procedure there already is.
bool __cdecl AttachProcToNewWindow(cIGZUnknown *proc, uint32_t iid, void **window);
