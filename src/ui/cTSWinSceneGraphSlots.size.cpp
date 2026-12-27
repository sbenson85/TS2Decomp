#include "ui/cTSWinSceneGraph.h"

#include "app/AppInit.h" // LanguageManager
#include "compgeom/CompGeom.h"
#include "compgeom/Frames.h" // nGZCompGeom::FrameMath::SetRotation
#include "compgeom/Linear3.h"
#include "gz/GraphicServices.h" // nGZGraphic4::GetCurrentDeviceCached
#include "gz/RenderStates.h"    // nGZGraphic4::cRenderTargetsState
#include "gz/cDeviceDX.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZCursor.h" // GetGraphicSystem, ColorFormatBits
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cIGZDrawContext.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSObject.h"
#include "rz/MiscHelpersB.h"     // GetCachedServiceObjectB
#include "rz/RZMessageServer.h"  // GetCachedMessageServer
#include "rz/ServiceGetters.h"   // CachedService
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM, GetWorldDB, GetWallPartitions
#include "rz/StaticGetters2.h"   // GetCachedSingletonB, GetGameStateController
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h" // nGZSceneGraph::GetDetailObject
#include "sg/SGUtilities.h"  // NodeInterfaceRef, MakeSegmentBoxMesh
#include "sg/SgSystemService.h" // nTSSG::GetCachedStateService
#include "sg/cAwningDataExtension.h"
#include "sg/cCurvedPoolManager.h" // cICurvedPoolWall
#include "sg/cFenceDataExtension.h"
#include "sg/cFloorManager.h"
#include "sg/cGeometryNode.h"
#include "sg/cIDisplayList.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cRoofManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "sg/cViewerRefNodeImpl.h" // cViewerRefEntry
#include "ui/cHTMLElement.h" // HTMLRect
#include "ui/cIGZUIDefaults.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cRZWinKeyAcceleratorRes.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUserToolHandler.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h" // worldsvc::GetWorldDB
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallSnap.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {

constexpr uint32_t kCanvasServiceId = 0xa3460deb;
constexpr uint32_t kModeCAS = 0x0c18059a;
constexpr uint32_t kModeNeighborhood = 0xabea28c7;
constexpr uint32_t kModeLot = 0x0bea28c2;
constexpr uint32_t kCameraMoveToImmediateEvent = 0xbb661106;
constexpr uint32_t kCameraScrollXEvent = 0xbb6c7808;
constexpr uint32_t kCameraScrollYEvent = 0x3b6c780f;
constexpr uint32_t kMsgPrerenderBegin = 0x8c9251a3;
constexpr uint32_t kMsgPrerenderEnd = 0x4c8e7905;
constexpr uint32_t kMsgFrame3Ready = 0x2ef0d374;
constexpr uint32_t kIndicatorFontId = 0x2c7764d3;
constexpr uint32_t kFallbackFontId = 0x68963c4c;
constexpr uint32_t kShapeRefNodeClassId = 0x65245517;
constexpr uint32_t kShapeClassId = 0xfc6eb1f7;
constexpr uint32_t kMultiTileTrackerIid = 0x5a6216f6;
constexpr uint32_t kModelAggregateClassId = 0xfa1c39f7;
constexpr uint32_t kAccelResType = 0xa2e3d533;
constexpr uint32_t kAccelResGroupBase = 0x8ca033a2;
constexpr uint32_t kFenceWallId = 0x12d;
constexpr int32_t kSavedLevelSentinel = -0x303b;

struct OutlinePassOffset {
    int32_t x;
    int32_t y;
    int32_t colorIndex; // 1 = black outline, 0 = foreground
};

// Shared 9-pass text outline offset table (0x1017fd0 in CostIndicator::Redraw, 0x1018040 in DimensionsIndicator::Redraw).
constexpr OutlinePassOffset kTextOutlinePasses[9] = {
    {1, 1, 1}, {1, 2, 1}, {1, 3, 1}, {2, 1, 1}, {2, 3, 1}, {3, 1, 1}, {3, 2, 1}, {3, 3, 1}, {2, 2, 0},
};

struct OwnedRZString {
    union {
        cRZString value;
    };
    OwnedRZString() { value.Construct(); }
    ~OwnedRZString() { value.Destruct(); }
    OwnedRZString(const OwnedRZString &) = delete;
    OwnedRZString &operator=(const OwnedRZString &) = delete;
};

// Scoped virtual-base reference holder for interfaces whose cIGZUnknown lives in a virtual base (cIObject, camera
// controllers).
template <class T, class VBase> class VirtualBaseRef {
public:
    VirtualBaseRef() = default;
    explicit VirtualBaseRef(T *ptr) : mPtr(ptr)
    {
        if (mPtr) static_cast<VBase *>(Get())->AddRef();
    }
    VirtualBaseRef(const VirtualBaseRef &) = delete;
    VirtualBaseRef &operator=(const VirtualBaseRef &) = delete;
    ~VirtualBaseRef()
    {
        if (mPtr) static_cast<VBase *>(Get())->Release();
    }
    T *Get() const { return static_cast<T *>(mPtr); }
    T *operator->() const { return Get(); }
    void **AsPPVoid() { return &mPtr; }

private:
    void *mPtr = nullptr;
};

// Narrow local view of cITSMainToolbar's slot 80 (+0x140, 0x622554: returns cTSWinSceneGraph's +0xf8 face) so
// PickRoof avoids referencing the placeholder name in cTSMainToolbar.h.
class cITSMainToolbarWinSceneGraph : public padslots::PadAfter<cIGZUnknown, 77> {
public:
    virtual cIGZUnknown *GetSceneGraphWindow() = 0; // slot 80 (+0x140)
};

nGZSceneGraph::cICompositionTreeNode *CastSceneRay(nGZSceneGraph::cISceneNode *root, nGZCompGeom::cILinear3 *ray,
                                                   float *t,
                                                   nGZSceneGraph::cINearerIntersectionQueryStrategy *strategy)
{
    return std::bit_cast<nGZSceneGraph::cICompositionTreeNode *>(root->SceneRayCast(t, strategy, ray));
}

nTSSG::cISceneManager *SceneManagerOf(nTSSG::cITSSGSystem *sg)
{
    return static_cast<nTSSG::cISceneManager *>(sg->GetSceneManager());
}

cITSCameraControllerManager *CameraControllerManagerOf(nTSSG::cITSSGSystem *sg)
{
    return static_cast<cITSCameraControllerManager *>(sg->GetViewService());
}

nTSSG::cIQueryStrategyManager *QueryStrategyManagerOf(nTSSG::cITSSGSystem *sg)
{
    return static_cast<nTSSG::cIQueryStrategyManager *>(sg->GetQueryStrategyManager());
}

// IEEE-754 float ULP distance check used by PickWallHelper (0x5bd550..0x5bd590) and PickRoof (0x5bc50b..0x5bc530):
// maps sign-magnitude floats onto a signed integer line (-0 == +0 -> 0) and accepts -32 <= ordered(a) - ordered(b) <= 31.
bool FloatWithin32Ulps(float a, float b)
{
    auto toOrdered = [](float f) -> int64_t {
        const uint32_t bits = std::bit_cast<uint32_t>(f);
        const int32_t mag = static_cast<int32_t>(bits & 0x7fffffffu);
        return (bits & 0x80000000u) ? -static_cast<int64_t>(mag) : static_cast<int64_t>(mag);
    };
    const int64_t diff = toOrdered(a) - toOrdered(b);
    return diff >= -32 && diff <= 31;
}

void BroadcastTypeOnlyMessage(uint32_t msgType)
{
    auto *const msgSrv = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());
    cRZMessage2Standard *const constructed = new cRZMessage2Standard;
    auto *const msg = reinterpret_cast<cIGZMessage2Standard *>(constructed);
    if (msg) msg->AddRef();
    msg->SetType(msgType);
    msgSrv->MessageSend(msg);
    if (msg) msg->Release();
}

void DrawOutlinedTextToBuffer(cIGZFont *font, cIGZBuffer *buffer, const cRZString &text, int32_t bufferWidth,
                              bool hasFgColor, uint8_t fgR, uint8_t fgG, uint8_t fgB)
{
    const uint32_t textLen = text.Strlen();
    if (!font) {
        auto *const uiDefaults2 = static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB());
        font = uiDefaults2->GetFont(kFallbackFontId);
        if (!font) return;
    }

    cGZRect rect{0, 0, 0, 0};
    font->MeasureRect(text.ToChar(), textLen, &rect, false, true);
    const int32_t rightOffset = (rect.left - rect.right) + (bufferWidth - 4);

    if (buffer->Lock(0x8001)) {
        buffer->Fill(0, nullptr);
        buffer->Unlock(0x8001);
    }

    if (font->BeginDraw(buffer)) {
        uint32_t fgColor = 0;
        if (hasFgColor) {
            fgColor = GetGraphicSystem()->ConvertRGBToNative(fgR, fgG, fgB);
        }
        const uint32_t blackColor = GetGraphicSystem()->ConvertRGBToNative(0, 0, 0);
        const uint32_t colors[2] = {fgColor, blackColor};
        for (const OutlinePassOffset &pass : kTextOutlinePasses) {
            const int32_t dx = (pass.x - rect.left) + rightOffset;
            const int32_t dy = pass.y - rect.top;
            rect.left += dx;
            rect.right += dx;
            rect.top += dy;
            rect.bottom += dy;
            font->DrawBox(buffer, &rect, text.ToChar(), textLen, 2, colors[pass.colorIndex], 0x8000000u, nullptr,
                          nullptr);
        }
        font->EndDraw(buffer);
    }
}

