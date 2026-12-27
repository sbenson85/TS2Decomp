#pragma once
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"

namespace nTSWorld {

// The persist system service as world code reaches it: cached in game global 0x10faf6c and filled from the framework on first
// use. Uncounted, as the original's inlined getter leaves it.
inline cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

} // namespace nTSWorld
