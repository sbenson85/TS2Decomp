// nTSSG::cLotImposterDisplay (lane 261112l, scenegraph rows LT2c4b / LT2c4c): adding a lot (AddLot: its entry built, put
// in both maps, placed) and the lot's effect (RefreshLot: the effect the lot's state calls for, made by the effects
// manager and set over the lot). See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"

#include "compgeom/ConvexMath.h" // MulS / AddS, the SSE steps in the original's operand order
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSEffectsManager.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // GrowByShapeBounds
#include "sg/cDataListExtension.h"
#include "sg/cSceneManager.h"
#include "ts/EffectsTransform.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

#include <bit>
#include <cstdint>
#include <utility>

// The effect names (static cRZStrings).
TS2_OWNED_STATIC(cRZString, 10d8fa8); // "fxNeighborhoodPlumbob": the default
TS2_OWNED_STATIC(cRZString, 10d8fc8); // "EP3_NhoodPlumbobNoGlow": an owned lot whose family's two counts differ
TS2_OWNED_STATIC(cRZString, 10d8fe8); // "EP3_NhoodSimoleanNoGlow": a kind-1 lot with an owner
TS2_OWNED_STATIC(cRZString, 10d9008); // that one's owner the lot's own, or a kind-5 lot with a business
TS2_OWNED_STATIC(cRZString, 10d9048); // a kind-0 lot with an owner
TS2_OWNED_STATIC(cRZString, 10d9088); // a kind-8 lot with families, not all of them at odds
TS2_OWNED_STATIC(cRZString, 10d90a8); // a kind-8 lot with none, or all at odds
TS2_OWNED_STATIC(cRZString, ffb23c);  // a kind-0 lot whose owner's is its own, or a kind-5 lot with one before any part

