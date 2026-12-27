// nTSSG::cShadow (lane 261109e, scenegraph LG7d; src/sg/cShadow.h).
//
// The services: the world database 0x20e0b2, the scene graph system 0x20defb (ours, sg/RoofFaces.h: its lighting
// manager, shadow manager and overlay managers) and the scene manager 0x211ce1 (ours). BindSubsetMaterial (0x3ad4a0),
// IsDeckFoundationKind4Tile (0x7e0920), the render target's constructor (0x3c9ed0, sg/cBlurredRenderTarget.h), and
// MakeQuadMesh (0xaf16f0) are all ours. Row LG7d2 (lane 261109g) added UpdateSettings, PlaceProjectors, FloorTest and
// their helpers; row LG7d3 (lane 261109h) CreateResources, its two helpers and the visibility filter.
#include "sg/RoofFaces.h"
#include "sg/cShadow.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"

#include "compgeom/CompGeom.h" // BoundBox, RigidTransform3
#include "compgeom/ConvexMath.h" // MulS, AddS, SubS, Negated: SSE operand order
#include "compgeom/ConvexShapes.h" // ConvexBox
#include "compgeom/Frames.h"   // FrameMath
#include "compgeom/Matrix4.h"  // Matrix4Multiply
#include "compgeom/SeparatingAxes.h" // FramePlacement
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesE.h"   // GetCachedQueriedObject: the material manager
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cBlurredRenderTarget.h"
#include "sg/SGUtilities.h" // RelativeTransform 0xaeb2c0, MakeQuadMesh 0xaf16f0
#include "sg/cGeometryIterators.h"
#include "sg/cGeometryNode.h"
#include "sg/cIGeometryRender.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h" // cViewerRefEntry
#include "simantics/SimGeometry.h" // RotateByQuaternion
#include "world/WorldHeights.h"    // WithLevelOfGround, IsDeckFoundationKind4Tile
#include "world/WorldTileMath.h"   // WithTileValue, PositionToTileQuadrant

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>
#include "ifaces/cILightingManager.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cISceneManager.h"
#include "ifaces/cITSSGSystem.h"
#include "ui/cTSMainToolbar.h" // cITSMainToolbar (GetCachedSingletonB)
#include "ifaces/cTSObject.h"
#include "sg/SGLightingReceivers.h" // cISceneManagerScene
#include "sg/SgSystemService.h" // GetCachedSceneManager (0x211ce1)
#include "sg/cObject.h"         // cIObject
#include "ts/cTSOverlayManager.h" // cITSOverlayManager, cITSOverlay
#include "world/cWorldDB.h"       // cIWorldDB

