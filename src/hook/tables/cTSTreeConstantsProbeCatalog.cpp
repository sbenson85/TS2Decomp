#include "hook/hooks.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSObjectProbe.h"
#include "ts/cTSTreeConstants.h"

namespace {

// Standalone shape (lane 261223za): each Create builds our class and is its only creation site, so the class's switch: the
// game's vtables (0xdc8248 / 0xdc82b0, 0xdcd840, 0xda6a18, and 0xdc81f4 of the constants a table makes) are stored by the
// original code behind it alone. With the hook in no object carries them: the slot bodies have no entries and are trapped
// under Hooks.<class>_Create=1 ("in_effect": "callers").
//
// The two record destructors hook directly: vector code of the library calls them too, so their references cannot all be
// accounted for by the Create hook.
void __fastcall DestroyFrame(ObjectProbeFrame *self) { self->ObjectProbeFrame::~ObjectProbeFrame(); }
void __fastcall DestroyTree(ObjectProbeTree *self) { self->ObjectProbeTree::~ObjectProbeTree(); }

const HookSpec kHooks[] = {
    {"cTSTreeConstants_Create", 0x44c3c0, 32, 0x53d2d4bf, reinterpret_cast<void *>(&cTSTreeConstants::Create)},
    {"cTSObjectProbe_Create", 0x4de6c0, 32, 0xba105f14, reinterpret_cast<void *>(&cTSObjectProbe::Create)},
    {"ObjectProbeFrame_Dtor", 0xc0bbb6, 32, 0x0a3eb41c, reinterpret_cast<void *>(&DestroyFrame)},
    {"ObjectProbeTree_Dtor", 0xc0bbd6, 32, 0x1c1a1430, reinterpret_cast<void *>(&DestroyTree)},
    {"cTSCatalogResource_Create", 0x1efd10, 32, 0xe5664c0b, reinterpret_cast<void *>(&cTSCatalogResource::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
