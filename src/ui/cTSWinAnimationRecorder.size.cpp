#include "ui/cTSWinAnimationRecorder.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cIGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/QueryInterfaces.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcLotInfoDialog.h" // cITSUIDialogManager

#include <cctype>
#include <cstring>
#include <new>
#include <string>

namespace {

using winrec_detail::cIGZFontSysRecorder;
using winrec_detail::cIGZSndEaRendererRecorder;
using winrec_detail::cIGZWinControlAsWin;
using winrec_detail::cIGZWinTextEditRecorder;
using winrec_detail::cITestingServiceRecorder;

// Framework service ids queried by cTSWinAnimationRecorder.
constexpr uint32_t kSvcViewId = 0xfb6372ee, kSvcViewIid = 0x5b637209;             // 0x18ae10
constexpr uint32_t kSvcUIServiceMgrId = 0x0bd09b0b, kSvcUIServiceMgrIid = 0xebd09b07; // 0x20dd4a
constexpr uint32_t kSvcSndEaId = 0xe99b3207, kSvcSndEaIid = 0x899b182d;           // cIGZSndEaRenderer

// UI dialog / string-table constants.
constexpr uint32_t kStringTableGroup = 0x7fa7dc7c;
constexpr uint32_t kStringTableType = 0x2026960b;
constexpr uint16_t kErrorTable = 0xb5;
constexpr uint16_t kErrorTitleEntry = 1;
constexpr uint16_t kErrorGenericEntry = 2;
constexpr uint16_t kErrorReadbackEntry = 3;
constexpr uint16_t kErrorCodecEntry = 4;
constexpr uint16_t kStatus4Table = 0xa9;
constexpr uint16_t kStatus4Entry = 0x5b;
constexpr uint32_t kDialogFlagsOkCancel = 0x10001;
constexpr uint32_t kDialogFlagsOk = 0x10000;
constexpr uint32_t kDialogResultAccept = 0x5301814a;

// Messages posted/sent by the recorder window.
constexpr uint32_t kMsgStatus4Accept = 0x2df14dae;
constexpr uint32_t kMsgStatus4Data1 = 0xadf14e2d;
constexpr uint32_t kMsgPauseButtonClick = 0xccf2ce5;
constexpr uint32_t kMsgSlowFpsWarn = 0x6da7796c;
constexpr uint32_t kMsgSlowFpsData2 = 0x45;
constexpr uint32_t kMsgRecordingStopped = 0x4d6543b0;

// Option key for movies folder in cTSAppCommonImpl.
constexpr uint32_t kOptionMoviesPath = 0x6bcfce93;

// Border piece window ids laid out by Relayout.
constexpr uint32_t kBorderTop = 0x6c364771;
constexpr uint32_t kBorderTopRight = 0x6c364772;
constexpr uint32_t kBorderLeft = 0x6c364773;
constexpr uint32_t kBorderRight = 0x6c364774;
constexpr uint32_t kBorderBottomLeft = 0x6c364775;
constexpr uint32_t kBorderBottom = 0x6c364776;
constexpr uint32_t kBorderBottomRight = 0x6c364777;

// Window flags used by the recorder window.
constexpr uint32_t kWinFlagVisible = 0x1;
constexpr uint32_t kWinFlag800 = 0x800;
constexpr uint32_t kWinFlag2000 = 0x2000;

// 17 message ids registered on the message server in Activate and unregistered in Teardown.
constexpr uint32_t kRegisteredMessages[] = {
    0xecc08534, 0xecc0851b, 0x2ccf4bf9, 0xebf16aac, 0x2bea2063, 0x2f90ce2e,
    0x0ce5f8d7, 0x4c45e476, 0xec1aac03, 0x6c968570, 0xace5bfbe, 0xcca3d89f,
    0x4ce93d2d, 0x8e0e5752, 0x2d0d20ad, 0x8d0d021c, 0x8d0d022a,
};

// Queries a framework system service into `out` (cleared first), matching 0x18ae10 / 0x20db1f / 0x20dd4a.
void QueryFrameworkService(void **out, uint32_t serviceId, uint32_t iid)
{
    *out = nullptr;
    if (cIGZFrameWork *fw = RZFramework()) {
        fw->GetSystemService(serviceId, iid, out);
    }
}

// A new cRZMessage2Standard (RZMemory); null when the allocation failed.
cRZMessage2Standard *AllocMessage2Standard()
{
    return new cRZMessage2Standard;
}

// Stack-lifetime wrapper for cTSString (calls Destruct on scope exit).
struct ScopedTSString {
    union {
        cTSString value;
    };
    ScopedTSString(uint16_t table, uint16_t entry, uint32_t group, uint32_t resourceType)
    {
        value.Construct(table, entry, group, resourceType);
    }
    ~ScopedTSString() { value.Destruct(); }
    ScopedTSString(const ScopedTSString &) = delete;
    ScopedTSString &operator=(const ScopedTSString &) = delete;
};

// cIGZWin::GetAreaPtr (slot 56, +0xe0): returns pointer to the window's 4-int area rectangle (+0xc8 on cGZWin).
const int32_t *GetWinAreaPtr(void *win)
{
    return static_cast<cGZWin *>(win)->GetAreaPtr();
}

// cIGZWin::GetCaption (slot 89, +0x164): returns pointer to the window's caption cIGZString (+0x60 on cGZWin).
const cIGZString *GetWinCaption(void *win)
{
    return static_cast<cGZWin *>(win)->GetCaption();
}

} // namespace