namespace nTSSG {

namespace {

// The subsets (the game's table 0x100c1a8) and the two materials ("GUOBOff" 0xdb6908, "VisGUOBMaterial" 0xdba354).
constexpr const char *kSubsetNames[cShadow::kSubsets] = {"groundshadow",    "wallshadow",     "northwallshadow",
                                                        "southwallshadow", "eastwallshadow", "westwallshadow"};
constexpr const char *kShadowOff = "GUOBOff";
constexpr const char *kVisibleShadow = "VisGUOBMaterial";

constexpr uint32_t kIidShapeRefNode = 0xa516cd10;

// The shadow manager's option bits (its ChangeCount()[11], +0x4c).
constexpr uint32_t kOptionModeOne = 1u << 0;
constexpr uint32_t kOptionModeFour = 1u << 1;
constexpr uint32_t kOptionMaterials = 1u << 2;
constexpr uint32_t kOptionModeTwo = 1u << 3;
constexpr uint32_t kOptionVisible = 1u << 7;
constexpr uint32_t kOptionAllSubsets = 1u << 9;

// The lot view (GetCachedSingletonB): the main toolbar.
cITSMainToolbar *LotView() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
ifaces::cITSSGSystem *SgSystem() { return As<ifaces::cITSSGSystem>(nTSSG::GetCachedSgSystem()); }
nTSWorld::cIWorldDB *World() { return static_cast<nTSWorld::cIWorldDB *>(GetWorldDB()); }
cISceneManagerScene *SceneManager() { return As<cISceneManagerScene>(nTSSG::GetCachedSceneManager()); }

cIShadowManager *ShadowManager(ifaces::cITSSGSystem *system)
{
    return static_cast<cIShadowManager *>(system->GetShadowManager());
}
ifaces::cILightingManager *LightingManager(ifaces::cITSSGSystem *system)
{
    return As<ifaces::cILightingManager>(system->GetLightingManager());
}
// The system's overlay manager `index` (0 the ground's, 1 the one for the shadow manager's shadows, 8 the floors').
cITSOverlayManager *OverlayManager(ifaces::cITSSGSystem *system, int32_t index)
{
    return As<cITSOverlayManager>(system->GetOverlayManager(index));
}
// The overlay manager of floor `level` (the floor is not checked for null).
cITSOverlayManager *FloorOverlayManager(ifaces::cITSSGSystem *system, int32_t level)
{
    return static_cast<cIFloorManager *>(system->GetFloorManager())->GetFloor(level)->GetOverlayManager();
}
cITSOverlayManager *Grid(cIGZUnknown *grid) { return As<cITSOverlayManager>(grid); }
cITSOverlay *Overlay(cIGZUnknown *overlay) { return As<cITSOverlay>(overlay); }
nTSSG::cIObject *Object(cIGZUnknown *node) { return As<nTSSG::cIObject>(node); }
nTSSG::cIBlurredRenderTarget *RenderTarget(cIGZUnknown *target) { return As<nTSSG::cIBlurredRenderTarget>(target); }

const float *RelativeTransform(float *out, void *bone, cIGZUnknown *node)
{
    // 0xaeb2c0 (ours); both pointers as the game passes them.
    return nGZSceneGraph::RelativeTransform(out, static_cast<nGZSceneGraph::cICompositionTreeNode *>(bone),
                                            reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(node));
}
void TerrainQuery(const float *point) { worldheights::NearestGroundLevel(point); }
uint8_t QuadrantTest(const worldmath::TileQuadrant *tile)
{
    return worldheights::IsDeckFoundationKind4Tile(tile) ? 1 : 0;
}
void *LevelShown() { return nTSSG::GetCachedLevelService(); }

// A float rounded to the nearest integer the original's way: 1.5 * 2^23 added, the sum's low bits taken.
int32_t RoundToTile(float value)
{
    const float sum = value + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &sum, 4);
    return int32_t(bits + 0xb4c00000u);
}


// The director's classes CreateResources makes (with the interface asked of each).
constexpr uint32_t kViewerClass = 0xdca76dbb, kViewerIid = 0x5ca76db6;
constexpr uint32_t kTransformClass = 0x65246462, kTransformIid = 0xe51c10f5;
constexpr uint32_t kShapeRefClass = 0x65245517;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;

// A counted pointer local to a function: released (when set) at the end of its scope.
struct LocalRef {
    cIGZUnknown *p = nullptr;
    LocalRef() = default;
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
    ~LocalRef()
    {
        if (p) p->Release(); // receiver: the held object (cIGZUnknown, slot 2)
    }
    void **Out() { return reinterpret_cast<void **>(&p); }
};

// 0x3c9ed0 (ours, sg/cBlurredRenderTarget.h): nTSSG::cBlurredRenderTarget's constructor (its texture index, +0x10,
// starts at -1), on the game's operator new of 0x18 bytes.
cIGZUnknown *ConstructRenderTarget(void *memory)
{
    return nTSSG::cBlurredRenderTargetAdapters::Construct(static_cast<nTSSG::cBlurredRenderTarget *>(memory), nullptr);
}
// The render target's internal texture id (-1 when Create could not make it; the original reads it through the shared
// getter 0x149cf0).
int32_t TargetIndex(const cIGZUnknown *target)
{
    return int32_t(static_cast<const nTSSG::cBlurredRenderTarget *>(target)->Internal().mId);
}
// 0xaf16f0 (ours, nGZSceneGraph::MakeQuadMesh): a quad's geometry into *out (cleared first): the centre, the size,
// then the texture coordinates' two corners.
void MakeQuadGeometry(void **out, const float *center, const float *size, const float *uvLow, const float *uvHigh)
{
    nGZSceneGraph::MakeQuadMesh(reinterpret_cast<nGZSceneGraph::cIGeometryNode **>(out), center, size, uvLow, uvHigh);
}

// 0x1a77c0 (__cdecl; returns out; ours): a quaternion's three Euler angles, through its matrix.
const float *QuaternionAngles(float *out, const float *quaternion)
{
    return nGZCompGeom::QuaternionToEulerAngles(out, quaternion);
}

nGZSceneGraph::cICompositionTreeNode *TreeNode(cIGZUnknown *node) { return static_cast<nGZSceneGraph::cICompositionTreeNode *>(node); }

// An object's cIGZUnknown virtual base: the vbtable at +4, entry 1, is the base's offset from it.
cIGZUnknown *VirtualBase(cIGZUnknown *node)
{
    uint8_t *const vbptr = reinterpret_cast<uint8_t *>(node) + 4;
    return reinterpret_cast<cIGZUnknown *>(vbptr + reinterpret_cast<const int32_t *const *>(vbptr)[0][1]);
}

// Release a pointer member: zeroed first, then released (the original's order).
void Drop(ShadowRef<cIGZUnknown> &ref)
{
    if (cIGZUnknown *const old = ref.p) {
        ref.p = nullptr;
        old->Release(); // receiver: the held object (cIGZUnknown, slot 2)
    }
}

// The new one counted, stored, then the old one released; nothing for the same pointer.
void Assign(ShadowRef<cIGZUnknown> &ref, cIGZUnknown *object)
{
    cIGZUnknown *const old = ref.p;
    if (object == old) return;
    if (object) object->AddRef(); // receiver: the new object (cIGZUnknown, slot 1)
    ref.p = object;
    if (old) old->Release(); // receiver: the old object (cIGZUnknown, slot 2)
}

// The direction towards the light: the lighting manager's NegatedDirection (a cLightVector by value) negated back.
void LightDirection(ifaces::cILightingManager *lighting, float *out)
{
    float buffer[4];
    const float *const away = static_cast<const float *>(lighting->NegatedDirection(buffer));
    out[0] = -away[0];
    out[1] = -away[1];
    out[2] = -away[2];
}

// An overlay coloured with the lighting manager's shadow tint (a cLightVector by value).
void SetShadowTint(cIGZUnknown *overlay, ifaces::cILightingManager *lighting)
{
    float buffer[16];
    const void *const tint = lighting->ShadowTint(buffer);
    Overlay(overlay)->SetColor(static_cast<const fx::Vector3 *>(tint));
}

// The float's bits as a signed integer mapped so that integer order is float order, compared within 32 steps: the
// original's test that a cached value still matches (the mapped difference d, then ((d >> 26) ^ d) & ~31 == 0).
bool NearlyEqual(float cached, float fresh)
{
    int32_t c, r;
    std::memcpy(&c, &cached, 4);
    std::memcpy(&r, &fresh, 4);
    const uint32_t cs = uint32_t(c >> 31), rs = uint32_t(r >> 31);
    const uint32_t oc = (cs >> 1) ^ uint32_t(c);
    const uint32_t orr = (rs >> 1) ^ uint32_t(r);
    const uint32_t d = oc - orr + rs - cs;
    return ((uint32_t(int32_t(d) >> 26) ^ d) & ~31u) == 0;
}

// The shadow manager's settings as its ChangeCount() hands them out (from its +0x20: cShadowManager.h).
struct ShadowSettings {
    int32_t changeCount;  // +0x00
    float size;           // +0x04
    float distance;       // +0x08
    int32_t blurRadius;   // +0x0c (indoors)
    int32_t outdoorBlur;  // +0x10
    uint32_t resolution;  // +0x14
    uint32_t base;        // +0x18
    float w0, h0, w1, h1; // +0x1c..+0x28
    uint32_t options;     // +0x2c
};
static_assert(offsetof(ShadowSettings, w0) == 0x1c && offsetof(ShadowSettings, options) == 0x2c, "the settings");

const ShadowSettings &Settings(const int32_t *record) { return *reinterpret_cast<const ShadowSettings *>(record); }

// The world axes the settings turn about (the game's .data 0x1004ce0, read only by 0x356e40 and 0x357810).
constexpr float kAxisX[3] = {1.0f, 0.0f, 0.0f};
constexpr float kAxisY[3] = {0.0f, 1.0f, 0.0f};
constexpr float kAxisZ[3] = {0.0f, 0.0f, 1.0f};

constexpr float kNear = -8.0f, kFar = 1.0f; // the settings view's clip range

nGZSceneGraph::cIViewerRefNode *ViewerNode(cIGZUnknown *node)
{
    return reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(node);
}
nGZSceneGraph::cITransformNode *TransformNode(cIGZUnknown *node)
{
    return reinterpret_cast<nGZSceneGraph::cITransformNode *>(node);
}

// The span [out[0], out[1]] the two W / H rows give along slope t: the four values W1 + t H1, t H1 - W1, t H0 - W0 and
// W0 + t H0, the least and the greatest picked in the original's comparison order (NaNs fall where its comiss puts them).
void SettingsExtent(const ShadowSettings &s, float t, float *out)
{
    const float u = t * s.h1, v = t * s.h0;
    const float a = s.w1 + u, b = u - s.w1, c = v - s.w0, d = s.w0 + v;
    const float *p = a > b ? &b : &a;
    const float *q = c > *p ? p : &c;
    out[0] = *q < d ? *q : d;
    p = b > a ? &b : &a;
    q = *p > c ? p : &c;
    out[1] = *q > d ? *q : d;
}

// The settings view's box in mode 1: across, the larger W; up, from lo to hi; the pixel aspect to match.
void SetSettingsView(cIGZUnknown *const &viewer, float m, float lo, float hi)
{
    ViewerNode(viewer)->SetOrtho(0, -m, m, lo, hi, kNear, kFar); // receiver: nGZSceneGraph::cIViewerRefNode
    ViewerNode(viewer)->SetPixelAspect(0, (hi - lo) / (m + m));   // receiver: nGZSceneGraph::cIViewerRefNode
}

} // namespace

// ---- free helpers ---------------------------------------------------------------------------------------------------

// Each product and sum in the original's operand order (convex::MulS / AddS): of two NaNs the first operand's wins,
// so out[0] and out[1] both carry -a[3]'s NaN when a[3] and b[3] are NaNs.
uint8_t __cdecl ClipPlanesMeet(const float *a, const float *b, float *out)
{
    using namespace nGZCompGeom::convex;
    const float negA1 = Negated(a[1]), negB0 = Negated(b[0]);
    const float determinant = AddS(MulS(negA1, b[0]), MulS(b[1], a[0]));
    if (double(determinant) > 1e-6) {
        const float inverse = 1.0f / determinant;
        const float negA3 = Negated(a[3]), negB3 = Negated(b[3]);
        out[0] = AddS(MulS(MulS(b[1], inverse), negA3), MulS(MulS(negA1, inverse), negB3));
        out[1] = AddS(MulS(MulS(negB0, inverse), negA3), MulS(MulS(a[0], inverse), negB3));
        return 1;
    }
    return 0;
}

uint8_t __cdecl ShadowFootprint(const float *matrix, float *outMin, float *outMax)
{
    float sumX[4], diffX[4], sumY[4], diffY[4];
    for (int i = 0; i < 4; ++i) {
        // The original's operand orders (addps / subps): row 3 first in sumX only.
        sumX[i] = nGZCompGeom::convex::AddS(matrix[12 + i], matrix[i]);
        diffX[i] = nGZCompGeom::convex::SubS(matrix[i], matrix[12 + i]);
        sumY[i] = nGZCompGeom::convex::AddS(matrix[4 + i], matrix[12 + i]);
        diffY[i] = nGZCompGeom::convex::SubS(matrix[4 + i], matrix[12 + i]);
    }
    float p0[2], p1[2], p2[2], p3[2];
    if (!ClipPlanesMeet(sumX, sumY, p0) || !ClipPlanesMeet(diffX, sumY, p1) || !ClipPlanesMeet(sumX, diffY, p2) ||
        !ClipPlanesMeet(diffX, diffY, p3))
        return 0;
    for (int axis = 0; axis < 2; ++axis) {
        if (p2[axis] > p0[axis]) {
            if (p1[axis] > p0[axis]) {
                outMin[axis] = p0[axis];
                outMax[axis] = p3[axis];
            } else {
                outMin[axis] = p1[axis];
                outMax[axis] = p2[axis];
            }
        } else if (p3[axis] > p2[axis]) {
            outMin[axis] = p2[axis];
            outMax[axis] = p1[axis];
        } else {
            outMin[axis] = p3[axis];
            outMax[axis] = p0[axis];
        }
    }
    return 1;
}

