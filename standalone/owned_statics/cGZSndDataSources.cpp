// Owned statics of the sound data sources, caches and creators (standalone/owned_statics/README.md): the property cache's
// two cells, and the import slots of audio/SoundFileImports.h that ImportSlots.cpp and owned_statics.cpp don't have.
#include "audio/SoundFileImports.h"
#include "audio/cGZSndPropertyCache.h"

#include <windows.h>

#include <mmsystem.h>

TS2_OWNED_STATIC(cIGZSndSys *, 10fad8c){};
TS2_OWNED_STATIC(bool, 10fad90){};

// KERNEL32
TS2_OWNED_STATIC(void *, d9a20c) = reinterpret_cast<void *>(::ReadFile);

// WINMM
#pragma comment(lib, "winmm.lib")
TS2_OWNED_STATIC(void *, d9a624) = reinterpret_cast<void *>(::mmioAscend);
TS2_OWNED_STATIC(void *, d9a628) = reinterpret_cast<void *>(::mmioDescend);
TS2_OWNED_STATIC(void *, d9a62c) = reinterpret_cast<void *>(::mmioAdvance);
TS2_OWNED_STATIC(void *, d9a630) = reinterpret_cast<void *>(::mmioSetInfo);
TS2_OWNED_STATIC(void *, d9a634) = reinterpret_cast<void *>(::mmioGetInfo);
TS2_OWNED_STATIC(void *, d9a638) = reinterpret_cast<void *>(::mmioSeek);
TS2_OWNED_STATIC(void *, d9a640) = reinterpret_cast<void *>(::mmioClose);
TS2_OWNED_STATIC(void *, d9a644) = reinterpret_cast<void *>(::mmioOpenA);
TS2_OWNED_STATIC(void *, d9a650) = reinterpret_cast<void *>(::mmioRead);
