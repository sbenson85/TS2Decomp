#include "ts/cTSUserToolPlaceLotBase.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cDraw2D.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"

#include <cmath>
#include <cfloat>
#include <list>
#include <new>

namespace {

constexpr uint32_t kMsgPlaceLotInit = 0x6ce2f90bu;
constexpr uint32_t kTunableDirOptionId = 0x4c9faa54u;
constexpr float kDefaultMaxLotSlopeDeg = 30.0f;
constexpr float kSlopePiApprox = 3.14f;
constexpr float kDegreesHalfCircle = 180.0f;
constexpr float kDefaultHighlightOffset = 3.0f;
constexpr float kHeightSnapStep = 0.1875f;
constexpr float kMaxSlopeDelta = 0.01f;

class cISceneManagerRemoveView : public vtable_detail::Pad<9> {
public:
    virtual void RemoveNode(cIGZUnknown *node) = 0; // slot 9 (0x24)
};

class cIOccupantRectView : public vtable_detail::Pad<8> {
public:
    virtual void GetRect(int32_t *outRect) = 0; // slot 8 (0x20)
};

class cIOccupantMgrCollectView : public vtable_detail::Pad<10> {
public:
    virtual bool CollectOccupantsInRect(const int32_t *rect, uint32_t flags, PlaceLotRefVector *outVec) = 0; // slot 10 (0x28)
};

class cIPlaceLotOverlapView : public vtable_detail::Pad<12> {
public:
    virtual void GetRect(int32_t *outRect) = 0; // slot 12 (0x30)
};

using GZStringList = std::list<GZString, GZServiceAllocator<GZString>>;

} // namespace

// ---- PlaceLotPreview --------------------------------------------------------------------------------------------

// 0x7aa18f
PlaceLotPreview::PlaceLotPreview()
    : mValid(false),
      mOrientation(-1),
      mModelAddedToScene(false),
      mLotHighlight(nullptr),
      mEdgeHighlights{nullptr, nullptr, nullptr, nullptr}
{
}

// 0x7aa27e
PlaceLotPreview::~PlaceLotPreview()
{
    for (int i = 3; i >= 0; --i) {
        if (mEdgeHighlights[i] != nullptr) {
            mEdgeHighlights[i]->Release();
        }
    }
    if (mLotHighlight != nullptr) {
        mLotHighlight->Release();
    }
}

// ---- cTSUserToolPlaceLotBase ------------------------------------------------------------------------------------

// 0x7aa103
cTSUserToolPlaceLotBase::cTSUserToolPlaceLotBase()
    : mPlaceNeighborhood(nullptr),
      mPlaceTerrain(nullptr),
      mPlaceLotInitialized(false),
      mCancelled(false),
      mOccupantMgr(nullptr),
      mTerrainFx(nullptr),
      mLotPreviewNode(nullptr)
{
    new (&mPreview) PlaceLotPreview();
    if (!ts2_rva_10deef0) {
        LoadLotPlopTunables();
    }
    for (int i = 0; i < 4; ++i) {
        mEdgeEnabled[i] = false;
        mEdgeHeights[i] = 0.0f;
    }
}

// 0x7aa1dd
cTSUserToolPlaceLotBase::~cTSUserToolPlaceLotBase()
{
    cTSUserToolPlaceLotBase::Shutdown();
    if (mLotPreviewNode != nullptr) mLotPreviewNode->Release();
    if (mTerrainFx != nullptr) mTerrainFx->Release();
    if (mOccupantMgr != nullptr) mOccupantMgr->Release();
    mPreview.PlaceLotPreview::~PlaceLotPreview();
    if (mPlaceTerrain != nullptr) mPlaceTerrain->Release();
    if (mPlaceNeighborhood != nullptr) mPlaceNeighborhood->Release();
}