void __cdecl ObjectBounds(float *box, int32_t mask, cIGZUnknown *node)
{
    using namespace nGZSceneGraph;
    auto *const shapes = reinterpret_cast<cIShapeRefNode *>(node);
    // receiver: the node (cIShapeRefNode: TestFlag 48, IsEverywhere 70, HasShapeParts 97)
    if (shapes->TestFlag(4) && !shapes->IsEverywhere() && shapes->HasShapeParts()) {
        const cBoundBox own = shapes->GetBoundBox(); // receiver: cIShapeRefNode
        nGZCompGeom::BoundBox grown;
        std::memcpy(&grown, &own, sizeof(grown));
        reinterpret_cast<nGZCompGeom::BoundBox *>(box)->Grow(grown);
    }
    const cChildRange children = shapes->GetChildren(); // receiver: cICompositionTreeNode
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
         child = child->GetNextSibling()) { // receiver: the child (cICompositionTreeNode)
        if (mask < 0 || !child->TestFlag(uint32_t(mask))) // receiver: the child (cICompositionTreeNode)
            ObjectBounds(box, mask, reinterpret_cast<cIGZUnknown *>(child));
    }
}

const char *__cdecl FindSubsetMaterial(cIGZUnknown *node, const char *subset)
{
    using namespace nGZSceneGraph;
    cIShapeRefNode *holder = nullptr;
    const char *found = nullptr;
    if (node->QueryInterface(kIidShapeRefNode, reinterpret_cast<void **>(&holder))) { // receiver: the node (slot 0)
        const cShapeRange shapes = holder->GetShapes(); // receiver: cIShapeRefNode
        for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
            // receiver: the shape (cIShape)
            found = (*shape)->MaterialNameOf(subset);
            if (found) break;
        }
    }
    if (!found) {
        const cChildRange children = TreeNode(node)->GetChildren(); // receiver: cICompositionTreeNode
        for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
             child = child->GetNextSibling()) { // receiver: the child (cICompositionTreeNode)
            found = FindSubsetMaterial(reinterpret_cast<cIGZUnknown *>(child), subset);
            if (found) break;
        }
    }
    if (holder) holder->Release(); // receiver: cIShapeRefNode (slot 2)
    return found;
}

const char *__cdecl SubsetMaterial(cIGZUnknown *node, const char *subset)
{
    const char *const found = FindSubsetMaterial(node, subset);
    if (found && _stricmp(found, kShadowOff) == 0) {
        Object(node)->GetName(); // its answer unused
        return nullptr;
    }
    return found;
}

void __cdecl SubsetBounds(cIGZUnknown *node, const char *subset, float *out)
{
    using namespace nGZSceneGraph;
    out[0] = out[1] = out[2] = FLT_MAX;
    out[3] = out[4] = out[5] = -FLT_MAX;
    const cShapeRange shapes = reinterpret_cast<cIShapeRefNode *>(node)->GetShapesConst(); // receiver: cIShapeRefNode
    for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
        const uint32_t lod = (*shape)->GetShownLod(); // receiver: the shape (cIShape)
        // receiver: the shape (cIShape, slot 47: the part's object at the level)
        auto *const mesh = static_cast<cIGeometryNode *>((*shape)->PartObjectAtLod(lod));
        if (!mesh) continue;
        cIGeometryRender *const geometry = mesh->GetRenderConst();
        cGeometrySubsetRange cursor{};
        mesh->GetSubsetParts(&cursor, subset);
        auto *const walker = static_cast<cIGeometryIterator<uint32_t> *>(cursor.mCursor);
        auto *const end = static_cast<cIGeometryIterator<uint32_t> *>(cursor.mEnd);
        while (!walker->IsEqual(end)) {
            const uint32_t index = walker->Get();
            const GeometrySubset *const element = geometry->GetSubset(index);
            reinterpret_cast<nGZCompGeom::BoundBox *>(out)->Grow(element->mBounds);
            walker->Next();
        }
        if (cursor.mEnd) cursor.mEnd->Release();       // receiver: the cursor's end (cIGZUnknown, slot 2)
        if (cursor.mBegin) cursor.mBegin->Release();   // receiver: the cursor's mark (cIGZUnknown, slot 2)
        if (cursor.mCursor) cursor.mCursor->Release(); // receiver: the cursor's walker (cIGZUnknown, slot 2)
    }
}

void __cdecl SubsetWorldBounds(float *box, const char *subset, cIGZUnknown *node)
{
    using namespace nGZSceneGraph;
    auto *const shapes = reinterpret_cast<cIShapeRefNode *>(node);
    // receiver: the node (cIShapeRefNode: TestFlag 48, IsEverywhere 70, HasShapeParts 97)
    if (shapes->TestFlag(4) && !shapes->IsEverywhere() && shapes->HasShapeParts()) {
        nGZCompGeom::ConvexBox own;
        SubsetBounds(node, subset, reinterpret_cast<float *>(&own));
        const float *const b = reinterpret_cast<const float *>(&own);
        if (!(b[0] > b[3]) && !(b[1] > b[4]) && !(b[2] > b[5])) {
            const cRigidTransform world = shapes->GetWorldTransform(); // receiver: cICompositionTreeNode
            nGZCompGeom::RigidTransform3 placement;
            std::memcpy(&placement, &world, sizeof(placement));
            own.TransformRigid(&placement);
            reinterpret_cast<nGZCompGeom::BoundBox *>(box)->Grow(own);
        }
    }
    const cChildRange children = shapes->GetChildren(); // receiver: cICompositionTreeNode
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
         child = child->GetNextSibling()) { // receiver: the child (cICompositionTreeNode)
        SubsetWorldBounds(box, subset, reinterpret_cast<cIGZUnknown *>(child));
    }
}

void __cdecl TileSpan(const float *box, int32_t *x0, int32_t *x1, int32_t *y0, int32_t *y1)
{
    *x0 = RoundToTile(box[0]);
    *x1 = RoundToTile(box[3]);
    *y0 = RoundToTile(box[1]);
    const int32_t top = RoundToTile(box[4]);
    *y1 = top;
    const int32_t left = *x0, right = *x1;
    if (left != right) return;
    const int32_t bottom = *y0;
    if (bottom != top) return;
    if (0.01f > std::fabs(box[0] - box[3])) {
        // Thin in x: widened in y towards the end further from its tile.
        if (std::fabs(box[4] - float(top)) > std::fabs(box[1] - float(bottom)))
            *y1 = top + 1;
        else
            *y0 = bottom - 1;
    } else if (0.01f > std::fabs(box[1] - box[4])) {
        if (std::fabs(box[3] - float(right)) > std::fabs(box[0] - float(left)))
            *x1 = right + 1;
        else
            *x0 = left - 1;
    }
}

uint8_t __cdecl FloorTest(cIGZUnknown *node, uint32_t subset)
{
    ifaces::cTSObject *const owner = Object(node)->GetOwner();
    float position[6];
    const float height = reinterpret_cast<const float *>(owner->GetDefinitionKey(position))[2]; // slot 42: its position
    if (!static_cast<ifaces::cISceneManager *>(LevelShown())->FrameFlag(std::bit_cast<uint32_t>(height))) return 0; // receiver: the level service 0x20df51 (slot 22)
    // the lot view's view, asked twice
    if (LotView()->View() != 2 && LotView()->View() != 3) return 0;
    float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    SubsetWorldBounds(box, kSubsetNames[subset], node);
    if (box[0] > box[3] || box[1] > box[4] || box[2] > box[5]) return 0;
    int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    TileSpan(box, &x0, &x1, &y0, &y1);
    if (x0 == x1 && y0 == y1) return 0;
    auto *const walls = As<ifaces::cIPartitionManager>(World()->GetPartitions());
    float edge[6];
    edge[2] = edge[5] = height;
    if (x0 == x1) {
        for (int32_t y = y0; y < y1; ++y) {
            edge[0] = float(x0), edge[1] = float(y);
            edge[3] = float(x0), edge[4] = float(y + 1);
            if (!walls->HasWallSegment(edge)) return 0;
        }
    } else {
        for (int32_t x = x0; x < x1; ++x) {
            edge[0] = float(x + 1), edge[1] = float(y0);
            edge[3] = float(x), edge[4] = float(y0);
            if (!walls->HasWallSegment(edge)) return 0;
        }
    }
    return 1;
}

