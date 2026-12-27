#include "ui/cTSWinProcGameLoad.h"

#include "app/AppInit.h" // GetAppOptionList
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cFileParser.h" // ResetStopwatch
#include "gz/cGZAny.h"      // GZString
#include "gz/cGZDrawContext.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/StaticGetters2.h" // GetGameStateController
#include "rz/cRZFile.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSString.h"
#include "ui/WinGenHelpers.h"
#include "ui/cGZWinGen.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource

#include <algorithm>
#include <bit>
#include <list>
#include <string>
#include <string_view>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameLoad_vftable=??_7cTSWinProcGameLoad@@6BcITSWinProcTransitionScreen@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameLoad_winproc_vftable=??_7cTSWinProcGameLoad@@6BcIGZWinProc@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGameLoad_target_vftable=??_7cTSWinProcGameLoad@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kOpaqueWhite = 0xffffffff;
constexpr uint32_t kTransparentWhite = 0x00ffffff;
constexpr uint32_t kOpaqueBlack = 0xff000000;
constexpr uint32_t kLoadingBackground = 0xff01233e;
constexpr uint32_t kNoBackground = 0x0001233e; // with an alpha of 0 nothing is painted

// How long things take, in milliseconds.
constexpr int32_t kStopwatchMilliseconds = 4;
constexpr uint32_t kNoticeTime = 5000;
constexpr uint32_t kScriptTime = 4000;
constexpr uint32_t kPauseTime = 500;
constexpr uint32_t kMovieFadeTime = 1800;
constexpr uint32_t kFadeOutTime = 1500;
constexpr uint32_t kScrollTime = 400; // for a tip to take the last one's place
constexpr uint32_t kLeastTipTime = 1000;
constexpr uint32_t kLeastCopyrightTime = 4000; // what the first tip stays while the copyright line is there

// Layout, in pixels.
constexpr int32_t kTipBarHeight = 0x23;
constexpr int32_t kTipTop = 3; // in the bar
constexpr int32_t kTipGap = 0x18;
constexpr int32_t kPictureRaise = 0x28; // how far above the centre the picture is

constexpr uint32_t kMovieClass = 0x8c466cf9; // a decoder that is also a window
constexpr uint32_t kFileClass = 0xeb0abb55;
constexpr uint32_t kTextClass = 0x592;
constexpr uint32_t kButtonClass = 0x22ecfc47;
constexpr const char *kLogoMovie = "ealogo_audio.movie";
constexpr const char *kIntroMovie = "intro_eng_audio.movie";
constexpr uint32_t kMovieFolders = 0xeceb24ed; // the application option that lists them
constexpr uint32_t kMovieOpenMode = 2;         // what every caller gives the decoder

constexpr uint32_t kImageGroup = 0x499db772;
constexpr uint32_t kBackgroundImage = 0xccc9af80;
constexpr uint32_t kPictureImage = 0x8cbb9323;
constexpr uint32_t kAnimationMovie = 0x8da3ade7;

constexpr uint32_t kNoticeFont = 0x4a9c7970;
constexpr uint32_t kTipFont = 0x0a9c7973;
constexpr uint32_t kCopyrightFont = 0x4a809916;

constexpr uint32_t kStringGroup = 0x7fa7dc7c;
constexpr uint16_t kNoticeTable = 0x99;
constexpr uint16_t kFirstNoticeEntry = 0x1c;
constexpr uint16_t kSecondNoticeEntry = 0x1d;
constexpr uint16_t kCopyrightTable = 0x9a;
constexpr uint16_t kCopyrightEntry = 6;
constexpr uint16_t kTipTable = 900;

constexpr uint32_t kSimplifiedChinese = 0x11; // the one language with notices

constexpr uint32_t kScript = 0x0d373dfa;
constexpr uint32_t kScriptBitmap = 0xad374993;

// The animation's frame each tip plays it to; the last one is for all further tips.
constexpr uint32_t kTipFrames[] = {0, 21, 58, 91, 112, 129, 146};
constexpr int32_t kLastTipFrame = static_cast<int32_t>(std::size(kTipFrames)) - 1;