// ---- cTSWinAnimationRecorder ----

// 0x775645: constructs cGZWin base, initializes member strings/stopwatch/fields, registers the 17 message ids.
cTSWinAnimationRecorder::cTSWinAnimationRecorder()
    : mAnimationDir("Animation"), mString12c("0")
{
    for (uint32_t id : kRegisteredMessages) mMessageIds.insert(id);
}

// 0x77589b: releases mEventReflector and mRecorder, destroys strings/set/mScript in reverse order, then cGZWin dtor.
cTSWinAnimationRecorder::~cTSWinAnimationRecorder() noexcept = default;

// 0x7762b5: cIGZMessageTarget2 (+0xfc) answered directly; everything else forwarded to cGZWin::QueryInterface.
bool cTSWinAnimationRecorder::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == kIidMessageTarget2) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
        AddRef();
        return true;
    }
    return qi::GZWinQueryInterface(this, nullptr, riid, ppv);
}

// 0x5c51e0 -> 0x15e520 (folded): increments the cGZWin reference count at +0xc.
uint32_t cTSWinAnimationRecorder::AddRef() { return cGZWin::AddRef(); }

// 0x5c6ab2 -> 0x932619 (folded): decrements +0xc, deleting through slot 170 when count <= 1.
uint32_t cTSWinAnimationRecorder::Release() { return cGZWin::Release(); }

// 0x776028 (+0xf8 slot 3): returns pointer to mLastMovieFileName (+0x194 = face + 0x9c).
cRZString *cTSWinAnimationRecorder::GetLastMovieFileName() { return &mLastMovieFileName.value; }

// 0x77602f (slot 85): clears visible flag through cGZWin::Hide, then stops recording with warning.
void cTSWinAnimationRecorder::Hide()
{
    cGZWin::Hide();
    StopRecording(true);
}

// 0x776378 (slot 173): sets flag 0x800, brings window to front, sets visible flag via cGZWin::SetVisible, starts recording.
void cTSWinAnimationRecorder::Show()
{
    SetFlag(kWinFlag800, 1);
    BringToFront();
    cGZWin::SetVisible(1);
    StartRecording();
}

// 0x775f38 (slot 155): acquires mouse capture through the window manager; records drag origin on success.
bool cTSWinAnimationRecorder::OnMouseDown(int32_t x, int32_t y, uint32_t)
{
    if (mWinMgr->SetCapture(this)) {
        mDragStartX = x;
        mDragStartY = y;
    }
    return true;
}

// 0x775f5e (slot 159): while captured, moves the window by the delta from the saved drag point.
bool cTSWinAnimationRecorder::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (mWinMgr->GetCapture() == this) {
        const int32_t savedX = mDragStartX;
        const int32_t savedY = mDragStartY;
        MoveBy(x - savedX, y - savedY);
        mDragStartY = savedY;
        mDragStartX = savedX;
    }
    return true;
}

// 0x775fa7 (slot 157): releases mouse capture when held.
bool cTSWinAnimationRecorder::OnMouseUp(int32_t, int32_t, uint32_t)
{
    auto *const winMgr = mWinMgr;
    if (winMgr->GetCapture() == this) {
        winMgr->ReleaseCapture(this);
    }
    return true;
}

// 0x775fc0 (slot 164): captures/updates while active and error-free; hides window once recording exceeds max seconds.
bool cTSWinAnimationRecorder::OnTick(uint32_t)
{
    if (mRecording && !mErrorShown) {
        CaptureAndUpdate();
        if (mRecorder) {
            mFrameCount = mRecorder->FrameIndex();
            const uint32_t fps = mRecorder->FramesPerSecond();
            if ((mFrameCount * 1000u) / fps > mMaxRecordingSeconds * 1000u) {
                Hide();
            }
        }
    }
    return true;
}

