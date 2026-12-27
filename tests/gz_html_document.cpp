// The reader of an HTML page and its shutdown (src/gz/cHTMLDocument.size.cpp).
//
// Both sides work on pages made by the image's own constructor (gz_html_fixture.h) and the tag table the original filled;
// after every call everything the two pages hold is compared, the attributes in the order their table keeps them. Sources
// are strung together from the pieces the reader looks for: tags known and unknown, whole and cut off, attributes with
// every way of quoting, comments, white space and characters of more than one byte.
//
// Narrowings:
// - 0x981218: no source holds a tag of 16 or more characters of nothing but white space: 0x9873a7 (in 0x98736f, which
//   0x98139d calls) then reads the byte before a heap block.
// - 0x98713f: an image that has not come has a request at a WWW system: 0x987250 uses the WWW system unchecked. 0x986bed
//   files such an image only after asking the system for it.
#include "code_patch.h"
#include "gz_html_fixture.h"

#include "gz/HTMLElements.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cGZWinHTML.h"
#include "rz/cRZString.h"

using namespace htmlfx;

namespace {

const char *const kMarkup[] = {
    "<P>", "</P>", "<br>", "<BR/>", "<br />", "<hr >", "<TABLE width=50% BORDER=1>", "</table >", "<unknown>", "<>", "< >",
    "< b >", "<!-- a comment -->", "<!---->", "<!-->", "<!--", "-->", "<!", "<!-", "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.0//EN\">",
    "<a href=\"http://x/y\" name='z'>", "<img src=\"a>b\">", "<IMG alt=\"\" src=\"a.png\">", "<font color=#ff0000 color=blue>",
    "<td nowrap>", "<option selected value = \"1\">", "text", " ", "\n", "\t", "&amp;", "\"", "'", "=", "/", ">", "<",
    "\xc3\xa9", "\xe2\x82\xac", "\xc3", "words of text ", "<h1>", "</H1>", "<ul><li>",
};
const char *const kAttributePieces[] = {
    "name", "HREF", "a", "x-y", "http-equiv", "=", "=", " = ", " ", " ", "\t", "\"", "\"", "\"\"", "'", "''", "/", "-", "1", "50%", "#",
    "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80", "\xc3", "\xff", "=\"value\"", "='value'", "=value", "=\"two words\"", "a=1", "A=2", "\"x\"",
};

template <size_t N> std::string Strung(std::mt19937 &rng, const char *const (&pieces)[N], uint32_t most)
{
    std::string out;
    for (uint32_t n = rng() % (most + 1); n; --n) out += Pick(rng, pieces);
    return out;
}

// A page for each side, with the same source.
struct Pages {
    explicit Pages(difftest::Context &context) : ctx(context), original(context), ours(context) {}

    template <class F> void Both(F &&prepare)
    {
        prepare(*original);
        prepare(*ours);
    }
    // Compares the answers and the pages; false after a difference.
    bool Same(const char *what, uint32_t originalAnswer, uint32_t oursAnswer)
    {
        ++ctx.cases;
        const std::string a = Describe(*original), b = Describe(*ours);
        if (originalAnswer == oursAnswer && a == b) return true;
        size_t at = 0;
        while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
        at = at > 40 ? at - 40 : 0;
        ctx.Fail("%s: %u vs %u, ...%.150s vs ...%.150s", what, originalAnswer, oursAnswer, a.c_str() + at,
                 b.size() > at ? b.c_str() + at : "");
        return false;
    }

    difftest::Context &ctx;
    Page original;
    Page ours;
};

using Method = void(__thiscall *)(cHTMLDocument *);

} // namespace

DIFF_TEST(cHTMLDocument_ReadText, 0x984272)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<bool(__thiscall *)(cHTMLDocument *)>(0x984272);
    std::mt19937 rng(0x984272);
    for (int i = 0; i < 1500; ++i) {
        Pages pages(ctx);
        const std::string source = Strung(rng, kMarkup, 10);
        const uint32_t position = source.empty() ? 0 : rng() % (source.size() + 1);
        pages.Both([&](cHTMLDocument &page) {
            page.mSource.mString = source;
            page.mPosition = position;
            page.mText.mString = "before";
        });
        const bool a = original(&*pages.original), b = pages.ours->ReadText();
        pages.Same("ReadText", a, b);
    }
}

