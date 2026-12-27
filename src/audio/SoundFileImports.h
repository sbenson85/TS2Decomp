#pragma once
// The import slots that cGZWave and cWaveXA read their files through (lane 261225zr; game/import_slots.h says how they work).
// CreateFileA and SetFilePointer are declared in rz/PathFileOps.h.
#include "game/import_slots.h"
#include "rz/PathFileOps.h"

// KERNEL32
TS2_OWNED_STATIC(void *, d9a20c); // ReadFile

// WINMM
TS2_OWNED_STATIC(void *, d9a624); // mmioAscend
TS2_OWNED_STATIC(void *, d9a628); // mmioDescend
TS2_OWNED_STATIC(void *, d9a62c); // mmioAdvance
TS2_OWNED_STATIC(void *, d9a630); // mmioSetInfo
TS2_OWNED_STATIC(void *, d9a634); // mmioGetInfo
TS2_OWNED_STATIC(void *, d9a638); // mmioSeek
TS2_OWNED_STATIC(void *, d9a640); // mmioClose
TS2_OWNED_STATIC(void *, d9a644); // mmioOpenA
TS2_OWNED_STATIC(void *, d9a650); // mmioRead