// 0x7ab479
bool cTSUserToolPlaceLotBase::Init(uint32_t a1)
{
    cTSNHoodUserToolBase::Init(a1);
    cITSGlobals *const globals = TSGlobals();
    reinterpret_cast<RZUnknownSlot *>(&mPlaceNeighborhood)->Assign(globals->GetNeighborhood());
    if (mPlaceNeighborhood != nullptr) {
        mPlaceTerrainCellSize = mPlaceNeighborhood->GetTerrainCellSize();
        mPlaceMaxTileX = static_cast<int32_t>(mPlaceNeighborhood->GetWidth()) - 1;
        mPlaceHeight = static_cast<int32_t>(mPlaceNeighborhood->GetHeight());
        mPlaceMaxTileY = mPlaceHeight - 1;
        mPlaceWidth = mPlaceMaxTileX + 1;
    }
    reinterpret_cast<RZUnknownSlot *>(&mOccupantMgr)->Assign(globals->GetOccupantManager());
    reinterpret_cast<RZUnknownSlot *>(&mPlaceTerrain)->Assign(globals->GetNeighborhoodTerrain());
    auto *const stateSvc = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService());
    if (stateSvc != nullptr) {
        reinterpret_cast<RZUnknownSlot *>(&mTerrainFx)->Assign(stateSvc->GetNHoodTerrain());
    }
    PostNeighborhoodMessage(kMsgPlaceLotInit, 0, 0, 0);
    mPlaceLotInitialized = true;
    return true;
}

// 0x7ac8a2
bool cTSUserToolPlaceLotBase::Shutdown()
{
    if (mPlaceLotInitialized) {
        ClearPreviewScene();
        reinterpret_cast<RZUnknownSlot *>(&mTerrainFx)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mPlaceTerrain)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mOccupantMgr)->Assign(nullptr);
        reinterpret_cast<RZUnknownSlot *>(&mPlaceNeighborhood)->Assign(nullptr);
        cTSNHoodUserToolBase::Shutdown();
        mPlaceLotInitialized = false;
    }
    return true;
}

// 0x7aaeb5
bool cTSUserToolPlaceLotBase::UnidentifiedSlot14()
{
    return mCancelled;
}

// 0x7ab070
bool cTSUserToolPlaceLotBase::AlignLotEdges(const int32_t *rect, bool skipFlatten)
{
    PlaceLotRefVector edgeVecs[4];
    bool visited[4];
    for (int i = 0; i < 4; ++i) {
        if (mEdgeEnabled[i]) {
            CollectEdgeOccupants(rect, i, &edgeVecs[i]);
            visited[i] = false;
        } else {
            visited[i] = true;
        }
    }

    for (int i = 0; i < 4; ++i) {
        if (visited[i]) {
            continue;
        }
        std::vector<int32_t> group;
        group.push_back(i);

        // Original leaves visited[i] false entering the forward walk, so if all 4 edges are enabled the walk wraps
        // back to i, merges edgeVecs[i] into itself, pushes i again, and sets visited[i] true.
        for (int j = (i + 1) & 3; !visited[j]; j = (j + 1) & 3) {
            MergeOccupants(&edgeVecs[j], &edgeVecs[i]);
            group.push_back(j);
            visited[j] = true;
        }
        for (int j = (i + 3) & 3; !visited[j]; j = (j + 3) & 3) {
            MergeOccupants(&edgeVecs[j], &edgeVecs[i]);
            group.push_back(j);
            visited[j] = true;
        }

        float height = 0.0f;
        if (!FindCompatibleEdgeHeight(&edgeVecs[i], &height, false)) {
            return false;
        }
        // Original uses the add-and-subtract-12582912.0f round-to-nearest-even trick (exact for |h / 0.1875| < 2^22).
        const float snapped = std::rint(height / kHeightSnapStep) * kHeightSnapStep;
        for (int32_t edgeIdx : group) {
            mEdgeHeights[edgeIdx] = snapped;
        }
        if (!skipFlatten) {
            SetOccupantRectHeights(&edgeVecs[i], snapped);
        }
    }
    return true;
}

// 0x7ab440
void cTSUserToolPlaceLotBase::CollectEdgeOccupants(const int32_t *rect, int32_t edge, PlaceLotRefVector *outVec)
{
    int32_t edgeRect[4] = {};
    ComputeEdgeRect(edge, rect, edgeRect);
    outVec->clear();
    As<cIOccupantMgrCollectView>(mOccupantMgr)->CollectOccupantsInRect(edgeRect, 2, outVec);
}

