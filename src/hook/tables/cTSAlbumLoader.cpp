#include "hook/hooks.h"
#include "ui/cTSAlbumLoader.h"

namespace {

// cTSAlbumLoader (lane 261221aq): hooking the constructor (0x760001), both non-deleting
// destructors (0x760163, 0x7600ce — breaking the dtor/deleting-dtor vtable cycles), Load (0x760b1d),
// nTSUI::LoadAlbumById (0x60aaac), and nTSUI::FormatAlbumFilename (0x60a674) puts our
// compiler-generated vtables and handlers in effect for every album/entry loader instance.
// Folded shared_vf_* bodies (0x1ac1d1, 0x165e30, 0x1ac25a, 0x144910, 0x1477b0, 0x148260,
// 0x1ac160, 0x1ac110, 0x147a70) are intentionally never hooked.
const HookSpec kHooks[] = {
    {"cTSAlbumLoader_Construct", 0x760001, 32, 0x9dadc8cf,
     reinterpret_cast<void *>(&cTSAlbumLoaderAdapters::Construct)},
    {"cTSAlbumLoader_Destruct", 0x760163, 32, 0xc9ece499,
     reinterpret_cast<void *>(&cTSAlbumLoaderAdapters::Destruct)},
    {"cTSAlbumEntryLoader_Destruct", 0x7600ce, 32, 0xf6a80aa5,
     reinterpret_cast<void *>(&cTSAlbumLoaderAdapters::EntryDestruct)},
    {"cTSAlbumLoader_Load", 0x760b1d, 32, 0x2c26847c,
     reinterpret_cast<void *>(&cTSAlbumLoaderAdapters::Load)},
    {"nTSUI_LoadAlbumById", 0x60aaac, 32, 0xfc7e60af,
     reinterpret_cast<void *>(&cTSAlbumLoaderAdapters::LoadAlbumById)},
    {"nTSUI_FormatAlbumFilename", 0x60a674, 32, 0xb35c68da,
     reinterpret_cast<void *>(&nTSUI::FormatAlbumFilename)},
};
REGISTER_HOOKS(kHooks);

} // namespace
