// nTSSG::cLotImposterDisplay (lane 261112k, scenegraph row LT2c4): placing a lot's imposter (PlaceLot: its node put in or
// taken out of the scene, turned and moved to the lot's corner), the lot's terrain names onto its shadow node's shape
// (BuildLotTerrain), and the maps' node allocator. See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"
#include "sg/cNHoodTerrain.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"

#include "compgeom/ConvexMath.h" // the SSE / x87 operations in the original's operand order
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cIndexedMeshBuilder.h" // HeldString
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrainOverlayGeometry.h" // cILotSkirt

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include "ifaces/cILotImposterDisplay.h"

namespace nTSSG {
namespace {

using namespace nGZCompGeom::convex;
using nGZSceneGraph::indexedmesh::HeldString;

constexpr float kDegree = std::bit_cast<float>(0x3c8efa35u); // pi / 180 as the original's float

// fadd dword [mem] on a register holding a callee's st0 result, at the precision control. Of two NaNs a signalling memory
// operand loses to the (quiet) register; else the larger significand wins.
double FaddMem(double reg, float mem)
{
    if (reg != reg && mem != mem && !(BitsOf(mem) & 0x00400000u)) return x87::Rounded(reg);
    return Add87(reg, static_cast<double>(mem));
}

// cIGZString's slot 33, the scalar deleting destructor every string class puts after the interface's own slots.
class StringDeletingSlot : public cIGZString {
public:
    virtual void *DeletingDestructor(uint32_t flags) = 0; // 33
};

// The vector mNHoodTerrain's GetRectTerrainMaterials fills ({first, last, end}); its cRZString names destroyed and its
// buffer freed, whatever happens after.
struct NameList {
    cRZString *first = nullptr;
    cRZString *last = nullptr;
    cRZString *end = nullptr;
    NameList() = default;
    NameList(const NameList &) = delete;
    NameList &operator=(const NameList &) = delete;
    ~NameList()
    {
        if (!first) return;
        for (cRZString *p = first; p != last; ++p)
            static_cast<StringDeletingSlot *>(p->AsInterface())->DeletingDestructor(0u);
        // The original 0x2b2da0 frees this std::vector<cRZString> buffer with process-heap ::operator delete.
        std::allocator<cRZString>().deallocate(first, static_cast<size_t>(end - first));
    }
};
static_assert(sizeof(NameList) == 0xc);

} // namespace

void *__fastcall AllocateLotNodes([[maybe_unused]] void *allocator, [[maybe_unused]] void *unusedEdx, uint32_t count,
                                    const void * /*hint*/)
{
    // No overflow check (the original multiplies as it is).
    return as2::AllocateViaAllocatorService(count * 0x54u, 0);
}

void cLotImposterDisplay::BuildLotTerrain(LotEntry *entry, const int32_t *place)
{
    NameList names;
    static_cast<cINHoodTerrain *>(mNHoodTerrain.Get())
        ->GetRectTerrainMaterials(reinterpret_cast<const NHoodTerrainRect *>(place),
                                  reinterpret_cast<std::vector<cRZString> *>(&names));
    if (names.first == names.last) return;
    const uint32_t count = static_cast<uint32_t>(names.last - names.first);
    if (!BuildTerrainShape(entry, count)) return;
    nGZSceneGraph::cIShape *shape = *As<nGZSceneGraph::cIShapeRefNode>(entry->refs[2].Get())->GetShapes().mFirst;
    if (shape) shape->AddRef();
    int32_t subset = 0;
    for (cRZString *p = names.first; p != names.last; ++p) {
        HeldString subsetName;
        subsetName.value.Sprintf("subset%d", subset);
        ++subset;
        HeldString material;
        NameImposter(p->ToChar(), material.value.AsInterface());
        // ORIGINAL-BUG: the shape is not checked for null here (a shadow node with an empty first entry faults).
        shape->BindMaterial(material.value.ToChar(), subsetName.value.ToChar());
    }
    if (entry->refs[2].Get()) {
        PlaceShadow(entry);
        entry->mTilesMarked = 1;
    }
    LotTileRect unused{}; // not read (useRect false); the original passes a stale stack address
    MarkTiles(entry->refs[0].Get(), 1, &unused, false);
    PlaceOnGrid(entry->refs[0].Address());
    if (shape) shape->Release();
}

void cLotImposterDisplay::PlaceLot(LotEntry *entry)
{
    if (!entry->refs[0].Get() || !entry->refs[1].Get() || entry->m21) return;
    auto *const lot = static_cast<cITSLotInfo *>(entry->refs[0].Get());
    auto *const part = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    const uint32_t partTurn = part->GetRotation();
    const int32_t turn = static_cast<int32_t>(static_cast<uint32_t>(entry->m24) - partTurn + 4u) % 4;
    const int32_t turned = static_cast<int32_t>(static_cast<uint32_t>(turn) - static_cast<uint32_t>(m44) + 4u) % 4;
    int32_t size[2] = {}; // (the original's are whatever the stack held if slot 5 writes nothing)
    part->GetSize(&size[0], &size[1]);
    const bool odd = (turn & 1) != 0;
    int32_t place[4] = {
        entry->mOriginX,
        entry->mOriginY,
        static_cast<int32_t>(static_cast<uint32_t>(entry->mOriginX) + static_cast<uint32_t>(odd ? size[1] : size[0])),
        static_cast<int32_t>(static_cast<uint32_t>(entry->mOriginY) + static_cast<uint32_t>(odd ? size[0] : size[1])),
    };
    auto *const root = As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get());
    auto *const lotNode = As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[1].Get());
    auto *const shadowNode = As<nGZSceneGraph::cIShapeRefNode>(entry->refs[2].Get());
    if (place[0] < 0 || place[1] < 0 || place[0] > mGridMaxX || place[1] > mGridMaxY || !InGrid(place[2], place[3])) {
        if (!entry->mInScene) return;
        root->RemoveChild(lotNode);
        if (m3d && shadowNode) {
            if (shadowNode->GetParent() == root) root->RemoveChild(shadowNode);
        }
        entry->mInScene = 0;
        return;
    }
    if (!entry->mInScene) {
        root->AddChild(lotNode);
        if (m3d && shadowNode) {
            if (shadowNode->ShapeCount() == 0) BuildLotTerrain(entry, place);
            if (entry->refs[2].Get()) {
                auto *const currentShadow = As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[2].Get());
                if (currentShadow->GetParent() != root) root->AddChild(currentShadow);
            }
        }
        entry->mInScene = 1;
    }

    // The node turned about the game's axis by the lot's turn less m44, in quarter turns.
    const float *const axis = ImposterTurnAxis();
    const float sum = AddS(AddS(MulS(axis[0], axis[0]), MulS(axis[1], axis[1])), MulS(axis[2], axis[2]));
    const double length = std::sqrt(static_cast<double>(sum));
    const float inverse = 1.0f / static_cast<float>(length);
    const double angle = static_cast<double>(static_cast<float>(-turned) * 90.0f * kDegree * 0.5f);
    const float s = static_cast<float>(std::sin(angle));
    const float rotation[4] = {
        MulS(MulS(inverse, axis[0]), s),
        MulS(MulS(inverse, axis[1]), s),
        MulS(MulS(inverse, axis[2]), s),
        static_cast<float>(std::cos(angle)),
    };
    As<nGZSceneGraph::cITransformNode>(lotNode)->SetRotation(rotation);

    // The corner the turn faces.
    int32_t dx = 0, dy = 0;
    switch (turn) {
    case 1: dy = size[0]; break;
    case 2: dx = size[0], dy = size[1]; break;
    case 3: dx = size[1]; break;
    default: break;
    }
    int32_t at[2] = {
        static_cast<int32_t>(static_cast<uint32_t>(entry->mOriginX) + static_cast<uint32_t>(dx)),
        static_cast<int32_t>(static_cast<uint32_t>(entry->mOriginY) + static_cast<uint32_t>(dy)),
    };
    if (!m3d) {
        auto *const mapper = static_cast<cILotSkirt *>(As<cITSSGSystem>(GetCachedStateService())->GetLotSkirt());
        if (mapper) mapper->LotToWorldTile(at[0], at[1], &at[0], &at[1]);
    }
    float position[3] = {static_cast<float>(at[0]) * 10.0f, static_cast<float>(at[1]) * 10.0f, 0.0f};
    if (m3d) {
        if (entry->m20) {
            // The lot's height (its st0) plus the offset on the x87, then stored.
            position[2] = Stored(FaddMem(lot->GetElevation(), ImposterZOffset()));
            As<nGZSceneGraph::cITransformNode>(lotNode)->SetTranslation(position);
            return;
        }
        if (mGrid.Get()) {
            // The original's two outs hold whatever its stack did if the grid writes nothing; ours start at 0.
            float unused = 0.0f, height = 0.0f;
            As<ifaces::cITSNHoodTerrain>(mGrid.Get())->GetHeightRange(reinterpret_cast<uint32_t *>(place), &unused, &height);
            position[2] = AddS(height, ImposterZOffset());
        }
    } else {
        const float height = lot->GetElevation();
        position[2] = SubS(height, m40);
    }
    As<nGZSceneGraph::cITransformNode>(lotNode)->SetTranslation(position);
}

