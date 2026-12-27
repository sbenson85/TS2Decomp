// The build thumbnail factories' life: what each adds to the scene is in cTSUIThumbnailFactoryBuildStructures.cpp and
// cTSUIThumbnailFactoryBuildPatterns.cpp.
#include "ui/cTSUIThumbnailFactoryBuild.h"

#include "game/owned.h"

// Names the compiler's two vtables of a class for its OwnVTable and OwnFactoryVTable.
#define FACTORY_VTABLES(Class)                                                                                         \
    __pragma(comment(linker, "/alternatename:_ts2_" #Class "_vftable=??_7" #Class "@@6BcGZPersistResourceFactory@@@")) \
    __pragma(comment(linker, "/alternatename:_ts2_" #Class "_factory_vftable=??_7" #Class                              \
                             "@@6BcITSUIThumbnailFactory@@@"))                                                         \
    extern "C" const OwnedVTable ts2_##Class##_vftable;                                                                \
    extern "C" const OwnedVTable ts2_##Class##_factory_vftable;                                                        \
    const void *Class::OwnVTable() { return &ts2_##Class##_vftable; }                                                  \
    const void *Class::OwnFactoryVTable() { return &ts2_##Class##_factory_vftable; }

FACTORY_VTABLES(cTSUIThumbnailFactoryAwning)
cTSUIThumbnailFactoryAwning::cTSUIThumbnailFactoryAwning() {}
cTSUIThumbnailFactoryAwning::~cTSUIThumbnailFactoryAwning() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryAwning::Create() { return new cTSUIThumbnailFactoryAwning; }

FACTORY_VTABLES(cTSUIThumbnailFactoryDormer)
cTSUIThumbnailFactoryDormer::cTSUIThumbnailFactoryDormer() {}
cTSUIThumbnailFactoryDormer::~cTSUIThumbnailFactoryDormer() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryDormer::Create() { return new cTSUIThumbnailFactoryDormer; }

FACTORY_VTABLES(cTSUIThumbnailFactoryFence)
cTSUIThumbnailFactoryFence::cTSUIThumbnailFactoryFence() {}
cTSUIThumbnailFactoryFence::~cTSUIThumbnailFactoryFence() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryFence::Create() { return new cTSUIThumbnailFactoryFence; }

FACTORY_VTABLES(cTSUIThumbnailFactoryFenceArch)
cTSUIThumbnailFactoryFenceArch::cTSUIThumbnailFactoryFenceArch() {}
cTSUIThumbnailFactoryFenceArch::~cTSUIThumbnailFactoryFenceArch() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryFenceArch::Create() { return new cTSUIThumbnailFactoryFenceArch; }

FACTORY_VTABLES(cTSUIThumbnailFactoryFireplace)
cTSUIThumbnailFactoryFireplace::cTSUIThumbnailFactoryFireplace() {}
cTSUIThumbnailFactoryFireplace::~cTSUIThumbnailFactoryFireplace() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryFireplace::Create() { return new cTSUIThumbnailFactoryFireplace; }

FACTORY_VTABLES(cTSUIThumbnailFactoryFloorPattern)
cTSUIThumbnailFactoryFloorPattern::cTSUIThumbnailFactoryFloorPattern() {}
cTSUIThumbnailFactoryFloorPattern::~cTSUIThumbnailFactoryFloorPattern() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryFloorPattern::Create() { return new cTSUIThumbnailFactoryFloorPattern; }

FACTORY_VTABLES(cTSUIThumbnailFactoryModularStairs)
cTSUIThumbnailFactoryModularStairs::cTSUIThumbnailFactoryModularStairs() {}
cTSUIThumbnailFactoryModularStairs::~cTSUIThumbnailFactoryModularStairs() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryModularStairs::Create() { return new cTSUIThumbnailFactoryModularStairs; }

FACTORY_VTABLES(cTSUIThumbnailFactoryRoofPattern)
cTSUIThumbnailFactoryRoofPattern::cTSUIThumbnailFactoryRoofPattern() {}
cTSUIThumbnailFactoryRoofPattern::~cTSUIThumbnailFactoryRoofPattern() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryRoofPattern::Create() { return new cTSUIThumbnailFactoryRoofPattern; }

FACTORY_VTABLES(cTSUIThumbnailFactoryTerrainPattern)
cTSUIThumbnailFactoryTerrainPattern::cTSUIThumbnailFactoryTerrainPattern() {}
cTSUIThumbnailFactoryTerrainPattern::~cTSUIThumbnailFactoryTerrainPattern() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryTerrainPattern::Create() { return new cTSUIThumbnailFactoryTerrainPattern; }

FACTORY_VTABLES(cTSUIThumbnailFactoryWallPattern)
cTSUIThumbnailFactoryWallPattern::cTSUIThumbnailFactoryWallPattern() {}
cTSUIThumbnailFactoryWallPattern::~cTSUIThumbnailFactoryWallPattern() noexcept {}
cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryWallPattern::Create() { return new cTSUIThumbnailFactoryWallPattern; }
