// cTSMainToolbar (src/ui/cTSMainToolbar.h): making it, and what it does as a system service and as a saved resource.
#include "ui/cTSMainToolbar.h"

#include "gz/LoadUIScript.h" // ApplyScriptConditions
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZMessageServer.h"
#include "gz/cGZWinMgrW32.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "ts/cTSPersistSystem.h" // CachedFrameworkService
#include "ts/cTSProductInfo.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSMainToolbarEventSink.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIMode.h"
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcPIP.h"
#include "ui/cTSWinSceneGraph.h"

#include <iterator>
#include <new>

using namespace toolbar;

namespace {

// The messages of DoMessage (cTSMainToolbarMessages.size.cpp).
constexpr uint32_t kMessageIds[] = {
    0x62ba7b44, 0xd1,       0x0dd96f8f, 0xd2,       0xc0,       0xb7,       0x98,       0x86,       0x96,
    0x93,       0xb5,       0x4b46aebf, 0xcbccdece, 0xac646794, 0xd5,       0xcc,       0xde,       0xe3,
    0x4cb22952, 0x6ca29b2d, 0x6ca29b13, 0x4ca29b60, 0x6ca29b91, 0x0ca297f4, 0x6ca297fc, 0x0ccf2ce5, 0xed5059d3,
    0x4d6543b0, 0x6da7796c, 0x8e9dce8e, 0x0e9dd622, 0xcdafda21, 0x0dab45a0, 0xdd,       0xd25c46dd, 0xdf,
};

// The old message server's messages: a window opened or closed, and three that only the copy protection answered.
constexpr uint32_t kWindowMessageIds[] = {0x62ba7b42, 0x62ba7b43};
constexpr uint32_t kUnusedMessageIds[] = {0x8ecc276b, 0xaecc2782, 0xcecc27a8};
constexpr uint32_t kStateReadMessage = 0xcecc27a8;

// The message a change of the setting "livePIP" comes as.
constexpr uint32_t kLivePIPMessage = 0x8e00d3c9;
constexpr char kLivePIPSetting[] = "livePIP";

constexpr int32_t kSavedVersion = 3;

// 0x211051: the framework, by a cell of its own.
cIGZFrameWork *Framework()
{
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    return static_cast<cIGZFrameWork *>(framework);
}

} // namespace

// The original also registers a pair of the copy protection's probes here and in Init, which only its DoMessage reads
// (notes/decisions.md, 2026-12-21).
cTSMainToolbar::cTSMainToolbar()
    : rz::cRZSystemService(kServiceId, 0), mMode(kLiveCamera), mLotEntered(false), mUIBridge(nullptr), mPauseCount(0),
      mLevel(0), mView(2), mPanelMode(kNoMode), mRequestedPanelMode(kNoMode), mSeasonView(0), mUnidentified68(2),
      mZoom(4), mPaused(true), mPanel(nullptr), mControlPanel(nullptr), mTickPending(false),
      mPausedWhileInactive(false), mConstrainFloorElevation(true), mTilesLocked(true), mSnapObjectsToGrid(true),
      mUnidentified9F(false), mRotateCameraSims1Mode(false), mLevelViewOverride(false), mGoToObjectEnabled(true),
      mRunsWhileInactive(true), mRunningDialog(false), mUnidentifiedAD(false), mRoofPitch(0.0f),
      mUnidentifiedB4(1), mLivePicturesOn(true), mControlPets(false), mEnteredBuildOrBuy(false),
      mShowXRayCursor(true), mLotTerrainEditEnabled(false), mUnidentified129(false)
{
    mStopwatch.Construct(4); // milliseconds
    mMessageIds.insert(std::begin(kMessageIds), std::end(kMessageIds));
    Snapshot();
}

cTSMainToolbar::~cTSMainToolbar() noexcept = default;

cITSMainToolbar *__cdecl cTSMainToolbar::Create() { return new cTSMainToolbar; }