void SyncIndicatorBitmapRect(cIGZWinBitmap *bitmapWin, cIGZBuffer *buffer, int32_t anchorX, int32_t anchorY,
                             int32_t topOffset)
{
    const uint32_t height = buffer->GetHeight();
    const uint32_t width = buffer->GetWidth();
    cGZRect area;
    area.right = anchorX - 15;
    area.left = area.right - static_cast<int32_t>(width);
    area.top = anchorY + topOffset;
    area.bottom = area.top + static_cast<int32_t>(height);

    auto *const win = static_cast<cGZWin *>(bitmapWin->GetWindow());
    const auto *const curArea = reinterpret_cast<const cGZRect *>(win->GetAreaPtr());
    if (!(*curArea == area)) {
        win->SetAreaRect(&area.left);
    }

    cGZRect imgRect{0, 0, area.right - area.left, area.bottom - area.top};
    bitmapWin->SetImageRect(&imgRect.left);
}

bool InitIndicatorWindow(cTSWinSceneGraph *owner, cRZAutoRefCount<cIGZWinBitmap> &bitmapWin,
                         cRZAutoRefCount<cIGZBuffer> &buffer, uint32_t bufWidth, uint32_t bufHeight)
{
    if (!owner) return false;

    cIGZCOM *const com = GZCOM();
    com->GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, bitmapWin.AsPPVoid());
    bitmapWin->SetFlag(cIGZWinBitmap::kFlagTransparentBack | cIGZWinBitmap::kFlagClickThrough, true);

    static_cast<cGZWin *>(bitmapWin->GetWindow())->SetFlag(0x200000, 1);
    static_cast<cGZWin *>(bitmapWin->GetWindow())->SetFlag(4, 1);
    static_cast<cGZWin *>(bitmapWin->GetWindow())->SetFlag(8, 1);
    static_cast<cGZWin *>(bitmapWin->GetWindow())->Hide();

    ifaces::cIGZGraphicSystem *const gfx = GetGraphicSystem();
    if (gfx->CreateBuffer(buffer.AsPPVoid())) {
        const uint32_t bpp = ColorFormatBits(1);
        if (!buffer->Init(bufWidth, bufHeight, 1, bpp)) return false;

        cGZRect bounds = *buffer->GetBoundsPtr();
        bounds.right -= bounds.left;
        bounds.bottom -= bounds.top;
        bounds.left = 0;
        bounds.top = 0;
        bitmapWin->SetImage(reinterpret_cast<cIGZLegacyImage *>(buffer.Get()));
        bitmapWin->SetImageRect(&bounds.left);
    }

    cGZWin *const ownerWin = static_cast<cITSWinSceneGraph *>(owner)->AsIGZWin();
    ownerWin->InsertChild(As<ifaces::cIGZWin>(bitmapWin->GetWindow()));
    return true;
}

} // namespace

// ============================================================================
// Shared UI helpers (0x5bb46c, 0x743483, 0x74376f, 0x743c47)
// ============================================================================

// 0x5bb46c (__cdecl): finds the first object on `point`'s tile whose attribute 0x62 has bit 0 set and returns its
// cIObject model face.
bool __cdecl FindTileObjectAtPoint(const nTSWorld::WorldPoint *point, nTSWorld::cIWorldDB *worldDB,
                                   void *objectTable, nTSSG::cIObject **outObject)
{
    nTSWorld::WorldTile tile{};
    worldmath::PositionToTile(&tile.x, &point->x);

    const uint32_t count = static_cast<uint32_t>(worldDB->CountObjects(&tile));
    auto *const table = static_cast<ifaces::GscObjectTable *>(objectTable);
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t objId = worldDB->GetObjectAt(static_cast<int32_t>(i), &tile, true);
        cRZAutoRefCount<ifaces::cTSObject> obj;
        obj.Assign(static_cast<ifaces::cTSObject *>(table->FindObject(objId)));
        if (obj && (obj->GetAttribute(0x62) & 1u) != 0) {
            if (obj->ForwardsPrimitives()) {
                cRZAutoRefCount<ifaces::ObjectTracker> tracker;
                if (obj->QueryInterface(kMultiTileTrackerIid, tracker.AsPPVoid())) {
                    obj.Assign(tracker->GetHost()->GetMainObject());
                }
            }
            void *modelRaw = nullptr;
            if (obj->FindModelInterface(kModelAggregateClassId, nTSSG::cIObject::kIid, &modelRaw)) {
                *outObject = static_cast<nTSSG::cIObject *>(modelRaw);
                return true;
            }
        }
    }
    return false;
}

// 0x743483 (__cdecl): sets `out` to the UTF-8 Simoleon currency symbol ("\xc2\xa7").
void __cdecl SetSimoleonCurrencySymbol(cIGZString *out) { out->FromChar("\xc2\xa7"); }

// 0x74376f (__cdecl): loads localized (or default) key-accelerator resource and builds a cIGZWinKeyAccelerator.
bool __cdecl LoadAcceleratorResource(uint32_t resId, void **outSlot)
{
    const uint32_t langId = appinit::LanguageManager()->GetLanguage();
    cRZAutoRefCount<cIGZWinKeyAcceleratorRes> res;
    auto *const resMgr = CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, 0x056b906e, 0x656b8efc>();

    cGZPersistResourceKey key{kAccelResType, kAccelResGroupBase + langId, resId, 0};
    if (!resMgr->GetResource(key, cIGZWinKeyAcceleratorRes::kIid, res.AsPPVoid(), 0, 0)) {
        if (langId == 0) return false;
        auto *const fallbackMgr = CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, 0x056b906e, 0x656b8efc>();
        cGZPersistResourceKey defaultKey{kAccelResType, kAccelResGroupBase, resId, 0};
        if (!fallbackMgr->GetResource(defaultKey, cIGZWinKeyAcceleratorRes::kIid, res.AsPPVoid(), 0, 0)) {
            return false;
        }
    }

    if (GZCOM()->GetClassObject(cRZWinKeyAccelerator::kClsid, cIGZWinKeyAccelerator::kIid, outSlot)) {
        res->RegisterResources(static_cast<cIGZWinKeyAccelerator *>(*outSlot));
        return true;
    }
    return false;
}

// 0x743c47 (__cdecl): formats `amount` as a Simoleon currency string into a function-local static cRZString.
cRZString *__cdecl UIMakeMoneyString(int32_t amount)
{
    static OwnedRZString sMoneyText;

    if (appinit::LanguageManager() != nullptr && appinit::LanguageManager()->GetLanguageUtility(0) != nullptr) {
        cRZString *const symRaw = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
        cRZAutoRefCount<cIGZString> sym;
        if (symRaw) {
            symRaw->Construct();
            sym.Assign(static_cast<cIGZString *>(symRaw));
        }
        SetSimoleonCurrencySymbol(sym.Get());
        cIGZLanguageUtility *const util = appinit::LanguageManager()->GetLanguageUtility(0);
        if (util->FormatMoney(static_cast<int64_t>(amount), static_cast<cIGZString *>(&sMoneyText.value),
                              sym.Get())) {
            return &sMoneyText.value;
        }
    }

    sMoneyText.value.Sprintf("$%d", amount);
    return &sMoneyText.value;
}

// ============================================================================
// cTSSceneCostIndicator (0x30 bytes, vtable 0xdd88f4)
// ============================================================================

// 0x5b7ecf: construct cost indicator (mStartX and mStartY left unwritten).
cTSSceneCostIndicator::cTSSceneCostIndicator() = default;

// 0x5b821c (deleting 0x5b8488): release mBitmapWin, mBuffer, and run ~cRZUnknown.
cTSSceneCostIndicator::~cTSSceneCostIndicator() noexcept = default;

// 0x5ba780: create 128x32 bitmap window + buffer and attach to owner.
bool cTSSceneCostIndicator::Init(cTSWinSceneGraph *owner)
{
    mOwner = owner;
    return InitIndicatorWindow(owner, mBitmapWin, mBuffer, 128, 32);
}

// 0x5bceee: detach cost indicator window from owner and drop refs.
bool cTSSceneCostIndicator::Detach()
{
    if (mOwner && mBitmapWin) {
        mOwner->DestroyWindow(As<ifaces::cIGZWin>(mBitmapWin->GetWindow()));
    }
    mOwner = nullptr;
    mBitmapWin.Assign(nullptr);
    mBuffer.Assign(nullptr);
    return true;
}

// 0x5bc9b7: show cursor-attached cost indicator with amount and color flag.
void cTSSceneCostIndicator::Show(int32_t amount, uint32_t flags)
{
    const uint32_t colorMode = flags & 1u;
    mTimeLeftMs = 0.0f;
    if (mState != 1 || mColorMode != colorMode || mAmount != amount) {
        mState = 1;
        mColorMode = colorMode;
        mAmount = amount;
        Redraw();
        SetOpacity(colorMode != 0 ? 0xffu : 0x96u);
        ShowWindow();
    }
}

// 0x5ba72c: hide cursor-attached cost indicator (no-op if not in state 1).
void cTSSceneCostIndicator::Hide()
{
    if (mState == 1) {
        mTimeLeftMs = 0.0f;
        mState = 0;
        static_cast<cGZWin *>(mBitmapWin->GetWindow())->Hide();
    }
}

// 0x5b8793: promote active cursor-attached cost indicator into a 1500ms floating white label.
void cTSSceneCostIndicator::StartFloat()
{
    if (mState == 1) {
        mColorMode = 2;
        mState = 2;
        mTimeLeftMs = 1500.0f;
        Redraw();
    }
}