uint8_t __cdecl PointInView(cIGZUnknown *viewer, const float *point)
{
    float clip[3];
    ViewerNode(viewer)->WorldToClip(clip, point, 0); // receiver: nGZSceneGraph::cIViewerRefNode
    if (!(clip[0] >= -1.0f) || !(1.0f >= clip[0])) return 0;
    if (!(clip[1] >= -1.0f) || !(1.0f >= clip[1])) return 0;
    if (!(clip[2] >= 0.0f) || !(1.0f >= clip[2])) return 0;
    return 1;
}

// The masks swap places at each level, so the viewer (taking every bit away, then giving back the group's) gets the group
// alone while its children have the group taken away and every other bit given.
void __cdecl SwapLayerBitsDeep(cIGZUnknown *treeNode, uint32_t remove, uint32_t add)
{
    auto *const node = reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(treeNode);
    if (node->TestFlag(5)) {           // receiver: nGZSceneGraph::cIRenderableNode (cICompositionTreeNode slot 48)
        node->RemoveLayerBits(remove); // receiver: nGZSceneGraph::cIRenderableNode
        node->AddLayerBits(add);       // receiver: nGZSceneGraph::cIRenderableNode
    }
    const nGZSceneGraph::cChildRange children = node->GetChildren(); // receiver: nGZSceneGraph::cIRenderableNode
    for (nGZSceneGraph::cICompositionTreeNode *child = children.mCurrent; child != children.mEnd;
         child = child->GetNextSibling()) { // receiver: nGZSceneGraph::cICompositionTreeNode
        // ORIGINAL-BUG: 0x354630: the recursion passes (add, remove), so the masks swap at every level of the tree.
        SwapLayerBitsDeep(child, add, remove);
    }
}

int32_t __cdecl AddShadowMaterial(const char *name, const char *texture, const char *shader, uint8_t debug)
{
    nGZSceneGraph::cIMaterialDefinition *material = nullptr;
    // receiver: the director (cIGZCOM); its answer unused (the original calls on through the out unchecked)
    GZCOM()->GetClassObject(nGZSceneGraph::cMaterialDefinition::kClassId, nGZSceneGraph::cIMaterialDefinition::kIid,
                               reinterpret_cast<void **>(&material));
    material->SetMaterialName(name);                         // receiver: nGZSceneGraph::cIMaterialDefinition
    material->SetMaterialType(shader);                       // receiver: nGZSceneGraph::cIMaterialDefinition
    material->SetProperty("stdMatBaseTextureName", texture); // receiver: nGZSceneGraph::cIMaterialDefinition
    material->SetProperty("debugMode", debug ? "1" : "0");   // receiver: nGZSceneGraph::cIMaterialDefinition
    auto *const manager = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    const uint32_t index = manager->AddMaterial(material, 2); // receiver: nGZSceneGraph::cIMaterialManager
    if (material) material->Release();                        // receiver: nGZSceneGraph::cIMaterialDefinition
    return int32_t(index);
}

// ---- cObjectShadowFilter --------------------------------------------------------------------------------------------

cObjectShadowFilter::~cObjectShadowFilter() = default;

bool cObjectShadowFilter::QueryInterface(uint32_t riid, void **out) { return rz::cRZUnknown::QueryInterface(riid, out); }
uint32_t cObjectShadowFilter::AddRef() { return rz::cRZUnknown::AddRef(); }
uint32_t cObjectShadowFilter::Release() { return rz::cRZUnknown::Release(); }

bool cObjectShadowFilter::Accept(nGZSceneGraph::cIBoundedNode *node, void *)
{
    if (node->TestFlag(8)) return false; // receiver: nGZSceneGraph::cIBoundedNode
    nGZSceneGraph::cICompositionTreeNode *at = node;
    do {
        // The node's own bits each time round (not the parent's).
        if (node->TestFlag(5)) { // receiver: nGZSceneGraph::cIBoundedNode
            uint32_t state[2];
            // receiver: the node (nGZSceneGraph::cIRenderableNode)
            if ((*reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(node)->GetLayerState(state) & mMask) == 0)
                return false;
        }
        if (at->TestFlag(0xf)) { // receiver: nGZSceneGraph::cICompositionTreeNode (flag 15: an object's node)
            if (ifaces::cTSObject *const owner = As<nTSSG::cIObject>(at)->GetOwner()) {
                if (owner->GetObjectId() == mOwnerId) return true;
            }
        }
        at = at->GetParent(); // receiver: nGZSceneGraph::cICompositionTreeNode
    } while (at);
    return false;
}

// ---- life cycle -----------------------------------------------------------------------------------------------------

ShadowObjectRef::~ShadowObjectRef()
{
    if (p) VirtualBase(p)->Release(); // receiver: the object's cIGZUnknown virtual base (slot 2)
}

cShadow::cShadow() = default;

cShadow::~cShadow()
{
    if (mStarted) Shutdown();
}

cShadow *__cdecl cShadow::Create() { return new (std::nothrow) cShadow; }

__declspec(noinline) cShadow *__fastcall cShadowAdapters::Construct(void *memory, void *) { return ::new (memory) cShadow; }

bool cShadow::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cShadow::AddRef() { return ++mRefCount; }

uint32_t cShadow::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

// ---- slots ----------------------------------------------------------------------------------------------------------

bool cShadow::Init()
{
    if (mStarted) return false;
    mStarted = 1;
    mShown = 0;
    mEnabled = 0;
    mResourcesMade = 0;
    LightDirection(LightingManager(SgSystem()), mLightDirection);
    mChangeId = *ShadowManager(SgSystem())->ChangeCount(); // receiver: cIShadowManager
    return true;
}

bool cShadow::Shutdown()
{
    if (!mStarted) return false;
    mStarted = 0;
    ReleaseResources();
    UnbindMaterials();
    if (cIGZUnknown *const object = mObject.p) {
        mObject.p = nullptr;
        VirtualBase(object)->Release(); // receiver: the object's cIGZUnknown virtual base (slot 2)
    }
    return true;
}

void cShadow::SetObject(cIGZUnknown *object)
{
    cIGZUnknown *const old = mObject.p;
    if (object != old) {
        if (object) VirtualBase(object)->AddRef(); // receiver: the new object's cIGZUnknown virtual base (slot 1)
        mObject.p = object;
        if (old) VirtualBase(old)->Release(); // receiver: the old object's cIGZUnknown virtual base (slot 2)
    }
    BindMaterials();
    ApplyMaterials();
    UpdateLevel();
    UpdateVisibility();
    UpdateSettings();
}

void cShadow::SetMode(int32_t mode)
{
    if (mRequestedMode == mode) return;
    mRequestedMode = mode;
    SelectMode(1);
}

void cShadow::SetEnabled(uint8_t on)
{
    if (mEnabled == on) return;
    mEnabled = on;
    UpdateVisibility();
    ApplyMaterials();
}

void cShadow::Suspend()
{
    Hide();
    if (mResourcesMade && mMode == 2) ReleaseResources();
    UnbindMaterials();
}

void cShadow::Resume()
{
    BindMaterials();
    ApplyMaterials();
    Show();
}

void cShadow::Show()
{
    if (mShown) return;
    mShown = 1;
    if (mNode.p && !TreeNode(mNode.p)->GetParent()) { // receiver: our node (cICompositionTreeNode)
        SceneManager()->GetScene()->AddChild(TreeNode(mNode.p));
    }
    UpdateVisibility();
}

void cShadow::Hide()
{
    if (!mShown) return;
    mShown = 0;
    if (mNode.p && TreeNode(mNode.p)->GetParent()) {                       // receiver: our node (cICompositionTreeNode)
        TreeNode(mNode.p)->GetParent()->RemoveChild(TreeNode(mNode.p)); // receiver: our node, then its parent
    }
    if (mProjector.p) Overlay(mProjector.p)->SetVisible(false);
    if (mFloorProjector.p) Overlay(mFloorProjector.p)->SetVisible(false);
}

