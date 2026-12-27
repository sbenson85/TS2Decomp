// The ten thumbnail factories of the build catalogue (src/ui/cTSUIThumbnailFactoryBuild.h) and what they build their
// scenes with (src/ui/cTSUIThumbnailFactoryBuildScene.h). The COM director makes the factories through Create, so every
// one carries our vtables; the slots they take from the two base classes are in cTSUIThumbnailFactory.cpp.
#include "hook/hooks.h"
#include "ui/cTSUIThumbnailFactoryBuild.h"
#include "ui/cTSUIThumbnailFactoryBuildScene.h"

#include <new>

namespace {

template <class Factory> struct FactoryAdapters {
    static Factory *__fastcall Construct(void *at, void *) { return ::new (at) Factory; }

    static void __fastcall Destruct(Factory *self, void *) { self->Factory::~Factory(); }

    static Factory *__fastcall DeletingDestructor(Factory *self, void *, uint32_t flags)
    {
        self->Factory::~Factory();
        if (flags & 1) ::operator delete(self, sizeof(Factory));
        return self;
    }

    static bool __fastcall AddSubject(Factory *self, void *, uint32_t instance, uint32_t resource)
    {
        [[msvc::forceinline_calls]] return self->Factory::AddSubject(instance, resource);
    }
};

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactoryAwning_Construct", 0x73683d, 31, 0xa579b6a4,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryAwning>::Construct)},
    {"cTSUIThumbnailFactoryAwning_Destruct", 0x73685c, 18, 0xc12264cd,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryAwning>::Destruct)},
    {"cTSUIThumbnailFactoryAwning_DeletingDestructor", 0x73686e, 31, 0x8ed6fdd9,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryAwning>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryAwning_Create", 0x73688d, 32, 0x97f3011b,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryAwning::Create)},
    {"cTSUIThumbnailFactoryAwning_AddSubject", 0x7368d0, 32, 0xedb9e528,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryAwning>::AddSubject)},
    {"cTSUIThumbnailFactoryDormer_Construct", 0x737455, 31, 0x67f690ce,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryDormer>::Construct)},
    {"cTSUIThumbnailFactoryDormer_Destruct", 0x737474, 18, 0x421144f4,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryDormer>::Destruct)},
    {"cTSUIThumbnailFactoryDormer_DeletingDestructor", 0x737486, 31, 0x8ed8f41c,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryDormer>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryDormer_Create", 0x7374a5, 32, 0xb0e5bc1a,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryDormer::Create)},
    {"cTSUIThumbnailFactoryDormer_AddSubject", 0x7374e8, 32, 0x4d222c16,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryDormer>::AddSubject)},
    {"cTSUIThumbnailFactoryFence_Construct", 0x732f2b, 31, 0x9df0589d,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFence>::Construct)},
    {"cTSUIThumbnailFactoryFence_Destruct", 0x732f4a, 18, 0x32d63de8,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFence>::Destruct)},
    {"cTSUIThumbnailFactoryFence_DeletingDestructor", 0x732f5c, 31, 0x129c3535,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFence>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryFence_Create", 0x733311, 32, 0x0f110adc,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryFence::Create)},
    {"cTSUIThumbnailFactoryFence_AddSubject", 0x733354, 32, 0x24e045c3,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFence>::AddSubject)},
    {"cTSUIThumbnailFactoryFenceArch_Construct", 0x733817, 31, 0x98ad30ed,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFenceArch>::Construct)},
    {"cTSUIThumbnailFactoryFenceArch_Destruct", 0x733836, 18, 0x65953d2a,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFenceArch>::Destruct)},
    {"cTSUIThumbnailFactoryFenceArch_DeletingDestructor", 0x733848, 31, 0xb807cc31,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFenceArch>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryFenceArch_Create", 0x733867, 32, 0x49d3118b,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryFenceArch::Create)},
    {"cTSUIThumbnailFactoryFenceArch_AddSubject", 0x7338aa, 32, 0xbc40098f,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFenceArch>::AddSubject)},
    {"cTSUIThumbnailFactoryFireplace_Construct", 0x738120, 31, 0x597d02ec,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFireplace>::Construct)},
    {"cTSUIThumbnailFactoryFireplace_Destruct", 0x73813f, 18, 0x2d9a864c,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFireplace>::Destruct)},
    {"cTSUIThumbnailFactoryFireplace_DeletingDestructor", 0x738151, 31, 0x34c20e9f,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFireplace>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryFireplace_Create", 0x738170, 32, 0x2a952db6,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryFireplace::Create)},
    {"cTSUIThumbnailFactoryFireplace_AddSubject", 0x73834e, 32, 0x9448ffb2,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFireplace>::AddSubject)},
    {"cTSUIThumbnailFactoryFloorPattern_Construct", 0x734716, 31, 0x56d95201,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFloorPattern>::Construct)},
    {"cTSUIThumbnailFactoryFloorPattern_Destruct", 0x734735, 18, 0xaa532d1d,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFloorPattern>::Destruct)},
    {"cTSUIThumbnailFactoryFloorPattern_DeletingDestructor", 0x734747, 31, 0x307a7492,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFloorPattern>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryFloorPattern_Create", 0x734766, 32, 0x11b46e77,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryFloorPattern::Create)},
    {"cTSUIThumbnailFactoryFloorPattern_AddSubject", 0x7347a9, 32, 0x8bb007d4,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryFloorPattern>::AddSubject)},
    {"cTSUIThumbnailFactoryModularStairs_Construct", 0x736ec3, 31, 0x40d4b108,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryModularStairs>::Construct)},
    {"cTSUIThumbnailFactoryModularStairs_Destruct", 0x736ee2, 18, 0x64008435,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryModularStairs>::Destruct)},
    {"cTSUIThumbnailFactoryModularStairs_DeletingDestructor", 0x736ef4, 31, 0xe3836f5d,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryModularStairs>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryModularStairs_Create", 0x736f13, 32, 0x4f25b28d,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryModularStairs::Create)},
    {"cTSUIThumbnailFactoryModularStairs_AddSubject", 0x73705a, 32, 0x5a8f6d56,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryModularStairs>::AddSubject)},
    {"cTSUIThumbnailFactoryRoofPattern_Construct", 0x73796b, 31, 0x6402ba77,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryRoofPattern>::Construct)},
    {"cTSUIThumbnailFactoryRoofPattern_Destruct", 0x73798a, 18, 0x0fa4a1df,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryRoofPattern>::Destruct)},
    {"cTSUIThumbnailFactoryRoofPattern_DeletingDestructor", 0x73799c, 31, 0x400a3624,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryRoofPattern>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryRoofPattern_Create", 0x7379bb, 32, 0x3f572326,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryRoofPattern::Create)},
    {"cTSUIThumbnailFactoryRoofPattern_AddSubject", 0x737a8d, 32, 0x3321cb81,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryRoofPattern>::AddSubject)},
    {"cTSUIThumbnailFactoryTerrainPattern_Construct", 0x734dac, 31, 0xc87bcec4,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryTerrainPattern>::Construct)},
    {"cTSUIThumbnailFactoryTerrainPattern_Destruct", 0x734dcb, 18, 0xaf7ca1f8,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryTerrainPattern>::Destruct)},
    {"cTSUIThumbnailFactoryTerrainPattern_DeletingDestructor", 0x734ddd, 31, 0x737ff525,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryTerrainPattern>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryTerrainPattern_Create", 0x734dfc, 32, 0x10318b12,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryTerrainPattern::Create)},
    {"cTSUIThumbnailFactoryTerrainPattern_AddSubject", 0x734e3f, 32, 0xc6d486ed,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryTerrainPattern>::AddSubject)},
    {"cTSUIThumbnailFactoryWallPattern_Construct", 0x733ec0, 31, 0xf52ed4e8,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryWallPattern>::Construct)},
    {"cTSUIThumbnailFactoryWallPattern_Destruct", 0x733edf, 18, 0x2003fe29,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryWallPattern>::Destruct)},
    {"cTSUIThumbnailFactoryWallPattern_DeletingDestructor", 0x733ef1, 31, 0x9bbd9bc8,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryWallPattern>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryWallPattern_Create", 0x733f10, 32, 0xce625fc4,
     reinterpret_cast<void *>(&cTSUIThumbnailFactoryWallPattern::Create)},
    {"cTSUIThumbnailFactoryWallPattern_AddSubject", 0x733f53, 32, 0x95992124,
     reinterpret_cast<void *>(&FactoryAdapters<cTSUIThumbnailFactoryWallPattern>::AddSubject)},
    {"thumbscene_MakeHalfWallPlate", 0x732f7b, 32, 0xbe17b4e1,
     reinterpret_cast<void *>(&thumbscene::MakeHalfWallPlate)},
    {"thumbscene_IsMansardToDiagonalRoofType", 0x7ffde0, 14, 0xf0c10803,
     reinterpret_cast<void *>(&thumbscene::IsMansardToDiagonalRoofType)},
    {"thumbscene_MakeRoofMaterial", 0x7379fe, 32, 0xb40de369, reinterpret_cast<void *>(&thumbscene::MakeRoofMaterial)},
    {"thumbscene_StairsPartModelName", 0x736fda, 32, 0x3aa0b21f,
     reinterpret_cast<void *>(&thumbscene::StairsPartModelName)},
    {"thumbscene_StairsModelNames", 0x736f56, 32, 0x8880e5f1, reinterpret_cast<void *>(&thumbscene::StairsModelNames)},
    {"thumbscene_ObjectModelName", 0x7382da, 32, 0x96a98199, reinterpret_cast<void *>(&thumbscene::ObjectModelName)},
    {"thumbscene_FireplaceModelNames", 0x7381b3, 32, 0xb0468948,
     reinterpret_cast<void *>(&thumbscene::FireplaceModelNames)},
};
REGISTER_HOOKS(kHooks);

} // namespace