namespace nTSSG {
namespace {

using namespace nGZCompGeom::convex;

// The effects manager (0xb39000, ours: the cached cell 0x10faf84 filled from the common system's slot 4).
ifaces::cITSEffectsManager *EffectsManager() { return As<ifaces::cITSEffectsManager>(GetCachedEffectsManager()); }

const char *EffectDefault() { return ts2_rva_10d8fa8.ToChar(); }
const char *EffectNoGlow() { return ts2_rva_10d8fc8.ToChar(); }
const char *EffectSimoleanNoGlow() { return ts2_rva_10d8fe8.ToChar(); }
const char *EffectOwnBusiness() { return ts2_rva_10d9008.ToChar(); }
const char *EffectKind0Owned() { return ts2_rva_10d9048.ToChar(); }
const char *EffectKind8Families() { return ts2_rva_10d9088.ToChar(); }
const char *EffectKind8NoneOrAtOdds() { return ts2_rva_10d90a8.ToChar(); }
const char *EffectKind0OwnOrKind5() { return ts2_rva_ffb23c.ToChar(); }

constexpr float kTile = std::bit_cast<float>(0x41200000u);   // 10.0f (0xda8658)
constexpr float kHalf = std::bit_cast<float>(0x3f000000u);   // 0.5f (0xd9c694)
constexpr float kRaise = std::bit_cast<float>(0x40000000u);  // 2.0f (0xd9c69c): the effect's height above the lot
constexpr float kFltMax = std::bit_cast<float>(0x7f7fffffu);

// The lot's centre on one axis: (low + high) tiles, scaled by 10 then halved (two mulss).
float Centre(int32_t low, int32_t high)
{
    const int32_t sum = static_cast<int32_t>(static_cast<uint32_t>(high) + static_cast<uint32_t>(low));
    return MulS(MulS(static_cast<float>(sum), kTile), kHalf);
}

// The family (or other) record's two counts differ: GetBusinessLot (slot 44) asked first.
bool CountsDiffer(ifaces::cITSFamily *record)
{
    const uint32_t a = record->GetBusinessLot();
    return record->GetHomeLot() != a;
}

// cITSLotInfo::GetRotation (slot 22) returns uint8_t, whereas AddLot stores the full 32-bit eax into entry->m24
// (LotImposterDisplay_AddLot compares all 32 bits of entry->m24 against the original).
class LotRotationWordSlot : public padslots::PadAfter<cIGZUnknown, 19> {
public:
    virtual int32_t GetRotation() = 0; // 22: GetRotation (full eax)
};

// cITSEffectsManager::CreateVisualEffect (slot 14) with a typed out-pointer: the interface takes void **, whereas
// LotImposterDisplay_RefreshLot logs the out-pointer address (requiring entry->refs[5].Address() to be passed directly
// rather than a stack local).
class CreateVisualEffectSlot : public padslots::PadAfter<cIGZUnknown, 11> {
public:
    virtual uint8_t CreateVisualEffect(const char *name, cIGZUnknown **out) = 0; // 14
};

} // namespace

void cLotImposterDisplay::RefreshLot(LotEntry *entry)
{
    if (!entry->refs[1].Get()) return;
    auto *const families = As<ifaces::cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    auto *const owners = As<ifaces::cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    auto *const lot = static_cast<cITSLotInfo *>(entry->refs[0].Get());
    const int32_t lotId = lot->GetLotNumber();
    ifaces::cITSFamily *const family = families->GetFamilyByLot(lotId);
    bool hadPart = entry->refs[5].Get() != nullptr;
    const bool hadPartAtStart = hadPart;
    const char *name = EffectDefault();
    bool wantPart = family != nullptr;

    // The original's rectangle locals are uninitialised; slot 13 writes all four words.
    int32_t rect[4]{};
    lot->GetInnerBounds(rect);
    float cx = Centre(rect[0], rect[2]);
    float cy = Centre(rect[1], rect[3]);
    auto *const grid = As<ifaces::cITSNHoodTerrain>(mGrid.Get());
    if (!hadPartAtStart && !grid->IsInWorld(cx, cy)) return;

    if (family) {
        if (CountsDiffer(family)) name = EffectNoGlow();
        lot->GetUnidentified4C(); // asked, the answer unused
    } else if (lot->GetLotType() == 5 && families->GetApartmentFamilyByLot(lotId)) {
        name = EffectKind0OwnOrKind5();
        wantPart = true;
        lot->GetUnidentified4C(); // asked, the answer unused
    } else {
        const int32_t owner = lot->GetUnidentified4C();
        bool done = false;
        // A kind-0 lot, then a kind-1 one, with the owner's record (slot 16 (owner, 1)): its family (slot 16 (0x3d), a
        // short) the lot's own changes the name.
        if (owner) {
            ifaces::cITSNeighbor *record = nullptr;
            if (lot->GetLotType() == 0 && (record = owners->GetNeighbor(owner, 1u)) != nullptr) {
                name = EffectKind0Owned();
                wantPart = true;
                const int32_t of = static_cast<int16_t>(record->GetAttribute(0x3du));
                ifaces::cITSFamily *const its = families->GetFamily(static_cast<uint32_t>(of));
                if (its && static_cast<int32_t>(its->GetBusinessLot()) == lotId) name = EffectKind0OwnOrKind5();
                done = true;
            } else if (lot->GetLotType() == 1 && (record = owners->GetNeighbor(owner, 1u)) != nullptr) {
                name = EffectSimoleanNoGlow();
                wantPart = true;
                const int32_t of = static_cast<int16_t>(record->GetAttribute(0x3du));
                ifaces::cITSFamily *const its = families->GetFamily(static_cast<uint32_t>(of));
                if (its && static_cast<int32_t>(its->GetBusinessLot()) == lotId) name = EffectOwnBusiness();
                done = true;
            }
        }
        if (!done) {
            if (lot->GetLotType() == 5 && families->GetApartmentFamilyByLot(lot->GetLotNumber())) {
                name = EffectOwnBusiness();
                wantPart = true;
            } else if (lot->GetLotType() == 8) {
                const int32_t count = lot->GetConnectionCount();
                wantPart = true;
                if (count <= 0) {
                    if (hadPartAtStart) {
                        DropPart(entry);
                        hadPart = false;
                    }
                    name = EffectKind8NoneOrAtOdds();
                } else {
                    int32_t atOdds = 0;
                    name = EffectKind8Families();
                    for (int32_t i = 0; i < count; ++i) {
                        ifaces::cITSFamily *const at = families->GetFamilyByLot(lot->GetConnectionUnidentified0(i));
                        if (!at || CountsDiffer(at)) ++atOdds;
                    }
                    if (atOdds == count) name = EffectKind8NoneOrAtOdds();
                }
            }
        }
    }

    if (wantPart == hadPart) return;
    if (!wantPart) {
        DropPart(entry);
        return;
    }
    ifaces::cITSEffectsManager *const effects = EffectsManager();
    if (!effects) return;
    entry->refs[5].Reset();
    if (!reinterpret_cast<CreateVisualEffectSlot *>(effects)->CreateVisualEffect(name, entry->refs[5].Address()))
        return;
    auto *const effect = static_cast<cITSVisualEffectFull *>(entry->refs[5].Get());
    effect->StartEffect(0u);

    int32_t again[4]{}; // a second rectangle local (uninitialised in the original; slot 13 writes all of it)
    lot->GetInnerBounds(again);
    cx = Centre(again[0], again[2]);
    cy = Centre(again[1], again[3]);
    grid->GetInterpolatedHeight(cx, cy); // the grid's height there, dropped

    // The lot's node's bounds (min corner, max corner), from an empty box.
    float box[6] = {kFltMax, kFltMax, kFltMax, -kFltMax, -kFltMax, -kFltMax};
    auto *const scene = static_cast<cISceneManager *>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetSceneManager());
    void *const frame = scene->GetScene();
    using nGZSceneGraph::cICompositionTreeNode;
    nGZSceneGraph::GrowByShapeBounds(box, -1, static_cast<cICompositionTreeNode *>(frame),
                                     reinterpret_cast<cICompositionTreeNode *>(entry->refs[1].Get()));
    float z = box[5];
    // Ordered compares (comiss / ja): a NaN corner counts as not empty.
    if (box[0] > box[3] || box[1] > box[4] || box[2] > box[5]) z = grid->GetInterpolatedHeight(cx, cy);

