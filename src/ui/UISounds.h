#pragma once
// Sounds the user interface plays by name. RVAs are 1.18.0.187.
#include <cstdint>

// 0x743ed4 (__cdecl): plays the sound called `name`. `player` identifies who plays it, for StopUISounds; 0 for a sound that
// nothing stops. False without a name or a sound system.
bool __cdecl PlayUISound(const char *name, uint32_t player);

// 0x744860 (__cdecl): stops the sounds `player` plays. False without a sound system.
bool __cdecl StopUISounds(uint32_t player);