// 0x775e4a (slot 165): handles toolbar button clicks (pause/resume, stop, and recording-status message).
bool cTSWinAnimationRecorder::OnCommand(uint32_t cmd, uint32_t id)
{
    if (cmd == kCommandButtonClick) {
        if (id == kControlPauseBtn) {
            if (mRecording) {
                if (void *msgSrv = GetCachedMessageServer()) {
                    cRZAutoRefCount<cIGZUnknown> msg(reinterpret_cast<cIGZUnknown *>(AllocMessage2Standard()));
                    As<ifaces::cIGZMessage2Standard>(msg.Get())->SetType(kMsgPauseButtonClick);
                    As<ifaces::cIGZMessageServer2>(msgSrv)->MessageSend(msg.Get());
                }
            }
        } else if (id == kControlStopBtn) {
            CloseWindow(true);
        } else if ((id == kControlPauseToggleA || id == kControlPauseToggleB) && mRecording) {
            if (!mPaused) PauseRecording();
            else ResumeRecording();
        }
    }
    return true;
}

// 0x7759de: stops recording if active, copies recorder file name into mLastMovieFileName, drops recorder, posts close.
void cTSWinAnimationRecorder::CloseWindow(bool warn)
{
    if (mRecording) StopRecording(warn);
    if (mRecorder) {
        const cIGZString *const fileName = mRecorder->FileName();
        *mLastMovieFileName.value.AsInterface() = *fileName;
    }
    mRecorder.Assign(nullptr);
    // cIGZWin::PostWindowMessage takes uint32_t param1 (Win32 message boundary); pass `this` as uintptr_t.
    PostWindowMessage(GetParent(), 1u, reinterpret_cast<uintptr_t>(this), 0u, 0u);
}

// 0x775a3c (+0xfc slot 3): dispatches cIGZMessage2Standard messages for record/pause toggle, resize, and close ids.
bool cTSWinAnimationRecorder::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZUnknown> stdMsgHolder;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(kIidMessage2Standard, stdMsgHolder.AsPPVoid())) {
        auto *const msg = As<ifaces::cIGZMessage2Standard>(stdMsgHolder.Get());
        const uint32_t type = msg->GetType();
        switch (type) {
        case kMsgCloseWithFlag: {
            bool warn = true;
            if (msg->HasData1()) warn = msg->GetData1() != 0;
            CloseWindow(warn);
            handled = true;
            break;
        }
        case 0x0ce5f8d7:
        case 0x2bea2063:
        case 0x2d0d20ad:
        case 0x2f90ce2e:
        case 0x4c45e476:
        case 0x4ce93d2d:
        case 0x6c968570:
        case 0x8d0d021c:
        case 0x8d0d022a:
        case 0x8e0e5752:
        case 0xace5bfbe:
        case 0xcca3d89f:
        case 0xebf16aac:
        case 0xec1aac03:
            CloseWindow(false);
            handled = true;
            break;
        case kMsgTogglePause:
            if (mRecording) {
                if (!mPaused) PauseRecording();
                else ResumeRecording();
            }
            handled = true;
            break;
        case kMsgToggleRecord:
            if (!mRecording) StartRecording();
            else StopRecording(true);
            handled = true;
            break;
        case kMsgGraphics:
            if (msg->GetData1() == kEventScreenResize) Relayout();
            handled = true;
            break;
        default:
            break;
        }
    }
    return handled;
}

// 0x775bf5: displays the error dialog for the recorder's Status() and marks mErrorShown.
void cTSWinAnimationRecorder::ShowError()
{
    const uint32_t status = mRecorder->Status();
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    ScopedTSString title(kErrorTable, kErrorTitleEntry, kStringTableGroup, kStringTableType);
    if (status == 4) {
        ScopedTSString body(kStatus4Table, kStatus4Entry, kStringTableGroup, kStringTableType);
        const uint32_t result = toolbar->ShowDialog(body.value.AsInterface(), title.value.AsInterface(), kDialogFlagsOkCancel, 0, 0);
        if (result == kDialogResultAccept) {
            cRZAutoRefCount<cIGZUnknown> msg(reinterpret_cast<cIGZUnknown *>(AllocMessage2Standard()));
            auto *const stdMsg = As<ifaces::cIGZMessage2Standard>(msg.Get());
            stdMsg->SetType(kMsgStatus4Accept);
            stdMsg->SetData1(kMsgStatus4Data1);
            As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        }
    } else {
        uint16_t entry = kErrorCodecEntry;
        if (status == 1) entry = kErrorReadbackEntry;
        else if (status != 2) entry = kErrorGenericEntry;
        ScopedTSString body(kErrorTable, entry, kStringTableGroup, kStringTableType);
        toolbar->ShowDialog(body.value.AsInterface(), title.value.AsInterface(), kDialogFlagsOk, 0, 0);
    }
    mErrorShown = true;
}

