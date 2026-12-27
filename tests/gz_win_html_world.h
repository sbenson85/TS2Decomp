#pragma once
// The world cGZWinHTML's own tests run in (tests/gz_win_html.cpp): that of its pages (tests/gz_html_document_fx.h: the web, the
// images, the fonts, the message server) and what a window has around it: its parent, its owner, the window manager with the
// messages posted, the control manager that makes scroll bars, cursors, the framework, the screen. All fakes that log; and a
// window made and called by either side's code.
// fakes: cIGZWin, cIGZWinMgr, cIGZWinCtrlMgr, cIGZWinScrollbar, cIGZCursorManager, cIGZCursor, cIGZFrameWork, cIGZWWWSystem, cIGZDrawContext
#include "gz_win_file_browser_world.h" // first: it has NOMINMAX
#include "gz_html_document_fx.h"

#include "rz/cRZHTTPClient.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZHTTPMessage.h"
#include "ui/cIGZWinScrollbar.h"

#include <deque>

namespace winhtmlfx {

using namespace htmlfx;
using drawfx::P;
using drawfx::Ptr;
using filebrowserfx::At;
using filebrowserfx::Table;
using filebrowserworld::CallAt;
using filebrowserworld::NoteArea;
using State = cIGZWinHTML::State;

inline constexpr auto kScrollbarSlots = Table<20>({
    {3, Of(0, "GetWindow", "")},
    {5, Of(1, "SetValue", "u")},
    {6, Of(0, "GetValue", "")},
    {7, Of(2, "SetRange", "uu")},
    {15, Of(2, "SetLinePageCount", "uu")},
    {17, Of(3, "SetImage", "rau")},
});
inline constexpr drawfx::Iface kScrollbar{"cIGZWinScrollbar", 20, kScrollbarSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kCursorsSlots = Table<17>({{9, Of(1, "GetCursor", "u")}, {10, Of(1, "SetCurrentCursor", "a")}});
inline constexpr drawfx::Iface kCursors{"cIGZCursorManager", 17, kCursorsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kCursorSlots = Table<15>({{12, Of(0, "UsesSystemCursor", "")}});
inline constexpr drawfx::Iface kCursor{"cIGZCursor", 15, kCursorSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFrameworkSlots = Table<6>({{5, Of(3, "GetSystemService", "uua")}});
inline constexpr drawfx::Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots.data(), false, drawfx::kTestTable};

constexpr uint32_t kWindowTag = 0x0c000000;
constexpr uint32_t kBarCount = 24;

struct Bar {
    Fake face;
    winfx::Win window;
    int32_t value;
};
inline Bar gBars[kBarCount]; // what the control manager makes
inline uint32_t gBarsMade;
inline winfx::Win gParent, gOwner;
inline Fake gManager, gControls, gCursors, gCursor[3], gFramework, gDraw, gOtherWeb;
inline Fake gScrollImages[3];
inline cGZRect gScrollBounds[3];

// What the world answers.
struct Answers {
    bool registered = true;   // the window manager knows the windows that messages go to
    uint32_t bars = kBarCount; // so many scroll bars can the control manager make
    bool takesKeys = false, takesLinks = true, dealsWithFailures = false; // the owner
    bool gameHand = true, hand = true, arrow = true; // the cursors there are
    bool webService = true, webClass = true;         // where a WWW system comes from
};
inline Answers gAnswers;

inline cGZWinHTML *gWindowUnderTest;

struct PageRequest {
    uint32_t id;
    std::string url;
};
inline std::deque<PageRequest> gPageRequests; // not answered yet
struct PostedMessage {
    void *target;
    WindowMessage message;
};
inline std::deque<PostedMessage> gPostedMessages; // not delivered yet

// How the WWW system answers for a page.
struct PageAnswer {
    bool succeeded = true;
    std::string text;
    uint32_t kind = cGZWWWOperation::kHTTP;
    uint32_t status = 0;
    bool hasTransaction = true, hasResponse = true;
};

inline uint32_t SendAnswer(uint32_t id, const PageAnswer &answer)
{
    cGZWWWOperation operation;
    operation.mId = id;
    operation.mKind = answer.kind;
    operation.mSucceeded = answer.succeeded;
    if (answer.succeeded) operation.mData = answer.text;
    // Of these the window reads one member each.
    alignas(8) uint8_t transactionMemory[sizeof(cRZHTTPTransaction)] = {}, responseMemory[sizeof(cRZHTTPMessage)] = {};
    auto *const transaction = reinterpret_cast<cRZHTTPTransaction *>(transactionMemory);
    auto *const response = reinterpret_cast<cRZHTTPMessage *>(responseMemory);
    ::new (&response->mBody) std::string(answer.text);
    static_assert(offsetof(cRZHTTPTransaction, mStatus) == offsetof(rzftp::cRZFTPTransfer, mStatus));
    transaction->mStatus = answer.status;
    transaction->mResponse = answer.hasResponse ? response : nullptr;
    operation.mTransaction = answer.hasTransaction ? transaction : nullptr;
    cRZMessage2Standard message;
    message.AddRef();
    message.SetType(cGZWWWSystem::kMessageDone);
    message.SetVoid1(&operation);
    message.SetVoid3(&operation);
    message.SetData2(answer.succeeded);
    const bool taken = CallAt<bool>(static_cast<cIGZMessageTarget2 *>(gWindowUnderTest), 3, static_cast<cIGZMessage2Standard *>(&message));
    std::destroy_at(&response->mBody);
    return taken;
}

inline constexpr const char *kSmallPage = "<HTML><BODY>the page</BODY></HTML>";

// "now" is answered before the request returns, "missing" likewise, "never" is refused.
inline uint32_t RequestPage(Fake &, const uint32_t *a)
{
    const std::string url = At<cRZURL>(a[0])->mText.mString;
    NoteString("requested", url);
    if (url.find("never") != std::string::npos) return 0;
    const uint32_t id = ++gLastRequest;
    PageAnswer answer;
    answer.text = kSmallPage;
    answer.succeeded = url.find("missing") == std::string::npos;
    if (answer.succeeded && url.find("now") == std::string::npos) {
        difftest::NotCounted bookkeeping;
        gPageRequests.push_back({id, url});
    } else {
        Note("answered", SendAnswer(id, answer));
    }
    return id;
}

inline uint32_t CancelRequest(Fake &, const uint32_t *a)
{
    difftest::NotCounted bookkeeping;
    const size_t pages = std::erase_if(gPageRequests, [&](const PageRequest &request) { return request.id == a[0]; });
    const size_t images = std::erase_if(gRequests, [&](const Request &request) { return request.id == a[0]; });
    return Bool(pages + images != 0);
}

// What the owner hears, and what it says to that.
inline uint32_t HearMessage(Fake &, const uint32_t *a)
{
    const auto &message = *At<WindowMessage>(a[0]);
    Note("heard", {message.id, Ptr(message.object), message.param3, gWindowUnderTest->mRefCount, gWindowUnderTest->mState});
    switch (message.id) {
    case cIGZWinHTML::kKeyMessage: Note("key", uint32_t(message.param2)); return Bool(gAnswers.takesKeys);
    case cIGZWinHTML::kLinkMessage:
    case cIGZWinHTML::kLoadFailedMessage:
        NoteString("URL", static_cast<const cIGZString *>(message.object2)->ToChar());
        return Bool(message.id == cIGZWinHTML::kLinkMessage ? gAnswers.takesLinks : gAnswers.dealsWithFailures);
    default: Note("state", uint32_t(message.param2)); return Bool(true);
    }
}

inline uint32_t PostMessage(Fake &, const uint32_t *a)
{
    difftest::NotCounted bookkeeping;
    const WindowMessage &message = *At<WindowMessage>(a[1]);
    const bool isFace = message.id == cIGZWinHTML::kPageLaidOutMessage;
    Note("posted", {message.id, isFace ? Ptr(message.object) : uint32_t(message.param1), uint32_t(message.param2), message.param3});
    gPostedMessages.push_back({At<void>(a[0]), message});
    return Bool(true);
}

inline uint32_t MakeScrollbar(Fake &, const uint32_t *a)
{
    if (gBarsMade == gAnswers.bars) return 0;
    Bar &bar = gBars[gBarsMade];
    const uint32_t id = 0x600 + 2 * gBarsMade++;
    bar.value = 0;
    bar.face.Reset<kScrollbar>(id);
    bar.face.owner = &bar;
    bar.face.refs = 1;
    bar.window.Reset(id + 1, a[0]);
    bar.window.f.iface = &filebrowserworld::kPartWindow;
    for (const unsigned slot : {4u, 7u, 8u, 12u}) bar.window.f.Returns(slot, 1u);
    bar.window.flags = cGZWin::kFlagOwnBuffer; // else cGZWin goes on to its children, as it does with windows of its own only
    bar.window.f.Returns(86, 1u);              // IsVisible
    bar.window.f.Returns(113, 1u);             // SetActiveChain
    bar.window.area[2] = 13;
    bar.window.area[3] = 11;
    bar.face.Returns(3, &bar.window.f);
    bar.face.On(5, [](Fake &f, const uint32_t *args) {
        static_cast<Bar *>(f.owner)->value = int32_t(args[0]);
        return Bool(true);
    });
    bar.face.On(6, [](Fake &f, const uint32_t *) { return uint32_t(static_cast<Bar *>(f.owner)->value); });
    return P(&bar.face);
}

// The window manager's: the parent lets go of the window.
inline uint32_t DestroyWindow(Fake &, const uint32_t *a)
{
    auto &children = gWindowUnderTest->mChildren->windows;
    auto *const window = At<ifaces::cIGZWin>(a[0]);
    if (std::ranges::find(children, window) == children.end()) return Bool(false); // it asks itself again
    if (gAnswers.registered) return CallAt<uint32_t>(static_cast<cGZWin *>(gWindowUnderTest), 22, a[0]); // RemoveAndDestroyChild
    children.remove(window);
    return Bool(false);
}

// To a page, which a window may drop before the message comes: the server holds it (cGZMessageServer2::GeneralMessagePostToTarget).
inline uint32_t PostCounted(Fake &self, const uint32_t *a)
{
    const uint32_t result = PostToPage(self, a);
    gPosts.back().target->AddRef();
    return result;
}
inline void ReleasePost(const Post &post)
{
    post.message->Release();
    post.target->Release();
}

inline uint32_t MakeForWindow(Fake &self, const uint32_t *a)
{
    if (a[0] != cIGZWWWSystem::kCLSID) return MakeObject(self, a);
    if (!gAnswers.webClass) return Bool(false);
    ++gOtherWeb.refs;
    *At<void *>(a[2]) = &gOtherWeb;
    return Bool(true);
}

inline void *__cdecl ControlManager() { return &gControls; }

struct Services {
    PageStandIns page;
    shape::CodePatch news{0x824632, shape::CodeOf(&filebrowserworld::GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&filebrowserworld::GameDelete)};
    shape::CodePatch frees{0x82540f, shape::CodeOf(&filebrowserworld::GameFree)};
    shape::StandIn controls{0x9c5baa, &GetCachedServiceObjectB, &ControlManager};
};

// After MakeWorld, which makes what the pages need.
inline void MakeWindowWorld(std::mt19937 &rng)
{
    gBarsMade = 0;
    gPageRequests.clear();
    gPostedMessages.clear();
    gWeb.On(18, &RequestPage);
    gWeb.On(24, &CancelRequest);
    gOtherWeb.Reset<kWeb>(0x507);
    gOtherWeb.On(18, &RequestPage);
    gOtherWeb.On(19, &RequestFromWeb);
    gOtherWeb.On(24, &CancelRequest);
    gClasses.On(3, &MakeForWindow);
    gServer.On(7, &PostCounted);
    for (cGZRect &bounds : gPictureBounds) { // 0x979af0 divides by the height
        ++bounds.bottom;
        ++bounds.right;
    }
    gScreen.Settle<30, 3>("bbb"); // ConvertRGBValueToNative
    gScreen.On(30, &NativeColor);

    gParent.Reset(0x601 + 2 * kBarCount, 0x77);
    gOwner.Reset(0x603 + 2 * kBarCount, 0x78);
    for (winfx::Win *window : {&gParent, &gOwner}) {
        window->f.iface = &filebrowserworld::kPartWindow;
        for (const unsigned slot : {56u, 59u}) // GetAreaPtr, GetScreenAreaPtr
            window->f.On(slot, [](Fake &f, const uint32_t *) { return P(static_cast<winfx::Win *>(f.owner)->area); });
        window->area[2] = 800;
        window->area[3] = 600;
        window->flags = winfx::kFlagVisible;
    }
    gOwner.f.On(3, &HearMessage);

    gManager.Reset<filebrowserworld::kManager>(0x680);
    gManager.Returns(33, &gCursors);
    gManager.On(13, &PostMessage);
    gManager.On(21, &DestroyWindow);
    gManager.On(22, [](Fake &, const uint32_t *) { return Bool(gAnswers.registered); });
    gControls.Reset<filebrowserworld::kControls>(0x681);
    gControls.On(17, &MakeScrollbar);
    gCursors.Reset<kCursors>(0x682);
    for (uint32_t i = 0; i < 3; ++i) gCursor[i].Reset<kCursor>(0x683 + i);
    gCursors.On(9, [](Fake &, const uint32_t *a) -> uint32_t {
        switch (a[0]) {
        case 0x12: return gAnswers.gameHand ? P(&gCursor[0]) : 0;
        case 0x11: return gAnswers.hand ? P(&gCursor[1]) : 0;
        default: return gAnswers.arrow ? P(&gCursor[2]) : 0;
        }
    });
    gFramework.Reset<kFramework>(0x686);
    gFramework.On(5, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] != cGZWWWSystem::kServiceId || !gAnswers.webService) return Bool(false);
        ++gWeb.refs;
        *At<void *>(a[2]) = &gWeb;
        return Bool(true);
    });
    gDraw.Reset<fx_slots::cIGZDrawContext>(0x687);
    gDraw.Settle<22, 1>("u"); // SetBlendMode
    gDraw.Settle<23, 1>("b"); // SetPremultipliedAlpha
    gDraw.Settle<24, 1>("b"); // SetTextureModulate
    for (uint32_t i = 0; i < 3; ++i) {
        gScrollBounds[i] = {0, 0, 20 + int32_t(rng() % 9), 30};
        MakeImage(gScrollImages[i], 0x688 + i, gScrollBounds[i]);
    }
}