// ---- moving, turning and removing a lot; loading the lots ----

namespace {

constexpr uint32_t kLotViewKind = 0xbea28c2; // the view (GetGameStateController) showing one lot

} // namespace

bool cLotImposterDisplay::MoveLot(int32_t key, int32_t x, int32_t y, uint8_t shown)
{
    if (!mNeighborhood.Get()) return false;
    const auto it = mLots.find(key);
    if (it == mLots.end()) return false;
    LotEntry *const entry = &it->second;
    if (entry->mOriginX == x && entry->mOriginY == y && entry->m20 == shown) return true;
    entry->mOriginX = x;
    entry->mOriginY = y;
    entry->m20 = shown;
    PlaceLot(entry);
    if (entry->m20 && entry->mRectKept && entry->mTilesMarked) {
        const LotTileRect kept{entry->mKeptRect[0], entry->mKeptRect[1], entry->mKeptRect[2], entry->mKeptRect[3]};
        MarkTiles(entry->refs[0].Get(), 0, &kept, true);
        PlaceShadow(entry);
        LotTileRect unused{}; // not read (useRect false); the original passes its find result's address
        MarkTiles(entry->refs[0].Get(), 1, &unused, false);
        entry->mRectKept = 0;
    }
    if (shown) RefreshLot(entry);
    else DropPart(entry);
    return true;
}