// 0x5bc8c5: record floating start position.
void cTSSceneCostIndicator::SetStartPos(const int32_t *pos)
{
    mStartX = pos[0];
    mStartY = pos[1];
}

// 0x5bc7c1: apply alpha byte via window tag (0xAARRGGBB with RGB = 0xffffff).
void cTSSceneCostIndicator::SetOpacity(uint8_t alpha)
{
    const uint32_t argb = (static_cast<uint32_t>(alpha) << 24) | 0x00ffffffu;
    static_cast<cGZWin *>(mBitmapWin->GetWindow())->SetTag(argb);
}

// 0x5bc98d: set bitmap window visible.
void cTSSceneCostIndicator::ShowWindow() { static_cast<cGZWin *>(mBitmapWin->GetWindow())->SetVisible(1); }

// 0x5ba6ed: hide bitmap window.
void cTSSceneCostIndicator::HideWindow() { static_cast<cGZWin *>(mBitmapWin->GetWindow())->Hide(); }

// 0x5b9636: true when inactive (state 0) or floating timer has expired (state 2 && timeLeft <= 0).
bool cTSSceneCostIndicator::IsFinished() const
{
    return mState == 0 || (mState == 2 && mTimeLeftMs <= 0.0f);
}

// 0x5bbeb2: render formatted "+§N" / "§N" cost text with 1px black outline into mBuffer.
void cTSSceneCostIndicator::Redraw()
{
    if (mState == 0 || !mBuffer || !mBitmapWin) return;

    auto *const uiDefaults = static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB());
    cIGZFont *const font = uiDefaults->GetFont(kIndicatorFontId);

    OwnedRZString label;
    if (mAmount < 0) {
        label.value.FromChar("+");
    }
    const cRZString *const money = UIMakeMoneyString(-mAmount);
    label.value.Append(*static_cast<const cIGZString *>(money));

    bool hasFg = false;
    uint8_t fgR = 0;
    uint8_t fgG = 0;
    uint8_t fgB = 0;
    if (mColorMode == 0) {
        hasFg = true;
        fgR = 0xff;
        fgG = 0xff;
        fgB = 0x28;
    } else if (mColorMode == 1) {
        hasFg = true;
        fgR = 0xff;
        fgG = 0x28;
        fgB = 0x28;
    } else if (mColorMode == 2) {
        hasFg = true;
        fgR = 0xff;
        fgG = 0xff;
        fgB = 0xff;
    }

    DrawOutlinedTextToBuffer(font, mBuffer.Get(), label.value, 128, hasFg, fgR, fgG, fgB);
}

// 0x5bd138: update position (cursor or upward-drifting float) and fade opacity.
void cTSSceneCostIndicator::Update(float dtSec)
{
    if (!mBitmapWin) return;

    int32_t posX = 0;
    int32_t posY = 0;
    static_cast<cITSWinSceneGraph *>(mOwner)->GetCursorPos(&posX, &posY);

    if (mState == 2) {
        mTimeLeftMs -= dtSec * 1000.0f;
        if (mTimeLeftMs <= 0.0f) {
            mState = 0;
            static_cast<cGZWin *>(mBitmapWin->GetWindow())->Hide();
            return;
        }
        posX = mStartX;
        posY = static_cast<int32_t>(static_cast<float>(mStartY) - ((1500.0f - mTimeLeftMs) * 200.0f) / 1500.0f);
        SetOpacity(static_cast<uint8_t>(static_cast<int32_t>((mTimeLeftMs * 255.0f) / 1500.0f) & 0xff));
    }

    SyncIndicatorBitmapRect(mBitmapWin.Get(), mBuffer.Get(), posX, posY, -15);
}

// ============================================================================
// cTSSceneDimensionsIndicator (0x38 bytes, vtable 0xdd8910)
// ============================================================================

// 0x5b7f14: construct dimensions indicator (mUnidentified24 and mUnidentified28 left unwritten).
cTSSceneDimensionsIndicator::cTSSceneDimensionsIndicator() = default;

// 0x5b8279 (deleting 0x5b84a7): release mBitmapWin, mBuffer, and run ~cRZUnknown.
cTSSceneDimensionsIndicator::~cTSSceneDimensionsIndicator() noexcept = default;

// 0x5ba8f4: create 256x32 bitmap window + buffer and attach to owner.
bool cTSSceneDimensionsIndicator::Init(cTSWinSceneGraph *owner)
{
    mOwner = owner;
    return InitIndicatorWindow(owner, mBitmapWin, mBuffer, 256, 32);
}

// 0x5bcac8: show single-length dimensions label.
void cTSSceneDimensionsIndicator::ShowLength(float length)
{
    mLengthMode = 1;
    if (mState != 1 || mColorMode != 0 || mLength != length) {
        mColorMode = 0;
        mState = 1;
        mLength = length;
        Redraw();
        ShowWindow();
    }
}

// 0x5bca1a: show rectangle (orthogonal or diagonal) dimensions label.
void cTSSceneDimensionsIndicator::ShowRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal)
{
    mLengthMode = 0;
    mDiagonal = diagonal ? 1u : 0u;
    int32_t width = 0;
    int32_t height = 0;
    if (!diagonal) {
        width = std::abs(x2 - x1);
        height = std::abs(y2 - y1);
    } else {
        const int32_t dx = x1 - x2;
        const float half = static_cast<float>(((dx - y2) + y1) / 2);
        width = static_cast<int32_t>(std::fabs(half));
        height = static_cast<int32_t>(std::fabs(half - static_cast<float>(dx)));
    }

    if (mState != 1 || mColorMode != 0 || mWidth != width || mHeight != height) {
        mColorMode = 0;
        mState = 1;
        mWidth = width;
        mHeight = height;
        Redraw();
        ShowWindow();
    }
}

// 0x5ba758: hide dimensions indicator if visible.
void cTSSceneDimensionsIndicator::Hide()
{
    if (mState == 1) {
        mState = 0;
        static_cast<cGZWin *>(mBitmapWin->GetWindow())->Hide();
    }
}

// 0x5bc9a2: set bitmap window visible.
void cTSSceneDimensionsIndicator::ShowWindow() { static_cast<cGZWin *>(mBitmapWin->GetWindow())->SetVisible(1); }

// 0x5bc0c5: render length or "W x H (diagonal)" text with 1px black outline into mBuffer.
void cTSSceneDimensionsIndicator::Redraw()
{
    if (mState == 0 || !mBuffer || !mBitmapWin) return;

    auto *const uiDefaults = static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB());
    cIGZFont *const font = uiDefaults->GetFont(kIndicatorFontId);

    OwnedRZString label;
    if (mLengthMode == 0) {
        const char *const suffix = mDiagonal != 0 ? "(diagonal)" : "";
        label.value.Sprintf("%d x %d %s", mWidth, mHeight, suffix);
    } else {
        const char *const fmt = (mLength == static_cast<float>(static_cast<int32_t>(mLength))) ? "%.0f" : "%.1f";
        label.value.Sprintf(fmt, static_cast<double>(mLength));
    }

    DrawOutlinedTextToBuffer(font, mBuffer.Get(), label.value, 256, mColorMode == 0, 0xf8, 0xf8, 0xff);
}

// 0x5bd307: follow cursor position at offset (-15, +5).
void cTSSceneDimensionsIndicator::Update()
{
    if (!mBitmapWin) return;

    int32_t posX = 0;
    int32_t posY = 0;
    static_cast<cITSWinSceneGraph *>(mOwner)->GetCursorPos(&posX, &posY);
    SyncIndicatorBitmapRect(mBitmapWin.Get(), mBuffer.Get(), posX, posY, 5);
}

// ============================================================================
// cTSWinSceneGraph: Draw (0x5b9c09), EdgeScroll (0x5b9225), UpdateHoverPick (0x5bb92e)
// ============================================================================

