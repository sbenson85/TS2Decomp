// nTSSG::cLotImposterDisplay (lane 261112g, scenegraph row LT2c2): the imposter material name, the shape colour, the
// lot's heights put on the terrain grid, and the lot outlines (the two outline choices and the modes that redo them).
// See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"
#include "sg/cNHoodTerrain.h"
#include "ts/cTSFamilyManager.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighborhood.h"
#include "misc/SmallVirtuals.h"          // cBranchNodesIIDFilter
#include "misc/UtilitiesE.h"             // GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h"         // TSGlobals
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"         // cICompositionTreeNode
#include "sg/SGUtilities.h"              // SetLayersByFlag
#include "sg/cCompositionTreeIterators.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"                   // ShapeMaterialHandle
#include "simantics/PrimS.h"             // SString::AssignText
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/nTSSGNHoodOccupantManager.h" // SetNodeColor

#include <cmath>
#include <xmmintrin.h>

// The three outline material names (cRZString statics built by the XC initialisers 151-153).
TS2_OWNED_STATIC(cRZString, ffb1dc); // "lotoutline-res"
TS2_OWNED_STATIC(cRZString, ffb1fc); // "lotoutline-com"
TS2_OWNED_STATIC(cRZString, ffb21c); // "lotoutline-dorm"

namespace nTSSG {
namespace {

constexpr uint32_t kShapeRefNodeIid = 0xa516cd10; // the nodes ShapeColor's walk visits
constexpr float kOutlineHeight = 1.5f;             // how far above the terrain BuildLotHighlight puts the outline

// A child range of a scene node (MakeIterator44 fills it): cursor, begin, end, each counted; released end, begin, cursor.
struct NodeRange {
    nGZSceneGraph::cCompositionTreeNodeRange mRange{};
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCurrent) mRange.mCurrent->Release();
    }
};

// cICompositionTreeNode::SetFlag (slot 29) with its value as a whole word: the bool form leaves upper 24 bits of the
// stack word unzeroed (0x100); LotImposterDisplay_Outlines logs the full 32-bit slot-29 argument word, so ShapeColor
// passes an explicit uint32_t.
class FlagWordSlot : public padslots::PadAfter<cIGZUnknown, 26> {
public:
    virtual void SetFlag(uint32_t bit, uint32_t value) = 0; // 29
};

// The local outline name: a cRZString-layout object on the stack (empty, the game's vtable).
struct OutlineName {
    cRZString mText;
    OutlineName() { mText.Construct(); }
    ~OutlineName() { mText.Destruct(); }
    OutlineName(const OutlineName &) = delete;
    OutlineName &operator=(const OutlineName &) = delete;
    void Assign(cRZString &from) { reinterpret_cast<SString *>(&mText)->AssignText(reinterpret_cast<const SString *>(&from)); }
};

cRZString &ResidentialOutline() { return ts2_rva_ffb1dc; }
cRZString &CommunityOutline() { return ts2_rva_ffb1fc; }
cRZString &DormOutline() { return ts2_rva_ffb21c; }
cRZString &LivedInOutline(int32_t kind) { return kind == 2 ? DormOutline() : ResidentialOutline(); }

// The lot's kind: its base lot info's GetLotType.
int32_t LotKind(cIGZUnknown *lot)
{
    return static_cast<int32_t>(static_cast<cITSBaseLotInfo *>(static_cast<cITSLotInfo *>(lot)->GetBaseLotInfo())->GetLotType());
}

} // namespace

// ---- the leaves ----

void __cdecl cLotImposterDisplay::NameImposter(const char *name, cIGZString *out)
{
    auto *const manager = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    out->Sprintf("%s_imposter", name);
    if (manager->IsLoaded(out->ToChar())) return;
    nGZSceneGraph::ShapeMaterialHandle handle(name);
    const nGZSceneGraph::MaterialInfo info = manager->GetInfo(handle.mIndex);
    auto *const clone = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone();
    if (clone) clone->AddRef();
    // ORIGINAL-BUG: the clone is used without a null check (a material that does not clone faults here).
    clone->SetMaterialName(out->ToChar());
    clone->SetProperty("isImposter", "true");
    manager->AddMaterial(reinterpret_cast<cIGZUnknown *>(clone), 2u);
    if (clone) clone->Release();
}

