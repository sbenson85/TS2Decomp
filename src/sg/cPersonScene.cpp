// nTSSG::cPerson in the scene (lane 261223zzf): what a frame does to it, the boxes that blur the parts of it the player
// is not to see, and the view of the lot that follows the selected person. See sg/cPerson.h.
#include "sg/cPerson.h"

#include "compgeom/ConvexShapes.h" // ConvexBox
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h" // cBranchNodesIIDFilter
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGLightingReceivers.h" // cIPartitionManager
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObjectModel.h" // ReplaceLayerBitsInTree
#include "sg/cPersonInternals.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cSkinExtension.h"
#include "cas/BodyPartIds.h" // the skins' words
#include "ts/cTSSimulator.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"

#include <cfloat>

namespace nTSSG {

using namespace person;
using nGZCompGeom::BoundBox;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cICompositionTreeTraversal;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cISkinExtension;

namespace {

// ---- visitors ----
// A tree traversal that tells persons from other objects (cCustomStatisticsTraversal is one).
class cIPersonVisitor : public cICompositionTreeTraversal {
public:
    static constexpr uint32_t kIid = 0x9a2e59ac;
    static constexpr uint32_t kReadOnlyIid = 0x5a355ad5;

    virtual uint32_t VisitObject(cIObject *object) = 0; // 16
    virtual void VisitPerson(cIPerson *person) = 0;     // 17
};

void AcceptVisitor(uint32_t iid, cICompositionTreeTraversal *traversal, cIObject *node, cIPerson *person)
{
    cRZAutoRefCount<cIPersonVisitor> visitor;
    if (traversal->QueryInterface(iid, visitor.AsPPVoid()))
        visitor->VisitPerson(person);
    else
        traversal->VisitBounded(node);
}

// ---- iteration ----
// The three counted iterators a range of nodes is handed out as; let go from the last to the first.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;