inline void NoteWindowWorld()
{
    Note("cursors", {uint32_t(gCursor[0].refs), uint32_t(gCursor[1].refs), uint32_t(gCursor[2].refs)});
    Note("window's references", {uint32_t(gOwner.f.refs), uint32_t(gParent.f.refs), uint32_t(gOtherWeb.refs), uint32_t(gDraw.refs)});
    for (const Fake &image : gScrollImages) Note("scroll image", uint32_t(image.refs));
    for (uint32_t i = 0; i < gBarsMade; ++i) Note("bar", {uint32_t(gBars[i].face.refs), uint32_t(gBars[i].window.f.refs), uint32_t(gBars[i].value)});
    for (const PageRequest &request : gPageRequests) Note("page still asked for", request.id);
}

// Calls that change nothing and are not compared: the colour of the background as the screen has it, which the original also
// asks for when the page has one of its own (0x979a89), and when the WWW system is counted: Activate takes over the reference that
// the service came with, the original counts it anew (0x979f9a). NoteWorld compares the counts. And a scroll bar's question for its window.
inline bool IsLeftOut(const drawfx::Call &call)
{
    return (call.object == gGraphics.id && call.slot == 34) || (call.iface == &kWeb && (call.slot == 1 || call.slot == 2)) ||
           (call.iface == &kScrollbar && call.slot == 3);
}

