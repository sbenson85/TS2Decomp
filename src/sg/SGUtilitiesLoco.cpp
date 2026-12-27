// nGZSceneGraph's locomotion helpers (lane 261111k): the path ribbon 0xae6990 and the locomotion request set-up 0xae2280
// (cLocomotable vf52). The arithmetic is SSE in the original's operand order (compgeom/ConvexMath.h); the headings'
// sines and cosines the toolchain's (double, as the original's _libm_sse2 calls).
#include "sg/SGUtilities.h"

#include "compgeom/ConvexMath.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "rz/StaticGetters.h"
#include "sg/cGeometryNode.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/SGNodeInterfaces.h"
#include "misc/X87.h"

#include <cmath>
#include <cstdlib> // _itoa
#include <cstring>
#include <emmintrin.h>
#include "ifaces/cIBlendFunction2.h"
#include "ifaces/cIChoreoQueue.h"
#include "ifaces/cIChoreoRequest.h"
#include "ifaces/cIPath.h"

namespace nGZSceneGraph {

namespace {

using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::SubS;
using nGZSceneDBAnim::cIBlendFunction2;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestLoco;

constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;

// The path (MakeLocomotionRequest's arguments 3, 30 and 31: the face the request's SetPath counts, a cIPath).
constexpr float kStepLength = 0.1f;   // 0xda74f0
constexpr float kOne = 1.0f;          // 0xd9c698
constexpr float kHalfWidth = 0.02f;   // 0xda74ec
constexpr float kLift = 0.04f;        // 0xdc87bc

template <class T> void Create(uint32_t classId, T **out)
{
    void *raw = nullptr;
    GZCOM()->GetClassObject(classId, T::kIid, &raw);
    *out = static_cast<T *>(raw);
}

int32_t KnotCount(void *path) { return As<ifaces::cIPath>(path)->WayPointCount(); }
float KnotTime(void *path, int32_t i) { return As<ifaces::cIPath>(path)->StartTime(i); }
void PositionAt(void *path, float *out, float t)
{
    As<ifaces::cIPath>(path)->StrategyPosition(out, t);
}
float HeadingAt(void *path, float t) { return As<ifaces::cIPath>(path)->StrategyHeading(t); }

} // namespace

// 0xae6990 (lane 261111k)
void MakePathRibbonMesh(void *path, cIGeometryNode **out)
{
    cIGeometryNode *node = nullptr;
    Create(kGeometryNodeClass, &node);
    cIIndexedMeshBuilder *mesh = nullptr;
    Create(kIndexedMeshBuilderClass, &mesh);
    // ORIGINAL-BUG: neither the node nor the mesh is checked.
    node->AddPart(mesh);
    mesh->Reset(false);

    const int32_t last = KnotCount(path) - 1;
    int32_t knot = 0;
    if (last > 0) {
        do {
            // "part" and the knot's number (a cRZString on the stack in the original; it never outgrows its buffer).
            char name[4 + 12] = {'p', 'a', 'r', 't'};
            _itoa(knot, name + 4, 10);
            mesh->SetGroupName(name);
            const float start = KnotTime(path, knot);
            ++knot;
            const float span = SubS(KnotTime(path, knot), start);
            int32_t steps = _mm_cvtt_ss2si(_mm_set_ss(AddS(DivS(span, kStepLength), kOne)));
            const float step = DivS(span, static_cast<float>(steps));
            float t = start;
            for (; steps > 0; --steps) {
                const uint32_t base = mesh->CountPositions();
                float a[3], b[3];
                PositionAt(path, a, t);
                const float headingA = HeadingAt(path, t);
                t = AddS(step, t);
                PositionAt(path, b, t);
                const float headingB = HeadingAt(path, t);

                const float cosA = MulS(static_cast<float>(std::cos(double(headingA))), kHalfWidth);
                const float sinA = MulS(static_cast<float>(std::sin(double(headingA))), kHalfWidth);
                const float p0[3] = {AddS(a[0], cosA), AddS(a[1], sinA), AddS(a[2], kLift)};
                mesh->AddPosition(p0);
                const float p1[3] = {SubS(a[0], cosA), SubS(a[1], sinA), AddS(a[2], kLift)};
                mesh->AddPosition(p1);
                const float cosB = MulS(static_cast<float>(std::cos(double(headingB))), kHalfWidth);
                const float sinB = MulS(static_cast<float>(std::sin(double(headingB))), kHalfWidth);
                const float p2[3] = {SubS(b[0], cosB), SubS(b[1], sinB), AddS(b[2], kLift)};
                mesh->AddPosition(p2);
                const float p3[3] = {AddS(b[0], cosB), AddS(b[1], sinB), AddS(b[2], kLift)};
                mesh->AddPosition(p3);

                mesh->MarkUnknown();
                mesh->AddPositionIndex(base + 3);
                mesh->AddPositionIndex(base + 2);
                mesh->AddPositionIndex(base + 1);
                mesh->AddPositionIndex(base);
                mesh->CommitGroup();
            }
        } while (knot < last);
    }
    mesh->Finish();
    *out = node;
    node->AddRef();
    if (mesh) mesh->Release();
    if (node) node->Release();
}

namespace {

// The locomotion request (cChoreoRequestLoco: class 0x9c1d008c, iid 0xdc1d0085 for its cIChoreoRequestLoco face) and
// its cIChoreoRequest face (virtual base 2), which the settings arguments go to.
constexpr uint32_t kRequestClass = 0x9c1d008c, kRequestIid = 0xdc1d0085;
constexpr uint32_t kNoTime = 0x80000100u;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;

const char *const kPathMaterials[3] = {"Anim_ChoreoLocoRequestPath", "Anim_ChoreoLocoRequestRefPath1",
                                       "Anim_ChoreoLocoRequestRefPath2"};
const char kWayPointMaterial[] = "Anim_ChoreoLocoRequestWayPoint";
const char kWayPointSubset[] = "subset0";

void *VirtualBaseAt(void *face, int index)
{
    char *p = static_cast<char *>(face) + 4;
    return p + (*reinterpret_cast<int32_t **>(p))[index];
}

float TimedValue(void *source, int32_t tick, int32_t startTick)
{
    const int32_t at = static_cast<int32_t>(static_cast<uint32_t>(tick) - static_cast<uint32_t>(startTick)); // wraps
    return As<ifaces::cIBlendFunction2>(source)->Evaluate(static_cast<float>(at));
}

} // namespace

// 0xae2280 (lane 261111k)
bool MakeLocomotionRequest(void **out, void *node, float turn, void *path, float startHeading, float endHeading,
                           float durationMs, void *speedBlend, int32_t tick, int32_t startTick, float progress,
                           float progressEnd, float startKey, float startPhase, float endKey, float endPhase,
                           uint32_t endMode, uint32_t rank, float weight, void *blend, const float *slotWeights,
                           uint32_t mirrored, uint32_t loopCount, float rate, void *attachment, uint32_t attachObject,
                           void *objectCC, void *eventHandler, uint32_t display, uint32_t topLevel, void *refPath1,
                           void *refPath2)
{
    void *request = nullptr;
    GZCOM()->GetClassObject(kRequestClass, kRequestIid, &request);
    if (speedBlend && static_cast<uint32_t>(tick) != kNoTime)
        durationMs = static_cast<float>(x87::Rounded(double(TimedValue(speedBlend, tick, startTick)) * 1000.0));
    // ORIGINAL-BUG: the path, and below the request, are called unchecked.
    const float length = As<ifaces::cIPath>(path)->Length();
    float animTime = MulS(length, progress);
    if (0.0f > rate) animTime = MulS(SubS(kOne, progress), length);
    if (blend && static_cast<uint32_t>(tick) != kNoTime) weight = TimedValue(blend, tick, startTick);

    cIChoreoRequest *const settings = static_cast<cIChoreoRequest *>(VirtualBaseAt(request, 2));
    cIChoreoRequestLoco *const walk = static_cast<cIChoreoRequestLoco *>(request);
    walk->SetPath(path);
    walk->SetStartHeading(startHeading);
    walk->SetEndHeading(endHeading);
    walk->SetTurn(turn);
    walk->SetDurationMs(durationMs);
    walk->SetSpeedBlend(static_cast<cIBlendFunction2 *>(speedBlend));
    settings->SetStartTick(startTick);
    settings->SetProgress(progress);
    settings->SetProgressEnd(progressEnd);
    walk->SetStartKey(startKey);
    walk->SetStartPhase(startPhase);
    walk->SetEndKey(endKey);
    walk->SetEndPhase(endPhase);
    settings->SetEndMode(static_cast<int32_t>(endMode));
    settings->SetRank(rank);
    settings->SetWeight(weight);
    settings->SetBlend(static_cast<cIBlendFunction2 *>(blend));
    if (slotWeights)
        for (int32_t i = 0; i < 20; ++i) walk->SetSlotWeight(i, slotWeights[i]);
    As<ifaces::cIChoreoRequest>(settings)->SetMirrored((mirrored & 0xff) != 0);
    settings->SetLoopCount(static_cast<int32_t>(loopCount));
    settings->SetRate(rate);
    walk->SetObjectCC(static_cast<cIGZUnknown *>(objectCC));
    settings->SetEventHandler(eventHandler);
    As<ifaces::cIChoreoRequest>(settings)->SetFlagBC((topLevel & 0xff) != 0);
    settings->SetAnimTime(animTime);
    if (attachment) settings->SetAttachment(static_cast<const nGZCompGeom::RigidTransform3 *>(attachment), reinterpret_cast<cIGZUnknown *>(attachObject));

    if (node) {
        As<ifaces::cIChoreoQueue>(node)->AddRequest(request ? As<ifaces::cIChoreoRequest>(settings) : nullptr);
        auto *const extension = static_cast<cIExtension *>(VirtualBaseAt(node, 1));
        if ((display & 0xff) && extension->GetOwner()) {
            cIGZUnknown *const owner = extension->GetOwner();
            void *sceneRaw = nullptr;
            const bool hasScene = owner->QueryInterface(cITransformNode::kIid, &sceneRaw);
            cITransformNode *const scene = static_cast<cITransformNode *>(sceneRaw);
            if (hasScene && scene->GetParent()) {
                cIShapeRefNode *shown = nullptr;
                Create(kShapeRefNodeClass, &shown);
                // ORIGINAL-BUG: the shape-ref node (and each shape and node below) is used unchecked.
                shown->SetTransform(reinterpret_cast<const cRigidTransform *>(settings->AttachTransform()));
                void *const paths[3] = {path, refPath1, refPath2};
                for (int which = 0; which < 3; ++which) {
                    void *const shownPath = paths[which];
                    if (!shownPath) continue;
                    cIShape *shape = nullptr;
                    Create(kShapeClass, &shape);
                    shown->AddShape(shape);
                    cIGeometryNode *ribbon = nullptr;
                    MakePathRibbonMesh(shownPath, &ribbon);
                    shape->AddPart(reinterpret_cast<cIGZUnknown *>(ribbon), 0);
                    const int32_t knots = KnotCount(shownPath);
                    for (int32_t i = 0; i < knots - 1; ++i) {
                        // "part" and the knot's number (a cRZString in the original).
                        char part[4 + 12] = {'p', 'a', 'r', 't'};
                        _itoa(i, part + 4, 10);
                        shape->BindMaterial(kPathMaterials[which], part);
                    }
                    if (which == 0) {
                        for (int32_t k = 0; k < knots; ++k) {
                            cIShapeRefNode *marker = nullptr;
                            Create(kShapeRefNodeClass, &marker);
                            cIShape *box = nullptr;
                            Create(kShapeClass, &box);
                            static constexpr float kLow[3] = {-0.04f, -0.04f, -0.04f};  // 0xbd23d70a
                            static constexpr float kHigh[3] = {0.04f, 0.04f, 0.04f};    // 0x3d23d70a
                            cIGeometryNode *boxMesh = nullptr;
                            MakeBoxMesh(&boxMesh, kLow, kHigh);
                            box->AddPart(reinterpret_cast<cIGZUnknown *>(boxMesh), 0);
                            box->BindMaterial(kWayPointMaterial, kWayPointSubset);
                            float heading = 0.0f;
                            if (knots > 1) heading = HeadingAt(shownPath, KnotTime(path, k));
                            static constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
                            float rotation[4];
                            QuatFromAxisAngle(rotation, kUp, 1, heading);
                            marker->SetRotation(rotation);
                            float point[3];
                            marker->SetTranslation(As<ifaces::cIPath>(path)->PositionOfWayPoint(point, k));
                            marker->AddShape(box);
                            shown->AddChild(marker);
                            if (boxMesh) boxMesh->Release();
                            if (box) box->Release();
                            if (marker) marker->Release();
                        }
                    }
                    if (ribbon) ribbon->Release();
                    if (shape) shape->Release();
                }
                scene->GetParent()->AddChild(shown);
                walk->SetDisplayNode(static_cast<cICompositionTreeNode *>(shown));
                if (shown) shown->Release();
            }
            if (scene) scene->Release();
        }
    }
    *out = request;
    // ORIGINAL-BUG: the reference is added through the request unchecked (released only when set).
    As<cIGZUnknown>(VirtualBaseAt(request, 1))->AddRef();
    if (request) As<cIGZUnknown>(VirtualBaseAt(request, 1))->Release();
    return true;
}

} // namespace nGZSceneGraph