// 0x7abcb8
void cTSUserToolPlaceLotBase::MergeOccupants(const PlaceLotRefVector *src, PlaceLotRefVector *dst)
{
    for (const auto &item : *src) {
        AddUniqueOccupant(item.Get(), dst);
    }
}

// 0x7aacbe
bool cTSUserToolPlaceLotBase::FindCompatibleEdgeHeight(const PlaceLotRefVector *items, float *outHeight,
                                                       bool useInitial)
{
    float minH = FLT_MAX;
    float maxH = -FLT_MAX;
    if (useInitial) {
        minH = *outHeight;
        maxH = *outHeight;
    }

    for (const auto &item : *items) {
        int32_t r[4] = {};
        As<cIOccupantRectView>(item.Get())->GetRect(r);
        int32_t expanded[4] = {r[0], r[1], r[2], r[3]};
        ExpandAndClampRect(expanded, 1);

        auto *const lot = As<cIPlaceLotOverlapView>(mPlaceNeighborhood->FindLotOverlapping(expanded));
        if (lot == nullptr) {
            continue;
        }
        int32_t lotRect[4] = {};
        lot->GetRect(lotRect);
        cGZRect inter{};
        const auto *const occRect = reinterpret_cast<const cGZRect *>(r);
        const auto *const lotGzRect = reinterpret_cast<const cGZRect *>(lotRect);
        if (!nGZGraphic4::cDraw2D::Intersect(&inter, occRect, lotGzRect)) {
            continue;
        }
        for (int32_t y = inter.top; y <= inter.bottom; ++y) {
            for (int32_t x = inter.left; x <= inter.right; ++x) {
                const float h = mPlaceTerrain->GetHeightAt(x, y);
                // Matches original 0x7aad95..0x7aadd3: both bounds are overwritten with h after each adjacent check.
                if (maxH - h > kMaxSlopeDelta) {
                    return false;
                }
                maxH = h;
                if (h - minH > kMaxSlopeDelta) {
                    return false;
                }
                minH = h;
            }
        }
    }

    // Original emits `comiss minH, maxH; jb`, which also returns false on NaN.
    if (!(minH >= maxH)) {
        return false;
    }
    if (maxH == minH) {
        *outHeight = maxH;
        return true;
    }

    for (const auto &item : *items) {
        int32_t r[4] = {};
        As<cIOccupantRectView>(item.Get())->GetRect(r);
        const float h = mPlaceTerrain->GetHeightAt(r[0], r[1]);
        if (h >= maxH && h <= minH) {
            *outHeight = h;
            return true;
        }
    }
    return false;
}

// 0x7ab309
void cTSUserToolPlaceLotBase::SetOccupantRectHeights(const PlaceLotRefVector *items, float height)
{
    for (const auto &item : *items) {
        int32_t r[4] = {};
        As<cIOccupantRectView>(item.Get())->GetRect(r);
        const uint32_t x0 = static_cast<uint32_t>(r[0]);
        const uint32_t y0 = static_cast<uint32_t>(r[1]);
        const uint32_t x1 = static_cast<uint32_t>(r[2]);
        const uint32_t y1 = static_cast<uint32_t>(r[3]);
        for (uint32_t y = y0; y <= y1; ++y) {
            for (uint32_t x = x0; x <= x1; ++x) {
                mPlaceTerrain->SetHeightAt(x, y, height, true);
            }
        }
    }
}

// 0x7aa5d7
void cTSUserToolPlaceLotBase::AddUniqueOccupant(cIGZUnknown *item, PlaceLotRefVector *outVec)
{
    for (const auto &existing : *outVec) {
        if (existing.Get() == item) {
            return;
        }
    }
    cRZAutoRefCount<cIGZUnknown> ref(item);
    outVec->push_back(ref);
}

