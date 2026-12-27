// nTSSG::cLotSkirt (lane 261112o, row LT1a1; src/sg/cLotSkirt.h): the height sample and blend weights, the geometry range
// transform and its two workers, and the world lot's buffer clear 0x3bc7e0 (also called by the skirt's mesh builder).
#include "hook/hooks.h"
#include "sg/cLotSkirt.h"

namespace {

struct LotSkirtAdapters {
    static nTSSG::cLotSkirt *__fastcall DeletingDestructor(nTSSG::cLotSkirt *self, void *, uint32_t flags)
    {
        return self->DeletingDestructor(flags);
    }
    static bool __fastcall QueryInterface(nTSSG::cLotSkirt *self, void *, uint32_t iid, void **out)
    {
        return self->cLotSkirt::QueryInterface(iid, out);
    }
};

const HookSpec kHooks[] = {
    {"nTSSG_cLotSkirt_Sample", 0x2fb310, 32, 0xdfbea326, MemberAddress<&nTSSG::cLotSkirt::Sample>()},
    {"nTSSG_cLotSkirt_AnySampleAtOrBelowLevel", 0x2fb930, 32, 0x7d6d391d,
     MemberAddress<&nTSSG::cLotSkirt::AnySampleAtOrBelowLevel>()},
    {"nTSSG_cLotSkirt_DeepWeights", 0x2fae90, 32, 0x64b07c9f, MemberAddress<&nTSSG::cLotSkirt::DeepWeights>()},
    {"nTSSG_cLotSkirt_ShallowWeights", 0x2fb440, 32, 0x3259e0d4, MemberAddress<&nTSSG::cLotSkirt::ShallowWeights>()},
    {"nTSSG_LotGeometryBuffers_Clear", 0x3bc7e0, 32, 0xf9eff086, MemberAddress(&nTSSG::LotGeometryBuffers::Clear)},
    {"nTSSG_AppendTransformedRange", 0x2f55f0, 32, 0x0f9263dd, reinterpret_cast<void *>(&nTSSG::AppendTransformedRange)},
    {"nTSSG_AppendProjectedPositions", 0x2f5970, 32, 0x3b71b1cb,
     reinterpret_cast<void *>(&nTSSG::AppendProjectedPositions)},
    {"nTSSG_AppendTransformedNormals", 0x2f5760, 32, 0x48c9761d,
     reinterpret_cast<void *>(&nTSSG::AppendTransformedNormals)},
    {"nTSSG_cLotSkirt_BuildMesh", 0x2f7b70, 32, 0x93de82f1, MemberAddress<&nTSSG::cLotSkirt::BuildMesh>()},
    {"nTSSG_cLotSkirt_EdgeWeight", 0x2fae40, 32, 0xcf60210d, MemberAddress<&nTSSG::cLotSkirt::EdgeWeight>()},
    {"nTSSG_cLotSkirt_LotPointToWorld", 0x2fc1c0, 32, 0xa4c26e0c, MemberAddress<&nTSSG::cLotSkirt::LotPointToWorld>()},
    {"nTSSG_cLotSkirt_BuildHeights", 0x2fb510, 32, 0x41b771ac, MemberAddress<&nTSSG::cLotSkirt::BuildHeights>()},
    {"nTSSG_cLotSkirt_AddRoadTile", 0x2f7190, 32, 0xff3258b6, MemberAddress<&nTSSG::cLotSkirt::AddRoadTile>()},
    {"nTSSG_cLotSkirt_ClassifyTiles", 0x2fab90, 32, 0x9401e1fb, MemberAddress<&nTSSG::cLotSkirt::ClassifyTiles>()},
    {"nTSSG_TriangleNormal", 0x2a5900, 32, 0x42a111af, reinterpret_cast<void *>(&nTSSG::TriangleNormal)},
    {"nTSSG_cLotSkirt_BuildTileMesh", 0x2f9730, 32, 0xb5afc88b, MemberAddress<&nTSSG::cLotSkirt::BuildTileMesh>()},
    {"nTSSG_cLotSkirt_SetUpMaterial", 0x2fbb40, 32, 0x4212b480, MemberAddress<&nTSSG::cLotSkirt::SetUpMaterial>()},
    {"nTSSG_cLotSkirt_BuildRoadMesh", 0x2fa4c0, 32, 0xd545c087, MemberAddress<&nTSSG::cLotSkirt::BuildRoadMesh>()},
    {"nTSSG_LotGridOrigin", 0x2fb9b0, 32, 0xe13f06fd, reinterpret_cast<void *>(&nTSSG::LotGridOrigin)},
    {"nTSSG_RotateLotPoint", 0x2fc280, 32, 0x37597fb2, reinterpret_cast<void *>(&nTSSG::RotateLotPoint)},
    {"nTSSG_cLotSkirt_DepthWeights", 0x2fb4c0, 32, 0xdf7e42d7, MemberAddress<&nTSSG::cLotSkirt::DepthWeights>()},
    {"nTSSG_cLotSkirt_BuildBoundaryClip", 0x2f8800, 32, 0xbb26a702,
     MemberAddress<&nTSSG::cLotSkirt::BuildBoundaryClip>()},
    {"nTSSG_cLotSkirt_BuildLotsMesh", 0x2f9cc0, 32, 0x0bfd4eb3, MemberAddress<&nTSSG::cLotSkirt::BuildLotsMesh>()},
    // TS2-Extender's OceanReflectionCheck patches 0x2f7894 inside it (not a compatibility target while we reimplement).
    {"nTSSG_cLotSkirt_ConfigureOceanReflection", 0x2f7740, 32, 0x928b97c8,
     MemberAddress<&nTSSG::cLotSkirt::ConfigureOceanReflection>()},
    {"nTSSG_cLotSkirt_BuildSea", 0x2f8d60, 32, 0xbe37aa10, MemberAddress<&nTSSG::cLotSkirt::BuildSea>()},
    // LT1a4's small members (src/sg/cLotSkirtFace.cpp): the cILotSkirt face's slots get the face (+8) as `this`, DoMessage
    // the message target's (+0xc).
    {"nTSSG_cLotSkirt_MarkReady", 0x2fb500, 7, 0xa041dcf9, MemberAddress(&nTSSG::cLotSkirtFace::MarkReady)},
    {"nTSSG_cLotSkirt_SetShown", 0x2fbf60, 32, 0x9deb22ec, MemberAddress(&nTSSG::cLotSkirtFace::SetShown)},
    {"nTSSG_cLotSkirt_GetWorldOrigin", 0x2fb2d0, 32, 0x845f4e2d, MemberAddress(&nTSSG::cLotSkirtFace::GetWorldOrigin)}, // eax-ignored: the one caller, the overlay geometry's SetSkirt 0x3af6c0, reads no eax after it (0x3af743)
    {"nTSSG_cLotSkirt_GetHeights", 0x2faf40, 32, 0xb9f5992c, MemberAddress(&nTSSG::cLotSkirtFace::GetHeights)}, // eax-ignored: the one caller, SetSkirt 0x3af6c0, reloads eax from the face's vtable (0x3af721)
    {"nTSSG_cLotSkirt_LeavesLot", 0x2fbaf0, 32, 0x026a86e6, MemberAddress(&nTSSG::cLotSkirtFace::LeavesLot)},
    {"nTSSG_cLotSkirt_GetHeightRange", 0x2faf80, 32, 0x73a55e72, MemberAddress(&nTSSG::cLotSkirtFace::GetHeightRange)},
    {"nTSSG_cLotSkirt_GetSkirtRect", 0x2faf20, 23, 0x748ac25a, MemberAddress(&nTSSG::cLotSkirtFace::GetSkirtRect)},
    {"nTSSG_cLotSkirt_LotToWorldTile", 0x2fc310, 32, 0x666aaf1d, MemberAddress(&nTSSG::cLotSkirtFace::LotToWorldTile)},
    {"nTSSG_cLotSkirt_WorldToLot", 0x2fc3a0, 32, 0x470646ab, MemberAddress(&nTSSG::cLotSkirtFace::WorldToLot)},
    {"nTSSG_cLotSkirt_DoMessage", 0x2fad20, 32, 0x824f8565, MemberAddress(&nTSSG::cLotSkirtTarget::DoMessage)},
    {"nTSSG_cLotSkirt_UpdateLotOrigin", 0x2f7680, 32, 0x3b0c7216, MemberAddress<&nTSSG::cLotSkirt::UpdateLotOrigin>()},
    {"nTSSG_cLotSkirt_vf8_4", 0x2fbf90, 32, 0xdbd1c6c3, MemberAddress(&nTSSG::cLotSkirtFace::Shutdown)},
    {"nTSSG_cLotSkirt_vf8_6", 0x2fc470, 32, 0x8c788b47, MemberAddress(&nTSSG::cLotSkirtFace::TearDown)},
    {"nTSSG_cLotSkirt_vf8_11", 0x2faff0, 32, 0xf2716195, MemberAddress(&nTSSG::cLotSkirtFace::GetRectHeightRange)},
    {"nTSSG_cLotSkirt_vf8_16", 0x2f7330, 32, 0x3894d976, MemberAddress(&nTSSG::cLotSkirtFace::Load)},
    // The class's shape (src/sg/cLotSkirtClass.cpp): the constructor 0x2f6ab0 and destructor 0x2f6d60 are in effect
    // through these (their only callers). The QI thunks 0x2fbacf / 0x2fbad7 stay the image's and reach ours.
    {"nTSSG_cLotSkirt_Create", 0x2fadd0, 32, 0x6253d7fc, reinterpret_cast<void *>(&nTSSG::cLotSkirt::Create)},
    {"nTSSG_cLotSkirt_vf3", 0x2f7120, 32, 0xeedda1d5, reinterpret_cast<void *>(&LotSkirtAdapters::DeletingDestructor)},
    {"nTSSG_cLotSkirt_QueryInterface", 0x2fba90, 32, 0x117d6462,
     reinterpret_cast<void *>(&LotSkirtAdapters::QueryInterface)},
    // The build (src/sg/cLotSkirtBuildAll.cpp): the face's slot 5 and its layer walk.
    {"nTSSG_cLotSkirt_vf8_5", 0x2fc5f0, 32, 0x39bebdc9, MemberAddress(&nTSSG::cLotSkirtFace::Build)},
    {"nTSSG_AddLayerToRenderables", 0x2f72c0, 32, 0xf05afecf, reinterpret_cast<void *>(&nTSSG::AddLayerToRenderables)},
};
REGISTER_HOOKS(kHooks);

} // namespace
