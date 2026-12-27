// Differential tests for the class cGZWinHTML (src/gz/cGZWinHTML.size.cpp, cGZWinHTMLView.size.cpp).
//
// Each side makes its window with its own constructor (0x978bd1) and is called through its own three tables, in the world of
// tests/gz_win_html_world.h. What the window calls runs for real on both sides: cGZWin, the pages, their layout and drawing,
// the URLs. After every step the results, all calls on the fakes, the messages the owner hears and everything the window and
// its page are afterwards are compared, and at the end the references and the blocks left behind.
//
// GZWinHTML_Use is a window in use: random calls of every slot of its own, with the messages it posts and the answers it waits
// for coming in between. GZWinHTML_Scrollbars has the two bars in every state; the others are what random use seldom meets.
//
// Narrowings:
// - 0x979100 (DoMessage): the page about a failure is in our words, not those that 0x979225 passes; its code is
//   compared (SettleFailurePage).
// - 0x97a97a (UpdateScrollbars): not with the horizontal bar alone, for which the original calls a vertical one that is not
//   there (0x97aa4d). GZWinHTML_HorizontalAlone checks ours.
// - 0x979273 (the WWW system's answers): not a failure without a transaction (a file's), which the original reads all the same
//   (0x979331), nor that of an FTP transfer, which it takes for an HTTP transaction. GZWinHTML_OtherFailures checks ours.
//
// Preconditions:
// - 0x97aa93, 0x979cb6, 0x97a453 (SetScrollPos, GetAnchorBounds, ScrollToAnchor): there is a page with a body: they ask it
//   unchecked (0x97aadc, 0x979cbd, 0x97a45f).
// - 0x9799ff (Draw): a background image has a height (0x979af0 divides by it), and a marked place is drawn only with a draw
//   context (0x979c2e).
// - 0x97ad92 (SetWWWSystem): the system is not taken away while it has a request of the window: 0x978ff4 cancels it unchecked.
// - A page without a WWW system names no pictures: 0x986d01 asks for them unchecked.
// - A page's own message does not reach a page that the window has dropped meanwhile: cHTMLDocument::DoMessage then posts another
//   through a message server that it has let go of (0x9834ef).
// - 0x97a97a: a window with a scroll bar is not just as high (wide) as its margins: 0x97a9e5 divides by what is left.
// - 0x97adcc (Teardown): a window that was never activated is taken apart without a page: 0x97add6 returns before it lets go of
//   the page (ORIGINAL-BUG).
//
// What the window reaches (GZWinHTML_Use, which calls all of it, and GZWinHTML_Scrollbars for the bars):
// its life: 0x978bd1 0x978d79 0x978e25 0x97a34a 0x979100 0x979e87 0x97adcc
// as a window: 0x97a511 0x9799ff 0x97a5f5 0x979452 0x979846 0x9798f0 0x97988c 0x979959 0x9799d0 0x9793a4
// as an HTML window: 0x97ad92 0x979dc3 0x979e46 0x97aa93 0x979cb6 0x97a453 0x979d1b 0x97a819 0x97a792 0x979e1d 0x979df4
//   0x979e5d 0x979dca 0x97ab94 0x97ad51 0x97a58f 0x97a734 0x979ce6 0x97a5cd 0x97a725 0x978fce 0x97906b 0x97a627 0x97a645
//   0x97904b 0x97a290 0x979d90 0x97a65d 0x97ab4f 0x97ab6d
// as the WWW system's listener: 0x979273
// its own: 0x97a1c0 0x97a037 0x97a3ae 0x97a69e 0x97a2da 0x97aefc 0x978e4a 0x97a3d6 0x97a8a0 0x97a97a 0x97a2a3
// through the tables also: the adjustors of QueryInterface (0x97a398, 0x97a3a3), and what is folded with other classes:
//   SetStyle (0x4799d0), Release (0x932619), GetWindow (0x5b8509), GetPageFlags (0x254680), cGZWin's other slots
#include "gz_win_html_world.h"

#include "rz/RZAtomicExchange.h"