// 0x5b9225: compute edge-scroll velocities from cursor position, update scroll cursor, and drive Sims 1 camera axes.
void cTSWinSceneGraph::EdgeScroll()
{
    int32_t cursorX = 0;
    int32_t cursorY = 0;
    As<ifaces::cIGZWinMgr>(mWinMgr)->GetCursorPos(&cursorX, &cursorY);

    float velX = 0.0f;
    float velY = 0.0f;

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    cRZAutoRefCount<nGZGraphic4::cIGZCanvas> canvas;
    if (cIGZFrameWork *const fw = RZFramework()) {
        fw->GetSystemService(kCanvasServiceId, nGZGraphic4::cIGZCanvas::kIid, canvas.AsPPVoid());
    }

    if (toolbar != nullptr && toolbar->PanelMode() != 1 && mEdgeScrollingEnabled != 0 && canvas->IsCaptionless()) {
        const int32_t margin = (mEdgeScrollVelX == 0.0f && mEdgeScrollVelY == 0.0f) ? 4 : 16;
        auto *const mainWin = static_cast<cGZWin *>(mWinMgr->GetMainWindow());
        const int32_t *const mainAreaSrc = mainWin->GetAreaPtr();
        HTMLRect mainRect{mainAreaSrc[0], mainAreaSrc[1], mainAreaSrc[2], mainAreaSrc[3]};
        if (mainRect.Contains(cursorX, cursorY)) {
            if (cursorX < mainRect.left + margin) {
                velX = mHorzEdgeScrollRate;
            } else if (cursorX > mainRect.right - margin) {
                velX = -mHorzEdgeScrollRate;
            }
            if (cursorY < mainRect.top + margin) {
                velY = mVertEdgeScrollRate;
            } else if (cursorY > mainRect.bottom - margin) {
                velY = -mVertEdgeScrollRate;
            }
        }
        mEdgeScrollingActive = (std::fabs(velY) + std::fabs(velX)) > 1e-5f;
    }

    if (velX != 0.0f || velY != 0.0f || mEdgeScrollVelX != 0.0f || mEdgeScrollVelY != 0.0f ||
        static_cast<cITSWinSceneGraph *>(this)->GetCursorAtPriority(1000) != 0) {
        static constexpr uint32_t kEdgeCursors[3][3] = {
            {0x25, 0x22, 0x24},
            {0x20, 0x00, 0x21},
            {0x27, 0x23, 0x26},
        };
        const int32_t row = (0.0f >= velY ? 1 : 0) + (0.0f > velY ? 1 : 0);
        const int32_t col = (0.0f >= velX ? 1 : 0) + (0.0f > velX ? 1 : 0);
        static_cast<cITSWinSceneGraph *>(this)->SetCursorAtPriority(kEdgeCursors[row][col], 1000);

        auto sendAxis = [&](uint32_t eventId, float value) {
            cITSCameraControllerManager *const camMgr = CameraControllerManagerOf(mSGSystem.Get());
            VirtualBaseRef<cITSCameraGenericController, nGZEvent::cIAbstractBehavior> activeCam(
                camMgr->GetActiveController());
            VirtualBaseRef<cITSCameraSmoothSims1Controller, nGZEvent::cIAbstractBehavior> sims1Cam;
            if (static_cast<nGZEvent::cIAbstractBehavior *>(activeCam.Get())
                    ->QueryInterface(cITSCameraSmoothSims1Controller::kIid, sims1Cam.AsPPVoid())) {
                nGZEvent::cFloatEvent ev(value);
                static_cast<nGZEvent::cIAbstractBehavior *>(sims1Cam.Get())->OnQuery(eventId, 0, &ev);
            }
        };

        if (velX != 0.0f || mEdgeScrollVelX != 0.0f) sendAxis(kCameraScrollXEvent, velX);
        if (velY != 0.0f || mEdgeScrollVelY != 0.0f) sendAxis(kCameraScrollYEvent, velY);

        mEdgeScrollVelX = velX;
        mEdgeScrollVelY = velY;
    }
}

// 0x5b9c09 (+0 slot 101): per-frame viewport render, edge scroll, prerender warmup frames, clear, wait-cursor reset.
bool cTSWinSceneGraph::Draw()
{
    UpdateHoverPick();

    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    GetBackgroundRGB(&r, &g, &b);
    SetBackgroundColor(r, g, b);

    const int32_t *const areaSrc = GetAreaPtr();
    const int32_t area[4] = {areaSrc[0], areaSrc[1], areaSrc[2], areaSrc[3]};
    SetArea(area[0], area[1], area[2], area[3]);

    EdgeScroll();

    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
        if (cITSUserToolHandler *const tools = toolbar->GetToolHandler()) {
            const WindowMessage draw{0x16, 0, 0, 0};
            tools->DoWinMessage(&draw);
        }
    }

    As<ifaces::cIGZDrawContext>(mDrawContext)->BeginBatch();

    int32_t prerenderRemaining = static_cast<int32_t>(mSGSystem->GetPrerenderFramesLeft());
    const bool doPrerender = (mFrameCount == 0) || (static_cast<int32_t>(mFrameCount) < 3 && prerenderRemaining > 0);
    const bool doClearAndDecrement = (mFrameCount == 0) || (prerenderRemaining > 0);

    if (doPrerender) {
        cITSCameraControllerManager *const camMgr = CameraControllerManagerOf(mSGSystem.Get());
        if (camMgr) {
            const int32_t savedCamIndex = camMgr->GetActiveIndex();
            camMgr->ActivateController("Prerender");

            float focusPos[3] = {0.0f, 0.0f, 0.0f};
            auto *const stateCtrl = As<ifaces::cITSGameStateController>(GetGameStateController());
            if (stateCtrl) {
                if (stateCtrl->GetModeId() == kModeCAS || stateCtrl->GetModeId() == kModeNeighborhood) {
                    if (auto *const hood = As<ifaces::cITSNeighborhood>(TSGlobals()->GetNeighborhood())) {
                        const float widthF = static_cast<float>(static_cast<double>(hood->GetTerrainWidth()));
                        focusPos[0] = hood->GetTerrainCellSize() * widthF * 0.5f;
                        const float heightF = static_cast<float>(static_cast<double>(hood->GetTerrainHeight()));
                        focusPos[1] = hood->GetTerrainCellSize() * heightF * 0.5f;
                    }
                } else {
                    const int32_t minX = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetMinX();
                    const int32_t maxX = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetMaxX();
                    const int32_t minY = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetMinY();
                    const int32_t maxY = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetMaxY();
                    focusPos[0] = static_cast<float>(minX + 1 + maxX) * 0.5f;
                    focusPos[1] = static_cast<float>(maxY + minY + 1) * 0.5f;
                    focusPos[2] = 0.0f;
                }
            }

            cITSCameraGenericController *const activeCam = camMgr->GetActiveController();
            {
                nGZEvent::cVector3fEvent moveEv(focusPos[0], focusPos[1], focusPos[2]);
                static_cast<nGZEvent::cIAbstractBehavior *>(activeCam)->OnQuery(kCameraMoveToImmediateEvent, 0,
                                                                                &moveEv);
            }
            camMgr->Update(0);

            int32_t savedLevel = kSavedLevelSentinel;
            int32_t savedView = 1;
            auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
            auto *const globalsState = As<ifaces::cITSGameStateController>(TSGlobals()->GetGameStateController());
            if (globalsState && globalsState->GetModeId() == kModeLot && mSGSystem &&
                !mSGSystem->IsCinematicPlaying() && toolbar && toolbar->PanelMode() != 1) {
                savedLevel = toolbar->Level();
                savedView = toolbar->View();
                toolbar->SetLevel(static_cast<uint32_t>(worldsvc::GetWorldDB()->GetMaxLevel()));
                toolbar->SetView(3);
            }

            mSGSystem->Update();
            if (mFrameCount == 0) {
                BroadcastTypeOnlyMessage(kMsgPrerenderBegin);
            }

            static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->SetPassCount(1);
            SceneManagerOf(mSGSystem.Get())->GetViewer()->Render();
            static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject())->SetPassCount(2);

            if (savedLevel != kSavedLevelSentinel) {
                toolbar->SetLevel(static_cast<uint32_t>(savedLevel));
                toolbar->SetView(static_cast<uint32_t>(savedView));
            }

            camMgr->SetActive(savedCamIndex);
            if (mFrameCount == 0) {
                BroadcastTypeOnlyMessage(kMsgPrerenderEnd);
            }
            mSGSystem->Update();
        }
    }

    if (doClearAndDecrement) {
        nGZGraphic4::cIDeviceDX *const dev = nGZGraphic4::GetCurrentDeviceCached();
        (void)dev->GetBackBuffer(0);
        static constexpr float kClearColor[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        dev->Clear(1, kClearColor, 1.0f, 0);
        if (prerenderRemaining > 0) {
            mSGSystem->SetPrerenderFramesLeft(static_cast<uint32_t>(prerenderRemaining - 1));
        }
    } else {
        SceneManagerOf(mSGSystem.Get())->GetViewer()->Render();
    }

    if (mFrameCount == 3) {
        BroadcastTypeOnlyMessage(kMsgFrame3Ready);
    }

    ++mFrameCount;
    As<ifaces::cIGZDrawContext>(mDrawContext)->EndBatch();

    if (mWaitCursorPending) {
        mWaitCursorPending = false;
        static_cast<cITSWinSceneGraph *>(this)->SetCursorAtPriority(0, 100);
    }
    return true;
}

// 0x5bb92e (+0 slot 173): update floor manager water-offset hover point in lot mode.
void cTSWinSceneGraph::UpdateHoverPick()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const stateCtrl = As<ifaces::cITSGameStateController>(globals->GetGameStateController());

    if (!stateCtrl || stateCtrl->GetModeId() != kModeLot || !mSGSystem || mSGSystem->IsCinematicPlaying() ||
        !toolbar || toolbar->PanelMode() == 1) {
        return;
    }

    nTSSG::WaterOffsetPoint hoverPt{-1.0f, -1.0f, 0};
    const bool hit = PickHoverPoint(&hoverPt);
    auto *const floorMgr = static_cast<nTSSG::cIFloorManager *>(mSGSystem->GetFloorManager());
    if (hit) {
        floorMgr->SetWaterOffset(&hoverPt);
    } else {
        floorMgr->ResetWaterOffset();
    }
}

// ============================================================================
// cTSWinSceneGraph: Indicator slots (38..45) & internal cost/dim helpers
// ============================================================================

// 0x5bca0f (+0xf8 slot 38)
void cTSWinSceneGraph::ShowCostIndicator(int32_t amount, uint32_t flags)
{
    mCostIndicator->Show(amount, flags);
}

// 0x5ba74d (+0xf8 slot 39)
void cTSWinSceneGraph::HideCostIndicator() { mCostIndicator->Hide(); }

// 0x5bcb1d (+0xf8 slot 40)
void cTSWinSceneGraph::ShowLengthDimensions(float length) { mDimensionsIndicator->ShowLength(length); }

// 0x5bcb0e (+0xf8 slot 41)
void cTSWinSceneGraph::ShowRectDimensions(int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal)
{
    mDimensionsIndicator->ShowRect(x1, y1, x2, y2, diagonal);
}

// 0x5ba775 (+0xf8 slot 42)
void cTSWinSceneGraph::HideDimensionsIndicator() { mDimensionsIndicator->Hide(); }