    // The effect's transform: the identity (the original leaves the byte at +1 as its stack held it), filled by the
    // effect's slot 19, then moved over the lot, 2 above the top of its bounds.
    fx::EffectsTransform xf;
    xf.flags = 0;
    xf.pad[0] = 0;
    xf.Version() = 0;
    xf.m[0][0] = 1.0f, xf.m[0][1] = 0.0f, xf.m[0][2] = 0.0f;
    xf.m[1][0] = 0.0f, xf.m[1][1] = 1.0f, xf.m[1][2] = 0.0f;
    xf.m[2][0] = 0.0f, xf.m[2][1] = 0.0f, xf.m[2][2] = 1.0f;
    xf.scale = 1.0f;
    xf.translation = {0.0f, 0.0f, 0.0f};
    effect->GetBlockB(&xf);
    xf.flags |= fx::EffectsTransform::kTranslated;
    ++xf.Version();
    xf.translation.x = cx;
    xf.translation.y = cy;
    xf.translation.z = AddS(z, kRaise);
    effect->UpdateFrom(&xf);
}

bool cLotImposterDisplay::AddLot(cIGZUnknown *rawLot)
{
    if (!rawLot) return false;
    auto *const lot = static_cast<cITSLotInfo *>(rawLot);
    const int32_t key = lot->GetLotNumber();
    // The original leaves the local entry's mKeptRect words (and its padding) as its stack held them, and copies them into
    // both maps; ours are 0. Nothing reads mKeptRect before DoMessage 0xb1 writes it together with mRectKept (MoveLot reads it only
    // with mRectKept set).
    LotEntry local;
    local.m21 = 1;
    if (lot->GetBaseLotInfo() && static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->HasFlags(0x10u)) return true;
    if (auto *const controller = As<ifaces::cITSGameStateController>(GetGameStateController())) {
        if (auto *const view = As<cITSLotInfo>(controller->GetNeighborhoodSubInfo()); // the viewed lot's
            view && view->GetLotType() == 9) {
            const int32_t viewed = view->GetLotId();
            if (viewed == lot->GetLotNumber()) return true;
        }
    }
    if (!BuildLot(lot, &local)) {
        {
            const std::pair<const int32_t, LotEntry> copy(key, local);
            mSecond.insert(copy);
        }
        return false;
    }
    if (m3d) UpdateOutline2(&local, mOutlineMode, 0, 0);

    // The lot's data holder (class 0x6a836d56): "LotData" (SetListName), "LotId" the lot's id (SetSint32), handed to
    // the node (AddExtension) as its cIExtension virtual base.
    void *holderRaw = nullptr;
    GZCOM()->GetClassObject(nGZSceneGraph::cDataListExtension::kClassId, nGZSceneGraph::cIDataListExtension::kIid,
                            &holderRaw);
    auto *const holder = static_cast<nGZSceneGraph::cIDataListExtension *>(holderRaw);
    if (holder) {
        holder->SetListName("LotData");
        const int32_t id = lot->GetLotNumber();
        holder->SetSint32("LotId", id);
        As<nGZSceneGraph::cIObjectGraphNode>(local.refs[1].Get())->AddExtension(holder);
    }

    if (!mNode.Get()) {
        cIGZCOM *const framework = GZCOM();
        mNode.Reset();
        framework->GetClassObject(0x65246462u, 0xe51c10f5u, mNode.Address());
        if (mShown) {
            auto *const scene =
                static_cast<cISceneManager *>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetSceneManager());
            scene->AddNodeToFrame(As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get()), 0);
        }
    }
    if (mNode.Get()) {
        auto *const root = As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get());
        root->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(local.refs[1].Get()));
        if (m3d && local.refs[2].Get()) root->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(local.refs[2].Get()));
        local.mInScene = 1;
    }

    LotEntryMap::iterator it;
    {
        const std::pair<const int32_t, LotEntry> copy(key, local);
        it = mLots.insert(copy).first;
    }
    {
        const std::pair<const int32_t, LotEntry> copy(key, local);
        mSecond.insert(copy);
    }
    LotEntry *const entry = &it->second;
    entry->m24 = reinterpret_cast<LotRotationWordSlot *>(lot)->GetRotation();
    PlaceLot(entry);
    if (m3d) {
        RefreshLot(entry);
        int32_t rect[4]{}; // slot 12 writes all four words (the original's overlaps dead locals)
        lot->GetBounds(rect);
        if (rect[0] >= 0 && rect[1] >= 0 && rect[0] <= mGridMaxX && rect[1] <= mGridMaxY && InGrid(rect[2], rect[3]))
            BuildLotTerrain(entry, rect);
    }
    if (holder) holder->Release();
    return true;
}

} // namespace nTSSG
