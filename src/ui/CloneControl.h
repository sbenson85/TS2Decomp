#pragma once
#include <cstdint>

class cIGZWinBtn;

// 0x742402: a new button with the looks, texts and sounds of `source`, asked for `iid`; its window, id and place are for
// the caller to give. False without a source or without the button class. The sound options and the custom playlist
// editor make a button for each radio station this way, from the one in their UI script.
bool __cdecl CloneControl(cIGZWinBtn *source, uint32_t iid, void **out);
