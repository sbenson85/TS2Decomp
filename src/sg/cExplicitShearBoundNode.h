#pragma once
// nTSSG::cExplicitShearBoundNode (lane 261126ad, scenegraph SG-LOT): an explicit-bound node whose shape is placed with a
// shear: the frame the shape is handed is the node's, its scale taken out, with one shear term (the x row's z column of
// the 4x4) set to the node's shear. 0x74 bytes: the explicit-bound node (0x70) and the shear float (vtables 0xdbfc54, 81
// slots, and 0xdbfd9c at +8). The fence manager builds them (0x305b60, through operator new and the constructor 0x3cffc0)
// for the fence pieces it bounds.
//
// The switch: the constructor 0x3cffc0 is hooked to Construct, the destructor 0x3cfff0 to Destruct and the deleting
// destructor 0x3d0010 (slot 79) to DeletingDestructor; no class derives from the game's, so once the constructor is ours
// no object carries its vtables, and its own slot bodies (71-75, 80) are in effect through those callers; every other
// slot is the explicit-bound node's (shared bodies, ours through cExplicitBoundNode). The frame helpers 0x3d0030 and
// 0x3d00d0 are hooked.
#include "sg/cExplicitBoundNode.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cExplicitShearBoundNode : public nGZSceneGraph::cExplicitBoundNode {
public:
    static constexpr size_t kSize = 0x74;

    cExplicitShearBoundNode() = default; // (0x3cffc0): the explicit-bound node, shear 0
    ~cExplicitShearBoundNode() override = default;

    // ---- the game's bodies as hookable members (thiscall on the node) ----
    // The constructor 0x3cffc0 (returns this), the destructor 0x3cfff0 (qualified, so non-virtual), the deleting
    // destructor 0x3d0010 (slot 79: the sized delete of 0x74 bytes on bit 0, returns this).
    cExplicitShearBoundNode *Construct();
    void Destruct();
    cExplicitShearBoundNode *DeletingDestructor(uint32_t flags);

    // 0x3d0030 (cdecl: frame, shear, out): `frame` with its scale taken out (FrameMath::UnscaledMatrix), as a 4x4 with
    // its offset (Matrix4FromRotationScaleTranslation, scale 1), the x row's z term set to `shear`, back as a frame
    // (FrameMath::FromMatrix4: flags 0x1f).
    static void __cdecl ShearFrame(const AffineTransform3 *frame, float shear, AffineTransform3 *out);
    // 0x3d00d0 (cdecl: rigid, shear, out): the same from a rigid transform (translation, quaternion): the quaternion's
    // matrix (QuaternionToMatrix), the translation the offset.
    static void __cdecl ShearRigid(const nGZSceneGraph::cRigidTransform *rigid, float shear, AffineTransform3 *out);

    // 71 (0x3d0340): the shape's box (its slot 37) in the cached transform composed with `frame`, sheared; without a
    // shape, the sheared frame's position twice.
    nGZSceneGraph::cBoundBox GetBoundBoxIn(const nGZSceneGraph::cTransform34 *frame) override;
    // 72 (0x3d0480): the shape's box in the cached transform, sheared; slot 37 of the shape as for 71 (where the
    // explicit-bound node's uses 38 with the rigid transform); without a shape, the position twice.
    nGZSceneGraph::cBoundBox GetBoundBox() override;
    // 73-75 (0x3d0170, 0x3d0200, 0x3d0290): the explicit-bound node's tests with the sheared cached transform. Unlike
    // those, the cache is refreshed and the frame built before the shape is tested, so a node without a shape still
    // refreshes.
    bool IntersectsBound(nGZCompGeom::cIBound *bound, const AffineTransform3 *boundFrame) override;
    bool IntersectsLinear(nGZCompGeom::cILinear3 *linear) override;
    bool FirstHitLinear(float *t, nGZCompGeom::cILinear3 *linear) override;

    // 80 (0x3d0550): the shear. Nothing is told: the next bound query uses it.
    virtual void SetShear(float shear);

    float mShear = 0.0f; // +0x70

private:
    nGZCompGeom::cIBound *Shape() { return static_cast<nGZCompGeom::cIBound *>(mImpl.mShape); }
    // The cached transform (refreshed if stale) sheared: what 72-75 hand the shape.
    AffineTransform3 ShearedCache();
};

} // namespace nTSSG
