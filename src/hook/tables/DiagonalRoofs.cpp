#include "hook/hooks.h"
#include "world/cBaseDiagonalRoof.h"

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
[[msvc::forceinline_calls]] float __fastcall VertexHeight(T *self, void *, uint32_t i, uint32_t j)
{
    return self->T::VertexHeight(i, j);
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall RemoveEaves(T *self, void *)
{
    return self->T::RemoveEaves();
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall SetCorners(T *self, void *, const nTSWorld::tRoofCorner &a, const nTSWorld::tRoofCorner &b)
{
    return self->T::SetCorners(a, b);
}
template <class T>
[[msvc::forceinline_calls]] void __fastcall BuildHeights(T *self, void *)
{
    return self->T::BuildHeights();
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
template <class T>
[[msvc::forceinline_calls]] T *__fastcall Construct5(void *memory, void *, uint32_t roofId, const nTSWorld::tRoofCorner &corner0, const nTSWorld::tRoofCorner &corner1, int32_t type, uint8_t hasEaves)
{
    return ::new (memory) T(roofId, corner0, corner1, type, hasEaves);
}

// Lane 261116h (row LT3h): the diagonal roofs. nTSWorld::cBaseDiagonalRoof's own slots, the diagonal gable's slot 6 and
// the helpers. The folded bodies the scene-graph diagonal roofs share (shared_vf_7fd240, 7f8030, 3ec410: objects the
// original constructs) are not hooked (docs/verification.md, folded bodies).
// The +8 roof object's slots: this is that base.
[[msvc::forceinline_calls]] int32_t __fastcall XVertexCount(const nTSWorld::tRoofObject *self, void *)
{
    return static_cast<const nTSWorld::cBaseDiagonalRoof *>(self)->nTSWorld::cBaseDiagonalRoof::XVertexCount();
}
// The +8 roof object's slots: this is that base.
[[msvc::forceinline_calls]] int32_t __fastcall YVertexCount(const nTSWorld::tRoofObject *self, void *)
{
    return static_cast<const nTSWorld::cBaseDiagonalRoof *>(self)->nTSWorld::cBaseDiagonalRoof::YVertexCount();
}

const HookSpec kHooks[] = {
    {"nTSWorld_cBaseDiagonalRoof_vf3", 0x7f5b30, 32, 0x89ffa9b6, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf7", 0x7fc6d0, 32, 0xd9f6a768, reinterpret_cast<void *>(&ResizeHeights<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf9", 0x7fb6d0, 32, 0xe5eb3419, reinterpret_cast<void *>(&InterpolatedHeight<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf10", 0x7f7cb0, 32, 0x2c344a3a, reinterpret_cast<void *>(&CellHeight<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf15", 0x7fc9b0, 32, 0x374061c2, reinterpret_cast<void *>(&ContainsVertex<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf16", 0x7fcb30, 32, 0xc9969fb8, reinterpret_cast<void *>(&NearCorners<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf17", 0x7fcbf0, 32, 0xbcc11e9b, reinterpret_cast<void *>(&IsOverEaves<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf20", 0x7f7a90, 32, 0x30d4b34a, reinterpret_cast<void *>(&VertexHeight<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf21", 0x7fde30, 32, 0xd8380f4b, reinterpret_cast<void *>(&RemoveEaves<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_vf22", 0x7f6f00, 32, 0xccb11651, reinterpret_cast<void *>(&SetCorners<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cDiagonalGableRoofType_vf6", 0x7f5db0, 32, 0x24c9befe, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cDiagonalGableRoofType>)},
    {"FUN_a07fe630", 0x7fe630, 32, 0xfbf8e017, reinterpret_cast<void *>(&nTSWorld::RoofPointInQuad)},
    {"FUN_a07f7fd0", 0x7f7fd0, 32, 0x98960e76, MemberAddress<&nTSWorld::cBaseDiagonalRoof::ToDiagonal>()},
    {"nTSWorld_cBaseDiagonalRoof_roof_vf0", 0x7fe8a0, 14, 0x7ba5747d, reinterpret_cast<void *>(&XVertexCount)},
    {"nTSWorld_cBaseDiagonalRoof_roof_vf1", 0x7fe8b0, 14, 0x78a34f02, reinterpret_cast<void *>(&YVertexCount)},
    // Lane 261116j (row LT3h2): the constructors, the corner order, the types' destructors and deleting destructors.
    {"OrderRoofCorners", 0x7df5a0, 32, 0x9ff2d463, reinterpret_cast<void *>(&nTSWorld::OrderRoofCorners)},
    {"nTSWorld_cBaseRoofType_ctor", 0x7f46a0, 32, 0x90f891c0, reinterpret_cast<void *>(&Construct5<nTSWorld::cBaseRoofType>)},
    {"nTSWorld_cBaseDiagonalRoof_ctor", 0x7f45c0, 32, 0x26d910f6, reinterpret_cast<void *>(&Construct4<nTSWorld::cBaseDiagonalRoof>)},
    {"nTSWorld_cBaseDiagonalRoof_Init", 0x7f78d0, 32, 0x727b67ab, MemberAddress<&nTSWorld::cBaseDiagonalRoof::Init>()},
    {"nTSWorld_cDiagonalGableRoofType_ctor", 0x7f47b0, 32, 0x39e6f28d, reinterpret_cast<void *>(&Construct4<nTSWorld::cDiagonalGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_ctor", 0x7f4950, 32, 0x39e6f28d, reinterpret_cast<void *>(&Construct4<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_ctor", 0x7f4af0, 32, 0xcec69c9c, reinterpret_cast<void *>(&Construct3<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHippedRoofType_ctor", 0x7f4b40, 32, 0x39e6f28d, reinterpret_cast<void *>(&Construct4<nTSWorld::cDiagonalHippedRoofType>)},
    {"nTSWorld_cDiagonalTallGableRoofType_ctor", 0x7f4ce0, 32, 0x4829e3c1, reinterpret_cast<void *>(&Construct3<nTSWorld::cDiagonalTallGableRoofType>)},
    {"nTSWorld_cDiagonalGableRoofType_dtor", 0x7f5970, 18, 0x47c36aa5, reinterpret_cast<void *>(&Destroy<nTSWorld::cDiagonalGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_dtor", 0x7f5990, 18, 0x3cd9996b, reinterpret_cast<void *>(&Destroy<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_dtor", 0x7f59b0, 18, 0x15403367, reinterpret_cast<void *>(&Destroy<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHippedRoofType_dtor", 0x7f59d0, 18, 0x6e5ac0a9, reinterpret_cast<void *>(&Destroy<nTSWorld::cDiagonalHippedRoofType>)},
    {"nTSWorld_cDiagonalTallGableRoofType_dtor", 0x7f59f0, 18, 0x0ab6d453, reinterpret_cast<void *>(&Destroy<nTSWorld::cDiagonalTallGableRoofType>)},
    {"nTSWorld_cDiagonalGableRoofType_vf3", 0x7f5ba0, 32, 0x479617bf, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDiagonalGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_vf3", 0x7f5bd0, 32, 0xbe1da4c7, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_vf3", 0x7f5c00, 32, 0xcdb1f72f, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHippedRoofType_vf3", 0x7f5c30, 32, 0x86cd36d3, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDiagonalHippedRoofType>)},
    {"nTSWorld_cDiagonalTallGableRoofType_vf3", 0x7f5c60, 32, 0x6bdb629b, reinterpret_cast<void *>(&DeletingDestructor<nTSWorld::cDiagonalTallGableRoofType>)},
    // Lane 261116j (row LT3h2): the half gable's, half hipped's and hipped's own slots and the hip edge helpers.
    {"nTSWorld_cDiagonalHalfGableRoofType_vf6", 0x7f5e00, 32, 0x352e3c5c, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_vf13", 0x7fd350, 32, 0xb4affe59, reinterpret_cast<void *>(&RidgeEdges<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_vf14", 0x7f80e0, 32, 0x27205fbb, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_vf12", 0x7fcd10, 32, 0x7edc19b1, reinterpret_cast<void *>(&HipEdges<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_vf14", 0x7f81c0, 32, 0x167d0211, reinterpret_cast<void *>(&RidgeHeight<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHippedRoofType_vf12", 0x7fce10, 32, 0xe825bd7d, reinterpret_cast<void *>(&HipEdges<nTSWorld::cDiagonalHippedRoofType>)},
    {"RoofHalfHipEdges", 0x7ffc60, 32, 0x2241c4da, reinterpret_cast<void *>(&nTSWorld::RoofHalfHipEdges)},
    {"RoofHipEdges", 0x7ffcd0, 32, 0x81f7caaa, reinterpret_cast<void *>(&nTSWorld::RoofHipEdges)},
    // Lane 261116m (row LT3h2): the half gable's slots 21 and 22, the hipped types' slot 6 and the hip builders.
    {"nTSWorld_cDiagonalHalfGableRoofType_vf22", 0x7f7300, 32, 0xcec714fb, reinterpret_cast<void *>(&SetCorners<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfGableRoofType_vf21", 0x7fe130, 32, 0xcbab5bd0, reinterpret_cast<void *>(&RemoveEaves<nTSWorld::cDiagonalHalfGableRoofType>)},
    {"nTSWorld_cDiagonalHalfHippedRoofType_vf6", 0x7f5e70, 32, 0xe04c8eae, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cDiagonalHalfHippedRoofType>)},
    {"nTSWorld_cDiagonalHippedRoofType_vf6", 0x7f6090, 32, 0x77c210d7, reinterpret_cast<void *>(&BuildHeights<nTSWorld::cDiagonalHippedRoofType>)},
    {"BuildHipHeights", 0x7f65b0, 32, 0xd79409e1, reinterpret_cast<void *>(&nTSWorld::BuildHipHeights)},
    {"BuildHippedPagodaHeights", 0x7f6790, 32, 0x4f1f5b1e, reinterpret_cast<void *>(&nTSWorld::BuildHippedPagodaHeights)},
};

REGISTER_HOOKS(kHooks);

} // namespace
