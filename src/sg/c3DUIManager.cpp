// nTSSG::c3DUIManager (lane 261127s): see sg/c3DUIManager.h and docs/subsystems/scenegraph/ntssg-3d-ui-manager.md.
#include "sg/c3DUIManager.h"

#include "compgeom/Matrix4.h" // Matrix4Inverse
#include "game/vtable.h"      // As
#include "gz/cIGZCOM.h"
#include "misc/UtilitiesC.h"     // MessageIdSet
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SGUtilities.h"         // SetLayerTagInTree
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <cmath>
#include <cstring>
#include <new>
#include "ifaces/cITSGlobals.h"
#include "ts/cTSNeighborhood.h"

namespace nTSSG {

using nGZSceneGraph::cIGeometryBuilder;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

namespace {

// The director's classes (each asked for by its interface).
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kOverlayLayerTag = 999;

// Internal render layer and subset tokens (verified against .rdata).
const char *PropsLayer() { return "Props"; }
const char *SubsetFormat() { return "subset%d"; }
const char *Subset0() { return "subset0"; }

// `field` let go of (cleared first) and made again from the director's class `classId`; the director is asked for
// before the old one is released, as the original.
template <class T> void Remake(UIRef<T> &field, uint32_t classId)
{
    cIGZCOM *const director = GZCOM();
    if (T *const old = field.p) {
        field.p = nullptr;
        old->Release(); // receiver: the held object (cIGZUnknown, slot 2)
    }
    director->GetClassObject(classId, T::kIid, reinterpret_cast<void **>(&field.p)); // receiver: cIGZCOM
}

// The props and overlay pairs: a "Props" layer node holding one shape, added to the scene's frame 0.
void MakeLayerNode(UIRef<cIShapeRefNode> &node, UIRef<cIShape> &shape)
{
    Remake(node, kShapeRefNodeClass);
    node.p->AddLayer(PropsLayer()); // receiver: cIShapeRefNode (cIRenderableNode, slot 77)
    Remake(shape, kShapeClass);
    node.p->AddShape(shape.p); // receiver: cIShapeRefNode (slot 94)
    // receiver: the cached scene manager (cISceneManager, slot 8)
    static_cast<cISceneManager *>(GetCachedSceneManager())->AddNodeToFrame(node.p, 0);
}

// Empties a node (its first child removed while it has any) and drops it.
void EmptyAndDrop(UIRef<cIShapeRefNode> &node)
{
    if (!node.p) return;
    while (node.p->HasChildren()) {                // receiver: cICompositionTreeNode (slot 52)
        cIShapeRefNode *const held = node.p;
        held->RemoveChild(held->GetChildren().mCurrent); // receiver: cICompositionTreeNode (slots 42, 46)
    }
    if (cIShapeRefNode *const old = node.p) {
        node.p = nullptr;
        old->Release(); // receiver: cIShapeRefNode (cIGZUnknown, slot 2)
    }
}

// A new geometry node holding a new indexed-mesh builder (reset), as both builds start.
void MakeMesh(cIGeometryNode **geometry, cIIndexedMeshBuilder **builder)
{
    *geometry = nullptr;
    GZCOM()->GetClassObject(kGeometryNodeClass, cIGeometryNode::kIid, reinterpret_cast<void **>(geometry));
    *builder = nullptr;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid,
                               reinterpret_cast<void **>(builder));
    (*geometry)->AddPart(*builder); // receiver: cIGeometryNode (slot 32), by the builder's cIGeometryBuilder face
    (*builder)->Reset(false);       // receiver: cIIndexedMeshBuilder (slot 0)
}

void ReleaseMesh(cIGeometryNode *geometry, cIIndexedMeshBuilder *builder)
{
    // receiver: the builder's virtual base cIGeometryBuilder (slot 2), then the geometry node (slot 2)
    if (builder) static_cast<cIGeometryBuilder *>(builder)->Release();
    if (geometry) geometry->Release();
}

// The neighbourhood's extent in one direction: cells times the cell size, rounded up to an integer by the magic-number
// trick (round to nearest after adding a half, one less when that one is exact).
int32_t RoundUpExtent(uint32_t cells, float scale)
{
    const float extent = static_cast<float>(static_cast<double>(cells)) * scale;
    const float rounded = (extent + 0.5f) + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &rounded, sizeof(bits));
    int32_t value = static_cast<int32_t>(bits - 0x4b400000u);
    if (static_cast<float>(value - 1) == extent) value = value - 1;
    return value;
}