void cShadow::Update()
{
    if (!mObject.p || !mShown) return;
    if (!mEnabled && (mRequestedMode != 1 || mResourcesMade)) return;
    SelectMode(0);
    if (!mResourcesMade) {
        CreateResources();
        if (!mResourcesMade) return;
        UpdateVisibility();
        UpdateSettings();
        PlaceProjectors();
        ApplyMaterials();
    }
    if (!ObjectVisible()) return;

    if (mMode == 2) {
        cIShadowManager *const manager = ShadowManager(SgSystem());
        mFacing = Object(mObject.p)->GetOwner()->GetFacingNotch();
        if (mLastFacing != mFacing) {
            mLastFacing = mFacing;
            if (mShadowIndex != -1) manager->ReleaseShadow(mShadowIndex); // receiver: cIShadowManager
            mShadowIndex = manager->AcquireShadow(mObject.p, mLastFacing); // receiver: cIShadowManager
            mMatrixStamp = 0;
            if (mShadowIndex != -1) {
                // The shadow's texture name (the texture manager's).
                if (const char *const name = manager->ShadowTexture(mShadowIndex)) { // receiver: cIShadowManager
                    if (mProjector.p) Overlay(mProjector.p)->SetTexture(name);
                    if (mFloorProjector.p) Overlay(mFloorProjector.p)->SetTexture(name);
                }
            }
            UpdateVisibility();
        }
        if (mShadowIndex != -1) {
            void *const bone = FindRootBone(mObject.p);
            float relative[7];
            if (bone) {
                float out[7];
                std::memcpy(relative, RelativeTransform(out, bone, mObject.p), sizeof(relative));
                bool changed = !mBoneValid || !NearlyEqual(mBone[0], relative[0]) ||
                               !NearlyEqual(mBone[1], relative[1]) || !NearlyEqual(mBone[2], relative[2]);
                if (!changed) {
                    // The rotation matches as it is or negated (the same rotation).
                    const bool same = NearlyEqual(mBone[3], relative[3]) && NearlyEqual(mBone[4], relative[4]) &&
                                      NearlyEqual(mBone[5], relative[5]) && NearlyEqual(mBone[6], relative[6]);
                    if (!same)
                        changed = !(NearlyEqual(mBone[3], -relative[3]) && NearlyEqual(mBone[4], -relative[4]) &&
                                    NearlyEqual(mBone[5], -relative[5]) && NearlyEqual(mBone[6], -relative[6]));
                }
                if (changed) {
                    std::memcpy(mBone, relative, sizeof(mBone));
                    mBoneValid = 1;
                    mMatrixStamp = 0;
                }
            }
            float projection[16];
            if (manager->GetShadowMatrix(mShadowIndex, projection, &mMatrixStamp)) { // receiver: cIShadowManager
                // receiver: the object (cICompositionTreeNode)
                const nGZSceneGraph::cRigidTransform world = TreeNode(mObject.p)->GetWorldTransform();
                nGZCompGeom::RigidTransform3 placed;
                std::memcpy(&placed, &world, sizeof(placed));
                const float origin[3] = {world.mValues[0], world.mValues[1], world.mValues[2]};
                TerrainQuery(&placed.translation.x);
                if (bone) {
                    const cShadowBox box = manager->GetShadowBox(mShadowIndex); // receiver: cIShadowManager
                    float offset[3] = {relative[0] - box.mValues[0], relative[1] - box.mValues[1],
                                       relative[2] - box.mValues[2]};
                    simgeom::RotateByQuaternion(offset, placed.rotation);
                    placed.translation.x += offset[0];
                    placed.translation.y += offset[1];
                    placed.translation.z += offset[2];
                }
                nGZCompGeom::RigidTransform3 lifted;
                lifted.translation.x = placed.translation.x - 0.0f;
                lifted.translation.y = placed.translation.y - 0.0f;
                lifted.translation.z = placed.translation.z - origin[2];
                static constexpr float kIdentity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
                std::memcpy(placed.rotation, kIdentity, sizeof(kIdentity));
                std::memcpy(lifted.rotation, kIdentity, sizeof(kIdentity));
                float toPlaced[16], toLifted[16], placedProjection[16], liftedProjection[16];
                placed.Invert()->ToMatrix4(toPlaced);
                lifted.Invert()->ToMatrix4(toLifted);
                nGZCompGeom::Matrix4Multiply(placedProjection, toPlaced, projection);
                nGZCompGeom::Matrix4Multiply(liftedProjection, toLifted, projection);
                float low[2], high[2];
                if (ShadowFootprint(liftedProjection, low, high)) {
                    float scaleOffset[2] = {0.0f, 0.0f};
                    float scale[2] = {1.0f, 1.0f};
                    manager->GetShadowScale(mShadowIndex, scaleOffset, scale); // receiver: cIShadowManager
                    float bounds[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
                    ObjectBounds(bounds, -1, mObject.p);
                    // The rectangle kept to the object's side away from the light.
                    if (0.0f > mLightDirection[0])
                        low[0] = bounds[0] > low[0] ? bounds[0] : low[0];
                    else
                        high[0] = high[0] > bounds[3] ? bounds[3] : high[0];
                    if (0.0f > mLightDirection[1])
                        low[1] = bounds[1] > low[1] ? bounds[1] : low[1];
                    else
                        high[1] = high[1] > bounds[4] ? bounds[4] : high[1];
                    const float rect[4] = {low[0], high[0], low[1], high[1]};
                    if (mProjector.p) {
                        Overlay(mProjector.p)->SetWindowedPlacement(rect, placedProjection, scaleOffset, scale, false);
                        int32_t ground[3];
                        worldmath::TileQuadrant tile;
                        worldmath::PositionToTileQuadrant(
                            &tile, reinterpret_cast<const float *>(worldmath::WithTileValue(
                                       ground, reinterpret_cast<const int32_t *>(origin))));
                        Overlay(mProjector.p)->SetLayer(uint16_t(QuadrantTest(&tile)));
                        SetShadowTint(mProjector.p, LightingManager(SgSystem()));
                    }
                    if (mFloorProjector.p) {
                        Overlay(mFloorProjector.p)->SetWindowedPlacement(rect, placedProjection, scaleOffset, scale,
                                                                         false);
                        SetShadowTint(mFloorProjector.p, LightingManager(SgSystem()));
                        // Both corners inside the world, else the floor projector shows on the ground level only.
                        const bool inside = World()->IsInWorld(low[0], low[1]) && World()->IsInWorld(high[0], high[1]);
                        if (!inside) Overlay(mFloorProjector.p)->SetVisible(mGroundLevel == 0);
                    }
                }
            }
        }
    }

    if (!mSettingsDone) UpdateSettings();
    ifaces::cILightingManager *const lighting = LightingManager(SgSystem());
    float direction[3];
    LightDirection(lighting, direction);
    const float dx = direction[0] - mLightDirection[0], dy = direction[1] - mLightDirection[1],
                dz = direction[2] - mLightDirection[2];
    if (double(dy * dy + dx * dx + dz * dz) > 1e-6) {
        mLightDirection[0] = direction[0];
        mLightDirection[1] = direction[1];
        mLightDirection[2] = direction[2];
        if (FollowsCamera()) {
            UpdateSettings();
            PlaceProjectors();
            if (mProjector.p) SetShadowTint(mProjector.p, lighting);
            if (mFloorProjector.p) SetShadowTint(mFloorProjector.p, lighting);
        }
    } else if (mMode == 1 || mMode == 4) {
        PlaceProjectors();
    }
}

void cShadow::Refresh()
{
    if (!mObject.p || !mShown || !mEnabled) return;
    SelectMode(1);
    UpdateLevel();
    UpdateVisibility();
    UpdateSettings();
    PlaceProjectors();
    ApplyMaterials();
    if (!mGrid.p || !mProjector.p || mLevel == mGroundLevel) return;
    mLevel = mGroundLevel;
    Grid(mGrid.p)->RemoveOverlay(Overlay(mProjector.p));
    cITSOverlayManager *const grid = mLevel == 0 ? OverlayManager(SgSystem(), mMode == 2 ? 1 : 0)
                                                 : FloorOverlayManager(SgSystem(), mLevel);
    Assign(mGrid, grid);
    Grid(mGrid.p)->AddOverlay(Overlay(mProjector.p));
}

void cShadow::UnidentifiedSlot14() {}

void cShadow::ApplyMaterials()
{
    if (!mObject.p || !mMaterialsBound || mRequestedMode == 1) return;
    if (Object(mObject.p)->GetOwner()->GetAttribute(0x22) & 1) return; // the owner's attribute 0x22, bit 0
    if (mMode == 3) {
        const uint32_t options = ShadowManager(SgSystem())->ChangeCount()[11]; // receiver: cIShadowManager
        const uint8_t visible = (options & kOptionVisible) ? 1 : 0;
        const bool allSubsets = (options & kOptionAllSubsets) != 0;
        if (mEnabled || allSubsets) {
            if (allSubsets) {
                for (uint32_t i = 0; i < kSubsets; ++i)
                    if (mMaterials[i].mString.size()) BindSubset(i, 1, visible);
                return;
            }
            if (mMaterials[0].mString.size()) BindSubset(0, 1, visible);
            if (mMaterials[1].mString.size()) {
                // The visible byte pushed before the call is BindSubset's third argument.
                const int32_t on = LotView()->View();
                BindSubset(1, on != 0, visible);
            }
            for (uint32_t i = 2; i < kSubsets; ++i)
                if (mMaterials[i].mString.size()) BindSubset(i, FloorTest(mObject.p, i), visible);
            return;
        }
    }
    for (uint32_t i = 0; i < kSubsets; ++i)
        if (mMaterials[i].mString.size()) BindSubset(i, 0, 0);
}

void cShadow::RestoreMaterials()
{
    for (uint32_t i = 0; i < kSubsets; ++i)
        if (mMaterials[i].mString.size()) BindSubset(i, 1, 0);
}

void cShadow::ApplyMaterialsAgain() { cShadow::ApplyMaterials(); }

uint8_t cShadow::IsShown() { return mShown; }
uint8_t cShadow::IsEnabled() { return mEnabled; }
int32_t cShadow::RequestedMode() { return mRequestedMode; }
int32_t cShadow::Mode() { return mMode; }

bool cShadow::HasMaterial(uint32_t subset) { return mMaterials[subset].mString.size() != 0; }

// ---- helpers --------------------------------------------------------------------------------------------------------

bool cShadow::CreateResources()
{
    ifaces::cITSSGSystem *const system = SgSystem();
    const ShadowSettings &settings = Settings(ShadowManager(system)->ChangeCount()); // receiver: cIShadowManager
    const uint8_t debug = uint8_t((settings.options >> 8) & 1);
    cRZString name;
    if (mMode != 4 && mMode != 1) {
        mSettingsDone = 1;
    } else {
        name.Sprintf("shadowTexture%lx", static_cast<unsigned long>(reinterpret_cast<uintptr_t>(this)));
        // The game's operator new (0x824632) throws rather than return null, so the original's null test is dead.
        Assign(mTarget, ConstructRenderTarget(::operator new(0x18)));
        RenderTarget(mTarget.p)->Create(name.ToChar(), int32_t(settings.resolution), int32_t(settings.resolution));
        if (TargetIndex(mTarget.p) == -1) {
            RenderTarget(mTarget.p)->Reset();
            Drop(mTarget);
            return false;
        }

        LocalRef viewer, node, holder;
        GZCOM()->GetClassObject(kViewerClass, kViewerIid, viewer.Out());     // receiver: the director (cIGZCOM)
        GZCOM()->GetClassObject(kTransformClass, kTransformIid, node.Out()); // receiver: the director (cIGZCOM)
        nGZSceneGraph::cIViewerRefNode *const view = ViewerNode(viewer.p);
        view->ResizeEntries(1);                                   // receiver: nGZSceneGraph::cIViewerRefNode
        view->SetTexture(uint32_t(TargetIndex(mTarget.p)));           // receiver: nGZSceneGraph::cIViewerRefNode
        view->SetRenderStrategy(mTarget.p);                                 // receiver: nGZSceneGraph::cIViewerRefNode
        view->SetOrtho(0, -2.0f, 2.0f, -2.0f, 2.0f, -6.0f, 1.0f); // receiver: nGZSceneGraph::cIViewerRefNode
        view->SetBoundFlag(true);                                 // receiver: nGZSceneGraph::cIViewerRefNode
        view->SetRenderType(1);                                          // receiver: nGZSceneGraph::cIViewerRefNode
        Assign(mNode, node.p);
        Assign(mViewer, viewer.p);

        // receiver: nGZSceneGraph::cIRenderGroupRegistry
        const uint32_t bit = nGZSceneGraph::RenderGroupRegistry()->BitOfName(mMode == 1 ? "Sims" : "Props");
        const uint32_t mask = 1u << (bit & 31);
        auto *const filter = new cObjectShadowFilter(mask);
        filter->mOwnerId = Object(mObject.p)->GetOwner()->GetObjectId();
        view->SetVisibilityFilter(static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(filter)); // receiver: cIViewerRefNode
        SwapLayerBitsDeep(mViewer.p, 0xffffffffu, mask);

        GZCOM()->GetClassObject(kTransformClass, kTransformIid, holder.Out()); // receiver: the director (cIGZCOM)
        TreeNode(holder.p)->AddChild(TreeNode(viewer.p)); // receiver: nGZSceneGraph::cICompositionTreeNode
        const float lift[3] = {0.0f, 0.125f, 0.0f};
        TransformNode(holder.p)->SetTranslation(lift);  // receiver: nGZSceneGraph::cITransformNode
        TreeNode(node.p)->AddChild(TreeNode(holder.p)); // receiver: nGZSceneGraph::cICompositionTreeNode

        if (mMode == 1) {
            using namespace nGZCompGeom::convex;
            const float size = settings.size;
            const float across = AddS(size, size);
            const float along = float(double(size) * 1.25);
            const uint32_t resolution = settings.resolution;
            const uint32_t inner = resolution - 2 * uint32_t(settings.blurRadius);
            const float ratio = DivS(float(double(inner)), float(double(resolution)));
            const float half = float(double(ratio) * 0.5);

            LocalRef shapeRef, shape, geometry;
            // receiver: the director (cIGZCOM)
            GZCOM()->GetClassObject(kShapeRefClass, nGZSceneGraph::cIShapeRefNode::kIid, shapeRef.Out());
            GZCOM()->GetClassObject(kShapeClass, nGZSceneGraph::cIShape::kIid, shape.Out()); // receiver: cIGZCOM
            const float extent[2] = {MulS(across, ratio), MulS(along, ratio)};
            const float corner[3] = {0.0f, 0.0f, 0.0f};
            const float high = AddS(half, 0.5f), low = SubS(0.5f, half);
            const float uvLow[2] = {low, low}, uvHigh[2] = {high, high};
            MakeQuadGeometry(geometry.Out(), corner, extent, uvLow, uvHigh);
            auto *const shapes = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(shapeRef.p);
            auto *const quad = reinterpret_cast<nGZSceneGraph::cIShape *>(shape.p);
            shapes->AddShape(quad);       // receiver: nGZSceneGraph::cIShapeRefNode
            quad->AddPart(geometry.p, 0); // receiver: nGZSceneGraph::cIShape
            shapes->AddLayer("Sims");     // receiver: nGZSceneGraph::cIShapeRefNode
            cRZString material;
            material.Sprintf("shadowMaterial%lx", static_cast<unsigned long>(reinterpret_cast<uintptr_t>(this)));
            const nGZSceneGraph::ShapeMaterialHandle handle(
                AddShadowMaterial(material.ToChar(), name.ToChar(), "ShadowShader", debug));
            quad->BindMaterial(material.ToChar(), "layer"); // receiver: nGZSceneGraph::cIShape
            Assign(mDrawable, shapeRef.p);
            // receiver: nGZSceneGraph::cIViewerRefNode
            view->SetBound(reinterpret_cast<nGZSceneGraph::cIBoundedNode *>(shapeRef.p));
            TreeNode(holder.p)->AddChild(TreeNode(mDrawable.p)); // receiver: nGZSceneGraph::cICompositionTreeNode
        }
        if (mShown) SceneManager()->GetScene()->AddChild(TreeNode(mNode.p));
    }

    if (mMode == 2) {
        mLastFacing = 8;
        mBoneValid = 0;
        name.mString.assign("reggrid2");
    }
    if (mMode == 2 || mMode == 4 || mMode == 1) {
        UpdateLevel();
        mLevel = mGroundLevel;
        cITSOverlayManager *const grid =
            mLevel == 0 ? OverlayManager(system, mMode == 2 ? 1 : 0) : FloorOverlayManager(system, mLevel);
        Assign(mGrid, grid);
        const float origin[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        const float identity[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                    0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        Assign(mProjector, Grid(mGrid.p)->CreateOverlay(name.ToChar(), origin, identity));
        if (debug) {
            Overlay(mProjector.p)->SetDraw(0);
        } else if (settings.options >> 5 & 1) {
            const fx::Vector3 white = {1.0f, 1.0f, 1.0f};
            Overlay(mProjector.p)->SetColor(&white);
            Overlay(mProjector.p)->SetDraw(6);
        } else if (settings.options >> 4 & 1) {
            SetShadowTint(mProjector.p, LightingManager(system));
            Overlay(mProjector.p)->SetDraw(5);
        } else {
            Overlay(mProjector.p)->SetDraw(2);
        }
        if (mMode == 2 || ((mMode == 4 || mMode == 1) && (settings.options >> 6 & 1))) {
            Assign(mFloorProjector, OverlayManager(system, 8)->CreateOverlay(name.ToChar(), origin, identity));
            if (debug) {
                Overlay(mFloorProjector.p)->SetDraw(0);
            } else if (settings.options >> 4 & 1) {
                SetShadowTint(mFloorProjector.p, LightingManager(system));
                Overlay(mFloorProjector.p)->SetDraw(5);
            } else {
                Overlay(mFloorProjector.p)->SetDraw(2);
            }
        }
    }
    mResourcesMade = 1;
    return true;
}

void cShadow::ReleaseResources()
{
    if (mNode.p && TreeNode(mNode.p)->GetParent()) {                       // receiver: our node (cICompositionTreeNode)
        TreeNode(mNode.p)->GetParent()->RemoveChild(TreeNode(mNode.p)); // receiver: our node, then its parent
    }
    if (mTarget.p) {
        RenderTarget(mTarget.p)->Reset();
        Drop(mTarget);
    }
    Drop(mDrawable);
    Drop(mViewer);
    Drop(mNode);
    ifaces::cITSSGSystem *const system = SgSystem();
    if (mShadowIndex != -1) {
        ShadowManager(system)->ReleaseShadow(mShadowIndex); // receiver: cIShadowManager
        mShadowIndex = -1;
    }
    if (mGrid.p && mProjector.p) {
        Grid(mGrid.p)->RemoveOverlay(Overlay(mProjector.p));
        Drop(mProjector);
    }
    Drop(mGrid);
    if (mFloorProjector.p) {
        OverlayManager(system, 8)->RemoveOverlay(Overlay(mFloorProjector.p));
        Drop(mFloorProjector);
    }
    mResourcesMade = 0;
}

void cShadow::UnbindMaterials()
{
    if (!mMaterialsBound) return;
    for (uint32_t i = 0; i < kSubsets; ++i) {
        if (mMaterials[i].mString.size()) {
            BindSubset(i, 1, 0);
            mMaterials[i].mString.clear();
        }
    }
    mMaterialsBound = 0;
}

void cShadow::BindMaterials()
{
    if (!mMaterialsBound) {
        for (uint32_t i = 0; i < kSubsets; ++i)
            mMaterials[i].AsInterface()->FromChar(SubsetMaterial(mObject.p, kSubsetNames[i])); // receiver: the string
        mMaterialsBound = 1;
        for (uint32_t i = 2; i < kSubsets; ++i)
            if (mMaterials[i].mString.size()) BindSubset(i, 0, 0);
    }
}

void cShadow::BindSubset(uint32_t index, uint8_t on, uint8_t visible)
{
    const char *const material = !on ? kShadowOff : visible ? kVisibleShadow : mMaterials[index].mString.c_str();
    nGZSceneGraph::BindSubsetMaterial(TreeNode(mObject.p), material, kSubsetNames[index]);
}

void cShadow::UpdateLevel()
{
    if (!mObject.p) {
        mGroundLevel = 0;
        return;
    }
    // receiver: the object (cIShapeRefNode: GetBoundBox 72)
    const nGZSceneGraph::cBoundBox box = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(mObject.p)->GetBoundBox();
    float centre[3];
    for (int i = 0; i < 3; ++i) centre[i] = (box.mMax[i] - box.mMin[i]) * 0.5f + box.mMin[i];
    nTSWorld::WorldPoint ground{};
    worldheights::WithLevelOfGround(&ground, centre);
    mGroundLevel = ground.level;
}

void cShadow::UpdateVisibility()
{
    const bool visible = ObjectVisible();
    if (mDrawable.p) TreeNode(mDrawable.p)->SetFlag(10, mEnabled && !visible); // flag 10: enabled and not outside
    const bool on = mEnabled && visible && !(mMode == 2 && mShadowIndex == -1);
    if (mProjector.p) Overlay(mProjector.p)->SetVisible(on);
    if (mFloorProjector.p) Overlay(mFloorProjector.p)->SetVisible(on && mGroundLevel == 0);
}

bool cShadow::SelectMode(uint8_t force)
{
    const int32_t *const record = ShadowManager(SgSystem())->ChangeCount(); // receiver: cIShadowManager
    const int32_t id = record[0];
    const int32_t seen = mChangeId;
    if (id != seen) mChangeId = id;
    if (!force && id == seen && mResourcesMade) return false;
    const uint32_t options = uint32_t(record[11]);
    int32_t mode = mRequestedMode;
    bool check = false; // mode 3: the object may still refuse it
    if ((options & kOptionMaterials) && (options & kOptionAllSubsets)) {
        mode = 3;
        check = true;
    } else {
        switch (mode) {
        case 1: mode = (options & kOptionModeOne) ? 1 : 0; break;
        case 2:
            if ((options & kOptionModeFour) && (options & kOptionModeTwo)) break;
            if (options & kOptionMaterials) {
                mode = 3;
                check = true;
            } else {
                mode = 0;
            }
            break;
        case 3:
            if (options & kOptionMaterials)
                check = true;
            else
                mode = 0;
            break;
        case 4: mode = (options & kOptionModeFour) ? 4 : 0; break;
        default: break;
        }
    }
    if (check && mObject.p && ObjectVisible()) {
        if (ifaces::cTSObject *const owner = Object(mObject.p)->GetOwner()) {
            const int32_t kind = owner->ObjectKind();
            if (kind < 8 || kind > 12) {
                // An object of another kind keeps its shadow mode only when it is placed on a wall (0x5432b0: attribute 0xd,
                // the wall placement word, & 0x3f) with one of attribute 8's bits 2 and 4 (0x541680).
                if (!owner->UnidentifiedSlot189() || !owner->UnidentifiedSlot144()) mode = 0;
            }
        }
    }
    if (mode != mMode) {
        mMode = mode;
        ModeChanged();
        return true;
    }
    if (id != seen) ModeChanged();
    return false;
}

void cShadow::ModeChanged()
{
    if (mResourcesMade) {
        ReleaseResources();
        CreateResources();
        UpdateVisibility();
        UpdateSettings();
        PlaceProjectors();
    }
    ApplyMaterials(); // through the table, as the original's tail jump
}

bool cShadow::FollowsCamera() { return mMode == 4 || mMode == 1; }

// The object's IsOutside (nTSSG::cIObject slot 112, in no room): outdoors the shadow follows the light.
bool cShadow::ObjectVisible() { return Object(mObject.p)->IsOutside() != 0; }

void cShadow::UpdateSettings()
{
    if (!mViewer.p) return;
    const ShadowSettings &settings = Settings(ShadowManager(SgSystem())->ChangeCount()); // receiver: cIShadowManager
    if (ObjectVisible()) {
        RenderTarget(mTarget.p)->SetRadius(settings.outdoorBlur);
        // The view along the light direction: its yaw about z, then its pitch about x.
        float n[3] = {mLightDirection[0], mLightDirection[1], mLightDirection[2]};
        const float length = float(std::sqrt(double(n[0] * n[0] + n[1] * n[1] + n[2] * n[2])));
        if (length > 0.0f) n[0] /= length, n[1] /= length, n[2] /= length;
        const float negY = -n[1];
        const float yaw = float(std::atan2(double(n[0]), double(negY)));
        const math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kAxisZ, double(yaw * 0.5f));
        const float pitch = float(std::asin(double(-n[2])));
        math::Quaternion tilt = math::Quaternion::FromAxisHalfAngle(kAxisX, double(pitch * 0.5f));
        const math::Quaternion rotation = *tilt.PreMultiplyNormalised(&turn);
        ViewerNode(mViewer.p)->SetRotation(&rotation.x); // receiver: nGZSceneGraph::cIViewerRefNode
        if (mMode == 1) {
            const float across = float(std::sqrt(double(1.0f - n[2] * n[2])));
            const float m = settings.w1 > settings.w0 ? settings.w1 : settings.w0;
            const float hi1 = across * settings.h1 + n[2] * settings.w1, hi0 = across * settings.h0 + n[2] * settings.w0;
            const float lo1 = across * settings.h1 - n[2] * settings.w1, lo0 = across * settings.h0 - n[2] * settings.w0;
            SetSettingsView(mViewer.p, m, lo1 < lo0 ? lo1 : lo0, hi1 > hi0 ? hi1 : hi0);
            SettingsExtent(settings, -n[0] / n[2], mExtents);
            SettingsExtent(settings, negY / n[2], mExtents + 2);
            mSettingsDone = 1;
            return;
        }
        // The node at the root bone's position (unrotated), the camera fitted to the object.
        void *const bone = FindRootBone(mObject.p);
        nGZSceneGraph::cICompositionTreeNode *const root = TreeNode(bone ? static_cast<cIGZUnknown *>(bone) : mObject.p);
        const nGZSceneGraph::cRigidTransform where = root->GetWorldTransform(); // receiver: nGZSceneGraph::cICompositionTreeNode
        const float position[3] = {where.mValues[0], where.mValues[1], where.mValues[2]};
        static constexpr float kIdentity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        TransformNode(mNode.p)->SetRotation(kIdentity);   // receiver: nGZSceneGraph::cITransformNode
        TransformNode(mNode.p)->SetTranslation(position); // receiver: nGZSceneGraph::cITransformNode
        FitShadowCamera(mViewer.p, mObject.p);
        if (!mSettingsDone) mSettingsDone = PointInView(mViewer.p, position);
        return;
    }
    RenderTarget(mTarget.p)->SetRadius(settings.blurRadius);
    // Straight down: the rotation taking y to -z.
    const float *const a = kAxisZ;
    float n[3] = {a[0], a[1], a[2]};
    const float length = float(std::sqrt(double(a[1] * a[1] + a[0] * a[0] + a[2] * a[2])));
    if (length > 0.0f) n[0] = a[0] / length, n[1] = a[1] / length, n[2] = a[2] / length;
    const float down[3] = {-a[0], -a[1], -a[2]};
    math::Quaternion rotation;
    const float *const turned = &rotation.SetRotationBetween(kAxisY, down)->x;
    ViewerNode(mViewer.p)->SetRotation(turned); // receiver: nGZSceneGraph::cIViewerRefNode
    if (mMode != 1) return;
    const float e = n[2];
    const float m = settings.w1 > settings.w0 ? settings.w1 : settings.w0;
    const float hi1 = settings.w1 * e, hi0 = settings.w0 * e;
    const float lo1 = -settings.w1 * e, lo0 = -settings.w0 * e;
    SetSettingsView(mViewer.p, m, lo1 < lo0 ? lo1 : lo0, hi1 > hi0 ? hi1 : hi0);
    SettingsExtent(settings, -n[0] / e, mExtents);
    SettingsExtent(settings, -n[1] / e, mExtents + 2);
    mSettingsDone = 1;
}

void cShadow::PlaceProjectors()
{
    void *const bone = FindRootBone(mObject.p);
    nGZSceneGraph::cICompositionTreeNode *const root = TreeNode(bone ? static_cast<cIGZUnknown *>(bone) : mObject.p);
    const bool visible = ObjectVisible();
    if (mNode.p) {
        const nGZSceneGraph::cRigidTransform where = root->GetWorldTransform(); // receiver: nGZSceneGraph::cICompositionTreeNode
        // receiver: nGZSceneGraph::cICompositionTreeNode (the object itself, not its bone)
        const float objectHeight = TreeNode(mObject.p)->GetWorldTransform().mValues[2];
        if (visible) {
            static constexpr float kIdentity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            const float position[3] = {where.mValues[0], where.mValues[1], where.mValues[2]};
            TransformNode(mNode.p)->SetRotation(kIdentity);   // receiver: nGZSceneGraph::cITransformNode
            TransformNode(mNode.p)->SetTranslation(position); // receiver: nGZSceneGraph::cITransformNode
        } else {
            // Turned by the bone's yaw only, just above the object (the game's 0.005 at 0xdba3e8).
            float angles[3];
            const float yaw = QuaternionAngles(angles, where.mValues + 3)[2];
            const math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kAxisZ, double(yaw * 0.5f));
            TransformNode(mNode.p)->SetRotation(&turn.x); // receiver: nGZSceneGraph::cITransformNode
            const float position[3] = {where.mValues[0], where.mValues[1], objectHeight + 0.005f};
            TransformNode(mNode.p)->SetTranslation(position); // receiver: nGZSceneGraph::cITransformNode
        }
    }
    if ((mMode == 4 || mMode == 1) && mViewer.p && visible) {
        // The viewer's view-projection: the inverse of its view frame, then its projection.
        float projection[16];
        // receiver: nGZSceneGraph::cIViewerRefNode
        std::memcpy(projection, ViewerNode(mViewer.p)->GetEntry(0)->mProjection, sizeof(projection));
        nGZSceneGraph::cRigidTransform buffer;
        const float *const view = ViewerNode(mViewer.p)->GetView(&buffer, 0)->mValues; // receiver: cIViewerRefNode
        nGZCompGeom::FramePlacement frame;
        frame.mFlags = 1;
        std::memcpy(frame.mOffset, view, sizeof(frame.mOffset));
        static_cast<nGZCompGeom::FrameMath &>(static_cast<AffineTransform3 &>(frame)).SetRotation(view + 3);
        float toView[16], matrix[16];
        nGZCompGeom::AsFrame(*frame.Invert()).ToMatrix4(toView);
        nGZCompGeom::Matrix4Multiply(matrix, toView, projection);
        // receiver: the object (cIShapeRefNode: GetBoundBox 72)
        const nGZSceneGraph::cBoundBox box = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(mObject.p)->GetBoundBox();
        // In the original's operand order (a NaN pair keeps the first operand's NaN): the half size first, then the centre.
        using nGZCompGeom::convex::AddS;
        using nGZCompGeom::convex::SubS;
        float centre[3];
        for (int i = 0; i < 3; ++i) centre[i] = AddS(SubS(box.mMax[i], box.mMin[i]) * 0.5f, box.mMin[i]);
        float rect[4];
        if (mMode == 1) {
            rect[0] = AddS(centre[0], mExtents[0]);
            rect[1] = AddS(centre[0], mExtents[1]);
            rect[2] = AddS(centre[1], mExtents[2]);
            rect[3] = AddS(centre[1], mExtents[3]);
        } else {
            float low[2], high[2];
            if (!ShadowFootprint(matrix, low, high)) return;
            rect[0] = low[0];
            rect[1] = high[0];
            rect[2] = low[1];
            rect[3] = high[1];
        }
        if (mProjector.p) {
            Overlay(mProjector.p)->SetPlacement(rect, matrix, false); // the rectangle, the view-projection
            int32_t ground[3];
            worldmath::TileQuadrant tile;
            worldmath::PositionToTileQuadrant(
                &tile, reinterpret_cast<const float *>(
                           worldmath::WithTileValue(ground, reinterpret_cast<const int32_t *>(centre))));
            Overlay(mProjector.p)->SetLayer(uint16_t(QuadrantTest(&tile)));
        }
        if (mFloorProjector.p) Overlay(mFloorProjector.p)->SetPlacement(rect, matrix, false);
    }
    if (mMode == 2) mMatrixStamp = 0;
}

} // namespace nTSSG