DIFF_TEST(cHTMLDocument_ParseAttributes, 0x9838eb)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<Method>(0x9838eb);
    std::mt19937 rng(0x9838eb);
    size_t attributes = 0;
    for (int i = 0; i < 6000; ++i) {
        Pages pages(ctx);
        const std::string text = Strung(rng, kAttributePieces, 12), before = Strung(rng, kAttributePieces, 4);
        const TagId tag = rng() % 8 ? kTable : kDoctype;
        for (int run = 0; run < 2; ++run) { // the second finds the attributes of the first
            pages.Both([&](cHTMLDocument &page) {
                page.mTag.id = run ? tag : kTable;
                page.mAttributeText.mString = run ? text : before;
            });
            original(&*pages.original);
            pages.ours->ParseAttributes();
            if (!pages.Same(Quoted(text).c_str(), 0, 0)) break;
        }
        attributes += pages.original->mAttributes.size();
    }
    if (!attributes) ctx.Fail("no attributes seen");
}

DIFF_TEST(cHTMLDocument_NextToken, 0x981218)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<void(__thiscall *)(cHTMLDocument *, bool)>(0x981218);
    std::mt19937 rng(0x981218);
    uint32_t known = 0, unknown = 0, text = 0;
    for (int i = 0; i < 1500; ++i) {
        Pages pages(ctx);
        const std::string source = Strung(rng, kMarkup, 14);
        pages.Both([&](cHTMLDocument &page) {
            page.mSource.mString = source;
            page.mTag.id = kP;
        });
        for (int token = 0; token < 20; ++token) {
            const bool skipText = rng() % 3 == 0, pushedBack = rng() % 5 == 0;
            pages.Both([&](cHTMLDocument &page) { page.mTokenPushedBack = pushedBack; });
            original(&*pages.original, skipText);
            pages.ours->NextToken(skipText);
            if (!pages.Same(Quoted(source).c_str(), 0, 0)) break;
            const TagId id = pages.original->mTag.id;
            ++(id == kUnknown ? unknown : id == kText ? text : known);
            if (id == kEndOfPage && rng() % 3) break;
        }
    }
    if (!known || !unknown || !text) ctx.Fail("%u known tags, %u unknown, %u texts", known, unknown, text);
}

DIFF_TEST(cHTMLDocument_SkipTo, 0x98732c)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<bool(__thiscall *)(cHTMLDocument *, TagId)>(0x98732c);
    static const TagId kWanted[] = {kP, kBR, kTable, kTableEnd, kText, kEndOfPage, kUnknown, kH1, kTitleEnd};
    std::mt19937 rng(0x98732c);
    uint32_t found = 0;
    for (int i = 0; i < 1500; ++i) {
        Pages pages(ctx);
        const std::string source = Strung(rng, kMarkup, 12);
        pages.Both([&](cHTMLDocument &page) { page.mSource.mString = source; });
        for (int run = 0; run < 3; ++run) {
            const TagId wanted = Pick(rng, kWanted);
            const bool a = original(&*pages.original, wanted), b = pages.ours->SkipTo(wanted);
            found += a;
            if (!pages.Same(Quoted(source).c_str(), a, b)) break;
        }
    }
    if (!found) ctx.Fail("nothing found");
}

DIFF_TEST(cHTMLDocument_SkipSpace, 0x9872ef)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<Method>(0x9872ef);
    std::mt19937 rng(0x9872ef);
    for (int i = 0; i < 600; ++i) {
        Pages pages(ctx);
        std::string source = rng() % 2 ? "<P>" : "";
        const uint32_t position = static_cast<uint32_t>(source.size());
        for (uint32_t n = rng() % 6; n; --n) source += " \t\n\r\f"[rng() % 5];
        source += Strung(rng, kMarkup, 2);
        pages.Both([&](cHTMLDocument &page) {
            page.mSource.mString = source;
            page.mPosition = position;
        });
        original(&*pages.original);
        pages.ours->SkipSpace();
        pages.Same(Quoted(source).c_str(), 0, 0);
    }
}

DIFF_TEST(cHTMLDocument_TakeAttribute, 0x97f047)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<bool(__thiscall *)(cHTMLDocument *, const char *, cRZString *, bool)>(0x97f047);
    static const char *const kNames[] = {"NAME", "HREF", "A", "X-Y", "B", "", "name"};
    std::mt19937 rng(0x97f047);
    uint32_t found = 0;
    for (int i = 0; i < 1500; ++i) {
        Pages pages(ctx);
        const std::string text = Strung(rng, kAttributePieces, 14) + " name=1 a=2";
        pages.Both([&](cHTMLDocument &page) {
            page.mAttributeText.mString = text;
            page.ParseAttributes();
        });
        for (int run = 0; run < 4; ++run) {
            const char *name = Pick(rng, kNames);
            const bool remove = rng() % 2 != 0;
            cRZString first("before"), second("before");
            const bool a = original(&*pages.original, name, &first, remove), b = pages.ours->TakeAttribute(name, &second, remove);
            found += a;
            if (first.mString != second.mString) ctx.Fail("%s: %s vs %s", name, Quoted(first.mString).c_str(), Quoted(second.mString).c_str());
            if (!pages.Same(name, a, b)) break;
        }
    }
    if (!found) ctx.Fail("nothing found");
}