// A key that no window had a use for; it skips the movie as a click does (0x5c06d6).
constexpr uint32_t kUnhandledKey = 0x1b;
// The scripts' winflag_moveable, which windows have from the start and 0x5c157a takes away.
constexpr uint32_t kMoveableWindowFlag = 0x100;

// A text of the game's string tables.
class TableText : public cTSString {
public:
    TableText(uint16_t table, uint16_t entry) { Construct(table, entry, kStringGroup, kStringTableType); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

template <class Control> cIGZWin *WindowOf(const cRZAutoRefCount<Control> &control)
{
    return As<cIGZWin>(control->GetWindow());
}

ifaces::cIGZWin *View(cIGZWin *window) { return As<ifaces::cIGZWin>(window); }

const cGZRect &AreaOf(cIGZWin *window) { return *reinterpret_cast<const cGZRect *>(window->GetAreaPtr()); }

cIGZWin *MainWindow()
{
    return As<cIGZWin>(static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->GetMainWindow());
}

cITSGameStateController *GameState() { return static_cast<cITSGameStateController *>(GetGameStateController()); }

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cIGZFont *Font(uint32_t id)
{
    return static_cast<cIGZFont *>(static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetFont(id));
}

// A new object of the COM class; what `object` held is let go first.
template <class Interface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Interface> &object)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, object.AsPPVoid())) != 0;
}

cRZAutoRefCount<cIGZWin> MovieWindow(nTSSG::cIGZVideoDecoder *movie)
{
    cRZAutoRefCount<cIGZWin> window;
    movie->QueryInterface(cIGZWin::kIid, window.AsPPVoid());
    return window;
}

void PostMessageOfType(uint32_t type)
{
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    MessageServer()->MessagePost(message.Get(), false);
}

// From now on the alpha of the window's tag fades it.
void AllowFading(cIGZWin *window)
{
    window->SetFlag(cGZWin::kFlagTinted, 1);
    window->SetFlag(cGZWin::kFlagBlended, 1);
}

// In the middle of a screen of this size, `raise` pixels up.
void MoveToCenter(cIGZWin *window, int32_t screenWidth, int32_t screenHeight, int32_t raise)
{
    const cGZRect area = AreaOf(window);
    window->MoveTo((screenWidth - (area.right - area.left)) / 2, (screenHeight - (area.bottom - area.top)) / 2 - raise);
}

void SetTextColors(cIGZWinText *text)
{
    text->SetColor(0, kOpaqueWhite);
    text->SetColor(1, kOpaqueBlack);
}

using FolderList = std::list<GZString, GZServiceAllocator<GZString>>;

bool FindMovieFile(const FolderList &folders, const cRZString &name, cRZString *path)
{
    for (const GZString &folder : folders) {
        path->FromChar(folder.c_str());
        path->Append(name);
        if (cRZFile::PathExists(*path)) return true;
    }
    return false;
}

} // namespace

// ---- life cycle ----

// 0x5c0777
cITSWinProcTransitionScreen *__cdecl cTSWinProcGameLoad::Create() { return new cTSWinProcGameLoad; }

// 0x5c014a
cTSWinProcGameLoad::cTSWinProcGameLoad()
{
    mScrollWatch.Construct(kStopwatchMilliseconds);
    mTipWatch.Construct(kStopwatchMilliseconds);
    mStateWatch.Construct(kStopwatchMilliseconds);
    mMessageIds.insert(kMsgDeferredStep);
}

// 0x5c0240
cTSWinProcGameLoad::~cTSWinProcGameLoad() noexcept {}

// 0x5bead8
bool cTSWinProcGameLoad::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1: // cIGZUnknown
    case cITSWinProcTransitionScreen::kIid:
        *ppv = static_cast<cITSWinProcTransitionScreen *>(this);
        break;
    case cIGZWinProc::kIid:
        *ppv = static_cast<cIGZWinProc *>(this);
        break;
    case cIGZMessageTarget2::kMessageTarget2Iid:
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

// 0x5c0864
uint32_t cTSWinProcGameLoad::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the window's messages ----

