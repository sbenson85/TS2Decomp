// A page of the HTML window in use: read, laid out, drawn, clicked, answered and left (gz_html_document_page.cpp, which says
// what is compared and what is narrowed, and gz_html_document_rare.cpp).
#pragma once
#include "gz_html_document_fx.h"
#include "gz_html_writer.h"

namespace htmlfx {

inline int32_t Within(std::mt19937 &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }

// A layout made, reset and destroyed by either side's functions.
class LiveLayout {
public:
    LiveLayout(difftest::Context &context, bool isOurs) : ctx(context), ours(isOurs)
    {
        std::memset(mMemory, 0xa5, sizeof(mMemory));
        ours ? cHTMLLayoutAdapters::Construct(mMemory) : ctx.Original<cHTMLLayout *(__thiscall *)(void *)>(0x97d054)(mMemory);
    }
    ~LiveLayout()
    {
        ours ? cHTMLLayoutAdapters::Destruct(Get()) : ctx.Original<void(__thiscall *)(cHTMLLayout *)>(0x978e09)(Get());
    }
    LiveLayout(const LiveLayout &) = delete;
    LiveLayout &operator=(const LiveLayout &) = delete;

    void Reset() { ours ? Get()->Reset() : ctx.Original<void(__thiscall *)(cHTMLLayout *)>(0x97d3c2)(Get()); }
    cHTMLLayout *Get() { return reinterpret_cast<cHTMLLayout *>(mMemory); }
    cHTMLLayout *operator->() { return Get(); }

private:
    difftest::Context &ctx;
    const bool ours;
    alignas(cHTMLLayout) uint8_t mMemory[sizeof(cHTMLLayout)];
};

// What the pages of a test had in them, so that it can say when it stopped looking at something.
struct Seen {
    uint32_t kinds[0x24] = {};
    uint32_t anchorsFound = 0, anchorsMissed = 0;
    uint32_t hits[3] = {};
    uint32_t images = 0, files = 0, failures = 0, again = 0, cancelled = 0;
};

// An element that tells when it is deleted.
class Probe : public cHTMLElement {
public:
    explicit Probe(bool *isDeleted) : cHTMLElement(kText), mIsDeleted(isDeleted) {}
    ~Probe() override { *mIsDeleted = true; }

private:
    bool *mIsDeleted;
};

// A page in use, as the window uses it.
class Session {
public:
    Session(difftest::Context &ctx, bool ours, uint32_t seed, Seen &seen)
        : mSeen(seen), mRandom(seed), mHasWeb(mRandom() % 6 != 0), mWriter(mRandom, mHasWeb), mPage(ctx, ours), mLayout(ctx, ours)
    {
        if (!ours) return;
        mCounts = true; // once for both sides
    }

    // A page of tables, in windows of several widths.
    void RunTables()
    {
        if (mRandom() % 3 == 0) { // one in another
            RunOn("<TABLE CELLPADDING=" + std::to_string(mRandom() % 6) + "><TR><TD>" + mWriter.Text() + mWriter.Table(1) + "</TABLE>");
        } else {
            RunOn(mWriter.Table(1) + mWriter.Text() + mWriter.Table(1));
        }
    }

    // One page, in windows of several widths.
    void RunOn(const std::string &body)
    {
        const cRZString url("http://host/dir/page.html"), face;
        mPage.Init(&gWeb, url, face, face);
        static constexpr uint32_t kSizes[] = {0, 0xff, 0x100, 0x101, 9, 12, 14}; // about where a SPAN's font-size takes another
        mPage->SetFontSizes(kSizes, int32_t(std::size(kSizes)));
        const cRZString source("<HTML><BODY>" + body + "</BODY></HTML>");
        NoteString("source", source.mString);
        Note("parsed", mPage->SetSourceAndParse(&source));
        SettleAnchors();
        for (int window = 0; window < 3; ++window) ShowPage();
        End();
    }