// 0x5bce4c (+0xf8 slot 43)
void cTSWinSceneGraph::FloatCostAtScreenPos(int32_t amount, int32_t x, int32_t y)
{
    const int32_t pos[2] = {x, y};
    mCostIndicator->SetStartPos(pos);
    mCostIndicator->Show(-amount, 0);
    mCostIndicator->StartFloat();
}

// 0x5bce03 (+0xf8 slot 44)
void cTSWinSceneGraph::FloatCostAtWorldPos(int32_t amount, const float *worldPos)
{
    int32_t screenPt[2];
    const int32_t *const pos = static_cast<cITSWinSceneGraph *>(this)->WorldToScreen(screenPt, worldPos);
    mCostIndicator->SetStartPos(pos);
    mCostIndicator->Show(-amount, 0);
    mCostIndicator->StartFloat();
}

// 0x5bce92 (+0xf8 slot 45)
void cTSWinSceneGraph::FloatCostAtCursor(int32_t amount)
{
    int32_t pos[2];
    As<ifaces::cIGZWinMgr>(GetWinMgr())->GetCursorPosIn(this, &pos[0], &pos[1]);
    mCostIndicator->SetStartPos(pos);
    mCostIndicator->Show(-amount, 0);
    mCostIndicator->StartFloat();
}

// 0x5bbcdd: spawn a new floating cost indicator at a projected world position.
void cTSWinSceneGraph::SpawnFloatingCostAtWorldPos(int32_t amount, const float *worldPos)
{
    cRZAutoRefCount<cTSSceneCostIndicator> ind;
    ind.Assign(new cTSSceneCostIndicator());
    mFloatingCosts.push_back(ind);
    ind->Init(this);

    int32_t screenPt[2];
    const int32_t *const pos = static_cast<cITSWinSceneGraph *>(this)->WorldToScreen(screenPt, worldPos);
    ind->SetStartPos(pos);
    ind->Show(-amount, 0);
    ind->StartFloat();
}

// 0x5bbd93: spawn a new floating cost indicator at the cursor position.
// ORIGINAL-BUG: original 0x5bbd93 omits Init(this) on this path, leaving mBitmapWin null when Show() calls
// SetOpacity()/ShowWindow() (which dereference mBitmapWin). Matched here for original parity.
void cTSWinSceneGraph::SpawnFloatingCostAtCursor(int32_t amount)
{
    int32_t pos[2];
    As<ifaces::cIGZWinMgr>(GetWinMgr())->GetCursorPosIn(this, &pos[0], &pos[1]);

    cRZAutoRefCount<cTSSceneCostIndicator> ind;
    ind.Assign(new cTSSceneCostIndicator());
    mFloatingCosts.push_back(ind);
    ind->SetStartPos(pos);
    ind->Show(-amount, 0);
    ind->StartFloat();
}

// 0x5bd298: update main cost indicator and tick/prune all active floating cost indicators.
void cTSWinSceneGraph::TickCostIndicators(float dtSec)
{
    mCostIndicator->Update(dtSec);
    for (auto it = mFloatingCosts.begin(); it != mFloatingCosts.end();) {
        if ((*it)->IsFinished()) {
            (*it)->Detach();
            it = mFloatingCosts.erase(it);
        } else {
            (*it)->Update(dtSec);
            ++it;
        }
    }
}

// 0x5bd3c4: update dimensions indicator.
void cTSWinSceneGraph::TickDimensionsIndicator(float /*dtSec*/) { mDimensionsIndicator->Update(); }

// ============================================================================
// cTSWinSceneGraph: Projection & Debug Ray slots (16, 21, 22)
// ============================================================================

// 0x5bcbcb (+0xf8 slot 16): build a segment-box geometry node for the picking ray and attach to root scene node.
void cTSWinSceneGraph::DrawDebugPickingRay(int32_t x, int32_t y)
{
    AddOffset(&x, &y);

    nGZSceneGraph::cIViewerRefNode *const viewer = SceneManagerOf(mSGSystem.Get())->GetViewer();
    nGZSceneGraph::cRigidTransform viewXform{};
    const nGZSceneGraph::cRigidTransform *const view = viewer->GetView(&viewXform, 0);
    const float origin[3] = {view->Translation()[0], view->Translation()[1], view->Translation()[2]};

    const float screenPt[3] = {static_cast<float>(x), static_cast<float>(y), 1.0f};
    float farTmp[3];
    const float *const farRaw = viewer->ScreenToWorld(farTmp, screenPt, 0);
    const float farPt[3] = {farRaw[0], farRaw[1], farRaw[2]};

    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> shapeRef;
    GZCOM()->GetClassObject(kShapeRefNodeClassId, nGZSceneGraph::cIShapeRefNode::kIid, shapeRef.AsPPVoid());

    cRZAutoRefCount<nGZSceneGraph::cIShape> shape;
    GZCOM()->GetClassObject(kShapeClassId, nGZSceneGraph::cIShape::kIid, shape.AsPPVoid());

    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> geom;
    {
        nGZSceneGraph::cIGeometryNode *rawGeom = nullptr;
        nGZSceneGraph::MakeSegmentBoxMesh(&rawGeom, origin, farPt, 0.01f);
        geom.Assign(rawGeom);
        if (rawGeom) rawGeom->Release();
    }

    shape->AddPart(geom.Get(), 0);
    shape->BindMaterial("DebugPickingRayMaterial", "subset0");
    shapeRef->SetFlag(0x14, true);
    shapeRef->AddShape(shape.Get());
    static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode()->AddChild(shapeRef.Get());
}

// 0x5bb9f9 (+0xf8 slot 21): build world-space picking ray starting on the near clip plane through screen (x, y).
nGZCompGeom::Ray3 *cTSWinSceneGraph::ScreenToWorldRay(nGZCompGeom::Ray3 *outRay, int32_t x, int32_t y)
{
    AddOffset(&x, &y);

    nGZSceneGraph::cIViewerRefNode *const viewer = SceneManagerOf(mSGSystem.Get())->GetViewer();
    nGZSceneGraph::cRigidTransform viewXform{};
    const nGZSceneGraph::cRigidTransform *const view = viewer->GetView(&viewXform, 0);
    const float originX = view->Translation()[0];
    const float originY = view->Translation()[1];
    const float originZ = view->Translation()[2];

    const float screenPt[3] = {static_cast<float>(x), static_cast<float>(y), 1.0f};
    float farTmp[3];
    const float *const farRaw = viewer->ScreenToWorld(farTmp, screenPt, 0);
    const float farX = farRaw[0];
    const float farY = farRaw[1];
    const float farZ = farRaw[2];

    const float nearDist = viewer->GetEntry(0)->mNear;
    const float dx = farX - originX;
    const float dy = farY - originY;
    const float dz = farZ - originZ;
    const float invLen = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy + dz * dz)));
    const float dirX = dx * invLen;
    const float dirY = dy * invLen;
    const float dirZ = dz * invLen;

    outRay->origin.x = originX + dirX * nearDist;
    outRay->origin.y = originY + dirY * nearDist;
    outRay->origin.z = originZ + dirZ * nearDist;
    outRay->direction.x = dirX;
    outRay->direction.y = dirY;
    outRay->direction.z = dirZ;
    return outRay;
}

// 0x5bd6b6 (+0xf8 slot 22): project worldPos to window-local pixel coordinates.
int32_t *cTSWinSceneGraph::WorldToScreen(int32_t *outPt, const float *worldPos)
{
    float screenPos[3];
    SceneManagerOf(mSGSystem.Get())->GetViewer()->WorldToScreen(screenPos, worldPos, 0);
    int32_t x = static_cast<int32_t>(screenPos[0]);
    int32_t y = static_cast<int32_t>(screenPos[1]);
    ScreenToWindow(&x, &y);
    outPt[0] = x;
    outPt[1] = y;
    return outPt;
}

// ============================================================================
// cTSWinSceneGraph: 3D Picking slots (23..34) & internal picking helpers
// ============================================================================