// 0x775d72: truncates `name` to 128 bytes and keeps only ASCII alphanumeric or whitespace characters.
void cTSWinAnimationRecorder::SanitizeFileName(cRZString *name)
{
    rz::cRZStringMember filtered;
    if (name->mString.size() > 0x80) name->mString.resize(0x80, '\0');
    const int32_t length = static_cast<int32_t>(name->mString.size());
    for (int32_t i = 0; i < length; ++i) {
        const char ch = name->mString[static_cast<size_t>(i)];
        if (ch >= 0 && (std::isalnum(static_cast<unsigned char>(ch)) || std::isspace(static_cast<unsigned char>(ch)))) {
            filtered.value.mString.push_back(ch);
        }
    }
    name->mString.assign(filtered.value.mString);
}

// 0x776277: stops stopwatch, pauses active unpaused recorder, relays out the window.
void cTSWinAnimationRecorder::PauseRecording()
{
    mStopwatch.Stop();
    if (mRecording && !mPaused && mRecorder) {
        mRecorder->Pause();
        mPaused = true;
    }
    Relayout();
}

// 0x7762f9: captures a frame if recording and error-free; shows error & hides on failure; updates readout.
void cTSWinAnimationRecorder::CaptureAndUpdate()
{
    if (mRecording && mRecorder && !mErrorShown) {
        if (!mRecorder->CaptureFrame()) {
            mErrorShown = true;
            ShowError();
            Hide();
        }
        UpdateReadout();
    }
}

// 0x776343: starts stopwatch, resumes paused recorder, relays out the window.
void cTSWinAnimationRecorder::ResumeRecording()
{
    mStopwatch.Start();
    if (mPaused && mRecorder) {
        mRecorder->Resume();
        mPaused = false;
    }
    Relayout();
}

// 0x776042 (slot 4): registers messages, initializes font/script/children/movies path/resize reflector.
bool cTSWinAnimationRecorder::Activate()
{
    if (!cGZWin::IsActivated()) {
        cIGZMessageTarget2 *const msgTarget = static_cast<cIGZMessageTarget2 *>(this);
        mMessageIds.AddNotifications(msgTarget, nullptr);
        GetCachedServiceObjectB();
        cIGZFontSysRecorder *const fontSys = reinterpret_cast<cIGZFontSysRecorder *>(GetCachedFontSysService());
        {
            OwnedInitString fontName("Letter Gothic Std");
            fontSys->CreateFont(&fontName.value, 0, 10, 0, 1);
        }
        ServiceQueryHolder winMgrHolder{};
        winMgrHolder.QueryWithIdsA();
        if (void *mainWin = As<ifaces::cIGZWinMgr>(winMgrHolder.mObject)->GetMainWindow()) {
            (void)GetWinAreaPtr(mainWin);
        }
        cGZWin::Activate();

        LoadUIScript(kScriptId, static_cast<cIGZUnknown *>(static_cast<cGZWin *>(this)), nullptr,
                     reinterpret_cast<cIGZScriptableControlSet **>(mScript.AsPPVoid()), true);
        void *const rootWin = As<ifaces::cIGZScriptableControlSet>(mScript.Get())->GetWindowAt(0);
        As<ifaces::cIGZWin>(rootWin)->BringToFront();

        cRZAutoRefCount<cIGZUnknown> readoutWin;
        if (As<ifaces::cIGZWin>(rootWin)->GetChildInterfaceRecursive(kControlReadout, kIidGZWin,
                                                                     readoutWin.AsPPVoid())) {
            const cIGZString *const caption = GetWinCaption(readoutWin.Get());
            *mReadoutPrefix.value.AsInterface() = *caption;
        }

        cRZAutoRefCount<cIGZUnknown> pauseBtn;
        As<ifaces::cIGZWin>(rootWin)->GetChildInterfaceRecursive(kControlPauseBtn, kIidGZWinBtn, pauseBtn.AsPPVoid());
        // ORIGINAL-BUG: 0x776198 stores raw pointer without AddRef; pauseBtn releases at end of Activate.
        mPauseButton = pauseBtn.Get();

        Relayout();
        SetFlag(kWinFlag800, 1);
        BringToFront();
        appinit::GetAppOptionText(kOptionMoviesPath, &mMoviesPath.value, 1, 0, 0xffffffffu);

        RZAutoRef viewSvc{};
        QueryFrameworkService(&viewSvc.mObject, kSvcViewId, kSvcViewIid);
        if (viewSvc.mObject) {
            cIGZCOM *const com = GZCOM();
            com->GetClassObject(kClsidEventReflector, kIidEventReflector, mEventReflector.AsPPVoid());
            if (mEventReflector) {
                mEventReflector->ReflectRegistered();
                mEventReflector->SetTarget(msgTarget);
                mEventReflector->Reflect(static_cast<nGZEvent::cIAbstractBehavior *>(viewSvc.mObject),
                                         kEventScreenResize);
            }
        }
        viewSvc.ReleaseObject();
        pauseBtn.Assign(nullptr);
        readoutWin.Assign(nullptr);
        reinterpret_cast<ScopedRef *>(&winMgrHolder)->ReleaseObject();
    }
    return true;
}