    void Run()
    {
        NotePage(mPage);
        static const char *const kPages[] = {"http://host/dir/page.html", "file://c:/pages/index.html", "page.html", ""};
        static const char *const kFaces[] = {"", "Arial", "none, other", "other"};
        Fake *const web = mHasWeb ? &gWeb : nullptr;
        const cRZString url(Pick(mRandom, kPages)), proportional(Pick(mRandom, kFaces)), fixed(Pick(mRandom, kFaces));
        Note("set up", mPage.Init(web, url, proportional, fixed));
        Note("again", mPage.Init(&gWeb, cRZString("http://not/this"), cRZString("nor this"), cRZString("nor this")));
        NotePage(mPage);

        Read();
        for (uint32_t step = 3 + mRandom() % 6; step; --step) Step();
        End();
    }

private:
    // Has the page read some HTML.
    void Read()
    {
        static constexpr Writer::Kind kKinds[] = {Writer::kPage, Writer::kPage, Writer::kPage, Writer::kPageWithDoctype,
                                                  Writer::kPlainText, Writer::kOtherDoctype};
        const cRZString source(mWriter.Page(Pick(mRandom, kKinds)));
        // The body of the page before is left behind by an HTML page (0x984cf3) and deleted for a plain text (0x9869d2).
        cHTMLBODY *const before = mPage->mBody;
        bool isDeleted = false;
        if (before) before->mChildren.push_back(new Probe(&isDeleted));
        NoteString("source", source.mString);
        // What ParseDoctype looks for no attribute's name can hold (0x985aee), as names have no blank. Here one does.
        static const char *const kVersions[] = {"DTD HTML", "-//w3c//dtd html 4.01//en", "\"-//IETF//DTD HTML 2.0//DE\"", "A DTD HTML  3.2",
                                                "none of it", "DTD HTML 4x//EN//FR", "DTD XHTML 1.0//EN"};
        if (mRandom() % 4 == 0) {
            const difftest::NotCounted bookkeeping;
            mPage->mAttributes.clear();
            mPage->mAttributes.emplace(cRZString(Pick(mRandom, kVersions)), cRZString());
        }
        if (mRandom() % 2) {
            Note("parsed", mPage->SetSourceAndParse(&source));
        } else {
            mPage->SetSource(&source);
            Note("source", mPage->GetSource() == &mPage->mSource);
            Note("parsed", mPage->Parse());
        }
        if (before && !isDeleted) {
            delete before->mChildren.back();
            before->mChildren.pop_back();
            if (before != mPage->mBody) mBodies.push_back(before);
        }
        SettleAnchors();
        NotePage(mPage);
        if (mCounts && mPage->mBody) {
            ForEachElement(mPage->mBody, [&](cHTMLElement *element) { ++mSeen.kinds[element->mKind]; });
        }
        FindAnchors();
    }

    // Leaves the anchors that are alive in the original's list (0x9837df); in ours there are no others.
    void SettleAnchors()
    {
        std::vector<cHTMLBODY *> bodies = mBodies;
        if (mPage->mBody) bodies.push_back(mPage->mBody);
        const std::vector<cHTMLAnchor *> live = LiveAnchors(mPage->mAnchors, bodies);
        if (mPage.ours && live.size() != mPage->mAnchors.size()) {
            mPage.ctx.Fail("ours holds %u anchors, %u of them alive", uint32_t(mPage->mAnchors.size()), uint32_t(live.size()));
        }
        mPage->mAnchors = live;
    }

    void FindAnchors()
    {
        for (const char *name : {"one", "TWO", "three", "four"}) {
            const cRZString text(name);
            const cHTMLAnchor *const anchor = mPage->FindAnchor(&text);
            const auto at = std::find(mPage->mAnchors.begin(), mPage->mAnchors.end(), anchor);
            Note("found", {anchor != nullptr, uint32_t(at - mPage->mAnchors.begin())});
            if (mCounts) ++(anchor ? mSeen.anchorsFound : mSeen.anchorsMissed);
        }
    }

    void Step()
    {
        switch (mRandom() % 12) {
        case 0:
        case 1:
        case 2: AnswerOne(); break;
        case 3:
        case 4: DeliverOne(); break;
        case 5:
        case 6: ShowPage(); break;
        case 7: Click(); break;
        case 8: Ask(); break;
        case 9:
            if (mPage->mWWWSystem) mPage->DropImages();
            break;
        case 10: Read(); break;
        default:
            if (mRandom() % 2) mPage->PostRepaint();
            else mPage->PostLayout();
            break;
        }
        NotePage(mPage);
    }

    void AnswerOne()
    {
        if (!mAnswered.empty() && mRandom() % 6 == 0) { // once more, also for an image that is there
            const Request request = mAnswered[mRandom() % mAnswered.size()];
            if (mCounts) ++mSeen.again;
            Answer(request, mRandom() % 3 != 0, true, request.url);
            return;
        }
        if (gRequests.empty()) return;
        const size_t at = mRandom() % gRequests.size();
        const Request request = gRequests[at];
        gRequests.erase(gRequests.begin() + at);
        const bool succeeded = mRandom() % 5 != 0, asFile = mRandom() % 2;
        if (mCounts) ++(!succeeded ? mSeen.failures : asFile ? mSeen.files : mSeen.images);
        Answer(request, succeeded, asFile, request.url);
        mAnswered.push_back(request);
    }

