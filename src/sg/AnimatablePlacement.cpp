// nTSSG::cAnimatable's world placement (lane 261127f): primary slots 38 (WorldPosition) and 39 (WorldHeading). An
// animated object answers from its skeleton (the position) or its root rotation node (the heading); without them it
// answers as any object does (cIObject's world transform and heading). See sg/cIAnimatable.h.
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"

#include <cmath>
#include <cstring>

namespace nTSSG {
namespace animatable_faces {
namespace {

float PlanarLengthSquared(const nGZCompGeom::Vec3 &v) { return v.y * v.y + v.x * v.x; }

} // namespace

// 0x270b60 (primary 38)
nGZCompGeom::Vec3 *__fastcall cAnimatableAdapters::WorldPosition(void *object, void *, nGZCompGeom::Vec3 *out)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    nGZSceneDBAnim::cIChoreoQueue *const queue = self->AnimatedQueue();
    nGZSceneGraph::cICompositionTreeNode *const skeleton = queue ? queue->Skeleton() : nullptr;
    const nGZSceneGraph::cRigidTransform world =
        skeleton ? skeleton->GetWorldTransform() : self->Object()->GetWorldTransform();
    std::memcpy(out, world.Translation(), sizeof(*out));
    return out;
}

// 0x2709e0 (primary 39)
float __fastcall cAnimatableAdapters::WorldHeading(void *object, void *)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    nGZSceneDBAnim::cIChoreoQueue *const queue = self->AnimatedQueue();
    nGZSceneGraph::cITransformNode *const root = queue ? queue->RootRot() : nullptr;
    if (!root) return self->Object()->GetWorldHeading();

    float rotation[4];
    std::memcpy(rotation, root->GetWorldTransform().Rotation(), sizeof(rotation));
    // The y and z axes turned by the root's rotation; the heading is taken from whichever lies flatter (the longer
    // projection onto the x, y plane), the y axis only when it is strictly longer (a tie or NaN takes the z axis).
    nGZCompGeom::Vec3 yAxis{0.0f, 1.0f, 0.0f};
    simgeom::RotateByQuaternion(&yAxis.x, rotation);
    const float yFlat = PlanarLengthSquared(yAxis);
    nGZCompGeom::Vec3 zAxis{0.0f, 0.0f, 1.0f};
    simgeom::RotateByQuaternion(&zAxis.x, rotation);
    const nGZCompGeom::Vec3 &axis = yFlat > PlanarLengthSquared(zAxis) ? yAxis : zAxis;
    return float(std::atan2(-double(axis.x), double(axis.y)));
}

} // namespace animatable_faces
} // namespace nTSSG