// --- Shutdown ------------------------------------------------------------------------------------------------------

namespace {

// What the objects of one page saw, and the page they look at while they are called.
struct ShutdownLog {
    std::string text;
    cHTMLDocument *page = nullptr;

    void Note(const char *what, uint32_t value)
    {
        const difftest::NotCounted quiet;
        char line[160];
        // the page as the callee finds it: what is still there, and whether the lock is held
        std::snprintf(line, sizeof(line), "%s(%x) [%d body%d base%d url%d links%u metas%u images%u loader%d www%d window%d server%d lock%d]\n",
                      what, value, page->mInitialized, page->mBody != nullptr, page->mBaseURL != nullptr, page->mURL != nullptr,
                      static_cast<uint32_t>(page->mLinks.size()), static_cast<uint32_t>(page->mMetas.size()),
                      static_cast<uint32_t>(page->mImages.size()), page->mImageLoader != nullptr, page->mWWWSystem != nullptr,
                      page->mWindow != nullptr, page->mMessageServer.Get() != nullptr, page->mLock.mBlock->lockCount);
        text += line;
    }
};

// The page's lock, on both sides: locks as the real one (0x1af6ce, 0x1af715) and writes down when.
ShutdownLog *gLockLog = nullptr;

int32_t __fastcall StandLock(cRZCriticalSection *lock)
{
    gLockLog->Note("lock", lock == &gLockLog->page->mLock);
    return ++lock->mBlock->lockCount;
}
int32_t __fastcall StandUnlock(cRZCriticalSection *lock)
{
    gLockLog->Note("unlock", lock == &gLockLog->page->mLock);
    return --lock->mBlock->lockCount;
}

class FakeElement : public cHTMLElement {
public:
    FakeElement(ShutdownLog &log, uint32_t number) : cHTMLElement(kMeta), mLog(log), mNumber(number) {}
    ~FakeElement() override { mLog.Note("delete", mNumber); }

private:
    ShutdownLog &mLog;
    uint32_t mNumber;
};

class FakeCounted : public cIGZUnknown {
public:
    FakeCounted(ShutdownLog &log, uint32_t number) : mLog(log), mNumber(number) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return mNumber; }
    uint32_t Release() override
    {
        mLog.Note("release", mNumber);
        return 1;
    }

private:
    ShutdownLog &mLog;
    uint32_t mNumber;
};

// The WWW system's Release and Cancel, by slot.
class FakeWWWSystem {
public:
    explicit FakeWWWSystem(ShutdownLog &log) : mSlots(mTable), mLog(log)
    {
        for (void *&slot : mTable) slot = reinterpret_cast<void *>(&Unexpected);
        mTable[2] = reinterpret_cast<void *>(&Release);
        mTable[24] = reinterpret_cast<void *>(&Cancel);
    }
    cIGZWWWSystem *Face() { return reinterpret_cast<cIGZWWWSystem *>(this); }

private:
    static void __fastcall Unexpected(FakeWWWSystem *self) { self->mLog.Note("unexpected slot", 0); }
    static uint32_t __fastcall Release(FakeWWWSystem *self)
    {
        self->mLog.Note("release www", 0);
        return 1;
    }
    static bool __fastcall Cancel(FakeWWWSystem *self, void *, uint32_t request)
    {
        self->mLog.Note("cancel", request);
        return true;
    }

    void **mSlots;
    ShutdownLog &mLog;
    void *mTable[32];
};