void __stdcall cLotImposterDisplay::ShapeColor(uint8_t on, float alpha, LotEntry *entry)
{
    cIGZUnknown *const node = entry->refs[3].Get();
    auto *const tree = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(node);
    auto *const renderable = reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(node);
    if (on) {
        const float color[4] = {alpha, 1.0f, 1.0f, 1.0f};
        cNHoodOccupantManager::SetNodeColor(renderable, 0, color);
        if (entry->mShapeColored) return;
        nGZSceneGraph::SetLayersByFlag(tree, 4, "ShapeColor", nullptr, -1);
    } else {
        if (!entry->mShapeColored) return;
        entry->mShapeColored = 0;
        const float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        cNHoodOccupantManager::SetNodeColor(renderable, 0, color);
        nGZSceneGraph::SetLayersByFlag(tree, 4, nullptr, "ShapeColor", -1);
    }
    nRZSceneGraph::cBranchNodesIIDFilter filter(kShapeRefNodeIid);
    {
        NodeRange shapes;
        tree->MakeIterator44(&shapes.mRange, 0u, &filter);
        while (!shapes.mRange.mCurrent->IsEqual(shapes.mRange.mEnd)) {
            reinterpret_cast<FlagWordSlot *>(shapes.mRange.mCurrent->Get())
                ->SetFlag(0x15u, static_cast<uint32_t>(on ? 1 : 0));
            shapes.mRange.mCurrent->Next();
        }
        if (on) entry->mShapeColored = 1;
    }
}

bool cLotImposterDisplay::PlaceOnGrid(cIGZUnknown **lotRef)
{
    auto *const lot = static_cast<cITSLotInfo *>(*lotRef);
    int32_t bounds[4];
    lot->GetInnerBounds(bounds);
    const LotTileRect r{bounds[0], bounds[1], bounds[2], bounds[3]};
    const int32_t maxX = mGridMaxX, maxY = mGridMaxY;
    if (r.x0 < 0 || r.y0 < 0 || r.x0 > maxX || r.y0 > maxY) return false;
    if (r.x1 < 0 || r.y1 < 0 || r.x1 > maxX || r.y1 > maxY) return false;
    int32_t corner[2];
    LotCorner(this, nullptr, corner, lotRef);
    LotHeightVector heights;
    auto *const part = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    if (!part->GetHeights(&heights)) return false;
    int32_t width = 0, depth = 0;
    part->GetSize(&width, &depth);
    if (static_cast<int32_t>(heights.size()) != (width + 1) * (depth + 1)) return false;
    const float base = lot->GetElevation();
    auto *const grid = As<ifaces::cITSNHoodTerrain>(mGrid.Get());
    const float gridBase = grid->GetWaterLevel();
    for (int32_t j = 0; j <= depth; ++j) {
        for (int32_t i = 0; i <= width; ++i) {
            const float height =
                _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(base), _mm_set_ss(heights[static_cast<size_t>((width + 1) * j + i)])));
            const uint8_t rotation = lot->GetRelativeRotation();
            int32_t tile[2];
            RotateOffset(rotation, i, j, corner[0], corner[1], tile);
            const float ground = grid->GetHeightAt(tile[0], tile[1]);
            if (static_cast<double>(std::fabs(height - ground)) > 0.01) {
                const bool flagged = part->HasFlags(0x80u);
                if (!flagged || !(gridBase > height) || !(ground > gridBase))
                    static_cast<cINHoodTerrain *>(mNHoodTerrain.Get())->SetVertexHeight(tile[0], tile[1], height);
            }
        }
    }
    return true;
}

// ---- the outlines ----

void cLotImposterDisplay::DropOutline(LotEntry *entry)
{
    if (entry->refs[4].Get() && mNode.Get()) {
        As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get())
            ->RemoveChild(As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[4].Get()));
        entry->refs[4].Reset();
    }
}

void cLotImposterDisplay::PutOutline(LotEntry *entry, cRZString &name)
{
    int32_t bounds[4];
    static_cast<cITSLotInfo *>(entry->refs[0].Get())->GetInnerBounds(bounds);
    const LotTileRect rect{bounds[0], bounds[1], bounds[2], bounds[3]};
    auto *const outliner = static_cast<cINHoodTerrain *>(mNHoodTerrain.Get());
    entry->refs[4].Reset();
    if (outliner->BuildLotHighlight(reinterpret_cast<const NHoodTerrainRect *>(&rect), kOutlineHeight, name.AsInterface(),
                                    reinterpret_cast<nGZSceneGraph::cIShapeRefNode **>(entry->refs[4].Address())) && mNode.Get())
        As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get())
            ->AddChild(As<nGZSceneGraph::cICompositionTreeNode>(entry->refs[4].Get()));
}