// 0x5c06a6
bool cTSWinProcGameLoad::DoWinProcMessage(ifaces::cIGZWin *sender, WindowMessage *message)
{
    if (!sender) return false;
    cIGZWin *const window = As<cIGZWin>(sender);
    switch (message->id) {
    case WindowMessage::kCommand:
        if (message->param1 == static_cast<int32_t>(kCommandButtonClick)) OnSkip(window, message);
        return true;
    case WindowMessage::kKeyDown:
    case WindowMessage::kMouseDown:
    case WindowMessage::kMouseDownR:
    case kUnhandledKey:
        return OnSkip(window, message);
    case WindowMessage::kTick:
        return OnTick(window);
    case cGZWinGen::kPaintedMessage:
        return OnPainted(window, message);
    case cGZWinGen::kLayoutMessage:
        return Layout(window, reinterpret_cast<const int32_t *>(message->param1));
    case cGZWinGen::kAttachedMessage:
        return OnAttached(window, message);
    case cGZWinGen::kDetachedMessage:
        return OnDetached(window, message);
    case cGZWinGen::kPaintMessage: // so the window paints nothing of its own
    case cGZWinGen::kPaintFinishedMessage:
    case cGZWinGen::kActivateMessage:
    case cGZWinGen::kTeardownMessage:
        return true;
    default:
        return false;
    }
}

// 0x5c0d7a
bool cTSWinProcGameLoad::OnSkip(cIGZWin *, const WindowMessage *)
{
    mSkips = true;
    return true;
}

// 0x5c21cf
bool cTSWinProcGameLoad::OnPainted(cIGZWin *window, const WindowMessage *)
{
    cIGZDrawContext *const context = window->GetDrawContext();
    const cGZRect area = *reinterpret_cast<const cGZRect *>(window->GetLocalAreaPtr());
    const uint32_t alpha = mBackgroundColor >> 24;
    if (alpha != 0) {
        context->SetColor(mBackgroundColor);
        context->FillRect(&area);
    }
    ++mTickCount;
    return true;
}

// 0x5c0b82
bool cTSWinProcGameLoad::OnAttached(cIGZWin *window, const WindowMessage *)
{
    mWindow = window;
    window->GetWinMgr()->SetFocus(window);
    window->SetFlag(cGZWin::kFlagTimerWindow, 1);
    window->SetFlag(cGZWin::kFlagRaisable, 0);
    window->SetNeedsRedraw();

    mMessageIds.AddNotifications(this, nullptr);
    GameState()->SetDeferLoadStep(true);

    SetWinGenFlag(window, cIGZWinGen::kFlagMoveable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagSizeable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagMinMaxVisible, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagNoTitleBar, true);
    SetWinGenFlag(window, cIGZWinGen::kFlagDefaultKeys, false);

    mWidth = MainWindow()->GetWidth();
    mHeight = MainWindow()->GetHeight();
    nGZCommandParser::ResetStopwatch(&mTipWatch);
    mStateWatch.Stop();
    nGZCommandParser::ResetStopwatch(&mStateWatch);
    return true;
}

// 0x5c0c89
bool cTSWinProcGameLoad::OnDetached(cIGZWin *window, const WindowMessage *)
{
    mTipWatch.Stop();
    GameState()->SetDeferLoadStep(false);
    mMessageIds.RemoveNotifications(this, nullptr);

    mTip = nullptr; // the bar's children, not the window's
    mLastTip = nullptr;
    const auto destroy = [window](auto &control) {
        if (!control) return;
        window->DestroyWindow(View(WindowOf(control)));
        control = nullptr;
    };
    destroy(mAnimation);
    destroy(mPicture);
    destroy(mSkipButton);
    destroy(mBackground);
    destroy(mCopyright);
    return true;
}