// True when `value` is within 31 units in the last place of zero (its bits mapped to a signed integer order).
bool NearZero(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t sign = bits >> 31;
    const int32_t ordered = static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
    return (((ordered >> 26) ^ ordered) & 0xffffffe0) == 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

c3DUIManager::c3DUIManager() = default;
c3DUIManager::~c3DUIManager() = default;

c3DUIManager *__cdecl c3DUIManager::Create() { return new (std::nothrow) c3DUIManager; }

__declspec(noinline) c3DUIManager *__fastcall c3DUIManager::Construct(void *memory, void *)
{
    return ::new (memory) c3DUIManager;
}

bool c3DUIManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIid) return false;
    *out = static_cast<cI3DUIManager *>(this);
    // Through the object's own table, as the original (the class is final: a plain call would bind directly).
    using AddRefSlot = uint32_t(__thiscall *)(void *);
    (*reinterpret_cast<AddRefSlot *const *>(this))[1](this); // receiver: this (slot 1, AddRef)
    return true;
}

uint32_t c3DUIManager::AddRef() { return ++mRefCount; }

uint32_t c3DUIManager::Release()
{
    if (--mRefCount) return mRefCount;
    // Through the object's own table (slot 12, flags 1), as the original.
    using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
    (*reinterpret_cast<DeletingDestructor *const *>(this))[12](this, 1u); // receiver: this (slot 12)
    return 0;
}

bool c3DUIManager::DoMessage(void *message)
{
    if (!message) return false;
    cIGZUnknown *face = nullptr;
    // receiver: the message (cIGZUnknown, slot 0)
    const bool result =
        static_cast<cIGZUnknown *>(message)->QueryInterface(kIidMessage, reinterpret_cast<void **>(&face));
    if (face) face->Release(); // receiver: the face got (cIGZUnknown, slot 2)
    return result;
}

// ---- the slots -------------------------------------------------------------------------------------------------------

bool c3DUIManager::Init()
{
    if (!mStarted) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.AddNotifications(target, nullptr);
        mStarted = 1;
    }
    return true;
}

bool c3DUIManager::Shutdown()
{
    if (mStarted) {
        mStarted = 0;
        EmptyAndDrop(mPropsNode);
        EmptyAndDrop(mOverlayNode);
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
    }
    return true;
}

void c3DUIManager::ClearProps()
{
    mRecords.clear();
    if (mPropsShape.p) {
        uint32_t info[8]; // the shape's render info (0x20 bytes); +0x10 its part count
        // receiver: cIShape (slot 52): returns `info`
        const auto *const got = static_cast<const uint32_t *>(mPropsShape.p->GetRenderInfo(info));
        if (got[4]) mPropsShape.p->RemovePart(0); // receiver: cIShape (slot 42)
    }
}

void c3DUIManager::BeginBuild()
{
    // The original calls slot 11 first and drops the result (as in AddConstRec and BuildProps).
    mBuilding = 1;
    mVertexBase = 0;
    ClearProps();
}

void c3DUIManager::AddConstRec(const float *start, float endX, float endY, float endZ, const char *material,
                               float radius, uint32_t sides, uint32_t segments, float angle)
{
    const int32_t index = static_cast<int32_t>(mRecords.end() - mRecords.begin());
    const ConstRec record{index, {start[0], start[1], start[2]}, {endX, endY, endZ}, std::string(material),
                          radius, sides, segments, angle};
    mRecords.push_back(record);
}

