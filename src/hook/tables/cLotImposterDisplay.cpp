#include "hook/hooks.h"
#include "sg/cLotImposterDisplay.h"

// nTSSG::cLotImposterDisplay (lane 261112f, scenegraph row LT2c1). The object keeps the image's vtables (their shared
// Release bodies and adjustor thunks are not ours), so each slot of ours is hooked at its RVA, with the factory,
// Clear, the entry's destructor and the leaves the original's remaining code calls. The constructor and destructor are
// reached only through the factory and the deleting destructor, the entry's assignment 0x2ae2d0 only through FindLot (in
// effect through callers, trapped: db/status/cLotImposterDisplay.jsonl). The map erase 0x2ade50 stays the original's
// (LT2c4): 0x2ae170, reached only from unwind data, still calls it.
// Bisect switch: every entry together (the factory builds our layout, which the hooked slots assume only as the original's).
namespace {

using nTSSG::cLotImposterDisplay;
using nTSSG::LotEntry;

struct cLotImposterDisplayAdapters {
    static bool __fastcall QueryInterface(cLotImposterDisplay *self, void *, uint32_t iid, void **out)
    {
        return self->cLotImposterDisplay::QueryInterface(iid, out);
    }
    static bool __fastcall FaceQueryInterface(cLotImposterDisplay::Face *self, void *, uint32_t iid, void **out)
    {
        return self->cLotImposterDisplay::Face::QueryInterface(iid, out);
    }
    static bool __fastcall MessageFaceQueryInterface(cLotImposterDisplay::MessageFace *self, void *, uint32_t iid, void **out)
    {
        return self->cLotImposterDisplay::MessageFace::QueryInterface(iid, out);
    }
    static bool __fastcall FaceInit(cLotImposterDisplay::Face *self, void *) { return self->cLotImposterDisplay::Face::Init(); }
    static bool __fastcall FaceShutdown(cLotImposterDisplay::Face *self, void *)
    {
        return self->cLotImposterDisplay::Face::Shutdown();
    }
    static void __fastcall FaceLoad3D(cLotImposterDisplay::Face *self, void *, uint32_t arg, uint32_t unused)
    {
        self->cLotImposterDisplay::Face::Load3D(arg, unused);
    }
    static void __fastcall FaceLoad2D(cLotImposterDisplay::Face *self, void *, int32_t lotId)
    {
        self->cLotImposterDisplay::Face::Load2D(lotId);
    }
    static void __fastcall FaceSetShown(cLotImposterDisplay::Face *self, void *, uint8_t shown)
    {
        self->cLotImposterDisplay::Face::SetShown(shown);
    }
    static void __fastcall FaceRefresh(cLotImposterDisplay::Face *self, void *) { self->cLotImposterDisplay::Face::Refresh(); }
    static void __fastcall FaceUpdate(cLotImposterDisplay::Face *self, void *, void *view)
    {
        self->cLotImposterDisplay::Face::Update(view);
    }
    static uint32_t __fastcall FaceSecondMap(cLotImposterDisplay::Face *self, void *, nTSSG::LotEntryMap **out)
    {
        return self->cLotImposterDisplay::Face::SecondMap(out);
    }
    static bool __fastcall FaceFindLot(cLotImposterDisplay::Face *self, void *, int32_t key, LotEntry *out)
    {
        return self->cLotImposterDisplay::Face::FindLot(key, out);
    }
    static bool __fastcall FaceIsDrawnKind(cLotImposterDisplay::Face *self, void *, void *object)
    {
        return self->cLotImposterDisplay::Face::IsDrawnKind(object);
    }
    static bool __fastcall MessageFaceDoMessage(cLotImposterDisplay::MessageFace *self, void *, cIGZUnknown *message)
    {
        return self->cLotImposterDisplay::MessageFace::DoMessage(message);
    }
};

const HookSpec kHooks[] = {
    {"nTSSG_cLotImposterDisplay_Create", 0x2b0f50, 32, 0x18bf749f, reinterpret_cast<void *>(&cLotImposterDisplay::Create)},
    {"nTSSG_cLotImposterDisplay_ClassId", 0x2b0fb0, 6, 0x4224de21, reinterpret_cast<void *>(&cLotImposterDisplay::ClassId)},
    {"nTSSG_cLotImposterDisplay_QueryInterface", 0x2b2090, 32, 0xc0d53228,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::QueryInterface)},
    {"nTSSG_cLotImposterDisplay_DeletingDestructor", 0x2ae440, 32, 0x69c60424,
     MemberAddress(&cLotImposterDisplay::DeletingDestructor)},
    // The faces' adjustor thunks (sub ecx, 8 / 0xc; jmp; 8 bytes): one-statement adapters onto the owner's slot.
    {"nTSSG_cLotImposterDisplay_FaceQueryInterface", 0x2b20db, 8, 0x58867e9d,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceQueryInterface)},
    {"nTSSG_cLotImposterDisplay_MessageFaceQueryInterface", 0x2b20e3, 8, 0x06a31464,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::MessageFaceQueryInterface)},
    {"nTSSG_cLotImposterDisplay_Shutdown", 0x2b2c20, 32, 0x4c14ec81,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceShutdown)},
    {"nTSSG_cLotImposterDisplay_SetShown", 0x2b2790, 32, 0x30c0a54b,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceSetShown)},
    {"nTSSG_cLotImposterDisplay_Refresh", 0x2b2020, 32, 0x2eaaf717,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceRefresh)},
    {"nTSSG_cLotImposterDisplay_SecondMap", 0x2b1020, 24, 0x2b1ca38f,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceSecondMap)},
    {"nTSSG_cLotImposterDisplay_FindLot", 0x2b0fc0, 32, 0x95bcafd8,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceFindLot)},
    {"nTSSG_cLotImposterDisplay_IsDrawnKind", 0x2b2be0, 32, 0x74d850af,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceIsDrawnKind)},
    {"nTSSG_cLotImposterDisplay_Clear", 0x2b24c0, 32, 0x81a000f4, MemberAddress(&cLotImposterDisplay::Clear)},
    {"nTSSG_cLotImposterDisplay_MarkTiles", 0x2b1040, 32, 0x5bf21c9f, MemberAddress(&cLotImposterDisplay::MarkTiles)},
    {"nTSSG_cLotImposterDisplay_InGrid", 0x2b1a70, 32, 0xeb31ad9e, MemberAddress(&cLotImposterDisplay::InGrid)},
    {"nTSSG_cLotImposterDisplay_DropPart", 0x2b26d0, 32, 0x3f2f6a59, reinterpret_cast<void *>(&cLotImposterDisplay::DropPart)},
    {"nTSSG_cLotImposterDisplay_RotateOffset", 0x2b2d00, 32, 0x66bc78f4,
     reinterpret_cast<void *>(&cLotImposterDisplay::RotateOffset)},
    {"nTSSG_cLotImposterDisplay_PlaceShadow", 0x2b34c0, 32, 0xa76f200b,
     reinterpret_cast<void *>(&cLotImposterDisplay::PlaceShadow)},
    {"nTSSG_cLotImposterDisplay_LotCorner", 0x2b1aa0, 32, 0xc15030c7, reinterpret_cast<void *>(&cLotImposterDisplay::LotCorner)},
    {"nTSSG_cLotImposterDisplay_HasTree", 0x2af4b0, 25, 0xafbaba44, reinterpret_cast<void *>(&cLotImposterDisplay::HasTree)},
    {"nTSSG_LotEntry_Destroy", 0x29b940, 32, 0x65bb0fe1, MemberAddress(&LotEntry::Destroy)},
    // Row LT2c2 (lane 261112g).
    {"nTSSG_cLotImposterDisplay_NameImposter", 0x2af160, 32, 0x4e703236,
     reinterpret_cast<void *>(&cLotImposterDisplay::NameImposter)},
    {"nTSSG_cLotImposterDisplay_ShapeColor", 0x2b0d30, 32, 0x1637ae56,
     reinterpret_cast<void *>(&cLotImposterDisplay::ShapeColor)},
    {"nTSSG_cLotImposterDisplay_PlaceOnGrid", 0x2b1c70, 32, 0x8c10215d, MemberAddress(&cLotImposterDisplay::PlaceOnGrid)},
    {"nTSSG_cLotImposterDisplay_UpdateOutline", 0x2b1140, 32, 0x629e126e,
     MemberAddress(&cLotImposterDisplay::UpdateOutline)},
    {"nTSSG_cLotImposterDisplay_UpdateOutline2", 0x2b1480, 32, 0x4094c9a1,
     MemberAddress(&cLotImposterDisplay::UpdateOutline2)},
    {"nTSSG_cLotImposterDisplay_SetOutlineMode", 0x2b17c0, 32, 0xfb9d3a02,
     MemberAddress(&cLotImposterDisplay::SetOutlineMode)},
    {"nTSSG_cLotImposterDisplay_SetOutlineMode2", 0x2b1810, 32, 0x21b1fe8d,
     MemberAddress(&cLotImposterDisplay::SetOutlineMode2)},
    // Row LT2c2b (lane 261112h): the tunables, Init (face slot 3) and Update (face slot 9; Refresh calls ours).
    {"nTSSG_cLotImposterDisplay_ReadTunables", 0x2b20f0, 32, 0xe5eea94b,
     reinterpret_cast<void *>(&cLotImposterDisplay::ReadTunables)},
    {"nTSSG_cLotImposterDisplay_Init", 0x2b1860, 32, 0x75afa79d, reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceInit)},
    {"nTSSG_cLotImposterDisplay_Update", 0x2b3040, 32, 0x3a281485,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceUpdate)},
    // Row LT2c3 (lane 261112h): the node building leaves.
    {"nTSSG_SourcedRef_Sync", 0x2b1fb0, 32, 0xd8b52837, MemberAddress(&nTSSG::SourcedRef::Sync)},
    {"nTSSG_cLotImposterDisplay_GroupChildren", 0x2b1b40, 32, 0xdd7167e4,
     reinterpret_cast<void *>(&cLotImposterDisplay::GroupChildren)},
    {"nTSSG_cLotImposterDisplay_MergeShapes", 0x3bbbc0, 32, 0xcb853cc0,
     reinterpret_cast<void *>(&cLotImposterDisplay::MergeShapes)},
    // Row LT2c3c (lane 261112i): the terrain shape and the two shared subtree helpers (also called by the rug and flora
    // geometry nodes; taken here as the imposter's callees).
    {"nTSSG_FirstShapeOfSubtree", 0x3bc4d0, 32, 0xac2107e8, reinterpret_cast<void *>(&nTSSG::FirstShapeOfSubtree)},
    {"nTSSG_ContainerOfSubtree", 0x3bbb30, 32, 0x2375e7bc, reinterpret_cast<void *>(&nTSSG::ContainerOfSubtree)},
    {"nTSSG_FirstShapeOfNode", 0x3bc690, 32, 0x6afdd7f3, reinterpret_cast<void *>(&nTSSG::FirstShapeOfNode)}, // lane 261113f
    {"nTSSG_cLotImposterDisplay_BuildTerrainShape", 0x2aff70, 32, 0x82f8cdca,
     reinterpret_cast<void *>(&cLotImposterDisplay::BuildTerrainShape)},
    // Row LT2c3b (lane 261112j): the cached cTSSGSystem getter (many callers outside the group) and its acquire.
    {"nTSSG_GetCachedStateService", 0x211da3, 32, 0x92dcfde1, reinterpret_cast<void *>(&nTSSG::GetCachedStateService)},
    {"nTSSG_SgSystemRef_Acquire", 0x20dcdb, 32, 0x2e3ac2db, MemberAddress(&nTSSG::SgSystemRef::Acquire)},
    // Lane 261126e: the cached scene manager (the system's slot 33), beside the system getter.
    {"nTSSG_GetCachedSceneManager", 0x211ce1, 32, 0x481eda9f, reinterpret_cast<void *>(&nTSSG::GetCachedSceneManager)},
    {"nTSSG_cLotImposterDisplay_BuildLot", 0x2af4d0, 32, 0xe7be9558, MemberAddress(&cLotImposterDisplay::BuildLot)},
    // Row LT2c4 (lane 261112k): the maps' node allocator, placing a lot and its terrain names.
    {"nTSSG_AllocateLotNodes", 0x2b3560, 32, 0x5c93ffe2, reinterpret_cast<void *>(&nTSSG::AllocateLotNodes)},
    {"nTSSG_cLotImposterDisplay_BuildLotTerrain", 0x2b2da0, 32, 0x66d0e906,
     MemberAddress(&cLotImposterDisplay::BuildLotTerrain)},
    {"nTSSG_cLotImposterDisplay_PlaceLot", 0x2b27e0, 32, 0xae48838b, MemberAddress(&cLotImposterDisplay::PlaceLot)},
    // Moving, turning and removing a lot (DoMessage's), loading the lots (the face's slots 5 / 6) and reloading them.
    {"nTSSG_cLotImposterDisplay_MoveLot", 0x2b1ec0, 32, 0x9be7156e, MemberAddress(&cLotImposterDisplay::MoveLot)},
    {"nTSSG_cLotImposterDisplay_TurnLot", 0x2b2700, 32, 0xa5325dc1, MemberAddress(&cLotImposterDisplay::TurnLot)},
    {"nTSSG_cLotImposterDisplay_RemoveLot", 0x2b25a0, 32, 0x6dcea171, MemberAddress(&cLotImposterDisplay::RemoveLot)},
    {"nTSSG_cLotImposterDisplay_Load3D", 0x2af430, 32, 0x0804c18d, MemberAddress(&cLotImposterDisplay::Load3D)},
    {"nTSSG_cLotImposterDisplay_Load2D", 0x2af250, 32, 0xdc483dec, MemberAddress(&cLotImposterDisplay::Load2D)},
    {"nTSSG_cLotImposterDisplay_Reload2D", 0x2b3520, 32, 0x112046fd, MemberAddress(&cLotImposterDisplay::Reload2D)},
    {"nTSSG_cLotImposterDisplay_FaceLoad3D", 0x2b2010, 15, 0x184a4ac7,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceLoad3D)},
    // The 8-byte adjustor thunk of face slot 6 (as the faces' QueryInterface thunks above): ours the face's member.
    {"nTSSG_cLotImposterDisplay_FaceLoad2D", 0x2b2000, 8, 0x607274c6,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::FaceLoad2D)},
    // Rows LT2c4b / LT2c4c (lane 261112l): a lot's effect and adding a lot.
    {"nTSSG_cLotImposterDisplay_RefreshLot", 0x2aeb80, 32, 0x9e66ca90, MemberAddress(&cLotImposterDisplay::RefreshLot)},
    {"nTSSG_cLotImposterDisplay_AddLot", 0x2ae460, 32, 0xe3a6830b, MemberAddress(&cLotImposterDisplay::AddLot)},
    // The +0xc face's slot 3 (row LT2c4c).
    {"nTSSG_cLotImposterDisplay_DoMessage", 0x2b0890, 32, 0xa919706e,
     reinterpret_cast<void *>(&cLotImposterDisplayAdapters::MessageFaceDoMessage)},
};

REGISTER_HOOKS(kHooks);

} // namespace