class FakeMessageServer : public cIGZMessageServer2 {
public:
    explicit FakeMessageServer(ShutdownLog &log) : mLog(log) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 2; }
    uint32_t Release() override
    {
        mLog.Note("release server", 0);
        return 1;
    }
    bool MessageSend(cIGZMessage2 *) override { return Unexpected(); }
    bool MessagePost(cIGZMessage2 *, bool) override { return Unexpected(); }
    bool AddNotification(cIGZMessageTarget2 *, uint32_t) override { return Unexpected(); }
    bool RemoveNotification(cIGZMessageTarget2 *target, uint32_t type) override
    {
        mLog.Note(target == static_cast<cIGZMessageTarget2 *>(mLog.page) ? "remove page" : "remove another", type);
        return true;
    }
    int32_t GeneralMessagePostToTarget(cIGZMessage2 *, cIGZMessageTarget2 *) override { return Unexpected(); }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget2 *) override { return Unexpected(); }
    bool OnTick(uint32_t) override { return Unexpected(); }
    uint32_t GetMessageQueueSize() override { return Unexpected(); }
    void SetAlwaysClearQueueOnTick(bool) override { Unexpected(); }
    uint32_t RefCount() override { return Unexpected(); }
    bool CreateMessage(uint32_t, uint32_t, void **) override { return Unexpected(); }

private:
    bool Unexpected()
    {
        mLog.Note("unexpected", 0);
        return false;
    }
    ShutdownLog &mLog;
};

} // namespace

DIFF_TEST(cHTMLDocument_Shutdown, 0x98713f)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<bool(__thiscall *)(cHTMLDocument *)>(0x98713f);

    shape::StandIn lock(0x1af6ce, shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Lock), &StandLock);
    shape::StandIn unlock(0x1af715, shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Unlock), &StandUnlock);
    std::mt19937 rng(0x98713f);
    uint32_t cancelled = 0;
    for (int i = 0; i < 1500; ++i) {
        const uint32_t seed = rng();
        std::string seen[2];
        long long blocks[2];
        for (int side = 0; side < 2; ++side) {
            ShutdownLog log;
            gLockLog = &log;
            FakeCounted image(log, 0x10), loader(log, 0x11), window(log, 0x12);
            FakeWWWSystem www(log);
            FakeMessageServer server(log);
            std::string answers;
            difftest::AllocationCounter counter;
            {
                Page page(ctx);
                log.page = &*page;
                std::mt19937 draw(seed);
                page->mInitialized = draw() % 10 != 0;
                if (draw() % 4) page->mBody = As<cHTMLBODY>(new FakeElement(log, 1));
                if (draw() % 3) page->mBaseURL = new cRZString("http://a.long.enough.host/for/the/heap");
                if (draw() % 3) page->mURL = new cRZString("http://b");
                for (uint32_t n = draw() % 4; n; --n) page->mMetas.push_back(draw() % 5 ? As<cHTMLMETA>(new FakeElement(log, 0x20 + n)) : nullptr);
                for (uint32_t n = draw() % 4; n; --n) page->mLinks.push_back(draw() % 5 ? As<cHTMLLink>(new FakeElement(log, 0x30 + n)) : nullptr);
                const bool online = draw() % 4 != 0;
                for (uint32_t n = draw() % 5; n; --n) {
                    char url[8];
                    std::snprintf(url, sizeof(url), "u%u", draw() % 100);
                    cHTMLDocument::Image &entry = page->mImages[cRZString(url)];
                    entry.image = !online || draw() % 2 ? As<cIGZBuffer>(&image) : nullptr;
                    entry.request = draw();
                    entry.requesters.resize(draw() % 3);
                }
                if (draw() % 2) page->mImageLoader = As<cIGZGimexFactory>(&loader);
                if (online) page->mWWWSystem = www.Face();
                if (draw() % 4) page->mWindow = As<cGZWinHTML>(&window);
                if (draw() % 4) page->mMessageServer = &server;

                for (int run = 0; run < 2; ++run) { // the second finds nothing to do
                    const bool answer = side ? page->Shutdown() : original(&*page);
                    const difftest::NotCounted quiet;
                    answers += std::to_string(answer) + Describe(*page) + "\n";
                }
                // what a page that was not initialised still holds is the test's
                delete page->mBody;
                page->mBody = nullptr;
                delete page->mBaseURL;
                page->mBaseURL = nullptr;
                delete page->mURL;
                page->mURL = nullptr;
                for (cHTMLElement *element : page->mLinks) delete element;
                for (cHTMLElement *element : page->mMetas) delete element;
                page->mLinks.clear();
                page->mMetas.clear();
            }
            blocks[side] = counter.Blocks();
            seen[side] = log.text + answers;
        }
        ++ctx.cases;
        cancelled += seen[0].find("cancel") != std::string::npos;
        if (seen[0] != seen[1]) ctx.Fail("seed %x:\n%.230s\nvs\n%.230s", seed, seen[0].c_str(), seen[1].c_str());
        if (blocks[0] != blocks[1]) ctx.Fail("seed %x: %lld blocks left vs %lld", seed, blocks[0], blocks[1]);
    }
    if (!cancelled) ctx.Fail("no request cancelled");
}