    void DeliverOne()
    {
        if (gPosts.empty() || mRandom() % 8 == 0) { // nothing it knows
            cRZMessage2Standard message;
            message.AddRef();
            message.SetType(0x1234);
            cIGZMessageTarget2 *const target = mPage.Get();
            Note("delivered", target->DoMessage(static_cast<cIGZMessage2Standard *>(&message)));
            return;
        }
        const Post post = gPosts.front();
        gPosts.erase(gPosts.begin());
        Note("delivered", post.target->DoMessage(static_cast<cIGZMessage2Standard *>(post.message)));
        post.message->Release();
    }

    // As the window paints (0x9799ff), somewhere in the page.
    void ShowPage()
    {
        cHTMLBODY *const body = mPage->GetBody();
        Note("body", body != nullptr);
        Note("laid out", {mPage->IsLaidOut(), mPage->HasBlinkingText()});
        if (!body) return;
        mLayout->mWindow = reinterpret_cast<cGZWinHTML *>(&gWindow);
        mLayout->mDocument = mPage.Get();
        mLayout->mBuffer = reinterpret_cast<cIGZBuffer *>(&gScreen);
        const int32_t left = Within(mRandom, 0, 30), top = Within(mRandom, 0, 30), width = Within(mRandom, 20, 500),
                      height = Within(mRandom, 20, 400);
        const int32_t x = mRandom() % 3 ? 0 : Within(mRandom, 0, 60), y = mRandom() % 3 ? 0 : Within(mRandom, 0, 200);
        mLayout->mArea = {left, top, left + width, top + height};
        mLayout->mView = {x, y, x + width, y + height};
        mLayout->mColor = 0x5a5a00;
        gClock = mRandom() % 4 ? mRandom() : 7500; // the last moment a BLINK is hidden
        if (mRandom() % 8) {
            if (mRandom() % 2) mLayout.Reset(); // which the body does itself
            NoteLayoutState(*mLayout.Get());
            body->Layout(mLayout.Get());
            NoteLayoutState(*mLayout.Get());
            NoteTree(*body);
            body->FinishLayout();
            mPage->SetLaidOut(true);
            NoteTree(*body);
        } // else what is not laid out yet is when it is drawn
        if (mRandom() % 4 == 0) { // and so is a block that no longer is
            ForEachElement(body, [&](cHTMLElement *element) {
                const bool isBlock = element->IsContainer() || element->mKind == cHTMLElement::kRule;
                if (isBlock && mRandom() % 3 == 0) element->mLaidOut = false;
            });
        }
        mLayout.Reset();
        body->Draw(mLayout.Get());
        NoteLayoutState(*mLayout.Get());
        NoteTree(*body);
        mIsShown = true;
    }

    // The mouse on the page (0x97a037 and the like).
    void Click()
    {
        cHTMLBODY *const body = mPage->GetBody();
        if (!body || !mIsShown) return;
        std::vector<cHTMLElement *> elements;
        ForEachElement(body, [&](cHTMLElement *element) { elements.push_back(element); });
        for (int point = 0; point < 12; ++point) {
            const cGZRect bounds = elements[mRandom() % elements.size()]->mBounds;
            const int32_t x = Within(mRandom, bounds.left, (std::max)(bounds.left, bounds.right)),
                          y = Within(mRandom, bounds.top, (std::max)(bounds.top, bounds.bottom));
            // Now and then what holds the others does not reach as far as they do.
            cHTMLElement *const narrow = mRandom() % 3 ? nullptr : elements[mRandom() % elements.size()];
            const auto whole = narrow ? narrow->mBounds : body->mBounds;
            if (narrow && narrow->IsContainer()) narrow->mBounds.bottom = Within(mRandom, whole.top, (std::max)(whole.top, whole.bottom));
            cHTMLElement *hit = nullptr;
            const int32_t answer = body->HitTest(&hit, x, y);
            if (narrow) narrow->mBounds = whole;
            if (mCounts) ++mSeen.hits[answer];
            const auto at = std::find(elements.begin(), elements.end(), hit);
            Note("hit", {uint32_t(answer), uint32_t(at - elements.begin())});
            if (answer != 2) continue;
            Note("accepts", hit->AcceptsHits());
            switch (mRandom() % 3) {
            case 0: hit->ShowActive(mLayout.Get()); break;
            case 1: hit->ShowVisited(mLayout.Get()); break;
            default: hit->SetLinkColor(mRandom()); break;
            }
        }
        for (cHTMLElement *element : elements) {
            if (!element->IsContainer()) continue;
            std::vector<cHTMLElement *> children{nullptr};
            static_cast<cHTMLContainerElement *>(element)->ListChildren(&children);
            Note("lists", uint32_t(children.size()));
            for (cHTMLElement *child : children) Note("child", uint32_t(std::find(elements.begin(), elements.end(), child) - elements.begin()));
        }
    }