// 0x5bb117 (+0xf8 slot 23): pick nearest scene object along ray, stepping through transparent/unsupported floors.
nTSSG::cIObject *cTSWinSceneGraph::PickObject(int32_t x, int32_t y, bool allowStructureNear, float *outPoint,
                                              float *outHitDist)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    cRZAutoRefCount<nGZSceneGraph::cINearerIntersectionQueryStrategy> strategy;
    strategy.Assign(QueryStrategyManagerOf(mSGSystem.Get())->GetNearer400());

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nTSWorld::cIWorldDB *const worldDB = worldsvc::GetWorldDB();
    void *const objTable = TSGlobals()->GetObjectTable();

    float totalDist = 0.0f;
    bool hitFlag13 = false;
    float t = std::numeric_limits<float>::max();

    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, strategy.Get()));

    while (hitNode) {
        totalDist += t;
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(t);

        nGZSceneGraph::NodeInterfaceRef ref{nullptr};
        ref.AssignNearestOfKind(hitNode.Get(), nTSSG::cIObject::kIid);
        auto *const obj = static_cast<nTSSG::cIObject *>(ref.pointer);
        if (obj) static_cast<cIEdithObjectAggregate *>(obj)->Release();

        if (obj) {
            if (outPoint) {
                outPoint[0] = hitPos.x;
                outPoint[1] = hitPos.y;
                outPoint[2] = hitPos.z;
            }
            if (outHitDist) *outHitDist = totalDist;
            return obj;
        }

        if (hitFlag13) break;

        if (hitNode->TestFlag(0x12)) {
            int32_t hitBits[3];
            std::memcpy(hitBits, &hitPos, sizeof(hitBits));
            nTSWorld::WorldPoint worldPt{};
            worldmath::WithTileValue(reinterpret_cast<int32_t *>(&worldPt), hitBits);

            if (worldstructure::IsPositionSupported(&worldPt, allowStructureNear, false, false)) {
                if (SceneManagerOf(mSGSystem.Get())->FrameFlag(worldPt.level) != 0) break;
            }

            if (worldPt.level == 0 && worldDB->IsInWorldPoint(&worldPt)) {
                nTSSG::cIObject *tileObj = nullptr;
                if (FindTileObjectAtPoint(&worldPt, worldDB, objTable, &tileObj)) {
                    if (outPoint) {
                        outPoint[0] = hitPos.x;
                        outPoint[1] = hitPos.y;
                        outPoint[2] = hitPos.z;
                    }
                    if (outHitDist) *outHitDist = totalDist;
                    // ORIGINAL-BUG: FindTileObjectAtPoint (0x5bb46c) returns a counted FindModelInterface pointer in
                    // tileObj, and original 0x5bb117 returns it directly without releasing that ref (unlike the direct
                    // AssignNearestOfKind path above, which releases its temporary ref before returning a borrowed ptr).
                    return tileObj;
                }
            }
        } else if (hitNode->TestFlag(0x13)) {
            hitFlag13 = true;
        } else if (hitNode->TestFlag(0x19)) {
            break;
        }

        totalDist += 0.001f;
        const nGZCompGeom::Vec3 nextOrigin = ray.PointAt(t + 0.001f);
        const nGZCompGeom::Vec3 dir = ray.GetDirection();
        nGZCompGeom::cRay3 nextRay(nGZCompGeom::Ray3{nextOrigin, dir});
        ray.Assign(nextRay);

        t = std::numeric_limits<float>::max();
        hitNode.Assign(CastSceneRay(root, &ray, &t, strategy.Get()));
    }

    return nullptr;
}

// 0x5b8a24 (+0xf8 slot 24): cast ray against scene with Nearer400 strategy, write hit position, return hit node.
nGZSceneGraph::cICompositionTreeNode *cTSWinSceneGraph::PickPoint(int32_t x, int32_t y, float *outPoint)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    nGZSceneGraph::cINearerIntersectionQueryStrategy *const strategy =
        QueryStrategyManagerOf(mSGSystem.Get())->GetNearer400();
    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());

    float t = std::numeric_limits<float>::max();
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, strategy));

    if (hitNode && outPoint) {
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(t);
        outPoint[0] = hitPos.x;
        outPoint[1] = hitPos.y;
        outPoint[2] = hitPos.z;
    }

    return hitNode.Get();
}

// 0x5ba299: multi-pass floor/terrain raycast with support/visibility/level/deck filtering.
bool cTSWinSceneGraph::PickFloorHelper(int32_t x, int32_t y, bool useIsPositionSupported, bool allowStructure,
                                       bool skipVisibility, bool filterLevel, bool checkDeckBelow,
                                       int32_t targetLevel, bool includeUnderground,
                                       nTSWorld::WorldPoint *outPoint, float *outHitDist)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    cRZAutoRefCount<nGZSceneGraph::cINearerIntersectionQueryStrategy> strategy;
    strategy.Assign(QueryStrategyManagerOf(mSGSystem.Get())->GetNearer440000());

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nTSWorld::cIWorldDB *const worldDB = worldsvc::GetWorldDB();

    float totalDist = 0.0f;
    float t = std::numeric_limits<float>::max();
    const int32_t minLevel = includeUnderground ? -1 : 0;

    while (CastSceneRay(root, &ray, &t, strategy.Get()) != nullptr) {
        totalDist += t;
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(t);
        int32_t hitBits[3];
        std::memcpy(hitBits, &hitPos, sizeof(hitBits));
        nTSWorld::WorldPoint worldPt{};
        worldmath::WithTileValue(reinterpret_cast<int32_t *>(&worldPt), hitBits);

        if (worldPt.level < minLevel) break;

        const bool forceVisCheck = (worldPt.level == 0) && includeUnderground;
        bool accepted = false;
        if (!useIsPositionSupported) {
            const bool effSkipVis = (!forceVisCheck) && skipVisibility;
            accepted = worldheights::HasFloorOrStructureAt(&worldPt, allowStructure, effSkipVis, false);
        } else {
            bool underDeckNotPool = false;
            if (checkDeckBelow && worldPt.level == 0) {
                worldmath::TileQuadrant quad{};
                worldmath::PositionToTileQuadrant(&quad, &worldPt.x);
                if (worldheights::IsLevelBelowDeckFoundation(&quad)) {
                    auto *const curvedPool = static_cast<nTSWorld::cIWorldCurvedPool *>(worldDB->GetCurvedPools());
                    if (!curvedPool->FindPoolAt(worldPt.x, worldPt.y, nullptr)) {
                        underDeckNotPool = true;
                    }
                }
            }
            const bool effSkipVis = (!forceVisCheck) && (skipVisibility || underDeckNotPool);
            accepted = worldstructure::IsPositionSupported(&worldPt, allowStructure, effSkipVis, false);
        }

        if (accepted && (!filterLevel || worldPt.level == targetLevel)) {
            if (SceneManagerOf(mSGSystem.Get())->FrameFlag(worldPt.level) != 0) {
                if (outPoint) *outPoint = worldPt;
                if (outHitDist) *outHitDist = totalDist;
                return true;
            }
        }

        const nGZCompGeom::Vec3 nextOrigin = ray.PointAt(t + 0.001f);
        const nGZCompGeom::Vec3 dir = ray.GetDirection();
        nGZCompGeom::cRay3 nextRay(nGZCompGeom::Ray3{nextOrigin, dir});
        ray.Assign(nextRay);
        totalDist += 0.001f;
        t = std::numeric_limits<float>::max();
    }

    return false;
}

// 0x5ba590 (+0xf8 slot 25)
bool cTSWinSceneGraph::PickFloorOrTerrain(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                                          bool checkDeckBelow, bool includeUnderground)
{
    return PickFloorHelper(x, y, true, true, true, false, checkDeckBelow, 0, includeUnderground, outPoint, nullptr);
}

// 0x5ba5bc (+0xf8 slot 26)
bool cTSWinSceneGraph::PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel, nTSWorld::WorldPoint *outPoint,
                                        bool checkDeckBelow)
{
    return PickFloorHelper(x, y, true, true, false, true, checkDeckBelow, targetLevel, targetLevel == -1, outPoint,
                           nullptr);
}

// 0x5b87af (+0xf8 slot 27): pick nearest visible ceiling above camera Z.
bool cTSWinSceneGraph::PickCeiling(int32_t x, int32_t y, bool allowStructure, bool skipVisibility,
                                   bool filterLevel, int32_t targetLevel, nTSWorld::WorldPoint *outPoint,
                                   float *outHitDist)
{
    nGZSceneGraph::cIViewerRefNode *const viewer = SceneManagerOf(mSGSystem.Get())->GetViewer();
    nGZSceneGraph::cRigidTransform viewXform{};
    const nGZSceneGraph::cRigidTransform *const view = viewer->GetView(&viewXform, 0);
    const float camZ = view->Translation()[2];

    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    cRZAutoRefCount<nGZSceneGraph::cINearerIntersectionQueryStrategy> strategy;
    strategy.Assign(QueryStrategyManagerOf(mSGSystem.Get())->GetNearer20000000());

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    (void)worldsvc::GetWorldDB();

    float totalDist = 0.0f;
    float t = std::numeric_limits<float>::max();

    while (CastSceneRay(root, &ray, &t, strategy.Get()) != nullptr) {
        totalDist += t;
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(t);
        if (hitPos.z < camZ) return false;

        int32_t hitBits[3];
        std::memcpy(hitBits, &hitPos, sizeof(hitBits));
        nTSWorld::WorldPoint worldPt{};
        worldmath::WithTileValue(reinterpret_cast<int32_t *>(&worldPt), hitBits);

        if (worldPt.level < 1) break;

        if (worldheights::HasFloorOrStructureAt(&worldPt, allowStructure, skipVisibility, false) &&
            (!filterLevel || worldPt.level == targetLevel)) {
            if (worldPt.level > SceneManagerOf(mSGSystem.Get())->FirstFrame() &&
                SceneManagerOf(mSGSystem.Get())->FrameFlag(worldPt.level - 1) != 0) {
                if (outPoint) *outPoint = worldPt;
                if (outHitDist) *outHitDist = totalDist;
                return true;
            }
        }

        const nGZCompGeom::Vec3 nextOrigin = ray.PointAt(t + 0.001f);
        const nGZCompGeom::Vec3 dir = ray.GetDirection();
        nGZCompGeom::cRay3 nextRay(nGZCompGeom::Ray3{nextOrigin, dir});
        ray.Assign(nextRay);
        totalDist += 0.001f;
        t = std::numeric_limits<float>::max();
    }

    return false;
}

// 0x5baf58: raycast wall geometry (Nearer80000), optionally stepping 0.001 past the first hit for a second distance.
bool cTSWinSceneGraph::PickWallRay(int32_t x, int32_t y, float *outHitPos, float *outHitDist1, float *outHitDist2)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nTSSG::cIQueryStrategyManager *const qsm = QueryStrategyManagerOf(mSGSystem.Get());

    float t = std::numeric_limits<float>::max();
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, qsm->GetNearer80000()));
    if (!hitNode) return false;

    if (outHitPos) {
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(t);
        outHitPos[0] = hitPos.x;
        outHitPos[1] = hitPos.y;
        outHitPos[2] = hitPos.z;
    }
    if (outHitDist1) *outHitDist1 = t;

    if (outHitDist2) {
        const nGZCompGeom::Vec3 nextOrigin = ray.PointAt(t + 0.001f);
        const nGZCompGeom::Vec3 dir = ray.GetDirection();
        nGZCompGeom::cRay3 nextRay(nGZCompGeom::Ray3{nextOrigin, dir});
        ray.Assign(nextRay);

        float t2 = std::numeric_limits<float>::max();
        hitNode.Assign(CastSceneRay(root, &ray, &t2, qsm->GetNearer80000()));
        if (hitNode) {
            *outHitDist2 = t + 0.001f + t2;
        }
    }
    return true;
}