bool cLotImposterDisplay::TurnLot(int32_t key, int32_t turn, uint8_t shown)
{
    if (!mNeighborhood.Get()) return false;
    const auto it = mLots.find(key);
    if (it == mLots.end()) return false;
    LotEntry *const entry = &it->second;
    if (entry->m24 == turn && entry->m20 == shown) return true;
    entry->m24 = turn;
    entry->m20 = shown;
    PlaceLot(entry);
    if (shown) RefreshLot(entry);
    else DropPart(entry);
    return true;
}

bool cLotImposterDisplay::RemoveLot(int32_t key)
{
    const auto it = mLots.find(key);
    if (it == mLots.end()) return false;
    LotEntry *const entry = &it->second;
    DropPart(entry);
    if (entry->mTilesMarked) {
        LotTileRect unused{}; // not read (useRect false); the original passes a stack word below its find result
        MarkTiles(entry->refs[0].Get(), 0, &unused, false);
    }
    if (entry->refs[1].Get()) {
        auto *const lotNode = As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[1].Get());
        if (mNode.Get() && entry->mInScene) {
            auto *const root = As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get());
            root->RemoveChild(lotNode);
            if (m3d && entry->refs[2].Get())
                root->RemoveChild(As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[2].Get()));
            entry->mInScene = 0;
        }
        if (entry->refs[3].Get()) lotNode->RemoveChild(As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[3].Get()));
        entry->refs[2].Reset();
    }
    mLots.erase(it); // the entry destroyed (~LotEntry, 0x29b940's work), the node freed through the allocator service
    return true;
}