void c3DUIManager::BuildProps()
{
    mBuilding = 0;
    if (!mPropsNode.p) MakeLayerNode(mPropsNode, mPropsShape);

    cIGeometryNode *geometry;
    cIIndexedMeshBuilder *builder;
    MakeMesh(&geometry, &builder);

    int32_t index = 0;
    for (const ConstRec &record : mRecords) {
        float first[3];
        float second[3];
        ControlPoints(&record, first, second);
        Tube(index, record.start, first, second, record.end, record.radius, record.sides, record.segments, builder);
        ++index;
    }
    builder->Finish();                                                // receiver: cIIndexedMeshBuilder (slot 1)
    mPropsShape.p->AddPart(static_cast<cIGZUnknown *>(geometry), 0); // receiver: cIShape (slot 41)

    index = 0;
    for (const ConstRec &record : mRecords) {
        nGZSceneGraph::indexedmesh::HeldString subset;
        subset.value.Sprintf(SubsetFormat(), index);
        mPropsShape.p->BindMaterial(record.material.c_str(), subset.value.ToChar()); // receiver: cIShape (slot 34)
        ++index;
    }
    ReleaseMesh(geometry, builder);
}

void c3DUIManager::ShowOverlay(const float *centre, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                               const char *material)
{
    if (mOverlayShown) HideOverlay();
    mOverlayShown = 1;

    // The far points: the neighbourhood's extent (rounded up) doubled, either side.
    // receiver: cTSGlobals (slot 6), then the neighbourhood (cITSNeighborhood, slots 50, 52, 53); unchecked
    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    const float scale = hood->GetTerrainCellSize();
    const int32_t width = RoundUpExtent(hood->GetWidth(), scale);
    const int32_t height = RoundUpExtent(hood->GetHeight(), scale);
    const UIVec3 nearCorner{static_cast<float>(width * -2), static_cast<float>(height * -2),
                            static_cast<float>(-(height + width))};
    const UIVec3 farCorner{static_cast<float>(width * 2), static_cast<float>(height * 2),
                           static_cast<float>(height + width)};

    // The viewer's viewport, inverted.
    // receiver: the state service (cITSSGSystemSceneManager, slot 33), its scene manager (cISceneManager, slot 18),
    // the viewer (cIViewerRefNode, slot 141)
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    auto *const scene = system->GetSceneManager();
    float viewport[16];
    float inverse[16];
    nGZCompGeom::Matrix4Inverse(inverse, scene->GetViewer()->GetViewport(viewport, 0));
    const float *const m = inverse;

    // The rectangle's centre, unprojected.
    const float right = static_cast<float>(w - 1 + x);
    const float bottom = static_cast<float>(h - 1 + y);
    const float left = static_cast<float>(x);
    const float top = static_cast<float>(y);
    const float cx = (((right + left) + left) + right) * 0.25f;
    const float cy = (((top + top) + bottom) + bottom) * 0.25f;
    const float wd = 1.0f / (((m[13] * cy + m[12] * cx) + m[14] * 1.0f) + m[15]);
    const float centreX = (((m[0] * cx + m[1] * cy) + m[2] * 1.0f) + m[3]) * wd;
    const float centreY = (((m[4] * cx + m[5] * cy) + m[6] * 1.0f) + m[7]) * wd;

    // The rim: the four rounded corners, then the centre, the given point and the two far points.
    std::vector<UIVec3> points;
    const float r = static_cast<float>(radius);
    const float topRight[3] = {right, top, 1.0f};
    const float topLeft[3] = {left, top, 1.0f};
    const float bottomLeft[3] = {left, bottom, 1.0f};
    const float bottomRight[3] = {right, bottom, 1.0f};
    CornerArc(topRight, r, 0, m, &points);
    CornerArc(topLeft, r, 1, m, &points);
    CornerArc(bottomLeft, r, 2, m, &points);
    CornerArc(bottomRight, r, 4, m, &points);
    const uint32_t rim = static_cast<uint32_t>(points.size());
    points.push_back(UIVec3{centreX, centreY, 0.0f});
    points.push_back(UIVec3{centre[0], centre[1], centre[2]});
    points.push_back(nearCorner);
    points.push_back(farCorner);

    if (!mOverlayNode.p) MakeLayerNode(mOverlayNode, mOverlayShape);
    nGZSceneGraph::SetLayerTagInTree(mOverlayNode.p, kOverlayLayerTag);

    cIGeometryNode *geometry;
    cIIndexedMeshBuilder *builder;
    MakeMesh(&geometry, &builder);
    // receiver: cIIndexedMeshBuilder throughout (slots 3, 11, 27, 28, 29, 35, 37)
    builder->AddPositions(static_cast<uint32_t>(points.size()), &points.data()->x);
    float uv[2] = {0.0f, 1.0f};
    builder->AddTexCoord(uv, 0);
    uv[0] = 1.0f;
    uv[1] = 0.0f;
    builder->AddTexCoord(uv, 0);
    builder->SetGroupName(Subset0());
    if (rim) {
        // The fan about the centre (texture coordinate 0), then the same edges about the given point (1 at it).
        for (uint32_t i = 0; i < rim; ++i) {
            builder->MarkUnknown();
            builder->AddPositionIndex(rim);
            builder->AddPositionIndex(i);
            builder->AddPositionIndex((i + 1) % rim);
            builder->AddTexCoordIndex(0, 0);
            builder->AddTexCoordIndex(0, 0);
            builder->AddTexCoordIndex(0, 0);
            builder->CommitGroup();
        }
        for (uint32_t i = 0; i < rim; ++i) {
            builder->MarkUnknown();
            builder->AddPositionIndex(rim + 1);
            builder->AddPositionIndex((i + 1) % rim);
            builder->AddPositionIndex(i);
            builder->AddTexCoordIndex(1, 0);
            builder->AddTexCoordIndex(0, 0);
            builder->AddTexCoordIndex(0, 0);
            builder->CommitGroup();
        }
    }
    // Two degenerate triangles at the far points (they widen the shape's bounds).
    for (uint32_t far = rim + 2; far <= rim + 3; ++far) {
        builder->MarkUnknown();
        builder->AddPositionIndex(far);
        builder->AddPositionIndex(far);
        builder->AddPositionIndex(far);
        builder->AddTexCoordIndex(1, 0);
        builder->AddTexCoordIndex(1, 0);
        builder->AddTexCoordIndex(1, 0);
        builder->CommitGroup();
    }
    builder->Finish();
    mOverlayShape.p->AddPart(static_cast<cIGZUnknown *>(geometry), 0); // receiver: cIShape (slot 41)
    mOverlayShape.p->BindMaterial(material, Subset0());                // receiver: cIShape (slot 34)
    ReleaseMesh(geometry, builder);
}