// 0x5b8b7f: raycast curved pool wall (Any80000) and read cICurvedPoolWall extension segment.
bool cTSWinSceneGraph::PickCurvedPool(int32_t x, int32_t y, nTSSG::WallSegment *outSeg)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nGZSceneGraph::cINearerIntersectionQueryStrategy *const strategy =
        QueryStrategyManagerOf(mSGSystem.Get())->GetAny80000();

    float t = std::numeric_limits<float>::max();
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, strategy));
    if (!hitNode) return false;

    cRZAutoRefCount<nTSSG::cICurvedPoolWall> wallExt;
    if (!hitNode->FindExtension(nTSSG::cICurvedPoolWall::kIid, wallExt.AsPPVoid(), nullptr)) return false;

    wallExt->GetWall(outSeg);
    return true;
}

// 0x5bd467: pick wall segment, comparing against floor depth (with 32-ULP tolerance), curved pool walls, and fences.
bool cTSWinSceneGraph::PickWallHelper(int32_t x, int32_t y, nTSSG::WallSegment *outSeg, float *outHitDist1,
                                      float *outHitDist2, uint32_t *outWallId)
{
    nTSWorld::WorldPoint floorPt{};
    floorPt.level = 0;
    float floorT = 0.0f;
    const bool hitFloor = PickFloorHelper(x, y, true, false, true, false, true, 0, false, &floorPt, &floorT);

    float wallHitPos[3];
    float wallT = 0.0f;
    const bool hitWall = PickWallRay(x, y, wallHitPos, &wallT, outHitDist2);

    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
    if (!hitWall) return false;

    bool foundSeg = false;
    if (hitFloor) {
        foundSeg = worldwalls::NearestWallSegmentOnGround(wallHitPos, &outSeg->from.x);
        bool bypassDepthCheck = false;
        if (foundSeg && outSeg->from.level == -1 && floorPt.level <= 0) {
            worldstructure::WallSegment poolSeg{};
            poolSeg.Unset();
            if (PickCurvedPool(x, y, reinterpret_cast<nTSSG::WallSegment *>(&poolSeg))) {
                std::memcpy(outSeg, &poolSeg, sizeof(*outSeg));
            }
            worldmath::TileQuadrant quad{};
            worldrect::SegmentToQuadrants(&quad, &outSeg->from.x);
            if (worldheights::IsDeckFoundationTile(&quad)) {
                bypassDepthCheck = true;
            }
        }
        if (!bypassDepthCheck && !(floorT > wallT) && !FloatWithin32Ulps(wallT, floorT)) {
            return false;
        }
        if (outHitDist1) *outHitDist1 = wallT;
        if (!foundSeg) return false;
    } else {
        if (outHitDist1) *outHitDist1 = wallT;
        foundSeg = worldwalls::NearestWallSegmentOnGround(wallHitPos, &outSeg->from.x);
        if (!foundSeg) return false;
    }

    const auto *const wsSeg = reinterpret_cast<const worldstructure::WallSegment *>(outSeg);
    *outWallId = partitions->GetWallId(wsSeg);
    if (worldcatalog::IsKind3(outWallId) && partitions->HasFenceSegment(wsSeg)) {
        const auto *const segOrigin = reinterpret_cast<const nTSWorld::WorldPoint *>(&outSeg->from);
        const float relZ = static_cast<float>(static_cast<double>(wallHitPos[2]) -
                                              worldheights::GroundHeightAt(segOrigin));
        if (relZ < 0.75f) {
            *outWallId = kFenceWallId;
        }
    }
    return true;
}

// 0x5bd694 (+0xf8 slot 28)
bool cTSWinSceneGraph::PickWall(int32_t x, int32_t y, nTSSG::WallSegment *outSeg, uint32_t *outWallId)
{
    return PickWallHelper(x, y, outSeg, nullptr, nullptr, outWallId);
}

// 0x5b9665: raycast fence geometry (Any800000) and extract cIFenceDataExtension segment and hit distance.
bool cTSWinSceneGraph::PickFenceHelper(int32_t x, int32_t y, nTSSG::FloorEdge *outEdge, float *outHitDist)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nGZSceneGraph::cINearerIntersectionQueryStrategy *const strategy =
        QueryStrategyManagerOf(mSGSystem.Get())->GetAny800000();

    float t = std::numeric_limits<float>::max();
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, strategy));
    if (!hitNode) return false;

    cRZAutoRefCount<nTSSG::cIFenceDataExtension> fenceExt;
    if (!hitNode->FindExtension(nTSSG::cIFenceDataExtension::kIid, fenceExt.AsPPVoid(), nullptr)) return false;

    fenceExt->GetData(outEdge);
    // ORIGINAL-BUG: original 0x5b9738 dereferences outHitDist unconditionally even though PickFence (0x5b978a) passes
    // nullptr; guard here to prevent null-pointer crash on hit.
    if (outHitDist) *outHitDist = t;
    return true;
}

// 0x5b978a (+0xf8 slot 29)
bool cTSWinSceneGraph::PickFence(int32_t x, int32_t y, nTSSG::FloorEdge *outEdge)
{
    return PickFenceHelper(x, y, outEdge, nullptr);
}

// 0x5b8652: raycast awning geometry (Any10000000) and extract cIAwningDataExtension tile and hit distance.
bool cTSWinSceneGraph::PickAwningHelper(int32_t x, int32_t y, worlditer::TileCoord *outTile, float *outHitDist)
{
    nGZCompGeom::Ray3 rayData{};
    static_cast<cITSWinSceneGraph *>(this)->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(
        static_cast<cITSWinSceneGraph *>(this)->GetRootSceneNode());
    nGZSceneGraph::cINearerIntersectionQueryStrategy *const strategy =
        QueryStrategyManagerOf(mSGSystem.Get())->GetAny10000000();

    float t = std::numeric_limits<float>::max();
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &t, strategy));
    if (!hitNode) return false;

    cRZAutoRefCount<nTSSG::cIAwningDataExtension> awningExt;
    if (!hitNode->FindExtension(nTSSG::cIAwningDataExtension::kIid, awningExt.AsPPVoid(), nullptr)) return false;

    awningExt->GetData(outTile);
    // ORIGINAL-BUG: original 0x5b8725 dereferences outHitDist unconditionally even though PickAwning (0x5b8777) passes
    // nullptr; guard here to prevent null-pointer crash on hit.
    if (outHitDist) *outHitDist = t;
    return true;
}

// 0x5b8777 (+0xf8 slot 30)
bool cTSWinSceneGraph::PickAwning(int32_t x, int32_t y, worlditer::TileCoord *outTile)
{
    return PickAwningHelper(x, y, outTile, nullptr);
}

// 0x5b97a6 (+0xf8 slot 31): pick nearer of floor (1) or ceiling (2), or 0 if neither hit.
uint32_t cTSWinSceneGraph::PickFloorOrCeiling(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint)
{
    nTSWorld::WorldPoint floorPt{-1.0f, -1.0f, 0};
    float floorT = 0.0f;
    const bool hitFloor = PickFloorHelper(x, y, true, true, true, false, true, 0, true, &floorPt, &floorT);

    nTSWorld::WorldPoint ceilPt{-1.0f, -1.0f, 0};
    float ceilT = 0.0f;
    const bool hitCeil =
        static_cast<cITSWinSceneGraph *>(this)->PickCeiling(x, y, true, true, false, 0, &ceilPt, &ceilT);

    if (!hitFloor) {
        if (!hitCeil) return 0;
        *outPoint = ceilPt;
        return 2;
    }

    if (!hitCeil || floorT < ceilT) {
        *outPoint = floorPt;
        return 1;
    }

    *outPoint = ceilPt;
    return 2;
}

// 0x5ba5f2: pick nearer of floor or wall, converting wall hit to WithLevelOfGround.
bool cTSWinSceneGraph::PickSurfaceOrWallHelper(int32_t x, int32_t y, bool skipVisibility,
                                               nTSWorld::WorldPoint *outPoint)
{
    nTSWorld::WorldPoint floorPt{-1.0f, -1.0f, 0};
    float floorT = 0.0f;
    const bool hitFloor =
        PickFloorHelper(x, y, true, false, skipVisibility, false, true, 0, false, &floorPt, &floorT);

    float wallHitPos[3];
    float wallT = 0.0f;
    float wallT2 = 0.0f;
    const bool hitWall = PickWallRay(x, y, wallHitPos, &wallT, &wallT2);

    if (!outPoint) {
        return hitFloor || hitWall;
    }

    if (!hitFloor) {
        if (!hitWall) return false;
        nTSWorld::WorldPoint groundPt{};
        *outPoint = *worldheights::WithLevelOfGround(&groundPt, wallHitPos);
        return true;
    }

    if (!hitWall || floorT <= wallT) {
        *outPoint = floorPt;
        return true;
    }

    nTSWorld::WorldPoint groundPt{};
    *outPoint = *worldheights::WithLevelOfGround(&groundPt, wallHitPos);
    return true;
}