// Runs a case on both sides, in the same world, and compares.
template <class Run> void InBothWindowWorlds(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    const Answers answers = gAnswers;
    InBothWorlds(ctx, what, seed, [&](bool ours) {
        gAnswers = answers;
        drawfx::Cells cells;
        cells.Set(0x10c9378, static_cast<const void *>(&gFramework));
        std::mt19937 rng(seed + 77);
        MakeWindowWorld(rng);
        difftest::AllocationCounter heap;
        run(ours);
        heap.Stop();
        Note("blocks left", uint32_t(heap.Blocks()));
        NoteWindowWorld();
    }, &IsLeftOut);
    gAnswers = answers;
}

// ---- a window of either side ----

class LiveWindow {
public:
    LiveWindow(difftest::Context &context, bool isOurs) : ctx(context), ours(isOurs)
    {
        void *const memory = std::memset(::operator new(sizeof(cGZWinHTML)), 0xcd, sizeof(cGZWinHTML));
        drawfx::AddRange(memory, sizeof(cGZWinHTML), kWindowTag);
        mWindow = ours ? ::new (memory) cGZWinHTML : ctx.Original<cGZWinHTML *(__thiscall *)(void *)>(0x978bd1)(memory);
        gWindowUnderTest = mWindow;
    }
    LiveWindow(const LiveWindow &) = delete;
    LiveWindow &operator=(const LiveWindow &) = delete;

