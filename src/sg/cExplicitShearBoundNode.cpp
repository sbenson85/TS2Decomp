// nTSSG::cExplicitShearBoundNode (lane 261126ad). See the header.
#include "sg/cExplicitShearBoundNode.h"

#include "compgeom/Frames.h"  // FrameMath::UnscaledMatrix, FromMatrix4
#include "compgeom/Matrix4.h" // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"   // QuaternionToMatrix

#include <cstring>
#include <new>

namespace nTSSG {

using nGZCompGeom::FrameMath;
using nGZSceneGraph::cBoundBox;

static_assert(sizeof(cExplicitShearBoundNode) == cExplicitShearBoundNode::kSize, "cExplicitShearBoundNode size");
static_assert(offsetof(cExplicitShearBoundNode, mShear) == 0x70, "cExplicitShearBoundNode::mShear");

cExplicitShearBoundNode *cExplicitShearBoundNode::Construct() { return ::new (this) cExplicitShearBoundNode; }
void cExplicitShearBoundNode::Destruct() { this->cExplicitShearBoundNode::~cExplicitShearBoundNode(); }
cExplicitShearBoundNode *cExplicitShearBoundNode::DeletingDestructor(uint32_t flags)
{
    this->cExplicitShearBoundNode::~cExplicitShearBoundNode();
    if (flags & 1) ::operator delete(this, kSize);
    return this;
}

namespace {
// The 4x4 of `rotation` (scale 1) at `translation`, the x row's z term the shear, as a frame.
void ShearedFrame(const float *rotation, const float *translation, float shear, AffineTransform3 *out)
{
    const float scale[3] = {1.0f, 1.0f, 1.0f};
    float m4[16];
    nGZCompGeom::Matrix4FromRotationScaleTranslation(rotation, scale, translation, m4);
    std::memcpy(&m4[8], &shear, sizeof shear);
    FrameMath frame;
    *out = *frame.FromMatrix4(m4);
}
} // namespace

void __cdecl cExplicitShearBoundNode::ShearFrame(const AffineTransform3 *frame, float shear, AffineTransform3 *out)
{
    float rotation[9];
    nGZCompGeom::AsFrame(*frame).UnscaledMatrix(rotation);
    ShearedFrame(rotation, frame->mOffset, shear, out);
}

void __cdecl cExplicitShearBoundNode::ShearRigid(const nGZSceneGraph::cRigidTransform *rigid, float shear,
                                                 AffineTransform3 *out)
{
    float rotation[9];
    nGZCompGeom::QuaternionToMatrix(rotation, rigid->Rotation());
    ShearedFrame(rotation, rigid->Translation(), shear, out);
}

AffineTransform3 cExplicitShearBoundNode::ShearedCache()
{
    mImpl.RefreshIfStale(this);
    const nGZSceneGraph::cRigidTransform cached = mImpl.mWorld;
    AffineTransform3 placement;
    ShearRigid(&cached, mShear, &placement);
    return placement;
}

cBoundBox cExplicitShearBoundNode::GetBoundBoxIn(const nGZSceneGraph::cTransform34 *frame)
{
    cBoundBox out;
    mImpl.RefreshIfStale(this);
    AffineTransform3 mine;
    mImpl.CachedFrame(&mine);
    const AffineTransform3 composed =
        *nGZSceneGraph::game_code::ComposeFrames(&mine, reinterpret_cast<const AffineTransform3 *>(frame));
    AffineTransform3 placement;
    ShearFrame(&composed, mShear, &placement);
    if (nGZCompGeom::cIBound *const shape = Shape()) {
        shape->GetBoundBoxIn(AsCompGeomBox(&out), &placement);
        return out;
    }
    std::memcpy(out.mMin, placement.mOffset, sizeof out.mMin);
    std::memcpy(out.mMax, placement.mOffset, sizeof out.mMax);
    return out;
}

cBoundBox cExplicitShearBoundNode::GetBoundBox()
{
    cBoundBox out;
    const AffineTransform3 placement = ShearedCache();
    if (nGZCompGeom::cIBound *const shape = Shape()) {
        shape->GetBoundBoxIn(AsCompGeomBox(&out), &placement);
        return out;
    }
    std::memcpy(out.mMin, placement.mOffset, sizeof out.mMin);
    std::memcpy(out.mMax, placement.mOffset, sizeof out.mMax);
    return out;
}

bool cExplicitShearBoundNode::IntersectsBound(nGZCompGeom::cIBound *bound, const AffineTransform3 *boundFrame)
{
    nGZCompGeom::cIBound *const shape = Shape();
    const AffineTransform3 placement = ShearedCache();
    if (!shape) return false;
    return shape->IntersectsBoundInAt(&placement, bound, boundFrame);
}

bool cExplicitShearBoundNode::IntersectsLinear(nGZCompGeom::cILinear3 *linear)
{
    nGZCompGeom::cIBound *const shape = Shape();
    const AffineTransform3 placement = ShearedCache();
    if (!shape) return false;
    return linear->IntersectsBoundIn(shape, &placement);
}

bool cExplicitShearBoundNode::FirstHitLinear(float *t, nGZCompGeom::cILinear3 *linear)
{
    nGZCompGeom::cIBound *const shape = Shape();
    const AffineTransform3 placement = ShearedCache();
    if (!shape) return false;
    float hit;
    if (linear->FirstHitBoundIn(&hit, shape, &placement) && hit < *t) {
        *t = hit;
        return true;
    }
    return false;
}

void cExplicitShearBoundNode::SetShear(float shear) { mShear = shear; }

} // namespace nTSSG
