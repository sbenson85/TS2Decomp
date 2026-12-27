// nTSSG::cLotImposterDisplay (lane 261112f, scenegraph row LT2c1): the life cycle, the COM slots, the simple face slots,
// Clear and the leaves. See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"
#include "ts/cTSEffectsManager.h" // cITSVisualEffect

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/MiscHelpersB.h"        // MessageIdSet
#include "rz/RZFrameworkHelpers.h" // RZUnknownQueryInterface
#include "rz/RZRefCountedLayout.h"
#include "rz/Singleton_20ddfb.h"    // RZFramework, ScopedRef
#include "rz/cRZRefCount.h"         // cRZUnknown::Destruct
#include "sg/SGNodeInterfaces.h"
#include "sg/cSceneManager.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

#include <new>

namespace nTSSG {
namespace {

cISceneManager *SceneManager()
{
    auto *const system = As<ifaces::cITSSGSystem>(GetCachedStateService());
    return static_cast<cISceneManager *>(system->GetSceneManager());
}

// cITSNHoodTerrain::SetVertexFlag with its flag arguments as whole words: MarkTiles forwards its caller's word.
class VertexFlagWordSlot : public padslots::PadAfter<cIGZUnknown, 20> {
public:
    virtual void SetVertexFlag(uint32_t *vertex, uint32_t set, uint32_t sendNow) = 0; // 23
};

// The message ids the +0xc face registers for, in the constructor's order.
constexpr uint32_t kMessageIds[] = {0xae,       0xaf,       0xb1, 0xb9, 0x6c363981, 0x4c4cccec, 0x6ce2f90b,
                                    0x52001524, 0xa6,       0xa4, 0xb23b7d66, 0xb23b7d6f, 0x522ced95};

} // namespace

// ---- the entry ----

LotEntry *LotEntry::Assign(const LotEntry &other)
{
    for (int i = 0; i < 6; ++i) refs[i] = other.refs[i];
    mOriginX = other.mOriginX;
    mOriginY = other.mOriginY;
    m20 = other.m20;
    m21 = other.m21;
    m24 = other.m24;
    mInScene = other.mInScene;
    mHasImposter = other.mHasImposter;
    mShapeColored = other.mShapeColored;
    for (int i = 0; i < 4; ++i) mKeptRect[i] = other.mKeptRect[i];
    mRectKept = other.mRectKept;
    mTilesMarked = other.mTilesMarked;
    return this;
}

void LotEntry::Destroy() { this->~LotEntry(); }

// ---- life cycle ----

cLotImposterDisplay::cLotImposterDisplay()
{
    for (uint32_t id : kMessageIds) mMessageIds.insert(id);
}

cLotImposterDisplay::~cLotImposterDisplay()
{
    mFace.Shutdown();
    // The members go in reverse: mNHoodTerrain .. mUnidentified4c released (not emptied), the ids, map B, map A.
}

cLotImposterDisplay::Face *__cdecl cLotImposterDisplay::Create()
{
    void *memory = ::operator new(kSize);
    if (!memory) return nullptr;
    return &(new (memory) cLotImposterDisplay())->mFace;
}

uint32_t __cdecl cLotImposterDisplay::ClassId() { return 0x8c360cf7; }

cLotImposterDisplay *cLotImposterDisplay::DeletingDestructor(uint32_t flags)
{
    this->cLotImposterDisplay::~cLotImposterDisplay();
    if (flags & 1) ::operator delete(this, kSize);
    return this;
}

bool cLotImposterDisplay::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kIidMessageTarget2) {
        *out = &mMessageFace;
    } else if (iid == kIid) {
        *out = &mFace;
    } else {
        return cRZUnknown::QueryInterface(iid, out);
    }
    AddRef();
    return true;
}

// The faces' slot 0 (the 8-byte adjustor thunks 0x2b20db / 0x2b20e3): the owner's.
bool cLotImposterDisplay::Face::QueryInterface(uint32_t iid, void **out) { return Owner()->QueryInterface(iid, out); }
bool cLotImposterDisplay::MessageFace::QueryInterface(uint32_t iid, void **out) { return Owner()->QueryInterface(iid, out); }

// ---- the face's slots ----

bool cLotImposterDisplay::Face::Shutdown()
{
    cLotImposterDisplay *const self = Owner();
    if (!self->mInitialised) return true;
    cIGZMessageTarget2 *const target = As<cIGZMessageTarget2>(&self->mMessageFace);
    self->mMessageIds.RemoveNotifications(target, nullptr);
    self->Clear();
    self->mNHoodTerrain.Reset();
    self->mGrid.Reset();
    self->mNeighborhood.Reset();
    self->mInitialised = false;
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(kSettingsClass, kSettingsIid, &settings.mObject);
    // ORIGINAL-BUG: the settings service is used without a null check (no framework, or none given back, faults).
    As<cIGZPropertyManagerString>(settings.mObject)->RemoveAllNotifications(target);
    settings.ReleaseObject();
    return true;
}

void cLotImposterDisplay::Face::SetShown(uint8_t shown)
{
    cLotImposterDisplay *const self = Owner();
    if (self->mShown == shown) return;
    self->mShown = shown;
    if (!self->mNode.Get()) return;
    cISceneManager *const scene = SceneManager();
    auto *const node = As<nGZSceneGraph::cICompositionTreeNode>(self->mNode.Get());
    if (self->mShown) scene->AddNodeToFrame(node, 0);
    else scene->RemoveNodeFromFrame(node, 0);
}

void cLotImposterDisplay::Face::Refresh()
{
    cISceneManager *const scene = SceneManager();
    void *const current = scene->GetViewer();
    Update(current); // this face's slot 9 (0x2b3040, ours)
}