void c3DUIManager::HideOverlay()
{
    // Like ClearProps: only a shape with a part loses part 0, and only then is the overlay marked hidden.
    if (!mOverlayShape.p) return;
    uint32_t info[8]; // the shape's render info (0x20 bytes); +0x10 its part count
    // receiver: cIShape (slot 52): returns `info`
    const auto *const got = static_cast<const uint32_t *>(mOverlayShape.p->GetRenderInfo(info));
    if (!got[4]) return;
    mOverlayShape.p->RemovePart(0); // receiver: cIShape (slot 42)
    mOverlayShown = 0;
}

bool c3DUIManager::IsBuilding() { return mBuilding != 0; }

// ---- the geometry ----------------------------------------------------------------------------------------------------

void __stdcall c3DUIManager::ControlPoints(const ConstRec *record, float *first, float *second)
{
    const float *const s = record->start;
    const float *const e = record->end;
    const float dx = e[0] - s[0];
    const float dy = e[1] - s[1];
    const float length = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
    const float nx = dx / length;
    const float ny = dy / length;
    const float quarter = length * 0.25f;
    const float threeQuarters = length * 0.75f;
    const float slope = static_cast<float>(std::tan(static_cast<double>(record->angle * 0.017453292f)));
    const float higher = (e[2] > s[2]) ? e[2] : s[2];
    const float z = ((slope * length) * 0.25f) + higher;
    first[0] = nx * quarter + s[0];
    first[1] = s[1] + ny * quarter;
    first[2] = z;
    second[0] = nx * threeQuarters + s[0];
    second[1] = s[1] + ny * threeQuarters;
    second[2] = z;
}

