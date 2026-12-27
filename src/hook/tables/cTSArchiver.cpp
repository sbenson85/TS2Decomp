// cTSArchiver (COM class 0xb1a28c47; vtables 0xdcdf24 +0, 0xdcdf40 +8).
// Inherited cRZUnknown slots (AddRef, Release, RemoveRef, GetRefCount) and compiler-emitted +8 adjustor thunks
// (0x4f08df QueryInterface) are never hooked here.
#include "hook/hooks.h"
#include "ts/cTSArchiver.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSArchiver_Create", 0x4f0320, 32, 0x0941c04d,
     reinterpret_cast<void *>(&cTSArchiverAdapters::Create)},
    {"cTSArchiver_QueryInterface", 0x4f08a0, 32, 0xe72cad7d,
     reinterpret_cast<void *>(&cTSArchiverAdapters::QueryInterface)},
    {"cTSArchiver_DeletingDestruct", 0x4efce0, 32, 0x0c2a5bf7,
     reinterpret_cast<void *>(&cTSArchiverAdapters::DeletingDestruct)},
    {"cTSArchiver_Archive", 0x4f00e0, 32, 0x20a4cb59,
     reinterpret_cast<void *>(&cTSArchiverAdapters::Archive)},
    {"cTSArchiver_ArchiveLot", 0x4efd50, 32, 0x8b528610,
     reinterpret_cast<void *>(&cTSArchiverAdapters::ArchiveLot)},
    {"cTSArchiver_AddOwnedBusinessLotValuesToFamily", 0x54d850, 32, 0x51f631c7,
     reinterpret_cast<void *>(&cTSArchiverAdapters::AddOwnedBusinessLotValuesToFamily)},
    {"cTSArchiver_ArchiveSim", 0x4efee0, 32, 0xd862049c,
     reinterpret_cast<void *>(&cTSArchiverAdapters::ArchiveSim)},
    {"cTSArchiver_BuildArchivePath", 0x4f03c0, 32, 0x98ad1d9f,
     reinterpret_cast<void *>(&cTSArchiver::BuildArchivePath)},
};
REGISTER_HOOKS(kHooks);

} // namespace
