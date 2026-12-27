// nTSSG::cNHoodOccupantManager (lane GO): occupants coming and going, node flags and colours, the fade and the per-frame update.
// Split from one file along these concerns; the shared helpers are in nTSSGNHoodOccupantManagerInternal.h.
#include "compgeom/CompGeom.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cVector4fEvent.h"
#include "sg/cIDisplayList.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cSceneManager.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cNHoodOccupantExtension.h"
#include "sg/DetailObject.h"
#include "std/StdInstances.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include <cstring>
#include "ts/nTSSGNHoodOccupantManagerInternal.h"
#include <cstring>
#include "world/WorldTileMath.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "ifaces/cITSSGSystem.h"

namespace nTSSG {

using namespace occupant_detail;

namespace {

constexpr uint32_t kNodeFeature = 4;
constexpr uint32_t kColorEventId = 0x8c798726;

constexpr int32_t kLayerCellSize = 640;

// An occupant's faces (QI), by the node builder that takes each.
constexpr uint32_t kFloraFaceIid = 0x4bd0e45b;     // AddFloraOccupant 0x2a5ef0; its position gives the layer
constexpr uint32_t kOccupantFaceBIid = 0xabd4c3f4; // 0x2a69b0
constexpr uint32_t kOccupantFaceCIid = 0x6bd4d6ce; // 0x2a7130
constexpr uint32_t kOtherFaceIid = 0x2c0c10c8;     // AddOtherOccupant 0x2a63a0

// The original's round-down of a float (x - 0.5 + 1.5 * 2^23, the mantissa read back; one up where that lands one short).
int32_t RoundDown(float value)
{
    const float biased = (value - 0.5f) + 12582912.0f;
    const int32_t result = std::bit_cast<int32_t>(biased) - 0x4b400000;
    return static_cast<float>(result + 1) == value ? result + 1 : result;
}

// The camera service (the world DB service), cached in game global 0x10cc45c.
constexpr uint32_t kDetailIid = 0x1c585e30;

// The inlined float compare of the original: `value` within 32 units in the last place of 1.0 (the bits mapped to a
// monotonic integer, the difference's high bits all equal).
bool NearlyOne(float value)
{
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint32_t sign = bits >> 31;
    const int32_t ordered = int32_t((((0u - sign) >> 1) ^ bits) + 0xc0800000u + sign);
    return ((ordered >> 26 ^ ordered) & 0xffffffe0u) == 0;
}

} // namespace

// 0x2a5560 (cdecl, recursive): on the node, where its slot 48 answers for 4, the flags `clear` cleared (slot 80) and `set`
// set (slot 78); then the same on each child (slot 42 gives the range, a child's slot 38 the next).
void __cdecl cNHoodOccupantManager::ChangeNodeFlags(nGZSceneGraph::cIRenderableNode *renderable, uint32_t set, uint32_t clear)
{
    if (renderable->TestFlag(kNodeFeature)) {
        renderable->RemoveLayerBits(clear);
        renderable->AddLayerBits(set);
    }
    const nGZSceneGraph::cChildRange children = renderable->GetChildren();
    for (nGZSceneGraph::cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
         child = child->GetNextSibling())
        ChangeNodeFlags(static_cast<nGZSceneGraph::cIRenderableNode *>(child), set, clear);
}

// 0x2a55e0 (cdecl, recursive, EH): on the node, where its slot 48 answers for 4, the colour event (a
// nGZEvent::cVectorEvent<cVector<4, float>> on the stack, vtable 0xdb07d4) sent through slot 7 with id 0x8c798726 and `arg`;
// then the same on each child.
void __cdecl cNHoodOccupantManager::SetNodeColor(nGZSceneGraph::cIRenderableNode *renderable, uint32_t arg, const float *rgba)
{
    if (renderable->TestFlag(kNodeFeature)) {
        nGZEvent::cVector4fEvent event(rgba[0], rgba[1], rgba[2], rgba[3]);
        renderable->SetAttribute(kColorEventId, arg, nGZEvent::AsAttributeValue(&event));
    }
    const nGZSceneGraph::cChildRange children = renderable->GetChildren();
    for (nGZSceneGraph::cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
         child = child->GetNextSibling())
        SetNodeColor(static_cast<nGZSceneGraph::cIRenderableNode *>(child), arg, rgba);
}

// 0x2a7f20 (cdecl): -1 for no occupant; else its position (slot 3's object, slot 6) rounded down per axis (RoundDown), each
// divided by 640 (truncating), qx + 2 qy capped at 3.
int32_t __cdecl cNHoodOccupantManager::LayerOf(cIGZUnknown *occupant)
{
    if (!occupant) return -1;
    auto *placement = static_cast<cINHoodPlacement *>(As<ifaces::cITSNHoodOccupant>(occupant)->GetPlacement());
    float position[3]; // the original's 12-byte frame (sub esp, 0xc)
    placement->GetPosition(position);
    const int32_t qx = RoundDown(position[0]) / kLayerCellSize;
    const int32_t qy = RoundDown(position[1]) / kLayerCellSize;
    const int32_t layer = qx + qy * 2;
    return layer > 3 ? 3 : layer;
}

// 0x2a8570 (cdecl): the footprint (slot 8 fills x0, y0, x1, y1) and the rectangle overlap and, with `whole`, the footprint
// lies wholly inside (its intersection with the rectangle is the footprint). The result is al only.
bool __cdecl cNHoodOccupantManager::FootprintIn(cIGZUnknown *footprint, const int32_t *rect, uint8_t whole)
{
    int32_t box[4];
    As<ifaces::cITSNHoodOccupant>(footprint)->GetTileBounds(box);
    if (box[2] >= rect[0] && box[0] <= rect[2] && box[3] >= rect[1] && box[1] <= rect[3]) {
        const int32_t x0 = box[0] > rect[0] ? box[0] : rect[0];
        const int32_t y0 = box[1] > rect[1] ? box[1] : rect[1];
        const int32_t x1 = box[2] < rect[2] ? box[2] : rect[2];
        const int32_t y1 = box[3] < rect[3] ? box[3] : rect[3];
        if (x0 == box[0] && y0 == box[1] && x1 == box[2] && y1 == box[3]) return true;
    }
    if (whole) return false;
    return box[2] >= rect[0] && box[0] <= rect[2] && box[3] >= rect[1] && box[1] <= rect[3];
}

// 0x2a7500 (ret 4, EH): an occupant without a node built by its kind: the flora face (QI 0x4bd0e45b, AddFloraOccupant
// 0x2a5ef0), else face 0xabd4c3f4 (0x2a69b0), else face 0x6bd4d6ce (0x2a7130), else face 0x2c0c10c8 (AddOtherOccupant
// 0x2a63a0). The four faces are released in the original's order (others, flora, b, c).
void cNHoodOccupantManager::AddOccupant(cIGZUnknown *occupant)
{
    if (OccupantNode(occupant)) return;
    SGCountedRef faceC, faceB, flora, other; // destroyed (released) as other, flora, faceB, faceC
    if (flora.Resolve(occupant, kFloraFaceIid)) {
        AddFloraOccupant(flora.mObject);
        return;
    }
    faceB.Reset();
    if (faceB.Resolve(occupant, kOccupantFaceBIid)) {
        AddRoadOccupant(faceB.mObject);
        return;
    }
    faceC.Reset();
    if (faceC.Resolve(occupant, kOccupantFaceCIid)) {
        AddFaceCOccupant(faceC.mObject);
        return;
    }
    other.Reset();
    if (other.Resolve(occupant, kOtherFaceIid)) AddOtherOccupant(other.mObject);
}

// 0x2a8e70 (ret 4, EH): an occupant's node taken down: the node's object 0xbb263d5 (slot 24; a class with a virtual base,
// counted through it) gets slot 8(0); the node leaves the layer node of the occupant's type (slot 4); the occupant's node is
// cleared (slot 10(0)); with layer 0 built, the layer of the occupant's flora face is marked dirty.
void cNHoodOccupantManager::RemoveOccupant(cIGZUnknown *occupant)
{
    void *node = OccupantNode(occupant);
    if (!node) return;
    // The effects extension (a class with a virtual base, counted through it): the count the lookup took is dropped
    // before the held one is taken (the original's order); the held one is released at the end.
    void *found = nullptr;
    static_cast<nGZSceneGraph::cIObjectGraphNode *>(node)->FindExtension(
        nGZSceneGraph::cITSEffectsExtension::kIid, &found, nullptr);
    auto *object = static_cast<nGZSceneGraph::cITSEffectsExtension *>(found);
    nGZSceneGraph::cIExtension *counted = object;
    if (counted) counted->Release();
    if (counted) counted->AddRef();
    if (object) object->RemoveByKind(0);
    const uint32_t type = OccupantType(occupant);
    static_cast<nGZSceneGraph::cICompositionTreeNode *>(mLayerNodes[type].mObject)
        ->RemoveChild(static_cast<nGZSceneGraph::cICompositionTreeNode *>(node));
    As<ifaces::cITSNHoodOccupant>(occupant)->SetNode(nullptr);
    if (mLayerNodes[0].mObject) {
        SGCountedRef flora;
        // ORIGINAL-BUG: LayerOf caps the layer at 3 but not below, so an occupant at a negative position (qx + 2 qy < 0) marks
        // a byte before mLayerDirty (the field before it, +0xb7 and below).
        if (flora.Resolve(occupant, kFloraFaceIid)) mLayerDirty[LayerOf(flora.mObject)] = 1;
    }
    if (counted) counted->Release();
}

// 0x2a53f0 (ret 8, EH): the occupant is taken down first (its old node leaves its layer); the node's "nhoodOcc" extension
// (made and added when the node has none) remembers the occupant; the node goes under the layer node of the occupant's type
// and the occupant is told its node.
void cNHoodOccupantManager::AttachOccupantNode(cIGZUnknown *occupant, cIGZUnknown *node)
{
    RemoveOccupant(occupant);
    auto *graphNode = static_cast<nGZSceneGraph::cIObjectGraphNode *>(node);
    void *found = nullptr;
    graphNode->FindExtension(cINHoodOccupantExtension::kIid, &found, nullptr);
    auto *held = static_cast<cINHoodOccupantExtension *>(found);
    if (!held) {
        held = new cNHoodOccupantExtension;
        held->AddRef();
        graphNode->AddExtension(held->AsExtension());
    }
    held->SetOccupant(occupant);
    static_cast<nGZSceneGraph::cICompositionTreeNode *>(mLayerNodes[OccupantType(occupant)].mObject)
        ->AddChild(static_cast<nGZSceneGraph::cICompositionTreeNode *>(node));
    As<ifaces::cITSNHoodOccupant>(occupant)->SetNode(node);
    held->Release();
}

// 0x2a9100 (ret 4, EH; reached through the thunk 0x2a8560): a queued occupant's props handed to its layer's target in the
// merged flora node (slot 93's table): the layer's merge node (slot 6) lists the occupant's entries, each a pair of names
// (slot 34 (second, first)) and the first name under "Props" and "Shade" (slot 36; game text at 0xdb076c / 0xdb34ec).
void cNHoodOccupantManager::HandOnPending(cIGZUnknown *occupant)
{
    auto *flora = static_cast<nGZSceneGraph::cIShapeRefNode *>(mFloraNode.mObject);
    const int32_t layer = LayerOf(occupant);
    if (layer == -1) return;
    CountedLocal target(static_cast<cIGZUnknown *>(flora->GetShapes().mFirst[layer]));
    PropsList list;
    // The merge node answers cINHoodLayerMerge (the original calls its slot unchecked).
    if (static_cast<cINHoodLayerMerge *>(mMergeNodes[layer].mObject)->ListProps(occupant, &list)) {
        for (uint32_t i = 0; i < uint32_t(list.mLast - list.mFirst); ++i) {
            PropsEntry &entry = list.mFirst[i];
            const char *first = entry.mFirst.mCapacity > 15 ? entry.mFirst.mPtr : entry.mFirst.mBuf;
            const char *second = entry.mSecond.mCapacity > 15 ? entry.mSecond.mPtr : entry.mSecond.mBuf;
            auto *shape = static_cast<nGZSceneGraph::cIShape *>(target.mObject);
            shape->BindMaterial(second, first);
            shape->AddRenderGroup("Props", first);
            shape->AddRenderGroup("Shade", first);
        }
    }
}

// 0x2a86a0. The two merge helpers take the object (this - 8) and are still game code.
void cNHoodOccupantManager::Update()
{
    if (mBuildAll && mFloraPending) {
        ClearLayers1And2();
        RebuildMergedLayers();
        mFloraPending = 0;
    }
    void *system = InlinedStateService(); // inlined in the original
    auto *scene = static_cast<cISceneManager *>(As<ifaces::cITSSGSystem>(system)->GetSceneManager());
    cIGZUnknown *view = scene->GetViewer();
    if (view) view->AddRef();
    UpdateFade(view);
    if (view) view->Release();
}

// 0x2a9610.
void cNHoodOccupantManager::UpdateFade(cIGZUnknown *view)
{
    if (mBuildAll || !mFadeDistanceSq || mNodes.empty() || !view) return;
    auto *camera = worldsvc::CachedWorldDB();
    nGZCompGeom::Vec3 position;
    {
        // The view's slot writes a whole rigid transform, of which only the translation is read.
        nGZSceneGraph::cRigidTransform out;
        static_cast<nGZSceneGraph::cIViewerRefNode *>(view)->GetView(&out, 0);
        position = {out.mValues[0], out.mValues[1], out.mValues[2]};
    }
    nTSWorld::WorldPoint ground;
    {
        // 0x7ddd30 works on the three words of a point; copied through word arrays (no aliasing of the float members).
        int32_t in[3], out[3] = {};
        static_assert(sizeof(in) == sizeof(position) && sizeof(out) == sizeof(ground));
        std::memcpy(in, &position, sizeof(in));
        worldmath::WithTileValue(out, in);
        std::memcpy(&ground, out, sizeof(ground));
    }
    ground.level = 0; // the camera asks about the ground plane
    const bool inside = camera->IsInWorldPoint(&ground);
    // the view's distance (squared) to the bounds; 0 inside
    float boundsDistance = 0.0f;
    if (!inside) {
        const float maxX = camera->GetMaxXF();
        const float halfWidth = float((double(maxX) - double(camera->GetMinXF())) * 0.5);
        const float maxY = camera->GetMaxYF();
        const float halfHeight = float((double(maxY) - double(camera->GetMinYF())) * 0.5);
        float x = halfWidth;
        if (position.x > camera->GetMinXF() && camera->GetMaxXF() > position.x) x = position.x;
        float y = halfHeight;
        if (position.y > camera->GetMinYF() && camera->GetMaxYF() > position.y) y = position.y;
        boundsDistance = (x - position.x) * (x - position.x) + (y - position.y) * (y - position.y) + 0.0f;
    }
    const uint32_t mask = ShapeColorMask();
    const uint32_t detailLimit = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->GetFrame() - 1;
    for (SGNodeEntry *entry = mNodes.data(), *end = entry + mNodes.size(); entry != end; ++entry) {
        cIGZUnknown *node = entry->mNode.mObject;
        const uint8_t faded = entry->mFaded;
        if (node) node->AddRef();
        {
            SGCountedRef shape;
            if (!shape.Resolve(node, kShapeNodeIid)) goto next;
            SGCountedRef level;
            const bool hasLevel = level.Resolve(shape.mObject, kDetailIid);
            if (!hasLevel || detailLimit <= static_cast<nGZSceneGraph::cIShapeRefNode *>(level.mObject)->GetDrawFrame()) {
                bool fade = false;
                float alpha = 1.0f;
                nGZCompGeom::BoundBox box;
                if (!inside) {
                    nGZSceneGraph::cBoundBox bounds = static_cast<nGZSceneGraph::cIBoundedNode *>(shape.mObject)->GetBoundBox();
                    box = *nGZSceneGraph::AsCompGeomBox(&bounds);
                    const float top = box.max.z;
                    if (0.0f > top) goto next; // below the ground: left as it is
                    float nodeDistance;
                    if (box.Contains(position)) {
                        nodeDistance = 0.0f;
                    } else {
                        float cy = (box.max.y - box.min.y) * 0.5f + box.min.y;
                        float cx = (box.max.x - box.min.x) * 0.5f + box.min.x;
                        if (position.x > box.min.x && box.max.x > position.x) cx = position.x;
                        if (position.y > box.min.y && box.max.y > position.y) cy = position.y;
                        nodeDistance = (cy - position.y) * (cy - position.y) + (cx - position.x) * (cx - position.x) + 0.0f;
                        if (20.0f > top) {
                            const float rise = top - position.z;
                            nodeDistance = nodeDistance - std::fabs(rise) * rise;
                        }
                    }
                    if (boundsDistance > nodeDistance) {
                        const float fadeDistance = float(double(mFadeDistanceSq));
                        if (fadeDistance > nodeDistance) alpha = float(std::pow(double(nodeDistance / fadeDistance), 4.0));
                        fade = !NearlyOne(alpha);
                    }
                }
                if (fade) {
                    const float color[4] = {alpha, 1.0f, 1.0f, 1.0f};
                    SetNodeColor(AsRenderable(shape.mObject), 0, color);
                    if (!faded) {
                        ChangeNodeFlags(AsRenderable(shape.mObject), mask, 0);
                        entry->mFaded = 1;
                    }
                } else if (faded) {
                    const float opaque[4] = {1.0f, 1.0f, 1.0f, 1.0f};
                    SetNodeColor(AsRenderable(shape.mObject), 0, opaque);
                    ChangeNodeFlags(AsRenderable(shape.mObject), 0, mask);
                    entry->mFaded = 0;
                }
            }
        }
    next:
        if (node) node->Release();
    }
}

// ---- adapters ----

using Adapters = cNHoodOccupantManagerAdapters;
using Self = cNHoodOccupantManager;

void __fastcall Adapters::Update(cINHoodOccupantManager *face, void *)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::Update();
}

void __fastcall Adapters::UpdateFade(cINHoodOccupantManager *face, void *, cIGZUnknown *view)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::UpdateFade(view);
}

} // namespace nTSSG
