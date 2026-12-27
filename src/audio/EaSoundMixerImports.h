#pragma once
// EA iSND mixer: the import slots only its output device and thread call through. The others are in game/import_slots.h,
// which explains them; standalone/owned_statics/EaSoundMixer.cpp defines these.
#include "game/import_slots.h"

// KERNEL32
TS2_OWNED_STATIC(void *, d9a2e8); // CreateThread
// USER32
TS2_OWNED_STATIC(void *, d9a4ac); // GetForegroundWindow
// WINMM
TS2_OWNED_STATIC(void *, d9a63c); // timeEndPeriod
TS2_OWNED_STATIC(void *, d9a648); // timeBeginPeriod
TS2_OWNED_STATIC(void *, d9a64c); // timeGetTime