void c3DUIManager::Tube(int32_t index, const float *p0, const float *p1, const float *p2, const float *p3,
                        float radius, uint32_t sides, uint32_t segments, cIIndexedMeshBuilder *builder)
{
    // The cubic's power-basis coefficients: pos(t) = a t^3 + b t^2 + c t + d.
    float a[3], b[3], c[3], d[3];
    for (int k = 0; k < 3; ++k) {
        a[k] = ((p1[k] * 3.0f - p0[k]) - p2[k] * 3.0f) + p3[k];
        b[k] = p2[k] * 3.0f + (p0[k] * 3.0f - p1[k] * 6.0f);
        c[k] = p1[k] * 3.0f + p0[k] * -3.0f;
        d[k] = p0[k];
    }

    nGZSceneGraph::indexedmesh::HeldString group;
    group.value.Sprintf(SubsetFormat(), index);
    builder->SetGroupName(group.value.ToChar()); // receiver: cIIndexedMeshBuilder (slot 27)

    if (segments) {
        const float last = static_cast<float>(static_cast<double>(segments - 1));
        uint32_t i = 0;
        do {
            const float t = static_cast<float>(static_cast<int32_t>(i)) / last;
            const float t2 = t * t;
            const float t3 = t2 * t;
            float pos[3], tangent[3], second[3];
            for (int k = 0; k < 3; ++k) {
                pos[k] = ((a[k] * t3 + b[k] * t2) + c[k] * t) + d[k];
                tangent[k] = (a[k] * (t2 * 3.0f) + b[k] * (t + t)) + c[k];
                second[k] = a[k] * (t * 6.0f) + b[k] * 2.0f;
            }
            const float *const tg = tangent;
            const float *const sd = second;
            const float u[3] = {tg[2] * sd[1] - tg[1] * sd[2], tg[0] * sd[2] - tg[2] * sd[0],
                                tg[1] * sd[0] - tg[0] * sd[1]};
            const float v[3] = {tg[1] * u[2] - tg[2] * u[1], tg[2] * u[0] - tg[0] * u[2],
                                tg[0] * u[1] - tg[1] * u[0]};
            float normalLength =
                static_cast<float>(std::sqrt(static_cast<double>((v[0] * v[0] + v[1] * v[1]) + v[2] * v[2])));
            if (NearZero(normalLength)) normalLength = 1.0f;
            const float tangentLength = static_cast<float>(
                std::sqrt(static_cast<double>((tg[0] * tg[0] + tg[1] * tg[1]) + tg[2] * tg[2])));
            const float n[3] = {v[0] / normalLength, v[1] / normalLength, v[2] / normalLength};
            const float tn[3] = {tg[0] / tangentLength, tg[1] / tangentLength, tg[2] / tangentLength};
            const float bn[3] = {n[2] * tn[1] - tn[2] * n[1], tn[2] * n[0] - tn[0] * n[2],
                                 tn[0] * n[1] - tn[1] * n[0]};

            // The ring: `sides` vertices (the last on the first: the step is 2 pi / (sides - 1)), outward normals.
            if (sides) {
                const float step = 6.2831855f / static_cast<float>(static_cast<double>(sides - 1));
                float angle = 0.0f;
                uint32_t left = sides;
                do {
                    const float sn = static_cast<float>(std::sin(static_cast<double>(angle)));
                    const float cs = static_cast<float>(std::cos(static_cast<double>(angle)));
                    float ring[3], out[3];
                    for (int k = 0; k < 3; ++k) {
                        ring[k] = ((bn[k] * sn + n[k] * cs) * radius) + pos[k];
                        out[k] = ring[k] - pos[k];
                    }
                    const float inv = 1.0f / static_cast<float>(std::sqrt(
                                                 static_cast<double>((out[0] * out[0] + out[1] * out[1]) + out[2] * out[2])));
                    const float normal[3] = {inv * out[0], inv * out[1], out[2] * inv};
                    builder->AddPosition(ring);  // receiver: cIIndexedMeshBuilder (slot 9)
                    builder->AddNormal(normal);  // receiver: cIIndexedMeshBuilder (slot 10)
                    angle += step;
                } while (--left);
            }
        } while (++i < segments);
    }

    // The faces: each pair of neighbouring rings joined by quads, once each way (both sides visible).
    // ORIGINAL-BUG: segments 0 makes the count 0xffffffff, so the passes run (nearly) forever.
    const uint32_t count = segments - 1;
    if (count) {
        uint32_t row = 0;
        uint32_t left = count;
        do {
            const uint32_t here = mVertexBase + row;
            const uint32_t next = here + sides;
            if (sides) {
                uint32_t k = 0;
                do {
                    builder->MarkUnknown(); // receiver: cIIndexedMeshBuilder (slots 28, 39, 29)
                    const uint32_t k1 = (k == sides - 1) ? 0 : k + 1;
                    builder->AddIndex(3, k + next);
                    builder->AddIndex(3, next + k1);
                    builder->AddIndex(3, here + k1);
                    builder->AddIndex(3, k + here);
                    builder->CommitGroup();
                    ++k;
                } while (k < sides);
            }
            row += sides;
        } while (--left);
        row = 0;
        left = count;
        do {
            const uint32_t here = mVertexBase + row;
            const uint32_t next = here + sides;
            if (sides) {
                uint32_t k = 0;
                do {
                    builder->MarkUnknown();
                    const uint32_t k1 = (k == sides - 1) ? 0 : k + 1;
                    builder->AddIndex(3, k + here);
                    builder->AddIndex(3, here + k1);
                    builder->AddIndex(3, next + k1);
                    builder->AddIndex(3, k + next);
                    builder->CommitGroup();
                    ++k;
                } while (k < sides);
            }
            row += sides;
        } while (--left);
    }
    mVertexBase += sides * segments;
}