uint32_t cLotImposterDisplay::Face::SecondMap(LotEntryMap **out)
{
    if (!out) return 0;
    *out = &Owner()->mSecond;
    return static_cast<uint32_t>(Owner()->mSecond.size());
}

bool cLotImposterDisplay::Face::FindLot(int32_t key, LotEntry *out)
{
    if (!out) return false;
    LotEntryMap &lots = Owner()->mLots;
    const auto it = lots.lower_bound(key);
    if (it == lots.end() || key < it->first) return false;
    out->Assign(it->second);
    return true;
}

bool cLotImposterDisplay::Face::IsDrawnKind(void *object)
{
    auto *const lot = static_cast<cITSLotInfo *>(object);
    auto *const part = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    if (!part->HasFlags(0x10u)) return true;
    const uint32_t kind = lot->GetLotType();
    return kind == 7 || kind == 9 || kind == 10;
}

// ---- Clear and the leaves ----

void cLotImposterDisplay::Clear()
{
    if (mNode.Get()) {
        if (mShown) SceneManager()->RemoveNodeFromFrame(As<nGZSceneGraph::cICompositionTreeNode>(mNode.Get()), 0);
        mNode.Reset();
    }
    for (auto &[key, entry] : mLots) {
        if (entry.mTilesMarked) {
            LotTileRect unused; // not read (useRect false)
            MarkTiles(entry.refs[0].Get(), 0, &unused, false);
        }
        if (entry.refs[3].Get() && entry.refs[1].Get())
            As<nGZSceneGraph::cICompositionTreeNode>(entry.refs[1].Get())
                ->RemoveChild(As<nGZSceneGraph::cICompositionTreeNode>(entry.refs[3].Get()));
    }
    mLots.clear();
    mSecond.clear();
}

void cLotImposterDisplay::MarkTiles(cIGZUnknown *lot, uint32_t value, const LotTileRect *rect, bool useRect)
{
    if (!lot || !mGrid.Get()) return;
    LotTileRect r;
    if (useRect) {
        r = *rect;
    } else {
        int32_t bounds[4];
        static_cast<cITSLotInfo *>(lot)->GetInnerBounds(bounds);
        r = {bounds[0], bounds[1], bounds[2], bounds[3]};
    }
    if (r.x0 < 0 || r.y0 < 0 || r.x0 > mGridMaxX || r.y0 > mGridMaxY) return;
    if (r.x1 < 0 || r.y1 < 0 || r.x1 > mGridMaxX || r.y1 > mGridMaxY) return;
    auto *const grid = static_cast<VertexFlagWordSlot *>(mGrid.Get());
    uint32_t tile[3]; // (x, y, pass), handed to the grid by address: the grid's slot 23 picks its bit by the third word
    for (tile[1] = static_cast<uint32_t>(r.y0); tile[1] < static_cast<uint32_t>(r.y1); ++tile[1])
        for (tile[0] = static_cast<uint32_t>(r.x0); tile[0] < static_cast<uint32_t>(r.x1); ++tile[0])
            for (tile[2] = 0; tile[2] < 2; ++tile[2]) grid->SetVertexFlag(tile, value, 1u);
}

bool cLotImposterDisplay::InGrid(int32_t x, int32_t y) { return x >= 0 && x <= mGridMaxX && y >= 0 && y <= mGridMaxY; }

void __stdcall cLotImposterDisplay::DropPart(LotEntry *entry)
{
    if (!entry->refs[5].Get()) return;
    static_cast<cITSVisualEffect *>(entry->refs[5].Get())->StopEffect(1u);
    entry->refs[5].Reset();
}

void __stdcall cLotImposterDisplay::RotateOffset(uint8_t rotation, int32_t dx, int32_t dy, int32_t x, int32_t y, int32_t *out)
{
    switch (rotation) {
    case 0: out[0] = x + dx, out[1] = y + dy; break;
    case 1: out[0] = x + dy, out[1] = y - dx; break;
    case 2: out[0] = x - dx, out[1] = y - dy; break;
    case 3: out[0] = x - dy, out[1] = y + dx; break;
    default: break;
    }
}

void __stdcall cLotImposterDisplay::PlaceShadow(LotEntry *entry)
{
    cIGZUnknown *const node = entry->refs[1].Get();
    if (!node) return;
    nGZSceneGraph::cRigidTransform position = As<nGZSceneGraph::cICompositionTreeNode>(node)->GetLocalTransform();
    position.mValues[2] -= ImposterZOffset();
    if (cIGZUnknown *const shadow = entry->refs[2].Get())
        As<nGZSceneGraph::cITransformNode>(shadow)->SetTransform(&position);
}

void __fastcall cLotImposterDisplay::LotCorner(void *, void *, int32_t *out, cIGZUnknown **lotRef)
{
    auto *const lot = static_cast<cITSLotInfo *>(*lotRef);
    const uint8_t rotation = lot->GetRelativeRotation();
    int32_t width, depth;
    static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->GetSize(&width, &depth);
    int32_t x, y;
    lot->GetOrigin(&x, &y);
    int32_t dx, dy;
    switch (rotation) {
    case 0: dx = 0, dy = 0; break;
    case 1: dx = 0, dy = width; break;
    case 2: dx = width, dy = depth; break;
    case 3: dx = depth, dy = 0; break;
    default: dx = width, dy = width; break;
    }
    out[0] = x + dx;
    out[1] = y + dy;
}

bool __cdecl cLotImposterDisplay::HasTree(cIGZString *text) { return text->Find("tree", 0u, false) != -1; }

} // namespace nTSSG
