// nTSSG::cLotImposterDisplay (lane 261112h, scenegraph row LT2c2b): the tunables read, the face's Init (slot 3) and
// its per-view Update (slot 9). See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"

#include "app/AppDebugger.h"       // AllocateListNodes, ListHeader, DestroyStringListNodes
#include "app/AppInit.h"           // GetAppOptionList
#include "compgeom/CompGeom.h"     // BoundBox, Vec3
#include "compgeom/ConvexMath.h"   // the SSE / x87 operations in the original's operand order
#include "game/vtable.h"
#include "gz/cGZAny.h"             // GZString
#include "gz/cGZPropertyManager.h" // cIGZPropertyManagerString
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSSGSystem.h"
#include "misc/UtilitiesC.h"       // MessageIdSet
#include "misc/X87.h"
#include "rz/RZTextParse.h"        // rztext::ParseDouble
#include "rz/ServiceGetters.h"     // CachedServiceGetter
#include "rz/Singleton_20ddfb.h"   // RZFramework, ScopedRef, TSGlobals
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/SGNodeInterfaces.h"   // cIBoundedNode, cICompositionTreeNode
#include "sg/SGUtilities.h"        // ShapeRefOfNodeOrSubtree
#include "sg/cIDisplayList.h"
#include "sg/cShapeRefNode.h"
#include "sg/cIViewerRefNode.h"
#include "world/WorldTileMath.h"   // WithTileValue
#include "world/cWorldDB.h"        // cIWorldDB

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {
namespace {

using namespace nGZCompGeom::convex;

// ---- ReadTunables ----
constexpr uint32_t kTunableDirectories = 0x4c9faa54; // the app option whose directory list is searched
constexpr const char *kTunablesSection = "ImposterDisplayTunables";
constexpr const char *kZOffsetKey = "ImposterZOffset";

// A node of the list the app's option fills (a std::list<std::string> node, 0x20 bytes).
struct PathNode {
    PathNode *mNext;
    PathNode *mPrev;
    GZString mText;
};
static_assert(sizeof(PathNode) == 0x20, "PathNode: a std::list<std::string> node");

// ---- Init ----
constexpr uint32_t kSgIdA = 0x9a353ce8, kSgIdB = 0xfa353cdb; // the scene graph service (cell 0x10cc458)
constexpr uint32_t kFadeSettingId = 0x6fbda451;
constexpr const char *kFadeSettingName = "neighborhoodPropFadeDistance";

// ---- Update ----
constexpr uint32_t kCameraIdA = 0x4a037ee3, kCameraIdB = 0x49ff7d6f; // the world DB service (cell 0x10cc45c)
constexpr uint32_t kDetailIid = 0x1c585e30;

using nGZCompGeom::Vec3;
using Box = nGZCompGeom::BoundBox;

// fsubr dword [mem] with the register holding a callee's st0 result: mem - reg at the precision control. Of two NaNs a
// signalling memory operand loses to the (quiet) register; else the larger significand wins.
double FsubrMem(double reg, float mem)
{
    if (reg != reg && mem != mem) {
        if (!(BitsOf(mem) & 0x00400000u)) return x87::Rounded(reg);
        return x87::Rounded(X87Pick(static_cast<double>(mem), reg));
    }
    return x87::Rounded(static_cast<double>(mem) - reg);
}

// The half extent of a bound pair as the original keeps it: (float(hi) - lo) * 0.5f on the x87, stored as a float.
float HalfExtent(float hi, double lo)
{
    const double difference = FsubrMem(lo, hi);
    return Stored(Mul87(difference, 0.5));
}

float Abs(float value) { return FloatOf(BitsOf(value) & 0x7fffffffu); }

// The inlined float compare: `value` not within 32 units in the last place of 1.0 (its bits mapped to a monotonic
// integer, the difference from 1.0's not all sign bits from bit 5 up).
bool AwayFromOne(float value)
{
    const uint32_t bits = BitsOf(value);
    const uint32_t sign = bits >> 31;
    const int32_t ordered = static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + 0xc0800000u + sign);
    return (ordered >> 5) != (ordered >> 31);
}

} // namespace

void cLotImposterDisplay::ReadTunables()
{
    cRZString value;
    cRZIniFile ini;

    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<PathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kTunableDirectories, &list, 1, 0,
                             0xffffffffu);
    if (sentinel->mNext != sentinel) {
        // From the last directory to the first (the loop stops once the first node has been read; a later one wins).
        PathNode *cursor = sentinel;
        do {
            PathNode *const node = cursor->mPrev;
            cRZString path(node->mText.c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                ini.SetPath(*path.AsInterface());
                const cRZString key(kZOffsetKey);
                const cRZString section(kTunablesSection);
                const bool found = ini.GetString(*section.AsInterface(), *key.AsInterface(), value.AsInterface());
                ImposterZOffset() =
                    found ? static_cast<float>(rztext::ParseDouble(value.ToChar())) : 1.0f;
            }
            cursor = node;
        } while (cursor != sentinel->mNext);
    }
    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

