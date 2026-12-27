#pragma once
#include <cstdint>

class cIGZUnknown;
class cIGZWin;

// Makes `object` the window procedure of the generic window `id` directly in `parent`. False when there is no such window,
// when the object is no window procedure, or when the window will not have it.
bool __cdecl AttachChildWinProc(cIGZWin *parent, uint32_t id, cIGZUnknown *object); // 0x741f4e

// Whether the window `id` anywhere below `parent` is there and shown.
bool __cdecl IsChildVisible(cIGZWin *parent, uint32_t id); // 0x935195