cTSMainToolbar *__fastcall cTSMainToolbarAdapters::Construct(void *memory, void *) { return ::new (memory) cTSMainToolbar; }

bool cTSMainToolbar::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSMainToolbar::kIID)
        *out = static_cast<cITSMainToolbar *>(this);
    else if (riid == kSerialIid)
        *out = static_cast<cIGZSerializable *>(this);
    else
        return rz::cRZSystemService::QueryInterface(riid, out);
    AddRef();
    return true;
}

uint32_t cTSMainToolbar::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSMainToolbar::Release() { return rz::cRZSystemService::Release(); }

bool cTSMainToolbar::Init()
{
    // The table's entries are the products' names, from 1.
    mGameTitle = TableText(1, cTSProductInfo::RunningProduct() + 1).ToChar();

    cIGZMessageServer *const windowMessages = GetMessageServer();
    for (const uint32_t id : kWindowMessageIds) windowMessages->AddNotification(this, id);
    const SettingsManager settings;
    if (settings) {
        const GZServiceString livePIP(kLivePIPSetting);
        settings->AddNotification(this, kLivePIPMessage, &livePIP, nullptr);
    }
    for (const uint32_t id : kUnusedMessageIds) windowMessages->AddNotification(this, id);
    mMessageIds.AddNotifications(this, nullptr);
    Framework()->AddToTick(this);
    return true;
}

bool cTSMainToolbar::Shutdown()
{
    cIGZMessageServer *const windowMessages = GetMessageServer();
    for (const uint32_t id : kWindowMessageIds) windowMessages->RemoveNotification(this, id);
    for (const uint32_t id : kUnusedMessageIds) windowMessages->RemoveNotification(this, id);
    const SettingsManager settings;
    if (settings) {
        const GZServiceString livePIP(kLivePIPSetting);
        settings->RemoveNotification(this, kLivePIPMessage, &livePIP);
    }
    mMessageIds.RemoveNotifications(this, nullptr);
    delete mPanel;
    mPanel = nullptr;
    mTickObjects.clear();
    return true;
}

bool cTSMainToolbar::OnTick(uint32_t counter)
{
    if (mTickPending) {
        for (auto it = mTickObjects.begin(); it != mTickObjects.end();) {
            const cRZAutoRefCount<cIGZUnknown> window = *it;
            if (static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->IsWindowRegistered(window.Get())) {
                ApplyScriptConditions(window.Get());
                ++it;
            } else {
                it = mTickObjects.erase(it);
            }
        }
        mTickPending = false;
    }
    return rz::cRZSystemService::OnTick(counter);
}

void cTSMainToolbar::Snapshot()
{
    mModified = false;
    mLotChanged = false;
    mInteractionChosen = false;
    mSavedPaused = mPaused;
    mSavedLevel = mLevel;
    mSavedView = mView;
}

bool cTSMainToolbar::Write(ifaces::cIGZOStream *stream)
{
    stream->SetSint32(kSavedVersion);
    stream->SetSint32(mPaused);
    stream->SetSint32(Level());
    stream->SetSint32(View());
    Snapshot();
    return stream->GetError() == 0;
}

bool cTSMainToolbar::Read(ifaces::cIGZIStream *stream)
{
    // DEVIATION(init): 0x6202da leaves these unwritten when the stream ends early.
    int32_t version = 0;
    int32_t value = 0;
    stream->GetSint32(&version);
    stream->GetSint32(&value);
    if (version == 0) {
        mPaused = true;
        stream->GetSint32(&value);
    } else {
        mPaused = value != 0;
    }
    stream->GetSint32(&mLevel);
    stream->GetSint32(&value);
    mView = value;
    if (version == 2) stream->GetSint32(&value); // not kept
    Snapshot();
    cGZMessage message{kStateReadMessage, 0, 0, 0};
    GetMessageServer()->MessagePost(&message, false);
    return stream->GetError() == 0;
}

uint32_t cTSMainToolbar::GetGZCLSID() { return kClassId; }
