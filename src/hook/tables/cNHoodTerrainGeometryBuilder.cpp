// nTSSG::cNHoodTerrainGeometryBuilder (lane 261212l, src/sg/cNHoodTerrainGeometryBuilder.h): the constructor, through an
// adapter (the class has a virtual base, so MemberAddress can't take it); the rest is in effect through our vtables.
#include "hook/hooks.h"
#include "sg/cNHoodTerrainGeometryBuilder.h"

#include <new>

namespace {

using nTSSG::cNHoodTerrainGeometryBuilder;

// 0x3baf20 (ret 0xc): cNHoodTerrain's only call (0x29ed20) passes mostDerived 1 (nothing derives from the class), so
// the virtual base is always built.
cNHoodTerrainGeometryBuilder *__fastcall Construct(cNHoodTerrainGeometryBuilder *self, void *, uint32_t level,
                                                   cIGZUnknown *terrain, uint32_t)
{
    return ::new (self) cNHoodTerrainGeometryBuilder(level, terrain);
}

const HookSpec kHooks[] = {
    {"nTSSG_cNHoodTerrainGeometryBuilder_cNHoodTerrainGeometryBuilder", 0x3baf20, 32, 0x4b35d44a,
     reinterpret_cast<void *>(&Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