bool cLotImposterDisplay::Face::Init()
{
    cLotImposterDisplay *const self = Owner();
    ReadTunables();
    auto *const singleton = As<ifaces::cITSGlobals>(TSGlobals());
    // ORIGINAL-BUG: the singleton and its GetNeighborhood() result are used unchecked.
    self->mNeighborhood.Assign(As<cITSNeighborhood>(singleton->GetNeighborhood()));
    auto *const neighborhood = As<ifaces::cITSNeighborhood>(self->mNeighborhood.Get());
    self->mGridMaxX = static_cast<int32_t>(neighborhood->GetTerrainWidth());
    self->mGridMaxY = static_cast<int32_t>(neighborhood->GetTerrainHeight());
    self->mGrid.Assign(As<cIGZUnknown>(singleton->GetNeighborhoodTerrain()));
    self->mNHoodTerrain.Assign(
        As<cIGZUnknown>(As<ifaces::cTSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSgIdA, kSgIdB>())->GetRenderIdRegistry()));

    cIGZMessageTarget2 *const target = As<cIGZMessageTarget2>(&self->mMessageFace);
    self->mMessageIds.AddNotifications(target, nullptr);

    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(kSettingsClass, kSettingsIid, &settings.mObject);
    {
        GZString name(kFadeSettingName);
        // ORIGINAL-BUG: the settings service is used without a null check (no framework, or none given back, faults).
        static_cast<cIGZPropertyManagerString *>(settings.mObject)->AddNotification(target, kFadeSettingId, &name, nullptr);
    }
    self->mInitialised = true;
    settings.ReleaseObject();
    return true;
}

void cLotImposterDisplay::Face::Update(void *view)
{
    cLotImposterDisplay *const self = Owner();
    if (self->m3d || !self->mFadeDistanceSquared || !view) return;
    auto *const camera = static_cast<nTSWorld::cIWorldDB *>(CachedServiceGetter<ts2_rva_10cc45c, kCameraIdA, kCameraIdB>());

    nGZSceneGraph::cRigidTransform viewTransform;
    static_cast<nGZSceneGraph::cIViewerRefNode *>(view)->GetView(&viewTransform, 0);
    const Vec3 position{viewTransform.mValues[0], viewTransform.mValues[1], viewTransform.mValues[2]};
    const float px = position.x, py = position.y, pz = position.z;
    nTSWorld::WorldPoint ground;
    {
        int32_t in[3], out[3] = {};
        static_assert(sizeof(in) == sizeof(position) && sizeof(out) == sizeof(ground));
        std::memcpy(in, &position, sizeof(in));
        worldmath::WithTileValue(out, in);
        std::memcpy(&ground, out, sizeof(ground));
    }
    ground.level = 0;
    const bool inside = camera->IsInWorldPoint(&ground);

    // Outside the camera's bounds: the squared distance of the position from the bounds' rectangle on the ground.
    float boundDistance = 0.0f;
    if (!inside) {
        const float maxX = camera->GetMaxXF();
        const float halfW = HalfExtent(maxX, camera->GetMinXF());
        const float maxY = camera->GetMaxYF();
        const float halfH = HalfExtent(maxY, camera->GetMinYF());
        // ORIGINAL-BUG: outside the rectangle the coordinate becomes the half extent, not a bound.
        float x = halfW;
        if (px > camera->GetMinXF() && camera->GetMaxXF() > px) x = px;
        float y = halfH;
        if (py > camera->GetMinYF() && camera->GetMaxYF() > py) y = py;
        const float dy = SubS(y, py);
        const float dx = SubS(x, px);
        boundDistance = AddS(AddS(MulS(dx, dx), MulS(dy, dy)), 0.0f);
    }

    const uint32_t limit = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->GetFrame() - 1;
    for (auto &pair : self->mLots) {
        LotEntry &entry = pair.second;
        if (!entry.refs[3].Get()) continue;
        cIGZUnknown *const shape = nGZSceneGraph::ShapeRefOfNodeOrSubtree(
            As<nGZSceneGraph::cICompositionTreeNode>(entry.refs[3].Get()));
        if (!shape) continue;
        shape->AddRef();
        void *detail = nullptr;
        const bool hasDetail = shape->QueryInterface(kDetailIid, &detail);
        if (!(hasDetail && limit > static_cast<nGZSceneGraph::cIShapeRefNode *>(detail)->GetDrawFrame())) {
            uint8_t on = 0;
            float alpha = 1.0f;
            if (!inside) {
                nGZSceneGraph::cBoundBox rawBox = static_cast<nGZSceneGraph::cIBoundedNode *>(shape)->GetBoundBox();
                const Box &box = *nGZSceneGraph::AsCompGeomBox(&rawBox);
                const Vec3 at = position;
                float distance;
                if (box.Contains(at)) {
                    distance = 0.0f;
                } else {
                    // The box's centre on the ground, or the position's own coordinate where it lies within the box.
                    float cx = AddS(MulS(SubS(box.max.x, box.min.x), 0.5f), box.min.x);
                    float cy = AddS(MulS(SubS(box.max.y, box.min.y), 0.5f), box.min.y);
                    if (px > box.min.x && box.max.x > px) cx = px;
                    if (py > box.min.y && box.max.y > py) cy = py;
                    const float ex = SubS(cx, px);
                    const float ey = SubS(cy, py);
                    const float ez = SubS(0.0f, pz);
                    const float rise = SubS(box.max.z, pz);
                    distance = SubS(AddS(AddS(MulS(ex, ex), MulS(ey, ey)), MulS(ez, ez)), MulS(Abs(rise), rise));
                }
                if (boundDistance > distance) {
                    const float fade = static_cast<float>(static_cast<double>(static_cast<uint32_t>(self->mFadeDistanceSquared)));
                    alpha = fade > distance ? static_cast<float>(std::pow(static_cast<double>(DivS(distance, fade)), 2.0))
                                            : 1.0f;
                    on = AwayFromOne(alpha) ? 1 : 0;
                }
            }
            ShapeColor(on, alpha, &entry);
        }
        if (detail) As<cIGZUnknown>(detail)->Release();
        shape->Release();
    }
}

} // namespace nTSSG