// 0x7763a2 (slot 5): unregisters messages, stops recording, releases controls/recorder/reflector, tears down cGZWin.
bool cTSWinAnimationRecorder::Teardown()
{
    if (cGZWin::IsActivated()) {
        mScript.Assign(nullptr);
        mPauseButton = nullptr;
        cIGZMessageTarget2 *const msgTarget = static_cast<cIGZMessageTarget2 *>(this);
        mMessageIds.RemoveNotifications(msgTarget, nullptr);
        if (mRecording) StopRecording(true);
        if (mTextEdit) {
            mTextEdit->Release();
            mTextEdit = nullptr;
        }
        if (mControl128) {
            mControl128->Release();
            mControl128 = nullptr;
        }
        if (mPauseButton) {
            mPauseButton->Release();
            mPauseButton = nullptr;
        }
        if (mStopButton) {
            mStopButton->Release();
            mStopButton = nullptr;
        }
        if (mStartButton) {
            mStartButton->Release();
            mStartButton = nullptr;
        }
        if (mControl158) {
            mControl158->Release();
            mControl158 = nullptr;
        }
        mRecorder.Assign(nullptr);
        if (mEventReflector) {
            mEventReflector->Reset();
            mEventReflector.Assign(nullptr);
        }
    }
    return cGZWin::Teardown();
}

// 0x7764a1 (__cdecl): audio tap registered on cIGZSndEaRenderer; feeds audio samples into the active global recorder.
void __cdecl cTSWinAnimationRecorder::AudioCallback(uint32_t, uint32_t count, uint32_t, uint8_t *samples)
{
    if (nTSSG::cIAnimationRecorder *const recorder = ActiveRecorder()) {
        recorder->AddAudio(count, samples);
    }
}

// 0x7764b9: configures recording limits/path, creates and starts cIAnimationRecorder, installs audio tap, restarts clock.
void cTSWinAnimationRecorder::StartRecording()
{
    mPaused = false;
    mErrorShown = false;
    SetFlag(kWinFlag2000, 1);

    ScopedRef uiSvcMgrHolder{};
    QueryFrameworkService(&uiSvcMgrHolder.mObject, kSvcUIServiceMgrId, kSvcUIServiceMgrIid);
    if (uiSvcMgrHolder.mObject) {
        if (cIGZUnknown *const dlgMgr = static_cast<cITSUIServiceManager *>(uiSvcMgrHolder.mObject)->GetService2()) {
            if (auto *const lotDlg = static_cast<cITSUIDialogManager *>(dlgMgr)->GetLotInfoDialog()) lotDlg->Close();
        }
    }

    if (mStopButton) {
        void *const win = static_cast<cIGZWinControlAsWin *>(mStopButton)->AsIGZWin();
        As<ifaces::cIGZWin>(win)->SetVisible(1);
    }
    if (mStartButton) {
        void *const win = static_cast<cIGZWinControlAsWin *>(mStartButton)->AsIGZWin();
        As<ifaces::cIGZWin>(win)->Hide();
    }
    if (mTextEdit) {
        static_cast<cIGZWinTextEditRecorder *>(mTextEdit)->GetText(&mMoviePrefix.value);
    }
    SanitizeFileName(&mMoviePrefix.value);

    ScopedRef testingSvcHolder{};
    as2::AcquireTestingService(testingSvcHolder);
    if (testingSvcHolder.mObject) {
        gz::AnyUint32 maxSeconds(0);
        // .data 0x1045118 -> .rdata 0xde5afc: "videoCaptureMaxRecordingSeconds" (property key token).
        GZServiceString optionKey("videoCaptureMaxRecordingSeconds");
        void *const props = static_cast<cITestingServiceRecorder *>(testingSvcHolder.mObject)->GetProperties();
        const bool found = As<ifaces::cIGZPropertySetString>(props)->GetPropertyValue(&optionKey, &maxSeconds);
        // Destroy optionKey explicitly before checking result (matching 0x7765c0 order).
        optionKey.clear();
        if (found) {
            const int32_t value = static_cast<int32_t>(maxSeconds.mValue);
            mMaxRecordingSeconds = static_cast<uint32_t>(value > 1 ? value : 1);
        }
    }

    {
        std::string combined = mMoviesPath.value.mString + mMoviePrefix.value.mString;
        rz::cRZStringMember pathStr;
        pathStr.value.mString = combined;
        cRZFileName fileName(pathStr.value);
        combined.clear();

        cIGZCOM *const com = GZCOM();
        com->GetClassObject(kClsidAnimationRecorder, nTSSG::cIAnimationRecorder::kIid, mRecorder.AsPPVoid());
        fileName.Assemble(0xf);
        const bool started = mRecorder->Start(mCaptureRect, mQualityMode, &fileName.mFull);
        if (!started) {
            ShowError();
        } else {
            ActiveRecorder() = mRecorder.Get();
            UpdateReadout();
            cRZAutoRefCount<cIGZSndEaRendererRecorder> sndEa;
            if (cIGZFrameWork *const fw = RZFramework()) {
                fw->GetSystemService(kSvcSndEaId, kSvcSndEaIid, sndEa.AsPPVoid());
            }
            if (sndEa) {
                sndEa->SetAudioTap(&cTSWinAnimationRecorder::AudioCallback);
            }
            mStopwatch.Restart(); // inlined in the original
            mFrameCount = 0;
            mRecording = true;
        }

        if (mErrorShown) CloseWindow(true);
        Relayout();
    }
    testingSvcHolder.ReleaseObject();
    uiSvcMgrHolder.ReleaseObject();
}