void cLotImposterDisplay::Load3D(uint32_t /*unused*/)
{
    m3d = 1;
    m40 = 0.0f;
    m44 = 0;
    mNeighborhood.Assign(TSGlobals()->GetNeighborhood());
    if (!mNeighborhood.Get()) return;
    Clear();
    auto *const nhood = As<ifaces::cITSNeighborhood>(mNeighborhood.Get());
    for (auto *lot = nhood->RewindLots(); lot; lot = nhood->NextLot()) AddLot(reinterpret_cast<cIGZUnknown *>(lot));
}

void cLotImposterDisplay::Load2D(int32_t lotId)
{
    mNeighborhood.Assign(TSGlobals()->GetNeighborhood());
    m3d = 0;
    m40 = 0.0f;
    m44 = 0;
    if (!mNeighborhood.Get()) return;
    Clear();
    auto *const nhood = As<ifaces::cITSNeighborhood>(mNeighborhood.Get());
    if (auto *const lot = reinterpret_cast<cITSLotInfo *>(nhood->GetLot(lotId))) {
        // The face's slot 12 (IsDrawnKind).
        if (!mFace.IsDrawnKind(lot)) return;
        m40 = lot->GetElevation();
        m44 = lot->GetRelativeRotation();
    }
    // ORIGINAL-BUG: with no mapper (the state service's slot 37) the original compares the lots against whatever its
    // stack held; ours against an empty area at 0.
    LotTileRect area{};
    if (auto *const mapper = static_cast<cILotSkirt *>(As<cITSSGSystem>(GetCachedStateService())->GetLotSkirt())) {
        int32_t skirt[4]{};
        mapper->GetSkirtRect(skirt);
        auto step = [](int32_t &v, uint32_t by) { v = int32_t(uint32_t(v) + by); }; // wrapping, as the original's inc / dec
        step(skirt[0], 1);
        step(skirt[2], ~0u);
        step(skirt[1], 1);
        step(skirt[3], ~0u);
        area = {skirt[0], skirt[1], skirt[2], skirt[3]};
    }
    for (auto *rawLot = nhood->RewindLots(); rawLot; rawLot = nhood->NextLot()) {
        auto *const lot = reinterpret_cast<cITSLotInfo *>(rawLot);
        if (lot->GetLotNumber() == lotId) continue;
        int32_t bounds[4]; // slot 12 writes all four words
        lot->GetBounds(bounds);
        const LotTileRect rect{bounds[0], bounds[1], bounds[2], bounds[3]};
        if (rect.x1 < area.x0 || rect.x0 > area.x1 || rect.y1 < area.y0 || rect.y0 > area.y1) continue;
        if ((std::max)(area.x0, rect.x0) != rect.x0 || (std::max)(area.y0, rect.y0) != rect.y0 ||
            (std::min)(area.x1, rect.x1) != rect.x1 || (std::min)(area.y1, rect.y1) != rect.y1)
            continue;
        AddLot(lot);
    }
}

void cLotImposterDisplay::Reload2D()
{
    if (!mShown) return;
    auto *const view = As<ifaces::cITSGameStateController>(GetGameStateController());
    if (view->GetModeId() != kLotViewKind) return;
    if (auto *const lot = static_cast<cITSLotInfo *>(view->GetNeighborhoodSubInfo())) Load2D(lot->GetLotNumber());
}

// The face's slots 5 (0x2b2010, two arguments, the second unused) and 6 (the adjustor thunk 0x2b2000).
void cLotImposterDisplay::Face::Load3D(uint32_t arg, uint32_t /*unused*/) { Owner()->Load3D(arg); }
void cLotImposterDisplay::Face::Load2D(int32_t lotId) { Owner()->Load2D(lotId); }

} // namespace nTSSG
