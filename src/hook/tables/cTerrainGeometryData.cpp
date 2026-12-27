#include "hook/hooks.h"
#include "sg/cTerrainGeometryData.h"

#include <new>

namespace {

using Data = nTSSG::cTerrainGeometryData;
using BoundBox = nGZCompGeom::BoundBox;
using nTSSG::cITerrainData;

// The slot bodies' and the constructor's ABI (thiscall as fastcall with an unused edx).
struct Adapters {
    static Data *__fastcall Construct(Data *self, void *) { return ::new (self) Data; }
    static void __fastcall Destruct(Data *self, void *) { self->Data::~Data(); }
    static Data *__fastcall DeletingDestruct(Data *self, void *, uint32_t flags)
    {
        self->Data::~Data();
        if (flags & 1) ::operator delete(self, sizeof(Data));
        return self;
    }
    static void __fastcall DestructSubset(Data::cSubset *self, void *) { self->Data::cSubset::~cSubset(); }
    static Data::cSubset *__fastcall DeletingDestructSubset(Data::cSubset *self, void *, uint32_t flags)
    {
        self->Data::cSubset::~cSubset();
        if (flags & 1) ::operator delete(self, sizeof(Data::cSubset));
        return self;
    }
    static bool __fastcall QueryInterface(Data *self, void *, uint32_t riid, void **out)
    {
        return self->Data::QueryInterface(riid, out);
    }

    // cITSEffectMap's slots: `this` is the face at +8.
    static void __fastcall GetBounds(cITSEffectMap *face, void *, float *minX, float *minY, float *maxX, float *maxY)
    {
        static_cast<Data *>(face)->Data::GetBounds(minX, minY, maxX, maxY);
    }
    static bool __fastcall Contains(cITSEffectMap *face, void *, float x, float y)
    {
        return static_cast<Data *>(face)->Data::Contains(x, y);
    }
    static float __fastcall GetHeight(cITSEffectMap *face, void *, float x, float y)
    {
        return static_cast<Data *>(face)->Data::GetHeight(x, y);
    }
    static fx::Vector3 *__fastcall GetNormal(cITSEffectMap *face, void *, fx::Vector3 *normal, float x, float y)
    {
        return static_cast<Data *>(face)->Data::GetNormal(normal, x, y);
    }