// 0x77674b: stops recording, clears audio tap, optionally posts slow-FPS warning & stopped notice, drops recorder.
void cTSWinAnimationRecorder::StopRecording(bool warn)
{
    SetFlag(kWinFlag2000, 0);
    mPaused = false;
    if (mRecorder) {
        const cIGZString *const fileName = mRecorder->FileName();
        *mLastMovieFileName.value.AsInterface() = *fileName;
    }
    mStopwatch.Stop();
    if (mStopButton) {
        void *const win = static_cast<cIGZWinControlAsWin *>(mStopButton)->AsIGZWin();
        As<ifaces::cIGZWin>(win)->Hide();
    }
    if (mStartButton) {
        void *const win = static_cast<cIGZWinControlAsWin *>(mStartButton)->AsIGZWin();
        As<ifaces::cIGZWin>(win)->SetVisible(1);
    }
    if (mRecording) {
        mRecording = false;
        cRZAutoRefCount<cIGZSndEaRendererRecorder> sndEa;
        if (cIGZFrameWork *const fw = RZFramework()) {
            fw->GetSystemService(kSvcSndEaId, kSvcSndEaIid, sndEa.AsPPVoid());
        }
        if (sndEa) {
            sndEa->ClearAudioTap();
        }
        if (warn) {
            ServiceHolder msgSrvHolder{};
            msgSrvHolder.QueryFromService();
            if (msgSrvHolder.mObject) {
                cRZAutoRefCount<cIGZUnknown> msg;
                bool &warned = SlowFpsWarned();
                if (!warned) {
                    uint32_t minFps = mRecorder->FramesPerSecond();
                    if (minFps > 5u) minFps = 5u;
                    const uint32_t framesWritten = mRecorder->FramesWritten();
                    uint32_t elapsed = mStopwatch.Elapsed();
                    if (elapsed < 1u) elapsed = 1u;
                    if (((framesWritten + 5u) * 1000u) / elapsed < minFps) {
                        cIGZCOM *const com = GZCOM();
                        if (com->GetClassObject(kClsidMessage2Standard, kIidMessage2Standard, msg.AsPPVoid())) {
                            auto *const stdMsg = As<ifaces::cIGZMessage2Standard>(msg.Get());
                            stdMsg->SetType(kMsgSlowFpsWarn);
                            stdMsg->SetData2(kMsgSlowFpsData2);
                            As<ifaces::cIGZMessageServer2>(msgSrvHolder.mObject)->MessageSend(msg.Get());
                        }
                        warned = true;
                    }
                }
                cIGZCOM *const com = GZCOM();
                if (com->GetClassObject(kClsidMessage2Standard, kIidMessage2Standard, msg.AsPPVoid())) {
                    auto *const stdMsg = As<ifaces::cIGZMessage2Standard>(msg.Get());
                    stdMsg->SetType(kMsgRecordingStopped);
                    As<ifaces::cIGZMessageServer2>(msgSrvHolder.mObject)->MessagePost(msg.Get(), false);
                }
            }
            reinterpret_cast<RZAutoRef *>(&msgSrvHolder)->ReleaseObject();
        }
        if (mRecorder) {
            mRecorder->Stop();
            mRecorder.Assign(nullptr);
        }
        UpdateReadout();
    }
    Relayout();
}