    NodeRange() = default;
    explicit NodeRange(const nGZSceneGraph::cSceneNodeRange &scenes)
        : mCursor(scenes.mCurrent), mBegin(scenes.mBegin), mEnd(scenes.mEnd)
    {
    }
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
    cICompositionTreeNode *Get() { return mCursor->Get(); }
    void Next() { mCursor->Next(); }
};

// ---- levels ----
constexpr uint32_t kWorldDbService = 0x4a037ee3, kWorldDbIid = 0x49ff7d6f;
constexpr uint32_t kSceneGraphService = 0xe5074b6b, kSceneGraphIid = 0x25074b4d;
constexpr uint32_t kViewChangedMessage = 0xcb46c21d; // data 1 the level, data 2 whether its walls show
constexpr uint32_t kBoundedNodeIid = 0x7d14eb66;     // cIBoundedNode
constexpr uint32_t kOnShownLevelOption = 5;          // an object's option: off, it is on a level that is not shown

nGZCompGeom::Vec3 PositionOf(cIObject *node)
{
    const nGZSceneGraph::cRigidTransform place = node->GetWorldTransform();
    return {place.Translation()[0], place.Translation()[1], place.Translation()[2]};
}

// ---- the simulator's side of a frame ----
constexpr uint32_t kAnimationOffAttribute = 0x38;   // 0 while the body is animated (sg/cObjectMessages.cpp)
constexpr uint32_t kLastSeenMinuteAttribute = 0x66; // 1 + the minute of the day the body was last drawn in
constexpr int32_t kHourGlobal = 0, kMinuteGlobal = 5;
constexpr uint32_t kNotInMirrors = 4; // kAppearanceData

// ---- censor boxes ----
// Bits of kCensoredPartsData.
enum CensoredPart : uint32_t {
    kCensorPelvis = 0x01,
    kCensorChest = 0x02, // of females
    kCensorHead = 0x04,
    kCensorLeftHand = 0x08,
    kCensorRightHand = 0x10,
    kCensorLeftFoot = 0x20,
    kCensorRightFoot = 0x40,
    kCensorWholeBody = 0x80, // one box around all of them
};

// The skeleton's bones by the CRC of their names.
constexpr int32_t kPelvisBone = 0x666b79e2;
constexpr int32_t kChestBone = static_cast<int32_t>(0xe087d770); // "spine1"
constexpr int32_t kHeadBone = 0x42cd1793;
constexpr int32_t kLeftHandBone = 0x37631ca5;                        // "l_hand"
constexpr int32_t kRightHandBone = 0x02929242;                       // "r_hand"
constexpr int32_t kLeftFootBone = static_cast<int32_t>(0x9a7875f5);  // "l_foot"
constexpr int32_t kRightFootBone = static_cast<int32_t>(0xaf89fb12); // "r_foot"

constexpr BoundBox kNoBox = {{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};

bool HoldsSomething(const BoundBox &box)
{
    return !(box.min.x > box.max.x) && !(box.min.y > box.max.y) && !(box.min.z > box.max.z);
}

// `box` made again about its centre (raised by `raise`), its half extents these shares of its size.
void Reshape(BoundBox &box, double halfWidth, double halfHeight, double raise)
{
    const nGZCompGeom::Vec3 size = {box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z};
    const nGZCompGeom::Vec3 half = {static_cast<float>(size.x * halfWidth), static_cast<float>(size.y * halfWidth),
                                    static_cast<float>(size.z * halfHeight)};
    const nGZCompGeom::Vec3 centre = {size.x * 0.5f + box.min.x, size.y * 0.5f + box.min.y,
                                      static_cast<float>(size.z * 0.5f + box.min.z + raise)};
    box.SetAround(centre, half);
}

// The part of `skin` that hangs on bone `bone` (an index of its transform slots), added to `box`.
void GrowByBone(BoundBox &box, cISkinExtension *skin, uint32_t bone)
{
    if (!skin) return;
    for (uint32_t i = 0; i < skin->GetPairCount(); ++i) {
        nGZSceneGraph::cShapeLodInfo info{};
        static_cast<nGZSceneGraph::cIShape *>(skin->GetPairSecond(i))->GetRenderInfo(&info);
        if (!info.mPartBounds || bone >= info.mTransformCount) continue;
        if (nGZCompGeom::cIBound *const bound = info.mPartBounds[bone]) {
            BoundBox part;
            bound->GetBoundBox(&part);
            box.Grow(part);
        }
    }
}

cITSDisplayListRenderStrategy *CensorStrategy()
{
    auto *const system = static_cast<cITSSGSystem *>(GetCachedStateService());
    return static_cast<cITSDisplayListRenderStrategy *>(system->GetRenderStrategy());
}

} // namespace

// 0x28c780
BoundBox __cdecl person::BodyPartBox(cIChoreoQueue *queue, int32_t bone, cISkinExtension *skinA, cISkinExtension *skinB,
                                     cISkinExtension *skinC)
{
    if (!queue) return kNoBox;
    const cRZAutoRefCount<cICompositionTreeNode> node(queue->IKTargetNode(bone));
    // DEVIATION(init): 0x28c780: the original hands back a box it never wrote for a bone the skeleton does not have
    if (!node) return kNoBox;
    nGZCompGeom::ConvexBox box;
    static_cast<BoundBox &>(box) = kNoBox;
    const uint32_t index = node->GetLimit55(); // the bone's index in the skins
    for (cISkinExtension *const skin : {skinA, skinB, skinC}) GrowByBone(box, skin, index);
    const nGZSceneGraph::cRigidTransform place = node->GetWorldTransform();
    box.TransformRigid(reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&place)); // the same seven floats
    return box;
}

