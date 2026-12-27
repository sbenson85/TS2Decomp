// Hooks for nTSCASCore::cTSBinCatalog (src/cas/cTSBinCatalog.cpp), lane JG: the standalone shape. The creator (0xb8b270,
// the COM director's) and the constructor (0xb86c50, called only by the creator) build our class, so every catalog
// carries our vtables; its slots, QueryInterface, destructors and the +4 / +0x1c thunks are reached only through those
// vtables, and its other members only from those (in effect through callers, trapped by tools/callers.py --write-traps).
// The type filter's constructor is also called by the game's 0x603904.
#include "hook/hooks.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinCatalogFilters.h"

namespace {

using nTSCASCore::cTSBinCatalog;
using nTSCASCore::cTSBinCatalogAdapters;
using nTSCASCore::cTSBinTypeFilterAdapters;

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSBinCatalog_Construct", 0xb86c50, 32, 0x39fe776e, reinterpret_cast<void *>(&cTSBinCatalogAdapters::Construct)},
    {"nTSCASCore_cTSBinCatalog_Create", 0xb8b270, 32, 0x58b1d506, reinterpret_cast<void *>(&cTSBinCatalog::Create)},
    {"nTSCASCore_cTSBinTypeFilter_Construct", 0xb644a0, 27, 0xa1f7baed, reinterpret_cast<void *>(&cTSBinTypeFilterAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