// 0x5c1f6f: the animation in the middle of the screen, with the tips at the bottom of it; the picture a little above the
// middle, the copyright line under it, and the background behind them all.
bool cTSWinProcGameLoad::Layout(cIGZWin *, const int32_t *)
{
    mWidth = MainWindow()->GetWidth();
    mHeight = MainWindow()->GetHeight();

    cGZRect area;
    if (mAnimation) {
        uint32_t size[2];
        mAnimation->GetFrameSize(size);
        const int32_t width = size[0], height = size[1];
        cIGZWin *const animation = WindowOf(mAnimation);
        animation->SetSize(width, height);
        animation->MoveTo((mWidth - width) / 2, (mHeight - height) / 2);
        animation->GetArea(&area.left);
    } else {
        MainWindow()->GetArea(&area.left);
    }
    if (mTipBar) {
        area.top = area.bottom - kTipBarHeight;
        WindowOf(mTipBar)->SetAreaRect(&area.left);
    }

    if (mPicture) {
        cIGZWin *const picture = WindowOf(mPicture);
        MoveToCenter(picture, mWidth, mHeight, kPictureRaise);
        picture->BringToFront();
        if (mCopyright) {
            cIGZWin *const copyright = WindowOf(mCopyright);
            const int32_t width = copyright->GetWidth();
            copyright->MoveTo((mWidth - width) / 2, picture->GetBottom());
        }
    }
    if (mBackground) {
        cIGZWin *const background = WindowOf(mBackground);
        MoveToCenter(background, mWidth, mHeight, 0);
        background->MoveToEnd();
    }
    if (mSkipButton) {
        cIGZWin *const button = WindowOf(mSkipButton);
        button->SetArea(0, 0, mWidth, mHeight);
        button->BringToFront();
    }
    return false;
}

// ---- movies ----

// 0x5c089b
bool cTSWinProcGameLoad::StartMovie(const cRZString &name, bool searchFirstFolders)
{
    CreateObject(kMovieClass, nTSSG::cIGZVideoDecoder::kIid, mMovie);
    // DEVIATION(ub-fix): 0x5c08e4 dereferences a null decoder if class 0x8c466cf9 is unavailable. Main wires it via
    // cGZMadCowPlayerWin (261226zw); guard null cleanly rather than faulting.
    if (!mMovie) return false;
    const cRZAutoRefCount<cIGZWin> movieWindow = MovieWindow(mMovie.Get());
    movieWindow->SetArea(0, 0, mWindow->GetWidth(), mWindow->GetHeight());
    AddChild(movieWindow.Get());

    cRZAutoRefCount<cIGZFile> file;
    CreateObject(kFileClass, cRZFile::kGZIID_cIGZFile, file);
    cRZString path;
    FolderList folders;
    appinit::GetAppOptionList(kMovieFolders, &folders, 1, 0, -1);
    bool isFound = searchFirstFolders && FindMovieFile(folders, name, &path);
    if (!isFound) {
        appinit::GetAppOptionList(kMovieFolders, &folders, 1, 1, -1);
        isFound = FindMovieFile(folders, name, &path);
    }
    if (!isFound) return false;

    constexpr uint32_t kRead = 1, kOpenExisting = 2, kShareRead = 1;
    file->SetPath(path);
    if (!file->Open(kRead, kOpenExisting, kShareRead)) return false;
    mMovieFile = file;
    mMovie->Open(mMovieFile.Get(), kMovieOpenMode);

    // As large as fits into the window.
    uint32_t movieWidth, movieHeight;
    mMovie->GetSize(&movieWidth, &movieHeight);
    const uint32_t windowWidth = mWindow->GetWidth();
    const uint32_t windowHeight = mWindow->GetHeight();
    uint32_t width = windowHeight * movieWidth / movieHeight;
    uint32_t height = windowHeight;
    if (width > windowWidth) {
        width = windowWidth;
        height = windowWidth * movieHeight / movieWidth;
    }
    const uint32_t left = (windowWidth - width) / 2;
    const uint32_t top = (windowHeight - height) / 2;
    movieWindow->SetArea(left, top, left + width, top + height);
    mMovie->Play();
    return true;
}

// 0x5c03a1
void cTSWinProcGameLoad::CloseMovie()
{
    if (mMovie) {
        const cRZAutoRefCount<cIGZWin> movieWindow = MovieWindow(mMovie.Get());
        mWindow->DestroyWindow(View(movieWindow.Get()));
        mMovie = nullptr;
    }
    if (mMovieFile) {
        mMovieFile->Close();
        mMovieFile = nullptr;
    }
}

// 0x5c07b2
uint32_t cTSWinProcGameLoad::BlendColors(uint32_t from, uint32_t to, float fraction)
{
    uint32_t blended = 0;
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        const int32_t start = from >> shift & 0xff;
        const int32_t end = to >> shift & 0xff;
        const float channel = static_cast<float>(end - start) * fraction + static_cast<float>(start);
        blended |= (static_cast<int32_t>(channel) & 0xff) << shift;
    }
    return blended;
}