// 0x290380
void cPerson::AddCensorBoxes()
{
    if (!Node()->TestOption(2) || !Node()->GetParent()) return;
    cITSDisplayListRenderStrategy *const blur = CensorStrategy();
    if (!blur) return;
    cIPerson *const self = this;
    const int32_t parts = SignedDataOf(self->GetSimPerson(), kCensoredPartsData);
    if (parts == 0) return;

    using namespace nTSCASCore;
    const auto skinOf = [this](uint32_t word) { return nGZSceneGraph::FindSkinExtension(Node(), word, nullptr); };
    cISkinExtension *const body = skinOf(kSkinWordBody);
    cISkinExtension *bottom = skinOf(kSkinWordBottom);
    if (bottom == body) bottom = nullptr;
    cISkinExtension *const top = skinOf(kSkinWordTop);
    cISkinExtension *const hair = skinOf(kSkinWordHair);
    skinOf(kSkinWordFace); // asked and dropped: the head's box is its hair's
    cISkinExtension *const hairExtra = skinOf(kSkinWordHairExtra);

    const cRZAutoRefCount<cIChoreoQueue> queue(static_cast<cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(Node())));
    const bool wholeBody = (parts & kCensorWholeBody) != 0;
    BoundBox whole = kNoBox;
    BoundBox torso = kNoBox;

    if (parts & (kCensorPelvis | kCensorWholeBody)) {
        BoundBox pelvis = BodyPartBox(queue.Get(), kPelvisBone, body, bottom, nullptr);
        if (HoldsSomething(pelvis)) {
            if (self->GetSimPerson()->IsMale()) Reshape(pelvis, 0.8, 0.5, 0.0);
            (wholeBody ? whole : torso).Grow(pelvis);
        }
    }
    if (((parts & kCensorChest) && self->GetSimPerson()->IsFemale()) || wholeBody) {
        BoundBox chest = BodyPartBox(queue.Get(), kChestBone, body, top, nullptr);
        if (HoldsSomething(chest)) {
            if (self->GetSimPerson()->IsFemale()) Reshape(chest, 0.5, 0.35, 0.05);
            (wholeBody ? whole : torso).Grow(chest);
        }
    }
    if (HoldsSomething(torso) && !wholeBody) blur->AddBox(&torso);

    const struct {
        uint32_t part;
        int32_t bone;
        cISkinExtension *skin, *extra;
    } limbs[] = {
        {kCensorHead, kHeadBone, hair, hairExtra},       {kCensorLeftHand, kLeftHandBone, top, nullptr},
        {kCensorRightHand, kRightHandBone, top, nullptr}, {kCensorLeftFoot, kLeftFootBone, bottom, nullptr},
        {kCensorRightFoot, kRightFootBone, bottom, nullptr},
    };
    for (const auto &limb : limbs) {
        if (!(parts & limb.part) && !wholeBody) continue;
        const BoundBox box = BodyPartBox(queue.Get(), limb.bone, body, limb.skin, limb.extra);
        if (!HoldsSomething(box)) continue;
        if (wholeBody)
            whole.Grow(box);
        else
            blur->AddBox(&box);
    }
    if (HoldsSomething(whole) && wholeBody) blur->AddBox(&whole);
}

// ---- cIObject ----
// 0x28fb80
uint32_t cPerson::Accept(cICompositionTreeTraversal *traversal)
{
    AcceptVisitor(cIPersonVisitor::kIid, traversal, this, this);
    return 0;
}
// 0x28fc50
uint32_t cPerson::AcceptReadOnly(cICompositionTreeTraversal *traversal)
{
    AcceptVisitor(cIPersonVisitor::kReadOnlyIid, traversal, this, this);
    return 0;
}

// 0x28d3e0: the frame. A body that is not drawn has its animations' outputs switched off while the game runs, and
// brought up to date in one go when it is drawn again (or the game is paused, and may look at it).
void cPerson::Update()
{
    if (Node()->GetAllOptionsShown()) {
        ShowInReflections(!(DataOf(static_cast<cIPerson *>(this)->GetSimPerson(), kAppearanceData) & kNotInMirrors));
        if (mSkeletonModel) FollowVisibility();
    }
    cLocomotable::Update();
    AddCensorBoxes();
    FollowGroundLevel();
    if (mNextAgePicturePending) TakeNextAgePicture();
}

void cPerson::ShowInReflections(bool shown)
{
    if (mShownInReflections == shown) return;
    const uint32_t hidden = 1u << nGZSceneGraph::RenderGroupRegistry()->BitOfName("InvisInReflections");
    ReplaceLayerBitsInTree(Node(), /*add*/ shown ? 0 : hidden, /*remove*/ shown ? hidden : 0);
    mShownInReflections = shown;
}

