#include "hook/hooks.h"
#include "world/WorldMessageData.h"

#include <new>

namespace {

// Hooked virtuals: the qualified call runs the class's own body on an object that carries the game's vtable.
struct Adapters {
    template <class C> static bool __fastcall Query(C *self, void *, uint32_t riid, void **ppv)
    {
        [[msvc::forceinline_calls]] return self->C::QueryInterface(riid, ppv);
    }
    static nTSWorld::cWallPatternChange *__fastcall ConstructWallPatternChange(void *memory, void *, const uint32_t &patternId,
                                                                               const worldstructure::WallSegment &segment,
                                                                               bool fence)
    {
        return ::new (memory) nTSWorld::cWallPatternChange(patternId, segment, fence);
    }
    static nTSWorld::cAwningUpdateData *__fastcall ConstructAwningUpdateData(void *memory, void *,
                                                                             const nTSWorld::WorldCellList *tiles)
    {
        return ::new (memory) nTSWorld::cAwningUpdateData(tiles);
    }
};

const HookSpec kHooks[] = {
    {"nTSWorld_cSupportChanged_QueryInterface", 0x544380, 32, 0x2f46cb86, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cSupportChanged>)},
    {"nTSWorld_cRoofAddSpec_QueryInterface", 0x80f2b0, 32, 0xc5df6da0, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cRoofAddSpec>)},
    {"nTSWorld_cRoofRemoveSpec_QueryInterface", 0x80f2f0, 32, 0x46b3f077, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cRoofRemoveSpec>)},
    {"nTSWorld_cRoofVisibilityChange_QueryInterface", 0x80f330, 32, 0x2d1bb82e, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cRoofVisibilityChange>)},
    {"nTSWorld_cPoolSpec_QueryInterface", 0x811dc0, 32, 0x304e0073, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cPoolSpec>)},
    {"nTSWorld_cFencePostAddSpec_QueryInterface", 0x816c00, 32, 0xc3d77656, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cFencePostAddSpec>)},
    {"nTSWorld_cWallAddSpec_QueryInterface", 0x816c80, 32, 0x3f946bd7, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cWallAddSpec>)},
    {"nTSWorld_cFloorElevationChange_QueryInterface", 0xd11260, 32, 0x955977dc, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cFloorElevationChange>)},
    {"nTSWorld_cFloorPatternChange_QueryInterface", 0xd112a0, 32, 0x9a9407d8, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cFloorPatternChange>)},
    {"nTSWorld_cFloorVisibilityChange_QueryInterface", 0xd112e0, 32, 0xbf10b689, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cFloorVisibilityChange>)},
    {"nTSWorld_cTerrainElevationChange_QueryInterface", 0xd11320, 32, 0xdaeb20d2, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cTerrainElevationChange>)},
    {"nTSWorld_cTerrainRectElevationChange_QueryInterface", 0x6b955c, 32, 0x0a657618, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cTerrainRectElevationChange>)},
    {"nTSWorld_cAwningUpdateData_QueryInterface", 0x6bce47, 32, 0x64f38d7d, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cAwningUpdateData>)},
    {"nTSWorld_cWallPatternChange_QueryInterface", 0x816cc0, 32, 0x155402eb, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cWallPatternChange>)},
    {"nTSWorld_cWallRemoveSpec_QueryInterface", 0x816d00, 32, 0x866f0f30, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cWallRemoveSpec>)},
    {"nTSWorld_cWaterElevationChange_QueryInterface", 0x8032a0, 32, 0x4dd9a237, reinterpret_cast<void *>(&Adapters::Query<nTSWorld::cWaterElevationChange>)},
    {"nTSWorld_cWallPatternChange_cWallPatternChange", 0x813da0, 32, 0xde71c8a0, reinterpret_cast<void *>(&Adapters::ConstructWallPatternChange)},
    {"nTSWorld_cAwningUpdateData_cAwningUpdateData", 0x6bcc4d, 32, 0x88bb1930, reinterpret_cast<void *>(&Adapters::ConstructAwningUpdateData)},
};
REGISTER_HOOKS(kHooks);

} // namespace