// ---- the states ----

// 0x5c0d83
bool cTSWinProcGameLoad::OnTick(cIGZWin *window)
{
    bool mayStepGoAhead = true;
    switch (mState) {
    case State::kFirstNotice:
    case State::kSecondNotice:
        ShowNotice();
        break;

    case State::kStartLogo:
        if (StartMovie(cRZString(kLogoMovie), true)) {
            mState = State::kLogo;
            mBackgroundColor = 0;
        } else {
            mState = State::kBuildLoadingScreen;
        }
        break;

    case State::kLogo:
        if (!mMovie->IsPlaying()) {
            mState = State::kPauseAfterLogo;
            mStateWatch.Stop();
        }
        break;

    case State::kPauseAfterLogo:
        CloseMovie();
        mBackgroundColor = kOpaqueBlack;
        if (HasStateLasted(kPauseTime)) {
            mState = State::kStartIntro;
            mStateWatch.Stop();
        }
        break;

    case State::kOpenScript:
        OpenScript(window);
        break;

    case State::kScript:
        if (HasStateLasted(kScriptTime)) {
            mState = State::kStartIntro;
            mScript = nullptr;
            mStateWatch.Stop();
        }
        break;

    case State::kStartIntro:
        StartIntro();
        break;

    case State::kIntro:
        if (mSkips) {
            mMovie->Stop();
            CloseMovie();
        }
        if (mMovie && mMovie->IsPlaying()) break;
        mState = State::kBuildLoadingScreen;
        mSkips = false;
        [[fallthrough]];

    case State::kBuildLoadingScreen:
        BuildLoadingScreen();
        if (!mMovie) break;
        [[fallthrough]];

    case State::kLoading:
        mayStepGoAhead = ScrollTips();
        if (mMovie) mayStepGoAhead = FadeMovieOut();
        break;

    case State::kFinishAnimation:
        CloseMovie();
        if (IsAnimationPlaying()) {
            mayStepGoAhead = false;
        } else {
            mState = State::kCloseAnimation;
        }
        break;

    case State::kCloseAnimation:
        CloseAnimation(window);
        mScrollWatch.Restart();
        mState = State::kFadeOut;
        mBackgroundColor = kNoBackground;
        [[fallthrough]];

    case State::kFadeOut: {
        const float fraction = static_cast<float>(mScrollWatch.Elapsed()) / kFadeOutTime;
        if (fraction > 1.0f) {
            // The screen's window goes, and this procedure may go with it.
            mWindow->GetParent()->DestroyWindow(View(mWindow));
            return true;
        }
        const uint32_t tint = BlendColors(kOpaqueWhite, kTransparentWhite, fraction);
        WindowOf(mPicture)->SetTag(tint);
        WindowOf(mBackground)->SetTag(tint);
        break;
    }
    }
    if (mayStepGoAhead) PostDeferredStep();
    ++mTickCount;
    return true;
}

bool cTSWinProcGameLoad::HasStateLasted(uint32_t milliseconds)
{
    if (!mStateWatch.IsRunning()) {
        nGZCommandParser::ResetStopwatch(&mStateWatch);
        mStateWatch.Start();
    }
    return mStateWatch.Elapsed() > milliseconds;
}

void cTSWinProcGameLoad::PostDeferredStep()
{
    if (!mDeferredStep) return;
    MessageServer()->MessagePost(mDeferredStep.Get(), false);
    mDeferredStep = nullptr;
}

void cTSWinProcGameLoad::AddChild(cIGZWin *child) { mWindow->InsertChild(View(child)); }