    // The page's questions and settings.
    void Ask()
    {
        uint32_t sizes[10];
        std::fill(std::begin(sizes), std::end(sizes), 0x77u);
        const int32_t count = Within(mRandom, 0, 9);
        Note("sizes", uint32_t(mPage->GetFontSizes(sizes, count)));
        for (const uint32_t size : sizes) Note("size", size);
        if (mRandom() % 2) {
            for (uint32_t &size : sizes) size = 1 + mRandom() % 40;
            mPage->SetFontSizes(sizes, Within(mRandom, 0, 9));
        }
        cRZString face("a face"), base("a base");
        uint32_t size = 0x77;
        mPage->GetProportionalFont(&face, &size);
        NoteString("proportional", face.mString);
        Note("size", size);
        size = 0x77;
        mPage->GetFixedFont(&face, &size);
        NoteString("fixed", face.mString);
        Note("size", size);
        Note("has base", mPage->GetBaseURL(&base));
        NoteString("base", base.mString);
        Note("has base", mPage->GetUnidentified25(&base));
        NoteString("base", base.mString);
        Note("colors", {mPage->GetActiveLinkColor(), mPage->GetVisitedLinkColor()});
        if (mRandom() % 2) Note("base set", mPage.SetBaseURL(cRZString(mWriter.Address())));
        if (mRandom() % 3 == 0) mPage.SetURL(cRZString("http://moved/" + mWriter.Address()));

        cIGZMessageTarget2 *const target = mPage.Get();
        for (const uint32_t iid : {1u, cHTMLDocument::kIid, cHTMLDocument::kMessageTargetIid, 0x1234u}) {
            for (int face2 = 0; face2 < 2; ++face2) {
                void *out = nullptr;
                const bool answers = face2 ? target->QueryInterface(iid, &out) : mPage->QueryInterface(iid, &out);
                Note("answers", {answers, drawfx::Ptr(out)});
                if (answers) Note("references", face2 ? target->Release() : mPage->Release());
            }
        }
    }

    void End()
    {
        const bool bodiesFirst = mRandom() % 2;
        if (bodiesFirst) DeleteBodies(); // which cancels what they wait for
        if (mCounts) mSeen.cancelled += uint32_t(gRequests.size());
        if (!bodiesFirst) {
            // They outlive the page: what they wait for is over before.
            for (cHTMLBODY *body : mBodies) {
                ForEachElement(body, [](cHTMLElement *element) {
                    cRZString none;
                    if (element->mKind == cHTMLElement::kImage) static_cast<cHTMLIMG *>(element)->mSource = nullptr;
                    if (element->mKind == cHTMLElement::kTable) static_cast<cHTMLTABLE *>(element)->mSource = nullptr;
                    if (element->mKind == cHTMLElement::kTableRow) static_cast<cHTMLTR *>(element)->mSource = nullptr;
                    if (element->mKind == cHTMLElement::kTableCell) static_cast<cHTMLTD *>(element)->mSource = nullptr;
                    if (element->mKind == cHTMLElement::kBody) static_cast<cHTMLBODY *>(element)->mSource = nullptr;
                });
            }
        }
        mPage.Destroy(mRandom() % 2);
        if (!bodiesFirst) DeleteBodies();
        for (const Post &post : gPosts) post.message->Release();
        gPosts.clear();
    }

    void DeleteBodies()
    {
        for (cHTMLBODY *body : mBodies) delete body;
        mBodies.clear();
    }

    Seen &mSeen;
    std::mt19937 mRandom;
    bool mHasWeb;
    Writer mWriter;
    LivePage mPage;
    LiveLayout mLayout;
    std::vector<cHTMLBODY *> mBodies; // of the pages before
    std::vector<Request> mAnswered;
    bool mIsShown = false;
    bool mCounts = false;
};

} // namespace htmlfx