    // Virtual calls through this are the side's own.
    cGZWinHTML *operator->() const { return mWindow; }
    cGZWinHTML *Get() const { return mWindow; }
    cGZWin *Window() const { return mWindow; }
    cIGZWinHTML *Html() const { return mWindow; }
    cIGZMessageTarget2 *Target() const { return mWindow; }

    // What is not virtual.
    template <class R, class... Params, class... Args> R Call(uint32_t rva, R (cGZWinHTML::*member)(Params...), Args... args) const
    {
        if (ours) return (mWindow->*member)(args...);
        return ctx.Original<R(__thiscall *)(cGZWinHTML *, Params...)>(rva)(mWindow, args...);
    }

    // The windows and services around it.
    void Place() const
    {
        mWindow->mRefCount = 1;
        mWindow->mID = 0x4711;
        mWindow->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gManager);
        mWindow->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDraw);
        mWindow->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent.f);
        mWindow->mUserData = P(&gOwner.f);
    }

    void Destroy(bool byRelease)
    {
        if (byRelease) {
            Note("released", mWindow->Release());
        } else {
            if (ours) mWindow->cGZWinHTML::~cGZWinHTML();
            else ctx.Original<void(__thiscall *)(cGZWinHTML *)>(0x978d79)(mWindow);
            ::operator delete(static_cast<void *>(mWindow));
        }
        mWindow = gWindowUnderTest = nullptr;
    }

    difftest::Context &ctx;
    const bool ours;