// A text in the middle of the screen, for a while; only one language has them.
void cTSWinProcGameLoad::ShowNotice()
{
    const bool isFirst = mState == State::kFirstNotice;
    cRZAutoRefCount<cIGZLanguageManager> languages;
    QueryServiceInto<appinit::kLanguageServiceFirstId, appinit::kLanguageServiceSecondId>(languages.AsPPVoid());
    if (!languages) {
        mState = State::kStartLogo;
        return;
    }
    if (mStateWatch.IsRunning()) {
        if (mStateWatch.Elapsed() > kNoticeTime) {
            mState = isFirst ? State::kSecondNotice : State::kStartLogo;
            mWindow->DestroyChildren();
            mStateWatch.Stop();
        }
        return;
    }

    mBackgroundColor = kOpaqueBlack;
    cRZString notice;
    if (languages->GetLanguage() == kSimplifiedChinese) {
        notice = *TableText(kNoticeTable, isFirst ? kFirstNoticeEntry : kSecondNoticeEntry).AsInterface();
    }
    if (notice.IsEmpty()) {
        mStateWatch.Stop();
        mState = State::kStartLogo;
        return;
    }

    cRZAutoRefCount<cIGZWinText> text;
    if (CreateObject(kTextClass, cIGZWinText::kIID, text)) {
        const cRZAutoRefCount<cIGZFont> font(Font(kNoticeFont));
        if (font) text->SetFont(font.Get());
        cIGZWin *const textWindow = WindowOf(text);
        textWindow->SetCaption(&notice);
        textWindow->SetArea(0, 0, mWindow->GetWidth(), mWindow->GetHeight());
        AddChild(textWindow);
        textWindow->BringToFront();
        text->SetAlignment(cIGZWinText::kAlignCenter);
        text->SetTextColor(kOpaqueWhite);
    }
    nGZCommandParser::ResetStopwatch(&mStateWatch);
    mStateWatch.Start();
}

// The first window of a UI script, centred.
// ORIGINAL-BUG: its right edge is made from its height too (0x5c1173); nothing shows it.
void cTSWinProcGameLoad::OpenScript(cIGZWin *window)
{
    LoadUIScript(kScript, nullptr, nullptr, mScript.AsOut(), true);
    cIGZWin *const page = As<cIGZWin>(mScript->GetWindowAt(0));
    cRZAutoRefCount<cIGZWinBitmap> bitmap; // not used
    page->GetChildInterfaceRecursive(kScriptBitmap, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    const uint32_t left = static_cast<uint32_t>(window->GetWidth() - page->GetWidth()) / 2;
    const uint32_t top = static_cast<uint32_t>(window->GetHeight() - page->GetHeight()) / 2;
    page->SetArea(left, top, page->GetHeight() + top, page->GetHeight() + top);
    mBackgroundColor = kOpaqueBlack;
    mState = State::kScript;
}

void cTSWinProcGameLoad::StartIntro()
{
    if (mSkips) {
        mState = State::kBuildLoadingScreen;
        mSkips = false;
        return;
    }
    CloseMovie();
    if (!StartMovie(cRZString(kIntroMovie), false)) {
        mState = State::kBuildLoadingScreen;
        return;
    }
    mState = State::kIntro;
    AddSkipButton();
}

// A button without a look, as large as the window, whose clicks come to the window.
void cTSWinProcGameLoad::AddSkipButton()
{
    if (!CreateObject(kButtonClass, cIGZWinBtn::kIID, mSkipButton)) return;
    cIGZWin *const button = WindowOf(mSkipButton);
    button->SetAreaRect(mWindow->GetAreaPtr());
    button->SetUserData(std::bit_cast<uint32_t>(mWindow));
    mSkipButton->SetImage(2, nullptr, nullptr);
    mSkipButton->SetStyle(cIGZWinBtn::kStyleNoBevel, 1);
    AddChild(button);
    button->BringToFront();
}

// ---- the loading screen ----

void cTSWinProcGameLoad::BuildLoadingScreen()
{
    if (mSkipButton) {
        mWindow->DestroyWindow(View(WindowOf(mSkipButton)));
        mSkipButton = nullptr;
    }
    if (mMovie) AllowFading(MovieWindow(mMovie.Get()).Get());
    PostMessageOfType(kMsgMoviesOver);

    AddImage(kBackgroundImage, mBackground, false);
    AddAnimation();
    AddImage(kPictureImage, mPicture, true);
    AddTips();
    AddCopyright();
    mBackgroundColor = kLoadingBackground;
    PostMessageOfType(kMsgLoadingScreenUp);
    Layout(mWindow, mWindow->GetAreaPtr());
    mTipWatch.Start();
    mState = State::kLoading;
}

void cTSWinProcGameLoad::AddImage(uint32_t imageId, cRZAutoRefCount<cIGZWinBitmap> &bitmap, bool isBlended)
{
    cRZAutoRefCount<cIGZLegacyImage> image;
    ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, image.AsPPVoid(), kImageGroup);
    if (!CreateObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, bitmap)) return;
    cIGZWin *const window = WindowOf(bitmap);
    window->SetSize(image->GetWidth(), image->GetHeight());
    if (isBlended) window->SetFlag(cGZWin::kFlagBlended, 1);
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    bitmap->SetImage(image.Get());
    AddChild(window);
}