// 0x7ac206
void __cdecl cTSUserToolPlaceLotBase::LoadLotPlopTunables()
{
    cRZString value;
    cRZIniFile ini;
    cRZString path;
    GZStringList dirs;
    appinit::GetAppOptionList(kTunableDirOptionId, &dirs, 1, 0, -1);

    bool foundAny = false;
    for (const GZString &dir : dirs) {
        path.mString.assign(dir.c_str());
        if (!cRZFile::PathExists(path)) {
            continue;
        }
        foundAny = true;
        ini.SetPath(path);

        const cRZString section("LotPlopTunables");
        const cRZString slopeKey("MaxLotSlope");
        float maxSlopeDeg = kDefaultMaxLotSlopeDeg;
        if (ini.GetString(section, slopeKey, &value)) {
            maxSlopeDeg = static_cast<float>(rztext::ParseDouble(value.Data()));
        }
        ts2_rva_1049aa8 = static_cast<float>(std::tan(static_cast<double>(maxSlopeDeg * kSlopePiApprox / kDegreesHalfCircle)));

        const cRZString offsetKey("HighlightOffsetAboveTerrain");
        if (ini.GetString(section, offsetKey, &value)) {
            ts2_rva_1049aac = static_cast<float>(rztext::ParseDouble(value.Data()));
        } else {
            ts2_rva_1049aac = kDefaultHighlightOffset;
        }
    }

    if (foundAny) {
        ts2_rva_10deef0 = true;
    }
}

// 0x79a97c
void __stdcall cTSUserToolPlaceLotBase::PostNeighborhoodMessage(uint32_t msgType, uint32_t data1, uint32_t data2,
                                                                uint32_t data3)
{
    auto *const server = As<cIGZMessageServer2>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(As<cIGZMessage2Standard>(raw));
    }
    msg->SetType(msgType);
    msg->SetData1(data1);
    msg->SetData2(data2);
    msg->SetData3(data3);
    server->MessagePost(msg.Get(), false);
}

// 0x7ab38c
void __stdcall cTSUserToolPlaceLotBase::ComputeEdgeRect(int32_t edge, const int32_t *inRect, int32_t *outRect)
{
    switch (edge) {
    case 0:
        outRect[0] = inRect[0];
        outRect[1] = inRect[1];
        outRect[2] = inRect[0] + 1;
        outRect[3] = inRect[3];
        break;
    case 1:
        outRect[0] = inRect[0];
        outRect[1] = inRect[3] - 1;
        outRect[2] = inRect[2];
        outRect[3] = inRect[3];
        break;
    case 2:
        outRect[0] = inRect[2] - 1;
        outRect[1] = inRect[1];
        outRect[2] = inRect[2];
        outRect[3] = inRect[3];
        break;
    case 3:
        outRect[0] = inRect[0];
        outRect[1] = inRect[1];
        outRect[2] = inRect[2];
        outRect[3] = inRect[1] + 1;
        break;
    default:
        break;
    }
}