// 0x776996: formats readout caption while recording, unpaused, and error-free.
void cTSWinAnimationRecorder::UpdateReadout()
{
    if (!mRecording || mPaused || mErrorShown) return;

    rz::cRZStringMember formatted;
    // ORIGINAL-BUG: 0x7769e4..0x7769fa copies the 32-byte cRZString mReadoutPrefix by value into varargs
    // Sprintf("%s %ld", ...), so %s reads mReadoutPrefix's vtable pointer and %ld reads its first std::string dword.
    struct RawRZStringCopy {
        uint32_t words[8];
    };
    RawRZStringCopy prefixCopy;
    std::memcpy(&prefixCopy, &mReadoutPrefix.value, sizeof(prefixCopy));
    formatted.value.Sprintf("%s %ld", prefixCopy, mFrameCount);

    cRZAutoRefCount<cIGZUnknown> readoutWin;
    void *const rootWin = As<ifaces::cIGZScriptableControlSet>(mScript.Get())->GetWindowAt(0);
    if (As<ifaces::cIGZWin>(rootWin)->GetChildInterfaceRecursive(kControlReadout, kIidGZWin, readoutWin.AsPPVoid())) {
        As<ifaces::cIGZWin>(readoutWin.Get())->SetCaption(&formatted.value);
    }
}

// 0x776a81: positions the pause/resume toggle and the 7 screen-edge border windows from the main window's area.
void cTSWinAnimationRecorder::Relayout()
{
    ServiceQueryHolder winMgrHolder{};
    winMgrHolder.QueryWithIdsA();
    void *const mainWin = As<ifaces::cIGZWinMgr>(winMgrHolder.mObject)->GetMainWindow();
    const int32_t *const mainAreaPtr = GetWinAreaPtr(mainWin);
    const int32_t mainArea[4] = {mainAreaPtr[0], mainAreaPtr[1], mainAreaPtr[2], mainAreaPtr[3]};

    int32_t cornerW = 10;
    int32_t cornerH = 10;

    if (mScript) {
        auto *const script = As<ifaces::cIGZScriptableControlSet>(mScript.Get());

        if (void *const pauseWin = script->FindWindowById(kControlPauseBtn)) {
            As<ifaces::cIGZWin>(pauseWin)->SetFlag(kWinFlagVisible, mPaused ? 0u : 1u);
        }
        if (void *const resumeWin = script->FindWindowById(kControlPauseToggleB)) {
            As<ifaces::cIGZWin>(resumeWin)->SetFlag(kWinFlagVisible, mPaused ? 1u : 0u);
        }
        if (void *const activeBtn = script->FindWindowById(mPaused ? kControlPauseToggleB : kControlPauseBtn)) {
            SetAreaRect(GetWinAreaPtr(activeBtn));
        }

        const int32_t screenRight = mainArea[2];
        const int32_t screenBottom = mainArea[3];

        if (void *const tr = script->FindWindowById(kBorderTopRight)) {
            const int32_t *const r0 = GetWinAreaPtr(tr);
            cornerW = r0[2] - r0[0];
            const int32_t *const r1 = GetWinAreaPtr(tr);
            cornerH = r1[3] - r1[1];
            const int32_t bottom = GetWinAreaPtr(tr)[3];
            const int32_t top = GetWinAreaPtr(tr)[1];
            As<ifaces::cIGZWin>(tr)->SetArea(screenRight - cornerW, top, screenRight, bottom);
        }
        if (void *const topWin = script->FindWindowById(kBorderTop)) {
            const int32_t bottom = GetWinAreaPtr(topWin)[3];
            const int32_t top = GetWinAreaPtr(topWin)[1];
            As<ifaces::cIGZWin>(topWin)->SetArea(cornerW, top, screenRight - cornerW, bottom);
        }
        if (void *const leftWin = script->FindWindowById(kBorderLeft)) {
            const int32_t right = GetWinAreaPtr(leftWin)[2];
            const int32_t left = GetWinAreaPtr(leftWin)[0];
            As<ifaces::cIGZWin>(leftWin)->SetArea(left, cornerH, right, screenBottom - cornerH);
        }
        if (void *const rightWin = script->FindWindowById(kBorderRight)) {
            const int32_t *const r = GetWinAreaPtr(rightWin);
            As<ifaces::cIGZWin>(rightWin)->SetArea((r[0] - r[2]) + screenRight, cornerH, screenRight,
                                                   screenBottom - cornerH);
        }
        if (void *const blWin = script->FindWindowById(kBorderBottomLeft)) {
            const int32_t right = GetWinAreaPtr(blWin)[2];
            const int32_t left = GetWinAreaPtr(blWin)[0];
            As<ifaces::cIGZWin>(blWin)->SetArea(left, screenBottom - cornerH, right, screenBottom);
        }
        if (void *const botWin = script->FindWindowById(kBorderBottom)) {
            const int32_t *const r = GetWinAreaPtr(botWin);
            As<ifaces::cIGZWin>(botWin)->SetArea(cornerW, (r[1] - r[3]) + screenBottom, screenRight - cornerW,
                                                 screenBottom);
        }
        if (void *const brWin = script->FindWindowById(kBorderBottomRight)) {
            As<ifaces::cIGZWin>(brWin)->SetArea(screenRight - cornerW, screenBottom - cornerH, screenRight,
                                                screenBottom);
        }
        if (void *const rootWin = script->FindWindowById(0)) {
            As<ifaces::cIGZWin>(rootWin)->BringToFront();
        }
    }

    reinterpret_cast<ScopedRef *>(&winMgrHolder)->ReleaseObject();
}