void cTSWinProcGameLoad::AddAnimation()
{
    CreateObject(cITSWinReiaPlayer::kClassId, cITSWinReiaPlayer::kIID, mAnimation);
    if (!mAnimation) return;
    const cGZPersistResourceKey key{0, kImageGroup, kAnimationMovie, 0};
    const bool isThere = mAnimation->Play(&key);
    mAnimation->PlayUntil(kTipFrames[0]);
    if (!isThere) {
        mAnimation = nullptr;
        return;
    }
    cIGZWin *const window = WindowOf(mAnimation);
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    window->SetFlag(cGZWin::kFlagRaisable, 0);
    window->SetFlag(kMoveableWindowFlag, 0);
    AddChild(window);
}

// The bar at the bottom, without a look of its own, and the two tips in it: the one that is read and the one before.
void cTSWinProcGameLoad::AddTips()
{
    if (CreateObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, mTipBar)) {
        cIGZWin *const bar = WindowOf(mTipBar);
        bar->BringToFront();
        bar->SetFlag(cGZWin::kFlagOwnBuffer, 1);
        bar->SetFlag(cGZWin::kFlagBlended, 1);
        bar->SetFlag(cGZWin::kFlagBufferAlpha, 1);
        bar->SetFlag(cGZWin::kFlagClearBuffer, 1);
        bar->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
        mTipBar->SetStyle(cIGZWinFlatRect::kNoFill);
        AddChild(bar);
    }
    if (CreateObject(kTextClass, cIGZWinText::kIID, mLastTip)) {
        WindowOf(mLastTip)->BringToFront();
        mLastTip->SetStyle(cIGZWinText::kStyleFill, false);
        mLastTip->SetAlignment(cIGZWinText::kAlignCenter);
        SetTextColors(mLastTip.Get());
        mLastTip->SetFont(Font(kTipFont));
        WindowOf(mTipBar)->InsertChild(View(WindowOf(mLastTip)));
    }
    if (CreateObject(kTextClass, cIGZWinText::kIID, mTip)) {
        WindowOf(mTip)->BringToFront();
        mTip->SetStyle(cIGZWinText::kStyleFill, false);
        SetTextColors(mTip.Get());
        mTip->SetFont(Font(kTipFont));
        mTip->SetTextColor(kOpaqueWhite);
        WindowOf(mTipBar)->InsertChild(View(WindowOf(mTip)));
    }
}

void cTSWinProcGameLoad::AddCopyright()
{
    if (!CreateObject(kTextClass, cIGZWinText::kIID, mCopyright)) return;
    cIGZWin *const window = WindowOf(mCopyright);
    window->BringToFront();
    mCopyright->SetStyle(cIGZWinText::kStyleFill, false);

    // The string table still has the year of the last release on disc.
    constexpr std::string_view kTableYear = "2009", kYears = "2004-2025";
    std::string line = TableText(kCopyrightTable, kCopyrightEntry).AsInterface()->ToChar();
    const size_t year = line.find(kTableYear);
    if (year != std::string::npos) line.replace(year, kTableYear.size(), kYears);
    const cRZString caption(line);
    window->SetCaption(&caption);

    SetTextColors(mCopyright.Get());
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    mCopyright->SetFont(Font(kCopyrightFont));
    mCopyright->SetTextColor(kOpaqueWhite);
    mCopyright->SizeToText(true, true);
    AddChild(window);
}