void __cdecl c3DUIManager::CornerArc(const float *corner, float r, uint32_t kind, const float *m,
                                     std::vector<UIVec3> *out)
{
    float x = 0.0f;
    float y = 0.0f;
    float angle = 0.0f;
    switch (kind) {
    case 0:
        x = corner[0] - r;
        y = r + corner[1];
        angle = 0.0f;
        break;
    case 1:
        x = r + corner[0];
        y = r + corner[1];
        angle = 1.5707964f;
        break;
    case 2:
        x = r + corner[0];
        y = corner[1] - r;
        angle = 3.1415927f;
        break;
    case 4:
        x = corner[0] - r;
        y = corner[1] - r;
        angle = 4.712389f;
        break;
    default:
        break;
    }
    for (int i = 0; i < 13; ++i) {
        const float px = static_cast<float>(std::cos(static_cast<double>(angle))) * r + x;
        const float py = y - static_cast<float>(std::sin(static_cast<double>(angle))) * r;
        const float w = 1.0f / (((px * m[12] + py * m[13]) + m[14]) + m[15]);
        const float sy = (((px * m[4] + py * m[5]) + m[6]) + m[7]) * w;
        const float sx = (((py * m[1] + px * m[0]) + m[2]) + m[3]) * w;
        out->push_back(UIVec3{sx, sy, 0.0f});
        angle += 0.1308997f;
    }
}

} // namespace nTSSG