// ---- Hook adapters ----

cTSWinAnimationRecorder *__fastcall cTSWinAnimationRecorderAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWinAnimationRecorder();
}

void __fastcall cTSWinAnimationRecorderAdapters::Destruct(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::~cTSWinAnimationRecorder();
}

cTSWinAnimationRecorder *__fastcall cTSWinAnimationRecorderAdapters::DeletingDestructor(cTSWinAnimationRecorder *self,
                                                                                        void *, uint32_t flags)
{
    self->cTSWinAnimationRecorder::~cTSWinAnimationRecorder();
    if (flags & 1u) ::operator delete(self, sizeof(cTSWinAnimationRecorder));
    return self;
}

bool __fastcall cTSWinAnimationRecorderAdapters::QueryInterface(cTSWinAnimationRecorder *self, void *, uint32_t riid,
                                                                void **ppv)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::QueryInterface(riid, ppv);
}

bool __fastcall cTSWinAnimationRecorderAdapters::Activate(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::Activate();
}

bool __fastcall cTSWinAnimationRecorderAdapters::Teardown(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::Teardown();
}

void __fastcall cTSWinAnimationRecorderAdapters::Hide(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::Hide();
}

bool __fastcall cTSWinAnimationRecorderAdapters::OnMouseDown(cTSWinAnimationRecorder *self, void *, int32_t x,
                                                             int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::OnMouseDown(x, y, keys);
}

bool __fastcall cTSWinAnimationRecorderAdapters::OnMouseUp(cTSWinAnimationRecorder *self, void *, int32_t x, int32_t y,
                                                           uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::OnMouseUp(x, y, keys);
}

bool __fastcall cTSWinAnimationRecorderAdapters::OnMouseMove(cTSWinAnimationRecorder *self, void *, int32_t x,
                                                             int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::OnMouseMove(x, y, keys);
}

bool __fastcall cTSWinAnimationRecorderAdapters::OnTick(cTSWinAnimationRecorder *self, void *, uint32_t a)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::OnTick(a);
}

bool __fastcall cTSWinAnimationRecorderAdapters::OnCommand(cTSWinAnimationRecorder *self, void *, uint32_t cmd,
                                                           uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cTSWinAnimationRecorder::OnCommand(cmd, id);
}

void __fastcall cTSWinAnimationRecorderAdapters::Show(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::Show();
}

cRZString *__fastcall cTSWinAnimationRecorderAdapters::GetLastMovieFileName(cITSWinAnimationRecorder *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSWinAnimationRecorder *>(face)
        ->cTSWinAnimationRecorder::GetLastMovieFileName();
}

bool __fastcall cTSWinAnimationRecorderAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<cTSWinAnimationRecorder *>(face)
        ->cTSWinAnimationRecorder::DoMessage(message);
}

void __fastcall cTSWinAnimationRecorderAdapters::CloseWindow(cTSWinAnimationRecorder *self, void *, uint32_t warn)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::CloseWindow((warn & 0xffu) != 0);
}

void __fastcall cTSWinAnimationRecorderAdapters::ShowError(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::ShowError();
}

void __fastcall cTSWinAnimationRecorderAdapters::SanitizeFileName(cTSWinAnimationRecorder *self, void *,
                                                                  cRZString *name)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::SanitizeFileName(name);
}

void __fastcall cTSWinAnimationRecorderAdapters::PauseRecording(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::PauseRecording();
}

void __fastcall cTSWinAnimationRecorderAdapters::CaptureAndUpdate(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::CaptureAndUpdate();
}

void __fastcall cTSWinAnimationRecorderAdapters::ResumeRecording(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::ResumeRecording();
}

void __fastcall cTSWinAnimationRecorderAdapters::StartRecording(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::StartRecording();
}

void __fastcall cTSWinAnimationRecorderAdapters::StopRecording(cTSWinAnimationRecorder *self, void *, uint32_t warn)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::StopRecording((warn & 0xffu) != 0);
}

void __fastcall cTSWinAnimationRecorderAdapters::UpdateReadout(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::UpdateReadout();
}

void __fastcall cTSWinAnimationRecorderAdapters::Relayout(cTSWinAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSWinAnimationRecorder::Relayout();
}