private:
    cGZWinHTML *mWindow;
};

inline void NoteURL(const char *label, cRZURL &url)
{
    NoteString(label, url.mText.mString);
    NoteString("host", url.GetHost()->mString);
    NoteString("path", url.GetPath()->mString);
    Note("kind", {url.GetKind(), url.IsRelative()});
}

// All that a window is.
inline void NoteWindow(const LiveWindow &window)
{
    cGZWinHTML &w = *window.Get();
    const auto *const words = reinterpret_cast<const uint32_t *>(&w);
    const auto side = window.ours ? vtpair::Side::Ours : vtpair::Side::Original;
    Note("tables", {vtpair::IsTableOf(words[0], side, cGZWinHTML::kVTable), vtpair::IsTableOf(words[0xf8 / 4], side, cGZWinHTML::kHTMLVTable),
                    vtpair::IsTableOf(words[0xfc / 4], side, cGZWinHTML::kTargetVTable)});
    Note("window", {w.mRefCount, w.mID, w.mFlags, w.mBackgroundColor, w.mNeedsRedraw, Ptr(w.mParent), Ptr(w.mTargetBuffer), Ptr(w.mCursor)});
    NoteString("caption", w.mCaption.mString);
    NoteArea("area", w.mArea);
    NoteArea("local area", w.mLocalArea);
    for (ifaces::cIGZWin *child : w.mChildren->windows) Note("child", Ptr(child));
    if (!w.mPage) w.mLayout.mDocument = nullptr; // the page that was, which nothing asks for without mPage
    NoteLayoutState(w.mLayout);
    for (const uint32_t word : w.mUnused178) Note("178", word);
    for (const uint32_t word : w.mUnused1c4) Note("1c4", word);
    Note("cursors", {Ptr(w.mLinkCursor), Ptr(w.mPageCursor)});
    NoteString("missing image", w.mMissingImageName.mString);
    Note("flags", w.mPageFlags);
    Note("margins", {uint32_t(w.mMarginLeft), uint32_t(w.mMarginTop), uint32_t(w.mMarginRight), uint32_t(w.mMarginBottom)});
    Note("scroll bars", {Ptr(w.mVerticalScrollbar), Ptr(w.mHorizontalScrollbar), Ptr(w.mVerticalScrollImage), Ptr(w.mHorizontalScrollImage)});
    NoteRect("vertical image", w.mVerticalScrollImageRect);
    NoteRect("horizontal image", w.mHorizontalScrollImageRect);
    Note("look", {w.mOutlineColor, Ptr(w.mImageLoader), w.mBlinkPhase});
    for (const uint32_t size : w.mFontSizes) Note("size", size);
    NoteURL("base URL", w.mBaseURL);
    NoteURL("URL", w.mURL);
    NoteURL("requested URL", w.mRequestedURL);
    Note("loading", {Ptr(w.mWWWSystem), uint32_t(w.mState), w.mRequest});
    NoteString("proportional", w.mProportionalFace.mString);
    NoteString("fixed", w.mFixedFace.mString);
    NoteRect("marked", w.mMarkedRect);
    NoteText("error page", w.mErrorPage);
    if (w.mWaitingPage) {
        NoteString("waits", w.mWaitingPage->GetSource()->mString);
        NoteText("waits from", w.mWaitingPage->mURL);
        NoteString("in", w.mWaitingPage->mProportionalFont.face.mString);
        NoteString("in", w.mWaitingPage->mFixedFont.face.mString);
        Note("waits for", Ptr(w.mWaitingPage->mWWWSystem));
    }
    Note("page", w.mPage != nullptr);
    if (w.mPage) NotePage(w.mPage);
}

} // namespace winhtmlfx