// 0x5ba6a4 (+0xf8 slot 32)
bool cTSWinSceneGraph::PickSurfaceOrWall(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint)
{
    return PickSurfaceOrWallHelper(x, y, false, outPoint);
}

// 0x5bbc15: hover pick helper for UpdateHoverPick.
bool cTSWinSceneGraph::PickHoverPoint(nTSSG::WaterOffsetPoint *outPoint)
{
    const int32_t x = static_cast<int32_t>(mLastMouseMoveMsg[1]);
    const int32_t y = static_cast<int32_t>(mLastMouseMoveMsg[2]);
    auto *const pt = reinterpret_cast<nTSWorld::WorldPoint *>(outPoint);
    if (!mHoverPickIncludesWalls) {
        return PickFloorHelper(x, y, true, true, true, false, false, 0, false, pt, nullptr);
    }
    return PickSurfaceOrWallHelper(x, y, true, pt);
}

// 0x5bb5a6 (+0xf8 slot 33): 6-way picking tournament among floor(1), ceiling(2), wall(3), object(4), fence(5), awning(6).
uint32_t cTSWinSceneGraph::PickElement(int32_t x, int32_t y, nTSWorld::WorldPoint *outPoint,
                                       nTSSG::WallSegment *outSegment, worlditer::TileCoord *outAwningTile,
                                       nTSSG::cIObject **outObject, uint32_t *outWallId, float *outHitDist)
{
    nTSWorld::WorldPoint floorPt{-1.0f, -1.0f, 0};
    float floorT = 0.0f;
    bool hitFloor = PickFloorHelper(x, y, false, false, false, false, false, 0, true, &floorPt, &floorT);

    nTSWorld::WorldPoint ceilPt{-1.0f, -1.0f, 0};
    float ceilT = 0.0f;
    bool hitCeil = static_cast<cITSWinSceneGraph *>(this)->PickCeiling(x, y, false, false, false, 0, &ceilPt, &ceilT);

    worldstructure::WallSegment wallSeg{};
    wallSeg.Unset();
    float wallT1 = 0.0f;
    float wallT2 = 0.0f;
    bool hitWall = PickWallHelper(x, y, reinterpret_cast<nTSSG::WallSegment *>(&wallSeg), &wallT1, &wallT2, outWallId);

    float objT = 0.0f;
    VirtualBaseRef<nTSSG::cIObject, cIEdithObjectAggregate> obj(
        static_cast<cITSWinSceneGraph *>(this)->PickObject(x, y, false, nullptr, &objT));
    bool hitObj = (obj.Get() != nullptr);

    worldstructure::WallSegment fenceSeg{};
    fenceSeg.Unset();
    float fenceT = 0.0f;
    bool hitFence = PickFenceHelper(x, y, reinterpret_cast<nTSSG::FloorEdge *>(&fenceSeg), &fenceT);

    worlditer::TileCoord awningTile{-1, -1, 0};
    float awningT = 0.0f;
    bool hitAwning = PickAwningHelper(x, y, &awningTile, &awningT);

    // 1. Wall vs Fence
    if (hitWall && hitFence) {
        if (fenceT <= wallT1) {
            hitWall = false;
        } else {
            hitFence = false;
        }
    }

    // 2. Floor vs Fence / Wall
    if (hitFloor) {
        if (hitFence) {
            if (floorT <= fenceT) {
                hitFence = false;
            } else {
                hitFloor = false;
            }
        }
        if (hitFloor && hitWall) {
            if (wallT1 < floorT) {
                hitFloor = false;
            } else {
                hitWall = false;
            }
        }
    }

    // 3. Object vs Floor / Wall / Fence (Object always beats Fence)
    if (hitObj) {
        if (hitFloor) {
            if (objT < floorT) {
                hitFloor = false;
            } else {
                hitObj = false;
            }
        }
        if (hitObj) {
            if (hitWall) {
                if (wallT2 <= objT) {
                    hitObj = false;
                } else {
                    hitWall = false;
                }
            }
            if (hitObj && hitFence) {
                hitFence = false;
            }
        }
    }

    // 4. Awning vs remaining candidates and Ceiling
    if (hitAwning) {
        if (hitWall) {
            if (!(awningT <= wallT1)) hitAwning = false;
        } else if (hitObj) {
            if (!(awningT <= objT)) hitAwning = false;
        } else if (hitFence) {
            if (!(awningT <= fenceT)) hitAwning = false;
        } else if (hitFloor && floorT < awningT) {
            hitAwning = false;
        }

        if ((!hitCeil || awningT <= ceilT) && hitAwning) {
            if (outAwningTile) {
                *outAwningTile = awningTile;
                // ORIGINAL-BUG: original 0x5bb5a6 guards the primary out-pointer on all 6 winner branches below but
                // dereferences outHitDist unconditionally when that primary out-pointer is non-null.
                *outHitDist = awningT;
            }
            return 6;
        }
    }

    // 5. Ceiling vs remaining candidates
    if (hitCeil) {
        if (hitWall) {
            if (!(ceilT <= wallT1)) hitCeil = false;
        } else if (hitObj) {
            if (!(ceilT <= objT)) hitCeil = false;
        } else if (hitFence) {
            if (!(ceilT <= fenceT)) hitCeil = false;
        } else if (hitFloor && !(ceilT <= floorT)) {
            hitCeil = false;
        }
        if (hitCeil) {
            if (outPoint) {
                *outPoint = ceilPt;
                *outHitDist = ceilT;
            }
            return 2;
        }
    }

    if (hitWall) {
        if (outSegment) {
            const float bestWallT = (wallT2 <= wallT1) ? wallT2 : wallT1;
            std::memcpy(outSegment, &wallSeg, sizeof(*outSegment));
            *outHitDist = bestWallT;
        }
        return 3;
    }
    if (hitFloor) {
        if (outPoint) {
            *outPoint = floorPt;
            *outHitDist = floorT;
        }
        return 1;
    }
    if (hitObj) {
        if (outObject) {
            *outObject = obj.Get();
            *outHitDist = objT;
        }
        return 4;
    }
    if (hitFence) {
        if (outSegment) {
            std::memcpy(outSegment, &fenceSeg, sizeof(*outSegment));
            *outHitDist = fenceT;
        }
        return 5;
    }
    return 0;
}

// 0x5bc306 (+0xf8 slot 34): pick roof under (x, y), returning roof id or -1 on miss.
int32_t cTSWinSceneGraph::PickRoof(int32_t x, int32_t y, float *outPoint, float *outHitDist)
{
    auto *const toolbar = static_cast<cITSMainToolbarWinSceneGraph *>(GetCachedSingletonB());
    cRZAutoRefCount<cIGZUnknown> winUnknown;
    winUnknown.Assign(toolbar->GetSceneGraphWindow());

    cRZAutoRefCount<cITSWinSceneGraph> winSG;
    if (!winUnknown->QueryInterface(cITSWinSceneGraph::kIid, winSG.AsPPVoid())) {
        return -1;
    }

    nGZCompGeom::Ray3 rayData{};
    winSG->ScreenToWorldRay(&rayData, x, y);
    nGZCompGeom::cRay3 ray(rayData);

    float floorT = std::numeric_limits<float>::max();
    PickFloorHelper(x, y, true, false, false, false, false, 0, false, nullptr, &floorT);

    auto *const sg = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    nTSSG::cIQueryStrategyManager *const qsm = QueryStrategyManagerOf(sg);

    float roofT = std::numeric_limits<float>::max();
    auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(winSG->GetRootSceneNode());
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hitNode;
    hitNode.Assign(CastSceneRay(root, &ray, &roofT, qsm->GetNearer1000000()));

    if (hitNode && outPoint && roofT < floorT) {
        const nGZCompGeom::Vec3 hitPos = ray.PointAt(roofT);
        outPoint[0] = hitPos.x;
        outPoint[1] = hitPos.y;
        outPoint[2] = hitPos.z;

        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> shapeRef;
        if (hitNode->QueryInterface(nGZSceneGraph::cIShapeRefNode::kIid, shapeRef.AsPPVoid())) {
            const nGZSceneGraph::cShapeRange shapes = shapeRef->GetShapes();
            for (nGZSceneGraph::cIShape **it = shapes.mFirst; it != shapes.mEnd; ++it) {
                float shapeT = std::numeric_limits<float>::max();
                const nGZSceneGraph::cRigidTransform worldXform = shapeRef->GetWorldTransform();

                nGZCompGeom::FrameMath affine{};
                affine.mFlags = 1;
                affine.mOffset[0] = worldXform.Translation()[0];
                affine.mOffset[1] = worldXform.Translation()[1];
                affine.mOffset[2] = worldXform.Translation()[2];
                affine.SetRotation(worldXform.Rotation());

                nGZSceneGraph::cShapeLodInfo lodInfo{};
                (*it)->GetRenderInfo(&lodInfo);
                if (lodInfo.mPartBounds != nullptr && lodInfo.mPartBounds[0] != nullptr &&
                    ray.FirstHitBoundIn(&shapeT, lodInfo.mPartBounds[0], &affine)) {
                    if (FloatWithin32Ulps(shapeT, roofT)) {
                        if (outHitDist) *outHitDist = roofT;
                        auto *const sg2 = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
                        auto *const roofMgr = static_cast<nTSSG::cIRoofManager *>(sg2->GetRoofManager());
                        auto *const partGeom =
                            static_cast<nGZSceneGraph::cIGeometryNode *>((*it)->FirstPartObject());
                        return roofMgr->FindRoofId(partGeom);
                    }
                }
            }
        }
    }

    return -1;
}