void cPerson::FollowVisibility()
{
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    ifaces::cTSObject *const owner = Node()->GetOwner();
    if (!owner || owner->GetAttribute(kAnimationOffAttribute) != 0) return;

    cIPerson *const self = this;
    const bool rendered = self->IsRendered();
    if (rendered) {
        const int32_t hour = simulator->GetGlobal(kHourGlobal);
        const int32_t minute = simulator->GetGlobal(kMinuteGlobal);
        owner->SetAttribute(kLastSeenMinuteAttribute, static_cast<uint16_t>(hour * 60 + minute + 1));
    }
    // ORIGINAL-BUG: 0x28d3e0: the queue is used unchecked; a person with a skeleton has one.
    cRZAutoRefCount<cIChoreoQueue> queue;
    Node()->FindExtension(cIChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    const bool update = rendered || simulator->IsPaused();
    const bool wasOff = queue->OutletMask() != 0;
    queue->SetOutletMask(update ? 0 : 1);
    if (wasOff && update) self->RestartQueue();
}

// ---- cIPerson: the player's view ----
// 0x28f720
void cPerson::SetSelected(bool selected)
{
    mSelected = selected;
    mLastLevel = kNoLevel;
}

// 0x28e450
void cPerson::SetLevelView(bool follow, bool wallsUp, bool wallsCutaway)
{
    mFollowLevel = follow;
    mLastLevel = kNoLevel;
    mWallView = wallsCutaway ? kWallsCutaway : wallsUp ? kWallsUp : kWallsDown;
}

// 0x28e410
void cPerson::SetInsideObjectOnlyOnSelectedSimLevel(bool on)
{
    mInsideObjectsOnLevelOnly = on;
    mLastLevel = kNoLevel;
    if (!on && mSelected) ShowInsideObjects(/*all*/ true);
}

// 0x290f20
void cPerson::FollowGroundLevel()
{
    if (!mSelected || !(mFollowLevel || mInsideObjectsOnLevelOnly)) return;
    const nGZCompGeom::Vec3 position = PositionOf(Node());
    const int32_t level = worldheights::NearestGroundLevel(&position.x);
    if (level == mLastLevel) return;
    mLastLevel = level;
    if (mFollowLevel) ShowOnlyCurrentLevel();
    if (mInsideObjectsOnLevelOnly) ShowInsideObjects(/*all*/ false);
}

// 0x28f5b0
void cPerson::ShowOnlyCurrentLevel()
{
    const cRZAutoRefCount<nTSWorld::cIWorldDB> world = SystemService<nTSWorld::cIWorldDB>(kWorldDbService, kWorldDbIid);
    const int32_t lowest = world->GetMinLevel(); // ORIGINAL-BUG: 0x28f5b0: unchecked; there is always a world here
    const int32_t highest = world->GetMaxLevel();
    for (int32_t level = lowest; level <= highest; ++level)
        static_cast<cISceneManager *>(GetCachedSceneManager())->SetFrameFlag(level, level == mLastLevel);
    PostLevelViewed();
}

// 0x28f7b0
void cPerson::PostLevelViewed()
{
    const bool wallsShown = mWallView != kWallsDown;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kViewChangedMessage);
    message->SetData1(static_cast<uint32_t>(mLastLevel));
    message->SetData2(wallsShown);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

// 0x28f290: an object is indoors when the partition it stands in is a room (0 is the outdoors).
void cPerson::ShowInsideObjects(bool all)
{
    auto *const rooms = As<cIPartitionManager>(worldsvc::CachedWorldDB()->GetPartitions());
    const auto graph = SystemService<nGZSceneGraph::cISceneGraphSystem>(kSceneGraphService, kSceneGraphIid);
    if (!graph) return;
    for (NodeRange scenes(graph->GetSceneNodes()); !scenes.AtEnd(); scenes.Next()) {
        const nRZSceneGraph::cBranchNodesIIDFilter bounded(kBoundedNodeIid);
        NodeRange nodes;
        scenes.Get()->MakeIterator44(&nodes, 0, &bounded);
        for (; !nodes.AtEnd(); nodes.Next()) {
            cRZAutoRefCount<nGZSceneGraph::cIBoundedNode> found; // (a cIObject has two ways to count)
            if (!nodes.Get()->QueryInterface(cIObject::kIid, found.AsPPVoid())) continue;
            auto *const object = static_cast<cIObject *>(found.Get());
            if (object->GetOwner()->IsKind8Or9() || object->GetOwner()->IsRoutingContainer()) continue;
            nTSWorld::WorldPoint place;
            object->GetOwner()->GetDefinitionKey(&place); // the tile it stands on
            const bool shown = all || place.level == mLastLevel;
            const bool indoors = static_cast<uint16_t>(rooms->GetLevelAt(&place, 0, 0)) != 0;
            if (all || indoors) object->SetOption(kOnShownLevelOption, shown);
        }
    }
}

} // namespace nTSSG