// 0x7ac554
void cTSUserToolPlaceLotBase::ClearPreviewScene()
{
    auto *const sceneMgr = As<cISceneManagerRemoveView>(nTSSG::GetCachedSceneManager());
    if (sceneMgr == nullptr) {
        return;
    }
    if (mPreview.mLotHighlight != nullptr) {
        sceneMgr->RemoveNode(mPreview.mLotHighlight);
        reinterpret_cast<RZUnknownSlot *>(&mPreview.mLotHighlight)->Assign(nullptr);
    }
    if (mLotPreviewNode != nullptr && mPreview.mModelAddedToScene) {
        sceneMgr->RemoveNode(mLotPreviewNode);
        mPreview.mModelAddedToScene = false;
    }
    for (int i = 0; i < 4; ++i) {
        if (mPreview.mEdgeHighlights[i] != nullptr) {
            sceneMgr->RemoveNode(mPreview.mEdgeHighlights[i]);
            reinterpret_cast<RZUnknownSlot *>(&mPreview.mEdgeHighlights[i])->Assign(nullptr);
        }
    }
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

PlaceLotPreview *__fastcall cTSUserToolPlaceLotBaseAdapters::PreviewConstruct(PlaceLotPreview *self, void *)
{
    return new (self) PlaceLotPreview();
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::PreviewDestruct(PlaceLotPreview *self, void *)
{
    self->PlaceLotPreview::~PlaceLotPreview();
}

cTSUserToolPlaceLotBase *__fastcall cTSUserToolPlaceLotBaseAdapters::Construct(cTSUserToolPlaceLotBase *self, void *)
{
    return new (self) cTSUserToolPlaceLotBase();
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::Destruct(cTSUserToolPlaceLotBase *self, void *)
{
    self->cTSUserToolPlaceLotBase::~cTSUserToolPlaceLotBase();
}

cTSUserToolPlaceLotBase *__fastcall cTSUserToolPlaceLotBaseAdapters::DeletingDestructor(cTSUserToolPlaceLotBase *self,
                                                                                        void *, uint32_t flags)
{
    self->cTSUserToolPlaceLotBase::~cTSUserToolPlaceLotBase();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolPlaceLotBase));
    return self;
}

bool __fastcall cTSUserToolPlaceLotBaseAdapters::Init(cTSUserToolPlaceLotBase *self, void *, uint32_t a1)
{
    return self->cTSUserToolPlaceLotBase::Init(a1);
}

bool __fastcall cTSUserToolPlaceLotBaseAdapters::Shutdown(cTSUserToolPlaceLotBase *self, void *)
{
    return self->cTSUserToolPlaceLotBase::Shutdown();
}

bool __fastcall cTSUserToolPlaceLotBaseAdapters::UnidentifiedSlot14(cTSUserToolPlaceLotBase *self, void *)
{
    return self->cTSUserToolPlaceLotBase::UnidentifiedSlot14();
}

bool __fastcall cTSUserToolPlaceLotBaseAdapters::AlignLotEdges(cTSUserToolPlaceLotBase *self, void *,
                                                               const int32_t *rect, bool skipFlatten)
{
    return self->cTSUserToolPlaceLotBase::AlignLotEdges(rect, skipFlatten);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::CollectEdgeOccupants(cTSUserToolPlaceLotBase *self, void *,
                                                                      const int32_t *rect, int32_t edge,
                                                                      PlaceLotRefVector *outVec)
{
    self->cTSUserToolPlaceLotBase::CollectEdgeOccupants(rect, edge, outVec);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::MergeOccupants(cTSUserToolPlaceLotBase *self, void *,
                                                                const PlaceLotRefVector *src, PlaceLotRefVector *dst)
{
    self->cTSUserToolPlaceLotBase::MergeOccupants(src, dst);
}

bool __fastcall cTSUserToolPlaceLotBaseAdapters::FindCompatibleEdgeHeight(cTSUserToolPlaceLotBase *self, void *,
                                                                          const PlaceLotRefVector *items,
                                                                          float *outHeight, bool useInitial)
{
    return self->cTSUserToolPlaceLotBase::FindCompatibleEdgeHeight(items, outHeight, useInitial);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::SetOccupantRectHeights(cTSUserToolPlaceLotBase *self, void *,
                                                                        const PlaceLotRefVector *items, float height)
{
    self->cTSUserToolPlaceLotBase::SetOccupantRectHeights(items, height);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant(cTSUserToolPlaceLotBase *self, void *,
                                                                   cIGZUnknown *item, PlaceLotRefVector *outVec)
{
    self->cTSUserToolPlaceLotBase::AddUniqueOccupant(item, outVec);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::PostNeighborhoodMessage(cTSUserToolPlaceLotBase *, void *,
                                                                         uint32_t msgType, uint32_t data1,
                                                                         uint32_t data2, uint32_t data3)
{
    cTSUserToolPlaceLotBase::PostNeighborhoodMessage(msgType, data1, data2, data3);
}

void __fastcall cTSUserToolPlaceLotBaseAdapters::ClearPreviewScene(cTSUserToolPlaceLotBase *self, void *)
{
    self->cTSUserToolPlaceLotBase::ClearPreviewScene();
}