// The last tip scrolls out to the left while the new one comes in from the right, to the middle of the bar.
bool cTSWinProcGameLoad::ScrollTips()
{
    cIGZWin *const bar = WindowOf(mTipBar);
    cIGZWin *const lastTip = WindowOf(mLastTip);
    cIGZWin *const tip = WindowOf(mTip);
    const uint32_t elapsed = mScrollWatch.Elapsed();
    const int32_t barWidth = bar->GetWidth();
    const int32_t lastTipWidth = lastTip->GetWidth();
    const int32_t tipWidth = tip->GetWidth();
    const int32_t distance = (barWidth + std::max(lastTipWidth, tipWidth)) / 2 + kTipGap;
    mScrollOffset = std::min(static_cast<int32_t>(distance * elapsed / kScrollTime), distance);
    tip->MoveTo(barWidth / 2 - tipWidth / 2 + distance - mScrollOffset, kTipTop);
    lastTip->MoveTo(barWidth / 2 - lastTipWidth / 2 - mScrollOffset, kTipTop);
    bar->SetNeedsRedraw();
    if (elapsed < kScrollTime) return false;

    mScrollWatch.Stop();
    if (!mIsLoaded) return !IsAnimationPlaying();
    mScrollWatch.Restart();
    AllowFading(WindowOf(mPicture));
    AllowFading(WindowOf(mBackground));
    mState = State::kFinishAnimation;
    return false;
}

// The movie gives way to the loading screen behind it.
bool cTSWinProcGameLoad::FadeMovieOut()
{
    const float fraction = static_cast<float>(mTipWatch.Elapsed()) / kMovieFadeTime;
    if (fraction < 1.0f) {
        const cRZAutoRefCount<cIGZWin> movieWindow = MovieWindow(mMovie.Get());
        movieWindow->BringToFront();
        movieWindow->SetTag(BlendColors(kOpaqueWhite, kTransparentWhite, fraction));
        return false;
    }
    CloseMovie();
    mTipWatch.Restart();
    return true;
}

void cTSWinProcGameLoad::CloseAnimation(cIGZWin *window)
{
    if (mAnimation) {
        cIGZWin *const animation = WindowOf(mAnimation);
        animation->Hide();
        window->DestroyWindow(View(animation));
        mAnimation = nullptr;
    }
    if (mCopyright) WindowOf(mCopyright)->Hide();
}

// ---- the load steps ----

// 0x5c041c
bool cTSWinProcGameLoad::DoMessage(void *anyMessage)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(anyMessage);
    if (message->GetType() != kMsgDeferredStep) return false;

    mIsLoaded = message->GetData1() != 0;
    message->GetIGZUnknown()->QueryInterface(cIGZMessage2::kIid, mDeferredStep.AsPPVoid());
    if (mState == State::kLoading) {
        const bool isCopyrightVisible = mCopyright && WindowOf(mCopyright)->IsVisible();
        const uint32_t leastTime = isCopyrightVisible ? kLeastCopyrightTime : kLeastTipTime;
        if (mTipWatch.Elapsed() >= leastTime && mCopyright) WindowOf(mCopyright)->Hide();
        if (mIsLoaded || mTipWatch.Elapsed() >= leastTime) {
            ShowNextTip(); // the step goes ahead once the tip is in place
        } else {
            PostDeferredStep();
        }
        if (mIsLoaded) {
            GameState()->SetDeferLoadStep(false);
            mMessageIds.RemoveNotifications(this, nullptr);
        }
    }
    ++mStepCount;
    return true;
}

// The next tip starts to scroll in (after the last step an empty one), and the animation goes on to the tip's frame.
void cTSWinProcGameLoad::ShowNextTip()
{
    mTipWatch.Restart();
    mScrollWatch.Restart();
    ++mTipIndex;
    if (mLastTip && mTip) {
        cIGZWin *const tip = WindowOf(mTip);
        WindowOf(mLastTip)->SetCaption(tip->GetCaption());
        mLastTip->SizeToText(true, true);
        tip->SetCaption(TableText(kTipTable, static_cast<uint16_t>(mTipIndex)).AsInterface());
        mTip->SizeToText(true, true);
        if (mIsLoaded) {
            const cRZString empty;
            tip->SetCaption(&empty);
        }
    }
    if (mAnimation) {
        const uint32_t lastFrame = mAnimation->GetFrameCount() - 1;
        const uint32_t tipFrame = kTipFrames[std::min(mTipIndex, kLastTipFrame)];
        mAnimation->PlayUntil(mIsLoaded ? lastFrame : std::min(tipFrame, lastFrame));
    }
}