void cLotImposterDisplay::UpdateOutline(LotEntry *entry, int32_t mode, uint32_t arg)
{
    OutlineName name;
    bool chosen = false;
    auto *const lots = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    auto *const world = As<ifaces::cITSGameStateController>(TSGlobals()->GetGameStateController());
    DropOutline(entry);
    auto *const lot = static_cast<cITSLotInfo *>(entry->refs[0].Get());
    const int32_t kind = LotKind(entry->refs[0].Get());
    switch (mode) {
    case 1:
        if (kind != 0 && kind != 3 && kind != 2 && kind != 8) return;
        name.Assign(LivedInOutline(kind));
        break;
    case 2:
        if (kind != 1) return;
        name.Assign(CommunityOutline());
        break;
    case 3:
        if (kind == 0 || kind == 3 || kind == 2) {
            if (auto *const query = As<ifaces::cITSFamilyManager>(TSGlobals()->GetFamilyManager())) {
                if (query->GetFamilyByLot(lot->GetLotNumber()) != nullptr) {
                    chosen = true;
                    name.Assign(LivedInOutline(kind));
                }
            }
        }
        if (kind == 8 && lot->GetConnectionCount() > 0) {
            name.Assign(ResidentialOutline());
        } else if (!chosen) {
            return;
        }
        break;
    case 4:
        if (kind == 2 || kind == 0) {
            if (auto *const query = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager())) {
                if (query->CanMoveFamilyIntoLot(arg, lot->GetLotNumber()) == 0) {
                    chosen = true;
                    name.Assign(LivedInOutline(kind));
                }
            }
        }
        if (kind == 8) {
            const int32_t id = lot->GetLotNumber();
            // ORIGINAL-BUG: the slot-9 object of the start is used here without a null check.
            if (lots->CheckLotMembers(arg, id) != 0xd && lots->CheckLotMembers(arg, id) != 9) {
                name.Assign(ResidentialOutline());
                break;
            }
        }
        if (!chosen) return;
        break;
    case 5: {
        bool shared = false;
        if (world) {
            const uint32_t which = world->GetActiveFamily()->GetFamilyId();
            if (lots) shared = lots->IsObjectInFamily(which, entry->refs[0].Get());
        }
        if (kind != 5 && !shared) return;
        name.Assign(CommunityOutline());
        break;
    }
    default:
        return;
    }
    PutOutline(entry, name.mText);
}

void cLotImposterDisplay::UpdateOutline2(LotEntry *entry, int32_t mode, int32_t limit, uint32_t extra)
{
    OutlineName name;
    bool chosen = false;
    DropOutline(entry);
    auto *const lot = static_cast<cITSLotInfo *>(entry->refs[0].Get());
    const int32_t kind = LotKind(entry->refs[0].Get());
    auto *const lots = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    switch (mode) {
    case 1:
        if (kind != 0 && kind != 3 && kind != 2 && kind != 8) return;
        name.Assign(LivedInOutline(kind));
        break;
    case 2:
        if (kind != 1) return;
        name.Assign(CommunityOutline());
        break;
    case 3:
        if (kind == 0 || kind == 3 || kind == 2) {
            if (auto *const query = As<ifaces::cITSFamilyManager>(TSGlobals()->GetFamilyManager())) {
                if (query->GetFamilyByLot(lot->GetLotNumber()) != nullptr) {
                    chosen = true;
                    name.Assign(LivedInOutline(kind));
                }
            }
        }
        if (kind == 8 && lot->GetConnectionCount() > 0) {
            name.Assign(ResidentialOutline());
        } else if (!chosen) {
            return;
        }
        break;
    case 4:
        if (kind == 2 || kind == 0) {
            if (auto *const query = As<ifaces::cITSFamilyManager>(TSGlobals()->GetFamilyManager())) {
                const int32_t id = lot->GetLotNumber();
                if (ifaces::cITSFamily *const family = query->GetFamilyByLot(id)) {
                    if (family->CountMembers(0xfu) + extra <= 8) {
                        chosen = true;
                        name.Assign(LivedInOutline(kind));
                    }
                } else if (kind == 2) {
                    name.Assign(DormOutline());
                    break;
                } else {
                    int32_t count = 0;
                    uint8_t unused = 0, found = 0;
                    if (As<ifaces::cITSNeighborhood>(mNeighborhood.Get())->GetLotValue(id, &count, &unused, &found, 1u) && found &&
                        count <= limit) {
                        chosen = true;
                        name.Assign(ResidentialOutline());
                    }
                }
            }
        }
        if (kind == 8) {
            // ORIGINAL-BUG: the slot-9 object is used here without a null check.
            if (lots->CheckLotAges(extra, lot->GetLotNumber()) != 0) {
                name.Assign(ResidentialOutline());
                break;
            }
        }
        if (!chosen) return;
        break;
    default:
        return;
    }
    PutOutline(entry, name.mText);
}

void cLotImposterDisplay::SetOutlineMode(int32_t mode, uint32_t arg)
{
    if (mode == mOutlineMode) return;
    mOutlineMode = mode;
    for (auto &[key, entry] : mLots) UpdateOutline(&entry, mode, arg);
}

void cLotImposterDisplay::SetOutlineMode2(int32_t mode, int32_t limit, uint32_t extra)
{
    if (mode == mOutlineMode) return;
    mOutlineMode = mode;
    for (auto &[key, entry] : mLots) UpdateOutline2(&entry, mode, limit, extra);
}

} // namespace nTSSG