    // cITerrainData's slots: `this` is the face at +0xc.
    static void __fastcall GetGrid(cITerrainData *face, void *, const float **vertices, const float **normals,
                                   const float **texcoords, int32_t *columnStride, int32_t *rowStride)
    {
        static_cast<Data *>(face)->Data::GetGrid(vertices, normals, texcoords, columnStride, rowStride);
    }
    static void __fastcall GetCellsBound(cITerrainData *face, void *, const int32_t *cells, BoundBox *bound)
    {
        static_cast<Data *>(face)->Data::GetCellsBound(cells, bound);
    }
    static void __fastcall GetBound(cITerrainData *face, void *, BoundBox *bound)
    {
        static_cast<Data *>(face)->Data::GetBound(bound);
    }
};

const HookSpec kHooks[] = {
    {"nTSSG_cTerrainGeometryData_Construct", 0x3b2000, 32, 0x1dfdab92, reinterpret_cast<void *>(&Adapters::Construct)},
    {"nTSSG_cTerrainGeometryData_Destruct", 0x3b2400, 32, 0x52a8088d, reinterpret_cast<void *>(&Adapters::Destruct)},
    {"nTSSG_cTerrainGeometryData_DeletingDestruct", 0x3b2650, 32, 0xb6b8a841, reinterpret_cast<void *>(&Adapters::DeletingDestruct)},
    {"nTSSG_cTerrainGeometryData_DestructSubset", 0x3b22c0, 32, 0x077f2c44, reinterpret_cast<void *>(&Adapters::DestructSubset)},
    {"nTSSG_cTerrainGeometryData_DeletingDestructSubset", 0x3b2630, 32, 0x60dd872b, reinterpret_cast<void *>(&Adapters::DeletingDestructSubset)},
    {"nTSSG_cTerrainGeometryData_QueryInterface", 0x3b4330, 32, 0xc7dc1870, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"nTSSG_cTerrainGeometryData_GetBounds", 0x3b3140, 32, 0xd6f38b4d, reinterpret_cast<void *>(&Adapters::GetBounds)},
    {"nTSSG_cTerrainGeometryData_Contains", 0x3b4000, 32, 0xadb0af4d, reinterpret_cast<void *>(&Adapters::Contains)},
    {"nTSSG_cTerrainGeometryData_GetHeight", 0x3b34a0, 32, 0x61a435a5, reinterpret_cast<void *>(&Adapters::GetHeight)},
    {"nTSSG_cTerrainGeometryData_GetNormal", 0x3b3d40, 32, 0x279e11a3, reinterpret_cast<void *>(&Adapters::GetNormal)},
    {"nTSSG_cTerrainGeometryData_GetGrid", 0x3b33e0, 32, 0x4c4fa3ac, reinterpret_cast<void *>(&Adapters::GetGrid)},
    {"nTSSG_cTerrainGeometryData_GetCellsBound", 0x3b3290, 32, 0x534ff642, reinterpret_cast<void *>(&Adapters::GetCellsBound)},
    {"nTSSG_cTerrainGeometryData_GetBound", 0x3b33c0, 30, 0x4c2913ae, reinterpret_cast<void *>(&Adapters::GetBound)},
    {"nTSSG_cTerrainGeometryData_Setup", 0x3b3850, 32, 0x8c6718bf, MemberAddress<&Data::Setup>()},
    {"nTSSG_cTerrainGeometryData_Clear", 0x3b4e70, 32, 0x7aa7748b, MemberAddress<&Data::Clear>()},
    {"nTSSG_cTerrainGeometryData_SetVertexHeight", 0x3b5080, 32, 0xa9eceba3, MemberAddress<&Data::SetVertexHeight>()},
    {"nTSSG_cTerrainGeometryData_GetVertexHeight", 0x3b58c0, 17, 0xfa739871, MemberAddress<&Data::GetVertexHeight>()},
    {"nTSSG_cTerrainGeometryData_GetVertex", 0x3b3420, 32, 0xff420c35, MemberAddress<&Data::GetVertex>()},
    {"nTSSG_cTerrainGeometryData_GetPosition", 0x3b3470, 32, 0xe18d619e, MemberAddress<&Data::GetPosition>()},
    {"nTSSG_cTerrainGeometryData_GetHeightInTiles", 0x3b3ff0, 7, 0xf9d6a937, MemberAddress<&Data::GetHeightInTiles>()},
    {"nTSSG_cTerrainGeometryData_UpdateCliffs", 0x3b40c0, 32, 0x4c3ed914, MemberAddress<&Data::UpdateCliffs>()},
    {"nTSSG_cTerrainGeometryData_UpdateCollision", 0x3b5710, 32, 0x4ab58739, MemberAddress<&Data::UpdateCollision>()},
    {"nTSSG_cTerrainGeometryData_SetCollisionEnabled", 0x3b53d0, 13, 0x0cec8baa, MemberAddress<&Data::SetCollisionEnabled>()},
    {"nTSSG_cTerrainGeometryData_ClearSubsetsChanged", 0x3b3cf0, 12, 0xf8006f18, MemberAddress<&Data::ClearSubsetsChanged>()},
    {"nTSSG_cTerrainGeometryData_MarkTriangle", 0x3b35e0, 32, 0x864c0959, MemberAddress<&Data::MarkTriangle>()},
    {"nTSSG_cTerrainGeometryData_UnmarkTriangle", 0x3b5580, 32, 0xb3f9a1a3, MemberAddress<&Data::UnmarkTriangle>()},
    {"nTSSG_cTerrainGeometryData_GetBaseSubset", 0x3b31d0, 32, 0xfbe91152, MemberAddress<&Data::GetBaseSubset>()},
    {"nTSSG_cTerrainGeometryData_GetLayerSubsets", 0x3b3200, 32, 0x4ca39d80, MemberAddress<&Data::GetLayerSubsets>()},
    {"nTSSG_cTerrainGeometryData_SetBaseSubsetByName", 0x3b5030, 32, 0x629aa994, MemberAddress<&Data::SetBaseSubsetByName>()},
    {"nTSSG_cTerrainGeometryData_SetLayerSubsetsByNames", 0x3b53e0, 32, 0x81e74b4b, MemberAddress<&Data::SetLayerSubsetsByNames>()},
    {"nTSSG_cTerrainGeometryData_ClearTriangleSubsets", 0x3b4da0, 32, 0x9c027f81, MemberAddress<&Data::ClearTriangleSubsets>()},
    {"nTSSG_cTerrainGeometryData_GrowRect", 0x3b2680, 32, 0x1787337f, reinterpret_cast<void *>(&Data::GrowRect)},
    {"nTSSG_cTerrainGeometryData_FindOrAddSubset", 0x3b55f0, 32, 0xe2e6d830, MemberAddress<&Data::FindOrAddSubset>()},
    {"nTSSG_cTerrainGeometryData_AddSubset", 0x3b26b0, 32, 0xd4642c49, MemberAddress<&Data::AddSubset>()},
    {"nTSSG_cTerrainGeometryData_SetBaseSubset", 0x3b2970, 32, 0xcafb8ab9, MemberAddress<&Data::SetBaseSubset>()},
    {"nTSSG_cTerrainGeometryData_AddLayerSubset", 0x3b29c0, 32, 0x0b9bf11f, MemberAddress<&Data::AddLayerSubset>()},
    {"nTSSG_cTerrainGeometryData_RemoveBaseSubset", 0x3b4c30, 32, 0xd729274b, MemberAddress<&Data::RemoveBaseSubset>()},
    {"nTSSG_cTerrainGeometryData_RemoveLayerSubset", 0x3b4c80, 32, 0x7572aa0d, MemberAddress<&Data::RemoveLayerSubset>()},
    {"nTSSG_cTerrainGeometryData_AddTriangleToSubset", 0x3b2a20, 32, 0x0bf6afd2, MemberAddress<&Data::AddTriangleToSubset>()},
    {"nTSSG_cTerrainGeometryData_RemoveTriangleFromSubset", 0x3b4d60, 32, 0x2fc085fa, MemberAddress<&Data::RemoveTriangleFromSubset>()},
    {"nTSSG_cTerrainGeometryData_InitVertex", 0x3b37e0, 32, 0xbd7bb9cc, MemberAddress<&Data::InitVertex>()},
    {"nTSSG_cTerrainGeometryData_FillCornerTables", 0x3b2fa0, 32, 0xca5e4647, MemberAddress<&Data::FillCornerTables>()},
    {"nTSSG_cTerrainGeometryData_BuildCollision", 0x3b3610, 32, 0x2e132afa, MemberAddress<&Data::BuildCollision>()},
    {"nTSSG_cTerrainGeometryData_ResetCollision", 0x3b3110, 32, 0x5452737a, MemberAddress<&Data::ResetCollision>()},
    {"nTSSG_cTerrainGeometryData_SetVertexZ", 0x3b5360, 32, 0xa8f047a7, MemberAddress<&Data::SetVertexZ>()},
    {"nTSSG_cTerrainGeometryData_UpdateCentreHeight", 0x3b2a80, 32, 0x7b0b9c68, MemberAddress<&Data::UpdateCentreHeight>()},
    {"nTSSG_cTerrainGeometryData_ComputeTriangleNormal", 0x3b2b00, 32, 0x7004b982, MemberAddress<&Data::ComputeTriangleNormal>()},
    {"nTSSG_cTerrainGeometryData_ComputeCentreNormal", 0x3b4900, 32, 0x8887c863, MemberAddress<&Data::ComputeCentreNormal>()},
    {"nTSSG_cTerrainGeometryData_ComputeGridNormal", 0x3b4a00, 32, 0x39e6c5c5, MemberAddress<&Data::ComputeGridNormal>()},
    {"nTSSG_cTerrainGeometryData_CornerIndex", 0x3b3d00, 32, 0x437018bd, MemberAddress<&Data::CornerIndex>()},
    {"nTSSG_cTerrainGeometryData_CentreIndex", 0x3b2cc0, 27, 0xc46b32d0, MemberAddress<&Data::CentreIndex>()},
    {"nTSSG_cTerrainGeometryData_CliffPlane", 0x3b2ce0, 32, 0x12774058, MemberAddress<&Data::CliffPlane>()},
    {"nTSSG_cTerrainGeometryData_RepaintRect", 0x3b57c0, 32, 0xccfba59e, MemberAddress<&Data::RepaintRect>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