namespace {

using namespace winhtmlfx;

const vtpair::Entry kPairs[] = {
    {"cGZWinHTML", cGZWinHTML::kVTable, &cGZWinHTML::OwnVTable},
    {"cGZWinHTML (cIGZWinHTML)", cGZWinHTML::kHTMLVTable, &cGZWinHTML::OwnHTMLVTable},
    {"cGZWinHTML (cIGZMessageTarget2)", cGZWinHTML::kTargetVTable, &cGZWinHTML::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kPairs);

int32_t Within(std::mt19937 &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }

// What a page is made of. No MAP, which the page leaks a part of, and no LINK (gz_html_document_page.cpp, 0x97e5d4, 0x9885a5).
std::string RandomPage(std::mt19937 &rng, bool hasPictures)
{
    static const char *const kBodies[] = {"<BODY>", "<BODY>", "<BODY BGCOLOR=#102030>", "<BODY BACKGROUND=now.gif>",
                                          "<BODY BACKGROUND=now-1.gif BGPROPERTIES=FIXED>", "<BODY BACKGROUND=a.gif BGCOLOR=red>"};
    static const char *const kParts[] = {
        "<P>Some words, enough of them to fill a line or two of the window, if it is not a wide one.</P>",
        "<A HREF=\"b.html\">a link to follow</A> ", "<A HREF=\"http://other/now\">another one</A><BR>",
        "<A NAME=one>a place</A><BR>", "<A NAME=two HREF=\"#one\">both of them</A> ", "<A NAME=far>far away</A> <BR>",
        "<BR><BR><BR><BR><BR><BR><BR><BR><BR><BR><BR><BR><BR><BR><BR>", "<TABLE WIDTH=900><TR><TD>wide<TD><A NAME=right>right</A></TABLE>",
        "<BLINK>on and off</BLINK>", "<IMG SRC=a.gif WIDTH=30 HEIGHT=300>", "<IMG SRC=now.gif>", "<A HREF=\"\">nowhere</A>"};
    switch (rng() % 14) {
    case 0: return "no more than a text";
    case 1: return "<!DOCTYPE xml PUBLIC><HTML>not one of ours</HTML>";
    case 2: return "<HTML></HTML>";
    }
    std::string page = "<HTML>";
    if (rng() % 3 == 0) page += "<HEAD><BASE HREF=\"http://base/dir/x.html\"></HEAD>";
    const auto add = [&](const std::string &part) {
        if (hasPictures || part.find(".gif") == std::string::npos) page += part;
    };
    add(Pick(rng, kBodies));
    for (uint32_t n = 1 + rng() % 9; n; --n) add(Pick(rng, kParts));
    return page + "</BODY></HTML>";
}

constexpr const char *kAddresses[] = {"http://host/dir/page.html", "http://host/now", "next.html", "missing.html", "http://never/x", "",
                                      "/now/2.html", "#one", "file://c:/pages/a.html"};

void RandomAnswers(uint32_t seed)
{
    std::mt19937 rng(seed ^ 0x51ed270b);
    const auto mostly = [&] { return rng() % 8 != 0; };
    gAnswers = {};
    gAnswers.registered = mostly();
    gAnswers.bars = mostly() ? kBarCount : 0;
    gAnswers.takesKeys = !mostly();
    gAnswers.takesLinks = rng() % 4 != 0;
    gAnswers.dealsWithFailures = rng() % 4 == 0;
    gAnswers.gameHand = rng() % 2;
    gAnswers.hand = rng() % 2;
    gAnswers.arrow = mostly();
    gAnswers.webService = rng() % 3 != 0;
    gAnswers.webClass = mostly();
}

// How often the interesting things happened, so that the test can say when it stopped looking at them.
struct Seen {
    uint32_t pages = 0, refused = 0, bars = 0, links = 0, failures = 0, drawn = 0, moved = 0, tiles = 0;
};

class Session {
public:
    Session(difftest::Context &ctx, bool ours, uint32_t seed, Seen &seen) : mSeen(seen), mRandom(seed), mCounts(ours), mWindow(ctx, ours) {}

    void Run()
    {
        NoteWindow(mWindow);
        mWindow.Place();
        SetArea();
        if (mRandom() % 3 == 0) mWindow->mURL.SetText(&mStartURL, true); // Activate loads it
        if (mRandom() % 4 == 0) mWindow->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        for (uint32_t n = mRandom() % 3; n; --n) Setting(); // before it is activated
        if (mRandom() % 4 == 0) {
            mWindow->SetWWWSystem(reinterpret_cast<cIGZWWWSystem *>(&gWeb));
            Load(); // which it does not do yet
        }
        Note("activated", mWindow->Activate());
        NoteWindow(mWindow);
        if (mRandom() % 3) {
            LoadHTML();
            Draw();
        }
        for (uint32_t step = 6 + mRandom() % 14; step; --step) {
            Step();
            NoteWindow(mWindow);
        }
        End();
    }

private:
    cHTMLBODY *Body() const { return mWindow->mPage ? mWindow->mPage->GetBody() : nullptr; }

    void SetArea()
    {
        const int32_t left = Within(mRandom, 0, 30), top = Within(mRandom, 0, 30);
        mWindow->SetArea(left, top, left + Within(mRandom, 60, 400), top + Within(mRandom, 30, 300));
    }

    // To another place, as large as before.
    void Move()
    {
        const auto &area = mWindow->mArea;
        const int32_t x = Within(mRandom, -9, 9), y = Within(mRandom, -9, 9);
        mWindow->SetArea(area[0] + x, area[1] + y, area[2] + x, area[3] + y);
    }

    void LoadHTML()
    {
        const std::string html = RandomPage(mRandom, mWindow->mWWWSystem != nullptr);
        const cRZString url(Pick(mRandom, kAddresses));
        const bool isShown = mWindow->LoadHTML(&html, &url);
        Note("shown", isShown);
        if (mCounts) ++(isShown ? mSeen.pages : mSeen.refused);
    }

    void Draw()
    {
        mWindow->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        if (mRandom() % 5 == 0 && mWindow->mDrawContext) mWindow->mMarkedRect = {3, 4, Within(mRandom, 3, 50), Within(mRandom, 4, 60)};
        gClock = mRandom();
        if (mRandom() % 8 == 0) mWindow->mLocalArea[2] -= Within(mRandom, 0, 9); // resized without SetArea: Draw looks again
        if (mCounts && Body() && Body()->mImage) ++mSeen.tiles;
        Note("drawn", mWindow->Draw());
        if (mCounts && Body()) ++mSeen.drawn;
        if (mCounts && mWindow->mVerticalScrollbar) ++mSeen.bars;
    }

    void Step()
    {
        switch (mRandom() % 18) {
        case 0:
        case 1: LoadHTML(); break;
        case 2:
        case 3:
            Load();
            if (mRandom() % 2) Answer();
            break;
        case 4: Answer(); break;
        case 5:
        case 6: Deliver(); break;
        case 7:
        case 8: Draw(); break;
        case 9:
        case 10: Mouse(); break;
        case 11:
        case 12: Key(); break;
        case 13: Scroll(); break;
        case 14: Setting(); break;
        case 15: Ask(); break;
        case 16:
            if (mRandom() % 2) SetArea();
            else Move();
            break;
        default: Rest(); break;
        }
    }

    void Load()
    {
        const cRZString address(Pick(mRandom, kAddresses));
        const bool reload = mRandom() % 3 == 0;
        switch (mRandom() % 5) {
        case 0: {
            const cRZURL url(&address);
            Note("loads", mWindow->LoadURL(&url, reload));
            break;
        }
        case 1: Note("loads", mWindow->Load(&address, reload)); break;
        case 2: { // the page shown
            const cRZString shown(mWindow->mURL.mText);
            Note("loads", mWindow->Load(&shown, reload));
            break;
        }
        case 3: Note("loads", mWindow->LoadAppended(&address)); break;
        default: Note("stopped", mWindow->Stop()); break;
        }
    }

    void Answer()
    {
        if (gPageRequests.empty() || mRandom() % 6 == 0) { // one of the images, or late
            if (!gRequests.empty()) {
                const Request request = gRequests.front();
                gRequests.erase(gRequests.begin());
                htmlfx::Answer(request, mRandom() % 4 != 0, false, request.url);
                return;
            }
            PageAnswer answer;
            answer.text = kSmallPage;
            answer.succeeded = mRandom() % 2;
            Note("answered", SendAnswer(0x999, answer));
            return;
        }
        const PageRequest request = gPageRequests.front();
        gPageRequests.pop_front();
        PageAnswer answer;
        answer.succeeded = mRandom() % 3 != 0;
        answer.status = 400 + mRandom() % 100;
        answer.kind = mRandom() % 2 ? cGZWWWOperation::kHTTP : cGZWWWOperation::kFile;
        answer.hasResponse = mRandom() % 3 != 0;
        if (mRandom() % 5) answer.text = answer.succeeded ? RandomPage(mRandom, mWindow->mWWWSystem != nullptr) : "<HTML>There is no such page.</HTML>";
        if (mCounts && !answer.succeeded) ++mSeen.failures;
        Note("answered", SendAnswer(request.id, answer));
    }

    void Deliver()
    {
        if (!gPosts.empty() && mRandom() % 2) { // the page's own
            const Post post = gPosts.front();
            gPosts.erase(gPosts.begin());
            // A page that the window dropped has no server any more, which it asks unchecked (0x9834ef).
            if (mWindow->mPage && post.target == mWindow->mPage) Note("delivered", post.target->DoMessage(static_cast<cIGZMessage2Standard *>(post.message)));
            ReleasePost(post);
            return;
        }
        if (gPostedMessages.empty()) { // what the window leaves to cGZWin
            WindowMessage message{};
            message.id = 0x7abe0000;
            Note("delivered", mWindow.Window()->DoMessage(AsTargetMessage(&message)));
            return;
        }
        PostedMessage posted = gPostedMessages.front();
        gPostedMessages.pop_front();
        if (posted.target != mWindow.Window()) return;
        // An error page of no text (the window itself keeps none: 0x979273 looks at the length).
        if (posted.message.id == cGZWinHTML::kPageFailedMessage && !mWindow->mErrorPage && mRandom() % 4 == 0) {
            mWindow->mErrorPage = new cRZString;
        }
        Note("delivered", mWindow.Window()->DoMessage(AsTargetMessage(&posted.message)));
        if (posted.message.id == cGZWinHTML::kPageFailedMessage) SettleFailurePage();
        if (mCounts && mWindow->mPage) ++mSeen.pages;
    }

    // The page about a failure is worded anew (0xe5be00): of its text only what follows the colon is compared, the code.
    void SettleFailurePage()
    {
        if (!mWindow->mWaitingPage) return;
        const std::string &source = mWindow->mWaitingPage->GetSource()->mString;
        if (source.starts_with('<') || source.find(':') == std::string::npos) return;
        NoteString("code", source.substr(source.find(':')));
        const cRZString same("It could not be loaded.");
        mWindow->mWaitingPage->SetSource(&same);
    }

    // Somewhere in the window, mostly on something of the page.
    void Mouse()
    {
        int32_t x = Within(mRandom, -5, 300), y = Within(mRandom, -5, 200);
        cHTMLElement *target = nullptr;
        if (cHTMLBODY *const body = Body(); body && mRandom() % 6) {
            std::vector<cHTMLElement *> elements;
            ForEachElement(body, [&](cHTMLElement *element) {
                if (element->mKind == cHTMLElement::kText || element->mKind == cHTMLElement::kAnchor) elements.push_back(element);
            });
            if (!elements.empty()) {
                target = elements[mRandom() % elements.size()];
                const cGZRect &place = target->mBounds, &area = mWindow->mLayout.mArea;
                if (mRandom() % 2) Note("scrolls", ScrollTo(place));
                const cGZRect &view = mWindow->mLayout.mView;
                x = place.left + 1 - view.left + area.left;
                y = place.top + 1 - view.top + area.top;
            }
        }
        const std::string before = mWindow->mRequestedURL.mText.mString;
        switch (mRandom() % 4) {
        case 0: Note("mouse", mWindow->OnMouseDown(x, y, mRandom() % 4)); break;
        case 1: Note("mouse", mWindow->OnMouseUp(x, y, mRandom() % 4)); break;
        case 2: Note("mouse", mWindow->OnMouseMove(x, y, mRandom() % 4)); break;
        default: {
            cHTMLElement *found = nullptr;
            const bool isFound = mWindow.Call(0x97a2da, &cGZWinHTML::FindElementAt, &found, x, y);
            Note("found", {isFound, isFound ? uint32_t(found->mKind) : 0u});
            break;
        }
        }
        if (mCounts && before != mWindow->mRequestedURL.mText.mString) ++mSeen.links;
    }
    bool ScrollTo(const cGZRect &place)
    {
        mWindow->SetScrollPos(place.left - 5, place.top - 5);
        return true;
    }

    void Key()
    {
        static constexpr uint32_t kKeys[] = {0x21, 0x22, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x28, 'R', 'Q'};
        const cGZRect before = mWindow->mLayout.mView;
        if (Body() && mRandom() % 3 == 0) { // from near the page's end
            int32_t size[2];
            mWindow->GetContentSize(size);
            const cGZRect &view = mWindow->mLayout.mView;
            mWindow->SetScrollPos(size[0] - (view.right - view.left) - Within(mRandom, 0, 9), size[1] - (view.bottom - view.top) - Within(mRandom, 0, 30));
        }
        for (uint32_t n = 1 + mRandom() % 3; n; --n) {
            const uint32_t key = Pick(mRandom, kKeys);
            const uint32_t modifiers = mRandom() % 3 ? 2 : mRandom() % 16;
            if (mRandom() % 5) {
                Note("key", mWindow->OnKeyDown(key, modifiers));
            } else {
                gManager.Returns(29, mRandom() % 4 ? nullptr : static_cast<const void *>(mWindow.Window())); // GetCapture
                Note("wheel", mWindow->OnMouseWheel(5, 6, 0, Within(mRandom, -350, 350)));
            }
            Note("view", {uint32_t(mWindow->mLayout.mView.left), uint32_t(mWindow->mLayout.mView.top), uint32_t(mWindow->mLayout.mView.right),
                          uint32_t(mWindow->mLayout.mView.bottom)});
        }
        if (mCounts && !(before == mWindow->mLayout.mView)) ++mSeen.moved;
    }

    void Scroll()
    {
        static constexpr const char *kNames[] = {"one", "TWO", "far", "right", "none"};
        cGZRect bounds = {71, 72, 73, 74};
        int32_t size[2] = {71, 72};
        if (mRandom() % 2) mWindow->GetContentSize(size); // which lays the page out
        Note("content", {uint32_t(size[0]), uint32_t(size[1])});
        if (Body()) { // asked for unchecked: 0x97aadc, 0x979cbd, 0x97a45f
            const cRZString name(Pick(mRandom, kNames));
            Note("has anchor", mWindow->GetAnchorBounds(&name, &bounds));
            NoteRect("anchor", bounds);
            if (mRandom() % 2) Note("scrolled", mWindow->ScrollToAnchor(&name));
            else mWindow->SetScrollPos(Within(mRandom, -30, 300), Within(mRandom, -30, 500));
        }
        if (Bar *const bar = VerticalBar()) {
            const uint32_t command = mRandom() % 4 ? 0x887113a3u : 5u;
            bar->value = Within(mRandom, 0, 90);
            Note("command", mWindow->OnCommand(command, mRandom() % 4 ? bar->window.id : 0x55));
        }
        int32_t left = 0, top = 0;
        mWindow->GetScrollPos(&left, &top);
        Note("at", {uint32_t(left), uint32_t(top)});
    }
    Bar *VerticalBar() const
    {
        const auto *const fake = reinterpret_cast<Fake *>(mWindow->mVerticalScrollbar);
        return fake ? static_cast<Bar *>(fake->owner) : nullptr;
    }

    void Setting()
    {
        static constexpr const char *kFaces[] = {"", "Arial", "other", "none, other"};
        const uint32_t which = mRandom() % 14;
        Note("setting", which);
        switch (which) {
        case 0: mWindow->SetMargins(Within(mRandom, 0, 9), Within(mRandom, 0, 9), Within(mRandom, 0, 25), Within(mRandom, 0, 9)); break;
        case 1: {
            uint32_t sizes[7];
            for (uint32_t &size : sizes) size = 5 + mRandom() % 30;
            if (mRandom() % 4 == 0) sizes[0] = 0;
            mWindow->SetFontSizes(sizes);
            break;
        }
        case 2: {
            const cRZString proportional(Pick(mRandom, kFaces)), fixed(Pick(mRandom, kFaces));
            mWindow->SetFonts(proportional, fixed);
            break;
        }
        // Not kHorizontalScrollbar: with that bar alone the original has no bar to tell of the view (0x97aa4d).
        case 3: mWindow->SetPageFlag(1u << Pick(mRandom, kFlagBits)); break;
        case 4: mWindow->ClearPageFlag(1u << Pick(mRandom, kFlagBits)); break;
        case 5: mWindow->SetPageFlags(mRandom() % 256 & ~cIGZWinHTML::kHorizontalScrollbar); break;
        case 6:
        case 7: {
            cGZRect rect = {1, 2, 11, 12};
            if (mRandom() % 2) rect = {};
            Fake *const image = mRandom() % 4 ? &gScrollImages[mRandom() % 3] : nullptr;
            auto *const face = reinterpret_cast<cIGZLegacyImage *>(image);
            Note("set", which == 6 ? mWindow->SetVerticalScrollbarImage(face, &rect) : mWindow->SetHorizontalScrollbarImage(face, &rect));
            break;
        }
        case 8: {
            const cRZString name("other.jpg");
            mWindow->SetMissingImageName(name);
            break;
        }
        case 9: {
            const cRZString url(Pick(mRandom, kAddresses));
            Note("set", mWindow->SetBaseURL(&url));
            break;
        }
        case 10: {
            Fake *web = Pick(mRandom, kWebs);
            if (!web && mWindow->mState == cIGZWinHTML::kLoading) web = &gWeb;
            Note("set", mWindow->SetWWWSystem(reinterpret_cast<cIGZWWWSystem *>(web)));
            break;
        }
        case 11: mWindow->SetBackgroundColor(uint8_t(mRandom()), uint8_t(mRandom()), uint8_t(mRandom())); break;
        case 12: mWindow->mOutlineColor = mRandom(); break;
        default: mWindow->mDrawContext = mRandom() % 4 ? reinterpret_cast<cIGZDrawContext *>(&gDraw) : nullptr; break;
        }
        if (!mWindow->mDrawContext) mWindow->mMarkedRect = {}; // drawn unchecked (0x979c2e)
    }
    static constexpr uint32_t kFlagBits[] = {1, 3, 4, 5, 6, 7, 9};
    static inline Fake *const kWebs[] = {&gWeb, &gOtherWeb, nullptr, &gWeb};

    void Ask()
    {
        cRZString url("before");
        Note("has URL", mWindow->GetURL(&url));
        NoteString("URL", url.mString);
        Note("has URL", mWindow->GetRequestedURL(&url));
        NoteString("requested", url.mString);
        std::string source("before");
        Note("has source", mWindow->GetSource(&source));
        NoteString("source", source);
        int32_t margins[4] = {};
        mWindow->GetMargins(&margins[0], &margins[1], &margins[2], &margins[3]);
        for (const int32_t margin : margins) Note("margin", uint32_t(margin));
        Note("state", {mWindow->GetState(), mWindow->GetPageFlags(), Ptr(mWindow->GetWindow())});
        const uint32_t style = mRandom();
        Note("style", mWindow->SetStyle(style));
        Note("style", {mWindow->GetStyle(), uint32_t(mWindow->mStyle)});
        const int32_t *const anchors = mWindow->GetAnchorAreaPtr();
        Note("anchor area", {uint32_t(reinterpret_cast<const uint8_t *>(anchors) - reinterpret_cast<const uint8_t *>(mWindow.Window()))});
        for (uint32_t bit = 0; bit < 10; ++bit) Note("flag", mWindow->HasPageFlag(1u << bit));
        for (const bool vertical : {true, false}) {
            cIGZLegacyImage *image = nullptr;
            cGZRect rect = {71, 72, 73, 74};
            Note("has image", vertical ? mWindow->GetVerticalScrollbarImage(&image, &rect) : mWindow->GetHorizontalScrollbarImage(&image, &rect));
            Note("image", Ptr(image));
            NoteRect("rect", rect);
        }
        for (const uint32_t iid : {1u, cIGZWinHTML::kIid, cIGZWin::kIid, cIGZMessageTarget2::kMessageTarget2Iid, 0x1234u}) {
            for (void *const face : {static_cast<void *>(mWindow.Window()), static_cast<void *>(mWindow.Html()), static_cast<void *>(mWindow.Target())}) {
                void *out = nullptr;
                const bool answers = CallAt<bool>(face, 0, iid, &out);
                Note("answers", {answers, Ptr(out)});
                Note("references", CallAt<uint32_t>(face, 1));
                Note("references", CallAt<uint32_t>(face, 2));
                if (answers) Note("references", CallAt<uint32_t>(face, 2));
            }
        }
    }

    void Rest()
    {
        const uint32_t which = mRandom() % 9;
        Note("rest", which);
        switch (which) {
        case 0:
        case 1: Note("tick", mWindow->OnTick(mRandom() % 3000)); break;
        case 2: Note("changed", mWindow.Call(0x97a69e, &cGZWinHTML::UpdateLayoutArea)); break;
        case 3: mWindow.Call(0x97a3ae, &cGZWinHTML::InvalidateLayout); break;
        case 4: Note("shown", mWindow.Call(0x97a037, &cGZWinHTML::ShowWaitingPage)); break;
        case 5: {
            const cRZString url(Pick(mRandom, kAddresses));
            Note("follows", mWindow->FollowLink(&url));
            break;
        }
        case 6: { // no message of the WWW system's
            cRZMessage2Standard message;
            message.AddRef();
            message.SetType(0x1234);
            Note("taken", CallAt<bool>(mWindow.Target(), 3, static_cast<cIGZMessage2Standard *>(&message)));
            break;
        }
        case 7: Note("activated", mWindow->Activate()); break;
        default:
            Note("torn down", mWindow->Teardown());
            Note("torn down", mWindow->Teardown());
            Note("activated", mWindow->Activate());
            break;
        }
    }

    void End()
    {
        // By its owner, or by its destructor. (Not activated, it would keep its page: 0x97add6.)
        if (mRandom() % 2) Note("torn down", mWindow->Teardown());
        NoteWindow(mWindow);
        const bool isLast = mWindow->mRefCount == 1;
        mWindow.Destroy(isLast && mRandom() % 2);
        for (const Post &post : gPosts) ReleasePost(post);
        gPosts.clear();
    }

    Seen &mSeen;
    std::mt19937 mRandom;
    const bool mCounts;
    const cRZString mStartURL{"http://start/page.html"};
    LiveWindow mWindow;
};

} // namespace

DIFF_TEST(GZWinHTML_Use, 0x978bd1)
{
    const Services services;
    Seen seen;
    for (uint32_t seed = 0; seed < 1500 && ctx.failures.empty(); ++seed) {
        RandomAnswers(seed);
        InBothWindowWorlds(ctx, "window", seed, [&](bool ours) { Session(ctx, ours, seed, seen).Run(); });
    }
    gAnswers = {};
    if (!ctx.failures.empty()) return;
    if (seen.pages < 500 || seen.refused < 50 || seen.bars < 50 || seen.links < 20 || seen.failures < 50 || seen.drawn < 500 || seen.moved < 100 ||
        seen.tiles < 50) {
        ctx.Fail("only %u pages, %u refused, %u with bars, %u links, %u failures, %u drawn, %u moved, %u with an image", seen.pages, seen.refused,
                 seen.bars, seen.links, seen.failures, seen.drawn, seen.moved, seen.tiles);
    }
}

// The two scroll bars in every state, with pages of made-up sizes. The horizontal one is never there without the other.
DIFF_TEST(GZWinHTML_Scrollbars, 0x97aefc)
{
    const Services services;
    uint32_t both = 0, removed = 0;
    for (uint32_t seed = 0; seed < 800 && ctx.failures.empty(); ++seed) {
        gAnswers = {};
        gAnswers.registered = seed % 9 != 0;
        gAnswers.bars = seed % 7 == 0 ? 0 : seed % 7 == 1 ? 1 : kBarCount;
        InBothWindowWorlds(ctx, "scroll bars", seed, [&](bool ours) {
            std::mt19937 rng(seed);
            LiveWindow window(ctx, ours);
            window.Place();
            window->SetArea(0, 0, Within(rng, 80, 300), Within(rng, 60, 200));
            window->Activate();
            const std::string html = "<HTML><BODY><TABLE WIDTH=900><TR><TD>wide</TABLE><IMG SRC=a.gif WIDTH=9 HEIGHT=800>";
            const cRZString url("http://host/page.html");
            window->ClearPageFlag(cIGZWinHTML::kVerticalScrollbar);
            window->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
            window->LoadHTML(&html, &url);
            window->Draw();
            cHTMLBODY &body = *window->mPage->GetBody();

            for (int step = 0; step < 14; ++step) {
                cIGZWinScrollbar *&vertical = window->mVerticalScrollbar, *&horizontal = window->mHorizontalScrollbar;
                const bool v = rng() % 2, h = rng() % 2;
                const uint32_t what = rng() % 10;
                Note("step", what);
                switch (what) {
                case 0:
                case 1:
                case 2: {
                    const cGZRect &view = window->mLayout.mView;
                    // One more than the view is where a bar is wanted.
                    body.mBounds.right = view.right - view.left + (rng() % 3 ? Within(rng, -1, 1) : 400);
                    body.mBounds.bottom = view.bottom - view.top + (rng() % 3 ? Within(rng, -1, 1) : 700);
                    const bool isTall = body.mBounds.bottom > view.bottom - view.top, isWide = body.mBounds.right > view.right - view.left;
                    const bool willHaveVertical = window->mPageFlags & 8 ? isTall : vertical != nullptr;
                    const bool willHaveHorizontal = window->mPageFlags & 4 ? isWide : horizontal != nullptr;
                    if (willHaveHorizontal && !willHaveVertical) break;
                    if (ours) removed += vertical && !willHaveVertical;
                    Note("chosen", window.Call(0x97aefc, &cGZWinHTML::ChooseScrollbars));
                    break;
                }
                case 3:
                case 4:
                    if (h && !vertical && !(v && window->mPageFlags & 8)) break;
                    Note("made", window.Call(0x978e4a, &cGZWinHTML::CreateScrollbars, v, h));
                    break;
                case 5:
                    if (v && !h && horizontal) break;
                    window.Call(0x97a3d6, &cGZWinHTML::RemoveScrollbars, v, h);
                    break;
                case 6: window->SetPageFlags(rng() % 4 ? 0x9e : rng() & 0xff); break;
                case 7: {
                    window.Call(0x97a8a0, &cGZWinHTML::PlaceScrollbars);
                    window.Call(0x97a97a, &cGZWinHTML::UpdateScrollbars, v);
                    // Which may lay the page out, with the bars that its true size takes.
                    if (vertical || !(window->mPageFlags & 4) || window->mPageFlags & 8) window->SetScrollPos(Within(rng, -9, 400), Within(rng, -9, 700));
                    break;
                }
                case 8: {
                    const cGZRect rect = {1, 2, v ? 1 : 12, 13};
                    auto *const image = reinterpret_cast<cIGZLegacyImage *>(rng() % 4 ? &gScrollImages[rng() % 3] : nullptr);
                    Note("set", h ? window->SetHorizontalScrollbarImage(image, &rect) : window->SetVerticalScrollbarImage(image, &rect));
                    break;
                }
                default:
                    if (cIGZWinScrollbar *const bar = h ? horizontal : vertical) {
                        auto &fake = *static_cast<Bar *>(reinterpret_cast<Fake *>(bar)->owner);
                        fake.value = Within(rng, 0, 99);
                        Note("command", window->OnCommand(0x887113a3, fake.window.id));
                    }
                    break;
                }
                if (ours) both += vertical && horizontal;
                Note("content", {uint32_t(body.mBounds.right), uint32_t(body.mBounds.bottom)});
                NoteWindow(window);
            }
            if (rng() % 2) { // laid out anew, with the bars that takes
                window->SetPageFlags(rng() % 2 ? 0xfe : 0xfa);
                if (window->mPageFlags & 4 || !window->mHorizontalScrollbar) Note("drawn", window->Draw());
                NoteWindow(window);
            }
            window->Teardown();
            window.Destroy(false);
        });
    }
    gAnswers = {};
    if (ctx.failures.empty() && (both < 100 || removed < 20)) ctx.Fail("both bars %u times, %u removed", both, removed);
}

// A page that is not parsed yet has no body. No page is shown so early, but all that asks for the body looks first.
DIFF_TEST(GZWinHTML_WithoutBody, 0x979d1b)
{
    const Services services;
    gAnswers = {};
    InBothWindowWorlds(ctx, "page without a body", 0, [&](bool ours) {
        LiveWindow window(ctx, ours);
        window.Place();
        window->SetArea(0, 0, 200, 100);
        window->Activate();
        window->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        const std::string html = "<HTML><BODY>words</BODY></HTML>";
        const cRZString url("http://host/page.html");
        Note("loaded", window.Call(0x97a1c0, &cGZWinHTML::LoadDocument, &html, &url, false));
        std::swap(window->mPage, window->mWaitingPage);
        window->mState = cIGZWinHTML::kPageShown;

        int32_t size[2] = {71, 72};
        window->GetContentSize(size);
        Note("content", {uint32_t(size[0]), uint32_t(size[1])});
        Note("drawn", window->Draw());
        cHTMLElement *element = nullptr;
        Note("found", window.Call(0x97a2da, &cGZWinHTML::FindElementAt, &element, 20, 20));
        Note("key", window->OnKeyDown(0x28, 2));
        Note("chosen", window.Call(0x97aefc, &cGZWinHTML::ChooseScrollbars));
        window.Call(0x97a97a, &cGZWinHTML::UpdateScrollbars, true);

        std::swap(window->mPage, window->mWaitingPage);
        NoteWindow(window);
        window->Teardown();
        window.Destroy(false);
    });
}

// A window that was scrolled, taken apart and activated again starts at the top.
DIFF_TEST(GZWinHTML_ActivatedAgain, 0x979e87)
{
    const Services services;
    gAnswers = {};
    gAnswers.webService = true;
    int32_t before = 0, after = 0;
    InBothWindowWorlds(ctx, "activated again", 0, [&](bool ours) {
        LiveWindow window(ctx, ours);
        window.Place();
        window->SetArea(0, 0, 200, 100);
        window->Activate();
        window->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        const cRZString url("http://host/page.html");
        window->mRequestedURL.SetText(&url, true);
        const std::string html = "<HTML><BODY><IMG SRC=a.gif WIDTH=9 HEIGHT=800></BODY></HTML>";
        Note("shown", window->LoadHTML(&html, &url));
        window->Draw();
        window->SetScrollPos(0, 50);
        before = window->mLayout.mView.top;
        window->Teardown();
        window->Activate();
        after = window->mLayout.mView.top;
        NoteWindow(window);
        window->Teardown();
        window.Destroy(false);
    });
    if (before == 0 || after != 0) ctx.Fail("at %d before, at %d after", before, after);
}

// ---- the two functions beside the class ----

DIFF_TEST(GZWinHTML_AcquireService, 0x978bac)
{
    const auto original = ctx.Original<ScopedRef *(__fastcall *)(ScopedRef *)>(0x978bac);
    for (const int which : {0, 1, 2}) { // a framework with the service, one without, none
        gAnswers = {};
        gAnswers.webService = which == 0;
        const auto side = [&](bool ours) {
            drawfx::Cells cells;
            return drawfx::Side([&] {
                std::mt19937 rng(1);
                MakeWorld(rng);
                MakeWindowWorld(rng);
                cells.Set(0x10c9378, which == 2 ? nullptr : static_cast<const void *>(&gFramework));
            }, [&] {
                // On bare memory: a holder that holds something would let go of it.
                alignas(ScopedRef) uint8_t memory[sizeof(ScopedRef)];
                std::memset(memory, 0xcd, sizeof(memory));
                auto *const holder = reinterpret_cast<ScopedRef *>(memory);
                Note("returns it", (ours ? AcquireWWWSystemService(holder) : original(holder)) == holder);
                Note("holds", {Ptr(holder->mObject), uint32_t(gWeb.refs)});
            });
        };
        const auto [a, errorsA] = side(false);
        const auto [b, errorsB] = side(true);
        if (!drawfx::Same(ctx, a, b, "service", uint32_t(which), errorsA)) return;
        for (const std::string &error : errorsB) ctx.Fail("ours: %s", error.c_str());
    }
    gAnswers = {};
}

DIFF_TEST(RZAtomicExchange_Pointer, 0x1bdbbe)
{
    const auto original = ctx.Original<void *(__cdecl *)(void *volatile *, void *)>(0x1bdbbe);
    void *const values[] = {nullptr, &gWeb, At<void>(0x80000001), At<void>(0xffffffff)};
    for (void *const before : values) {
        for (void *const after : values) {
            void *volatile cells[2] = {before, before};
            ++ctx.cases;
            void *const answers[2] = {original(&cells[0], after), RZAtomicExchange(&cells[1], after)};
            if (answers[0] != answers[1] || cells[0] != cells[1]) {
                ctx.Fail("%p for %p: the answers are %p and %p, left are %p and %p", after, before, answers[0], answers[1], cells[0], cells[1]);
            }
        }
    }
}

// ---- ours alone ----

namespace {

// A window of ours that shows a page in a world as usual.
template <class Run> void WithOurs(difftest::Context &ctx, const char *what, Run &&run)
{
    const Services services;
    gAnswers = {};
    const htmlfx::SharedStatics statics(ctx);
    ++ctx.cases;
    const auto side = drawfx::Side([] {
        std::mt19937 rng(1);
        MakeWorld(rng);
        MakeWindowWorld(rng);
    }, [&] {
        LiveWindow window(ctx, true);
        window.Place();
        window->SetArea(0, 0, 200, 100);
        window->SetWWWSystem(reinterpret_cast<cIGZWWWSystem *>(&gWeb));
        window->Activate();
        run(window);
        window->Teardown();
        window.Destroy(false);
    });
    for (const std::string &error : side.second) ctx.Fail("%s: %s", what, error.c_str());
}

} // namespace

DIFF_TEST(GZWinHTML_HorizontalAlone, 0x97a97a)
{
    WithOurs(ctx, "horizontal bar alone", [&](LiveWindow &window) {
        const std::string html = "<HTML><BODY><TABLE WIDTH=900><TR><TD>wide</TABLE>";
        const cRZString url("http://host/page.html");
        window->SetPageFlags(cIGZWinHTML::kHorizontalScrollbar);
        window->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        window->LoadHTML(&html, &url);
        window->Draw();
        if (window->mVerticalScrollbar || !window->mHorizontalScrollbar) ctx.Fail("not the bar that the page needs");
        window->SetScrollPos(50, 0);
        if (gBarsMade != 1 || gBars[0].value != 50) ctx.Fail("the bar is at %d", gBars[0].value);
    });
}

DIFF_TEST(GZWinHTML_OtherFailures, 0x979273)
{
    WithOurs(ctx, "failures", [&](LiveWindow &window) {
        for (const bool isFTP : {false, true}) {
            const cRZString url(isFTP ? "ftp://host/page.html" : "file://c:/page.html");
            window->Load(&url, false);
            gPostedMessages.clear();
            PageAnswer answer;
            answer.succeeded = false;
            answer.kind = isFTP ? cGZWWWOperation::kFTP : cGZWWWOperation::kFile;
            answer.status = 550;
            answer.hasTransaction = isFTP;
            answer.text = "what is no response";
            if (!SendAnswer(gLastRequest, answer) || window->mState != cIGZWinHTML::kNoPage || window->mRequest != 0) ctx.Fail("it still loads");
            if (window->mErrorPage) ctx.Fail("there is a page about it");
            if (gPostedMessages.size() != 1 || gPostedMessages[0].message.id != cGZWinHTML::kPageFailedMessage ||
                gPostedMessages[0].message.param1 != (isFTP ? 550 : 0)) {
                ctx.Fail("the window is told something else");
            }
        }
    });
}