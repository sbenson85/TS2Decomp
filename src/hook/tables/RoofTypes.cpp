#include "hook/SGRoofCode.h"
#include "hook/hooks.h"
#include "compgeom/Dot2.h"
#include "sg/RoofCover.h"
#include "sg/cBaseSGRoof.h"
#include "sg/cGableRoof.h"
#include "sg/cHalfGableRoof.h"
#include "sg/cPagodaGableRoof.h"
#include "sg/SnowLayer.h"
#include "sg/SnowRoofFaces.h"
#include "sg/SquareSnowRoofTypes.h"
#include "world/cBaseRoofType.h"
#include "world/cPlainRoofTypes.h"

namespace {

// Virtual members are hooked through qualified calls: a member pointer would name the vcall thunk. Destructors and
// constructors go the same way.
template <class T>
[[msvc::forceinline_calls]] void __fastcall Destroy(T *self, void *)
{
    self->T::~T();
}
template <class T>
[[msvc::forceinline_calls]] T *__fastcall DeletingDestructor(T *self, void *, uint32_t flags)
{
    self->T::~T();
    if (flags & 1) ::operator delete(self, sizeof(T));
    return self;
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall ResizeHeights(T *self, void *)
{
    return self->T::ResizeHeights();
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall SetPitch(T *self, void *, float pitch)
{
    return self->T::SetPitch(pitch);
}
template <class T>
[[msvc::forceinline_calls]] float __fastcall InterpolatedHeight(T *self, void *, float x, float y, float margin)
{
    return self->T::InterpolatedHeight(x, y, margin);
}
template <class T>
[[msvc::forceinline_calls]] float __fastcall CellHeight(T *self, void *, float x, float y, float margin)
{
    return self->T::CellHeight(x, y, margin);
}
template <class T>
[[msvc::forceinline_calls]] bool __fastcall ContainsVertex(T *self, void *, float x, float y)
{
    return self->T::ContainsVertex(x, y);
}
template <class T>
[[msvc::forceinline_calls]] bool __fastcall NearCorners(T *self, void *, float x, float y)
{
    return self->T::NearCorners(x, y);
}
template <class T>
[[msvc::forceinline_calls]] bool __fastcall IsOverEaves(T *self, void *, float x, float y)
{
    return self->T::IsOverEaves(x, y);
}
template <class T>
[[msvc::forceinline_calls]] bool __fastcall OverlapsRect(T *self, void *, float minX, float maxX, float minY, float maxY)
{
    return self->T::OverlapsRect(minX, maxX, minY, maxY);
}
template <class T>
[[msvc::forceinline_calls]] float __fastcall VertexHeight(T *self, void *, uint32_t i, uint32_t j)
{
    return self->T::VertexHeight(i, j);
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall BuildHeights(T *self, void *)
{
    return self->T::BuildHeights();
}
template <class T>
[[msvc::forceinline_calls]] bool __fastcall SurfaceNormal(T *self, void *, float x, float y, float *normal, float margin)
{
    return self->T::SurfaceNormal(x, y, normal, margin);
}
template <class T>
[[msvc::forceinline_calls]] uint8_t __fastcall RidgeEdges(T *self, void *, float x, float y)
{
    return self->T::RidgeEdges(x, y);
}
template <class T>
[[msvc::forceinline_calls]] float __fastcall RidgeHeight(T *self, void *)
{
    return self->T::RidgeHeight();
}
template <class T>
[[msvc::forceinline_calls]] uint8_t __fastcall HipEdges(T *self, void *, float x, float y)
{
    return self->T::HipEdges(x, y);
}
template <class T>
[[msvc::forceinline_calls]] T *__fastcall Construct3(void *memory, void *, uint32_t roofId, const nTSWorld::tRoofCorner &corner0, const nTSWorld::tRoofCorner &corner1)
{
    return ::new (memory) T(roofId, corner0, corner1);
}
template <class T>
[[msvc::forceinline_calls]] T *__fastcall Construct4(void *memory, void *, uint32_t roofId, const nTSWorld::tRoofCorner &corner0, const nTSWorld::tRoofCorner &corner1, int32_t type)
{
    return ::new (memory) T(roofId, corner0, corner1, type);
}
// The octagon's constructor also takes whether to clamp its extent to the world.
[[msvc::forceinline_calls]] nTSWorld::cOctogonalRoofType *__fastcall ConstructOctogonal(void *memory, void *, uint32_t roofId, const nTSWorld::tRoofCorner &corner0, const nTSWorld::tRoofCorner &corner1, uint8_t clampToWorld, int32_t type)
{
    return ::new (memory) nTSWorld::cOctogonalRoofType(roofId, corner0, corner1, clampToWorld, type);
}

// Lane 261116a (row LT3c): the roof types' bases. nTSWorld::cBaseRoofType's own slots and cell helpers.
const HookSpec kHooks[] = {
    {"FUN_a07f58f0", 0x7f58f0, 32, 0xf36ca9c4, reinterpret_cast<void *>(&Destroy<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf3", 0x7f5b60, 32, 0x8e912111, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf7", 0x7fc760, 32, 0xbcd97d56, reinterpret_cast<void *>(&ResizeHeights<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf8", 0x7fe610, 14, 0xbebc1cb5, reinterpret_cast<void *>(&SetPitch<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf9", 0x7fbb90, 32, 0xff28e48c, reinterpret_cast<void *>(&InterpolatedHeight<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf10", 0x7f7e70, 32, 0x38b1040f, reinterpret_cast<void *>(&CellHeight<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf15", 0x7fc9e0, 32, 0xe220a33f, reinterpret_cast<void *>(&ContainsVertex<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf16", 0x7fcb60, 32, 0xccfa6551, reinterpret_cast<void *>(&NearCorners<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf17", 0x7fcc60, 32, 0x5eb04d74, reinterpret_cast<void *>(&IsOverEaves<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf18", 0x7f79c0, 32, 0xa866b506, reinterpret_cast<void *>(&OverlapsRect<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseRoofType_vf20", 0x7f7b60, 32, 0x37ad5e65, reinterpret_cast<void *>(&VertexHeight<nTSWorld::cBaseRoofType>)},
    {"FUN_a0800440", 0x800440, 29, 0x2c7b51ad, reinterpret_cast<void *>(&nTSWorld::RoofEavesDrop)},
    {"FUN_a07f7a40", 0x7f7a40, 32, 0xdfa00d0c, reinterpret_cast<void *>(&nTSWorld::RoofHalfCellFraction)},
    {"FUN_a07fdd10", 0x7fdd10, 32, 0x8d30b786, MemberAddress<&nTSWorld::tRoofTriangle::Test>()},
    {"FUN_a07f4d70", 0x7f4d70, 32, 0x83255286, MemberAddress<&nTSWorld::tRoofTriangle::BuildDiagonalUpperLeft>()},
    {"FUN_a07f4e20", 0x7f4e20, 32, 0x4a22d00c, MemberAddress<&nTSWorld::tRoofTriangle::BuildDiagonalLowerRight>()},
    {"FUN_a07f5660", 0x7f5660, 32, 0x4a22d00c, MemberAddress<&nTSWorld::tRoofTriangle::BuildAntiLowerLeft>()},
    {"FUN_a07f5710", 0x7f5710, 32, 0x4a28535e, MemberAddress<&nTSWorld::tRoofTriangle::BuildAntiUpperRight>()},
    // The gable types. Their shared bodies (shared_vf_7f86d0, 7fd600, 7f8300, 7f60e0) are also the scene-graph roofs'
    // (constructed by the original): not hooked.
    {"nTSWorld_cGableRoofType_vf6", 0x7f6200, 32, 0xbd979f6d, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cGableRoofType>)},
    {"FUN_a07fe920", 0x7fe920, 32, 0x82ce0527, reinterpret_cast<void *>(&nTSWorld::BuildGableHeights)},
    {"FUN_a07fea40", 0x7fea40, 32, 0x494e80f2, reinterpret_cast<void *>(&nTSWorld::BuildHalfGableHeights)},
    {"nTSWorld_cHalfGableRoofType_vf6", 0x7f6250, 32, 0x2cedebfc, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_vf11", 0x7f8950, 32, 0x74aacdab, reinterpret_cast<void *>(&SurfaceNormal<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_vf13", 0x7fd740, 32, 0x079ce2d7, reinterpret_cast<void *>(&RidgeEdges<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_vf14", 0x7f8400, 32, 0xbc6fb74f, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cTallGableRoofType_vf14", 0x7f8630, 32, 0xc7c17a8c, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cTallGableRoofType>)},
    // Lane 261211g (Milestone L): the ten plain roof types' constructors, destructors and own slots, and the mansard's
    // and quads' free helpers. Their folded bodies (shared_vf_7fc860, 7fd600, 7f8300, 3ec350) are not hooked.
    {"nTSWorld_cGableRoofType_ctor", 0x7f4ed0, 32, 0x69e86298, reinterpret_cast<void *>(&Construct4<nTSWorld::cGableRoofType>)},
    {"nTSWorld_cGableRoofType_dtor", 0x7f5a30, 18, 0x66a69553, reinterpret_cast<void *>(&Destroy<nTSWorld::cGableRoofType>)},
    {"nTSWorld_cGableRoofType_vf3", 0x7f5cb0, 32, 0x79f011c2, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_ctor", 0x7f50c0, 32, 0x69e86298, reinterpret_cast<void *>(&Construct4<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_dtor", 0x7f5a70, 18, 0xd0205a2e, reinterpret_cast<void *>(&Destroy<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cHalfGableRoofType_vf3", 0x7f5cf0, 32, 0xc47d8069, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cHalfGableRoofType>)},
    {"nTSWorld_cTallGableRoofType_ctor", 0x7f57c0, 32, 0xcd92abbe, reinterpret_cast<void *>(&Construct3<nTSWorld::cTallGableRoofType>)},
    {"nTSWorld_cTallGableRoofType_dtor", 0x7f5b10, 18, 0xc97c2857, reinterpret_cast<void *>(&Destroy<nTSWorld::cTallGableRoofType>)},
    {"nTSWorld_cTallGableRoofType_vf3", 0x7f5d90, 32, 0x512b1658, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cTallGableRoofType>)},
    {"nTSWorld_cHippedRoofType_ctor", 0x7f52a0, 32, 0x69e86298, reinterpret_cast<void *>(&Construct4<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHippedRoofType_dtor", 0x7f5ab0, 18, 0x307acd46, reinterpret_cast<void *>(&Destroy<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHippedRoofType_vf3", 0x7f5d30, 32, 0x423f78ba, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHippedRoofType_vf6", 0x7f6530, 32, 0x215bb812, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHippedRoofType_vf11", 0x7fa3c0, 32, 0x56ddc03f, reinterpret_cast<void *>(&SurfaceNormal<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHippedRoofType_vf12", 0x7fd080, 32, 0x3a36b7ff, reinterpret_cast<void *>(&HipEdges<nTSWorld::cHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_ctor", 0x7f5240, 32, 0x89457bf0, reinterpret_cast<void *>(&Construct3<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_dtor", 0x7f5a90, 18, 0xe9a71e01, reinterpret_cast<void *>(&Destroy<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_vf3", 0x7f5d10, 32, 0xf141334f, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_vf6", 0x7f62c0, 32, 0x68d45dd8, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_vf11", 0x7f8ad0, 32, 0xe7a0eac9, reinterpret_cast<void *>(&SurfaceNormal<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_vf12", 0x7fcf00, 32, 0xfff52b07, reinterpret_cast<void *>(&HipEdges<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cHalfHippedRoofType_vf14", 0x7f8490, 32, 0x167d0211, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cHalfHippedRoofType>)},
    {"nTSWorld_cMansardRoofType_ctor", 0x7f5420, 32, 0x5af30126, reinterpret_cast<void *>(&Construct3<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_dtor", 0x7f5ad0, 18, 0x48b32731, reinterpret_cast<void *>(&Destroy<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf3", 0x7f5d50, 32, 0x4ccca2e4, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf6", 0x7f6580, 32, 0x8f005f04, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf11", 0x7fb090, 32, 0xf2ffbc0b, reinterpret_cast<void *>(&SurfaceNormal<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf12", 0x7fd160, 32, 0xb558b8fe, reinterpret_cast<void *>(&HipEdges<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf13", 0x7fd890, 32, 0xe1b40fcf, reinterpret_cast<void *>(&RidgeEdges<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cMansardRoofType_vf14", 0x7f85c0, 32, 0x4a69467f, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cMansardRoofType>)},
    {"nTSWorld_cConicalRoofType_ctor", 0x7f4770, 32, 0x5651b571, reinterpret_cast<void *>(&Construct3<nTSWorld::cConicalRoofType>)},
    {"nTSWorld_cConicalRoofType_dtor", 0x7f5950, 18, 0x4d54cd0b, reinterpret_cast<void *>(&Destroy<nTSWorld::cConicalRoofType>)},
    {"nTSWorld_cConicalRoofType_vf3", 0x7f5b80, 32, 0x50902da4, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cConicalRoofType>)},
    {"nTSWorld_cConicalRoofType_vf9", 0x7fbf50, 32, 0x8540ea29, reinterpret_cast<void *>(&InterpolatedHeight<nTSWorld::cConicalRoofType>)},
    {"nTSWorld_cDomeRoofType_ctor", 0x7f4d30, 32, 0x73339578, reinterpret_cast<void *>(&Construct3<nTSWorld::cDomeRoofType>)},
    {"nTSWorld_cDomeRoofType_dtor", 0x7f5a10, 18, 0x6780035d, reinterpret_cast<void *>(&Destroy<nTSWorld::cDomeRoofType>)},
    {"nTSWorld_cDomeRoofType_vf3", 0x7f5c90, 32, 0xca8e5a37, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDomeRoofType>)},
    {"nTSWorld_cDomeRoofType_vf9", 0x7fc130, 32, 0xd9f194b2, reinterpret_cast<void *>(&InterpolatedHeight<nTSWorld::cDomeRoofType>)},
    {"nTSWorld_cOctogonalRoofType_ctor", 0x7f5460, 32, 0x033cdf81, reinterpret_cast<void *>(&ConstructOctogonal)},
    {"nTSWorld_cOctogonalRoofType_dtor", 0x7f5af0, 18, 0x70e43d27, reinterpret_cast<void *>(&Destroy<nTSWorld::cOctogonalRoofType>)},
    {"nTSWorld_cOctogonalRoofType_vf3", 0x7f5d70, 32, 0xffb2e911, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cOctogonalRoofType>)},
    {"nTSWorld_cOctogonalRoofType_vf7", 0x7fc8e0, 32, 0xc906988f, reinterpret_cast<void *>(&ResizeHeights<nTSWorld::cOctogonalRoofType>)},
    {"nTSWorld_cOctogonalRoofType_vf9", 0x7fc330, 32, 0x23db8134, reinterpret_cast<void *>(&InterpolatedHeight<nTSWorld::cOctogonalRoofType>)},
    {"nTSWorld_cGlassGableRoofType_ctor", 0x7f5050, 32, 0x06e4c6d7, reinterpret_cast<void *>(&Construct3<nTSWorld::cGlassGableRoofType>)},
    {"nTSWorld_cGlassGableRoofType_dtor", 0x7f5a50, 18, 0x2ae4056d, reinterpret_cast<void *>(&Destroy<nTSWorld::cGlassGableRoofType>)},
    {"nTSWorld_cGlassGableRoofType_vf3", 0x7f5cd0, 32, 0x7703cb9c, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cGlassGableRoofType>)},
    {"nTSWorld_cGlassGableRoofType_vf8", 0x7fe620, 10, 0x6bc2564a, reinterpret_cast<void *>(&SetPitch<nTSWorld::cGlassGableRoofType>)},
    {"nTSWorld_cGlassGableRoofType_vf14", 0x7f8380, 32, 0x3642f6ac, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cGlassGableRoofType>)},
    {"nTSWorld_cGlassGableRoofType_vf20", 0x7f7c20, 32, 0x0e5b8043, reinterpret_cast<void *>(&VertexHeight<nTSWorld::cGlassGableRoofType>)},
    {"BuildMansardHeights", 0x7f6660, 32, 0xc2fd150a, reinterpret_cast<void *>(&nTSWorld::BuildMansardHeights)},
    {"MansardHipEdges", 0x7ffd50, 32, 0xe4a73bb2, reinterpret_cast<void *>(&nTSWorld::MansardHipEdges)},
    {"RoofQuadHolds", 0x7fda60, 32, 0x999f7f2d, reinterpret_cast<void *>(&nTSWorld::RoofQuadHolds)},
    // Lane 261116b: the pagoda builders, their Bezier curve, and the x87 2D dot product the roofs, the lighting manager
    // and the wall diffusion share.
    {"FUN_a07feb60", 0x7feb60, 32, 0xf8446f82, reinterpret_cast<void *>(&nTSWorld::BuildPagodaHeights)},
    {"FUN_a07ff150", 0x7ff150, 32, 0x7eba954e, reinterpret_cast<void *>(&nTSWorld::BuildHalfPagodaHeights)},
    {"FUN_a0800280", 0x800280, 32, 0x9d9f0d79, reinterpret_cast<void *>(&nTSWorld::RoofBezierPoint)},
    {"FUN_a019d250", 0x19d250, 21, 0x8d79d644, reinterpret_cast<void *>(&nGZCompGeom::Dot2X87)},
    // Lane 261116c (row LT3c2): the scene-graph roofs' base, nTSSG::cBaseSGRoof's small slots.
    {"nTSSG_cBaseSGRoof_vf3", 0x3d4230, 32, 0x529e062b, reinterpret_cast<void *>(&sgcode_cBaseSGRoofDelete)},
    {"nTSSG_cBaseSGRoof_vf6", 0x3ec5c0, 32, 0x3af742c6, reinterpret_cast<void *>(&sgcode_cBaseSGRoofCreateParts)},
    {"nTSSG_cBaseSGRoof_vf7", 0x3f2be0, 32, 0x48510b76, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddBuilders)},
    {"nTSSG_cBaseSGRoof_vf8", 0x3d9cd0, 11, 0xafd6ea22, reinterpret_cast<void *>(&sgcode_cBaseSGRoofClearParts)},
    {"nTSSG_cBaseSGRoof_vf9", 0x3d5440, 32, 0x50c90623, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddGridPositions)},
    {"nTSSG_cBaseSGRoof_vf10", 0x3d4f40, 32, 0xed8a0ae5, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddDiagonalGridPositions)},
    {"nTSSG_cBaseSGRoof_vf11", 0x3d5ce0, 32, 0x1d4140ed, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddGridTexCoords)},
    {"nTSSG_cBaseSGRoof_vf21", 0x3f12e0, 32, 0xe5a1685f, reinterpret_cast<void *>(&sgcode_cBaseSGRoofDetachShape)},
    // Lane 261116d (row LT3d): cBaseSGRoof's builders.
    {"nTSSG_cBaseSGRoof_vf12", 0x3e89e0, 32, 0x56e114fc, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddEdgeFaces)},
    {"nTSSG_cBaseSGRoof_vf13", 0x3e9d20, 32, 0xf26b4398, reinterpret_cast<void *>(&sgcode_cBaseSGRoofAddDiagonalEdgeFaces)},
    {"nTSSG_RoofEdgeLine_IsOnLine", 0x18eb90, 32, 0x427aba30, MemberAddress(&nTSSG::RoofEdgeLine::IsOnLine)},
    // Lane 261116e (row LT3d): the roof cover tests the builders ask, and their footprint helper.
    {"RoofObjectBounds", 0x3f1480, 32, 0xb5ed6643, reinterpret_cast<void *>(&nTSSG::RoofObjectBounds)},
    {"IsRoofInnerEdgeOnOtherRoof", 0x3edd90, 32, 0x8e6ad8a3, reinterpret_cast<void *>(&nTSSG::IsRoofInnerEdgeOnOtherRoof)},
    {"IsRoofPointCovered", 0x3ed460, 32, 0xdebb997b, reinterpret_cast<void *>(&nTSSG::IsRoofPointCovered)},
    {"IsRoofEdgeCovered", 0x3ecf00, 32, 0xa87b44a2, reinterpret_cast<void *>(&nTSSG::IsRoofEdgeCovered)},
    {"nTSSG_cGableRoof_ctor", 0x3d1ad0, 32, 0x5947696d, reinterpret_cast<void *>(&sgcode_cGableRoofCtor)},
    {"nTSSG_cHalfGableRoof_ctor", 0x3d1df0, 32, 0x0b82a16a, reinterpret_cast<void *>(&sgcode_cHalfGableRoofCtor)},
    {"nTSSG_cTallGableRoof_ctor", 0x3d2820, 32, 0x4f54bd8e, reinterpret_cast<void *>(&sgcode_cTallGableRoofCtor)},
    {"nTSSG_cPagodaGableRoof_ctor", 0x3d26a0, 32, 0x87b983bd, reinterpret_cast<void *>(&sgcode_cPagodaGableRoofCtor)},
    {"nTSSG_cPagodaHalfGableRoof_ctor", 0x3d2720, 32, 0xed68a10a, reinterpret_cast<void *>(&sgcode_cPagodaHalfGableRoofCtor)},
    // Lane 261116f (row LT3e): the plain gable scene roofs. shared_vf_3e0fc0 is referenced only by the gable, tall gable
    // and glass gable vtables (docs/verification.md, one family); shared_vf_3ec440 (19 roofs) stays unhooked.
    {"shared_vf_3e0fc0", 0x3e0fc0, 32, 0x6a139665, reinterpret_cast<void *>(&sgcode_cGableRoofAddTopFaces)},
    {"FUN_a03d3560", 0x3d3560, 32, 0x1cec2f5e, reinterpret_cast<void *>(&sgcode_cGableRoofDtor)},
    {"nTSSG_cGableRoof_vf3", 0x3d45e0, 32, 0x4f0ecce0, reinterpret_cast<void *>(&sgcode_cGableRoofDelete)},
    {"nTSSG_cGableRoof_vf19", 0x3ef2e0, 32, 0xc0d6cc10, reinterpret_cast<void *>(&sgcode_cGableRoofRebuild)},
    {"nTSSG_cGableRoof_vf24", 0x3eb0d0, 32, 0xa3c8fca9, reinterpret_cast<void *>(&sgcode_cGableRoofBuildMesh)},
    {"FUN_a03ed7e0", 0x3ed7e0, 32, 0xa1d05573, reinterpret_cast<void *>(&nTSSG::IsPagodaPointCovered)},
    // Lane 261117n (row LT3g4): the square snow roofs' lifetimes.
    {"FUN_a03d0e10", 0x3d0e10, 32, 0x45de2605, reinterpret_cast<void *>(&sgcode_cConicalRoofSnowCtor)},
    {"FUN_a03d19f0", 0x3d19f0, 32, 0x37cf5536, reinterpret_cast<void *>(&sgcode_cDomeRoofSnowCtor)},
    {"FUN_a03d1bc0", 0x3d1bc0, 32, 0x5947696d, reinterpret_cast<void *>(&sgcode_cGableRoofSnowCtor)},
    {"FUN_a03d1ee0", 0x3d1ee0, 32, 0x0b82a16a, reinterpret_cast<void *>(&sgcode_cHalfGableRoofSnowCtor)},
    {"FUN_a03d20b0", 0x3d20b0, 32, 0x2e054aa3, reinterpret_cast<void *>(&sgcode_cHalfHippedRoofSnowCtor)},
    {"FUN_a03d2280", 0x3d2280, 32, 0xb7c32ef1, reinterpret_cast<void *>(&sgcode_cHippedRoofSnowCtor)},
    {"FUN_a03d2400", 0x3d2400, 32, 0x569ea21b, reinterpret_cast<void *>(&sgcode_cMansardRoofSnowCtor)},
    {"FUN_a03d25c0", 0x3d25c0, 32, 0x6ad35647, reinterpret_cast<void *>(&sgcode_cOctogonalRoofSnowCtor)},
    {"FUN_a03d2900", 0x3d2900, 32, 0x4f54bd8e, reinterpret_cast<void *>(&sgcode_cTallGableRoofSnowCtor)},
    {"FUN_a03d26e0", 0x3d26e0, 32, 0x96aab6fd, reinterpret_cast<void *>(&sgcode_cPagodaGableRoofSnowCtor)},
    {"FUN_a03d2760", 0x3d2760, 32, 0x05ff2b0c, reinterpret_cast<void *>(&sgcode_cPagodaHalfGableRoofSnowCtor)},
    {"FUN_a03d27e0", 0x3d27e0, 32, 0x4e11fb1d, reinterpret_cast<void *>(&sgcode_cPagodaHippedRoofSnowCtor)},
    // Lane 261118i (row LT3g5): the snow layer's two __cdecl grid helpers and the faces' four helpers.
    {"nTSSG_SnowNoiseAlongNormals", 0x3f3060, 32, 0xecb7b6ca, reinterpret_cast<void *>(&nTSSG::SnowNoiseAlongNormals)},
    {"nTSSG_AddSnowGridFaces", 0x3d9e80, 32, 0x64099774, reinterpret_cast<void *>(&nTSSG::AddSnowGridFaces)},
    {"nTSSG_SmoothSnowNormals", 0x3db310, 32, 0xc93a4bc7, reinterpret_cast<void *>(&nTSSG::SmoothSnowNormals)},
    {"nTSSG_TakeRoofNormals", 0x3ebdd0, 32, 0x192b5384, reinterpret_cast<void *>(&nTSSG::TakeRoofNormals)},
    {"nTSSG_PinRoofNormals", 0x3ebf60, 32, 0x587375e6, reinterpret_cast<void *>(&nTSSG::PinRoofNormals)},
    {"nTSSG_SnowTexCoordAxis", 0x3ec4d0, 32, 0x895b73cd, reinterpret_cast<void *>(&nTSSG::SnowTexCoordAxis)},
};

REGISTER_HOOKS(kHooks);

} // namespace
