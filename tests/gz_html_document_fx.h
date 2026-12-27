// What the tests of whole HTML pages share: the world a page lives in (the window, the web, the message server, the image
// loader, the fonts and the graphics system, all fakes that do what they are asked and write it down), pages made and
// called by either side's code, and the elements of a page written down one by one. Random pages: gz_html_writer.h.
// fakes: cIGZWin, cIGZMessageServer2, cIGZWWWSystem, cIGZCOM, cIGZGimexFactory, cIGZGraphicSystem, cIGZBuffer, cIGZFont, cIGZFontSys
#pragma once
#include "gz_html_elements_fx.h"

#include "gz/GZCOM.h"
#include "gz/HTMLElements.h"
#include "gz/HTMLTableElements.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cGZWinHTML.h"
#include "rz/MiscHelpersB.h"
#include "rz/PathFileOps.h"
#include "rz/RZMemory.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "gz/TiledBlit.h"

#include "free_recorder.h"

#include <algorithm>
#include <ctime>
#include <functional>
#include <memory>

namespace htmlfx {

// ---- writing down ----

inline void NoteString(const char *label, const std::string &text)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call call;
    call.note = label;
    call.text = text + '\x1f';
    drawfx::gLog.push_back(std::move(call));
}
inline void NoteText(const char *label, const cRZString *text) { NoteString(label, text ? "'" + text->mString + "'" : "none"); }

// ---- the world ----

inline constexpr auto kServerSlots = filebrowserfx::Table<14>({
    {5, Of(2, "AddNotification", "au")},
    {6, Of(2, "RemoveNotification", "au")},
    {7, Of(2, "GeneralMessagePostToTarget", "aa")},
});
inline constexpr drawfx::Iface kServer{"cIGZMessageServer2", 14, kServerSlots.data(), false, drawfx::kTestTable};

inline constexpr auto kWebSlots = filebrowserfx::Table<34>({
    {18, Of(5, "Request", "aauub")},
    {19, Of(5, "RequestText", "Sauub")},
    {24, Of(1, "Cancel", "u")},
    {26, Of(1, "IsCached", "S")},
});
inline constexpr drawfx::Iface kWeb{"cIGZWWWSystem", 34, kWebSlots.data(), false, drawfx::kTestTable};

inline constexpr auto kLoaderSlots = filebrowserfx::Table<21>({
    {4, Of(3, "NewFromFile", "Sau")},
});
inline constexpr drawfx::Iface kLoader{"cIGZGimexFactory", 21, kLoaderSlots.data(), false, drawfx::kTestTable};

// What the object is to be stored in is compared by what it holds, not by where it is: the page's member at +0x228 or a
// local that the member is set from. The member itself is compared with the rest of the page.
inline constexpr auto kClassesSlots = filebrowserfx::Table<8>({
    {3, Of(3, "GetClassObject", "uuW1")},
});
inline constexpr drawfx::Iface kClasses{"cIGZCOM", 8, kClassesSlots.data(), false, drawfx::kTestTable};

constexpr uint32_t kPageTag = 0x00d00000; // the page itself, in what the fakes are handed
constexpr uint32_t kBulletCount = 24, kPictureCount = 4;
constexpr uint32_t kFirstBullet = 0x520; // the fakes' ids
constexpr const char *kTempPath = "C:\\temp\\page.tmp";

inline Fake gServer, gWeb, gLoader, gClasses, gGraphics, gWindow, gScreen, gPictures[kPictureCount];
inline Fake gBullets[kBulletCount], gContexts[kBulletCount];
inline cGZRect gScreenBounds, gPictureBounds[kPictureCount], gBulletBounds;
inline uint32_t gBulletsMade, gContextsMade;
inline uint32_t gClock;
inline bool gHasLoader;

struct Request {
    uint32_t id;
    std::string url;
    cIGZMessageTarget2 *target;
};
struct Post {
    cIGZMessage2 *message; // counted
    cIGZMessageTarget2 *target;
};
inline std::vector<Request> gRequests; // not answered yet
inline std::vector<Post> gPosts;       // not delivered yet
inline uint32_t gLastRequest;
inline std::string gTempFile; // what is in the file the page made

inline const cHTMLDocument *gPage; // the page in use
// How often the page's lock is taken, seen from what it calls: its images may be answered from another thread.
inline void NoteLock()
{
    if (gPage) Note("locked", uint32_t(gPage->mLock.mBlock->lockCount));
}

// The answer to a request, as the WWW system sends it. What the image is follows from the data.
inline void Answer(const Request &request, bool succeeded, bool asFile, const std::string &data)
{
    cGZWWWOperation operation;
    operation.mId = request.id;
    operation.mUrl.mString = request.url;
    operation.mSucceeded = succeeded;
    operation.mDataIsFileName = asFile;
    operation.mData = data;
    cRZMessage2Standard message;
    message.AddRef();
    message.SetType(cGZWWWSystem::kMessageDone);
    message.SetVoid3(&operation);
    Note("answered", request.target->DoMessage(static_cast<cIGZMessage2Standard *>(&message)));
}

inline bool __cdecl StandTempFile(cIGZString *name, const cIGZString *suffix)
{
    Note("MakeTempFile", suffix != nullptr);
    gTempFile.clear();
    name->FromChar(kTempPath);
    return true;
}
inline bool __fastcall StandOpen(cRZFile *, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    Note("Open", {access, creation, sharing});
    return true;
}
inline bool __fastcall StandWrite(cRZFile *, void *, const void *data, uint32_t length)
{
    difftest::NotCounted bookkeeping;
    gTempFile.assign(static_cast<const char *>(data), length);
    NoteString("Write", gTempFile);
    return true;
}
inline bool __fastcall StandClose(cRZFile *, void *)
{
    Note("Close", 0u);
    return true;
}
inline bool __cdecl StandDelete(const cIGZString *path)
{
    NoteString("PathDelete", path->ToChar());
    return true;
}
inline ServiceHolder *__fastcall StandServerQuery(ServiceHolder *holder, void *)
{
    holder->mObject = &gServer;
    ++gServer.refs;
    return holder;
}
inline cIGZCOM *StandClasses() { return reinterpret_cast<cIGZCOM *>(&gClasses); }
inline void __fastcall StandPageLaidOut(cGZWinHTML *window, void *) { Note("PostPageLaidOut", drawfx::Ptr(window)); }
inline bool __cdecl StandTileBlt(cIGZBuffer *to, cIGZBuffer *from, const cGZRect *source, const cGZRect *target,
                                 int32_t offsetX, int32_t offsetY, const cGZRect *clip)
{
    Note("TileBlt", {drawfx::Ptr(to), drawfx::Ptr(from), static_cast<uint32_t>(offsetX),
                     static_cast<uint32_t>(offsetY), clip ? 1u : 0u});
    NoteRect("source", *source);
    NoteRect("target", *target);
    if (clip) NoteRect("clip", *clip);
    return true;
}
inline void *__cdecl StandMalloc(size_t size) { return std::malloc(size); }
inline void __cdecl StandFree(void *block) { std::free(block); }
inline long __cdecl StandClock() { return static_cast<long>(gClock); }

// The code around the page and its window replaced on both sides, for as long as this lives.
struct PageStandIns {
    FontService fonts;
    shape::StandIn server{0x1c02bf, &ServiceHolder::QueryFromService, &StandServerQuery};
    shape::StandIn classes{0x1ae18d, &GZCOM, &StandClasses};
    shape::StandIn tiles{0x92c990, &TileBlit, &StandTileBlt};
    shape::StandIn tempFile{0x1c255e, &MakeTempFile, &StandTempFile};
    shape::StandIn open{0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandOpen};
    shape::StandIn write{0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandWrite};
    shape::StandIn close{0x1c0faa, shape::OurVirtualBody<cRZFile>(&cRZFile::Close), &StandClose};
    shape::StandIn remove{0x1c2e25, &PathDelete, &StandDelete};
    shape::StandIn allocate{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn release{0x1be3a1, &RZMemory::Free, &StandFree};
    shape::StandIn clock{0x1ba00b, &std::clock, &StandClock};
};
// And the window, for tests of the page alone.
struct StandIns : PageStandIns {
    shape::StandIn laidOut{0x97a2a3, &cGZWinHTML::PostPageLaidOut, &StandPageLaidOut};
};

inline uint32_t PostToPage(Fake &, const uint32_t *a)
{
    NoteLock();
    difftest::NotCounted bookkeeping;
    const Post post{filebrowserfx::At<cIGZMessage2>(a[0]), filebrowserfx::At<cIGZMessageTarget2>(a[1])};
    Note("type", post.message->GetType());
    post.message->AddRef();
    gPosts.push_back(post);
    return Bool(true);
}

// "now" is answered before the request returns, "never" is refused; all else waits.
inline uint32_t RequestFromWeb(Fake &, const uint32_t *a)
{
    NoteLock();
    Request request;
    {
        difftest::NotCounted bookkeeping;
        request.url = filebrowserfx::At<const cRZString>(a[0])->mString;
        request.target = filebrowserfx::At<cIGZMessageTarget2>(a[1]);
        if (request.url.find("never") != std::string::npos) return 0;
        request.id = ++gLastRequest;
        if (request.url.find("now") == std::string::npos) {
            gRequests.push_back(request);
            return request.id;
        }
    }
    Answer(request, true, true, request.url);
    return request.id;
}

inline uint32_t LoadPicture(Fake &, const uint32_t *a)
{
    NoteLock();
    difftest::NotCounted bookkeeping;
    std::string data = filebrowserfx::At<const cIGZString>(a[0])->ToChar();
    if (data == kTempPath) data = gTempFile;
    if (data.find("broken") != std::string::npos) return Bool(false);
    Fake &picture = gPictures[std::hash<std::string>{}(data) % kPictureCount];
    ++picture.refs;
    *filebrowserfx::At<void *>(a[1]) = &picture;
    return Bool(true);
}

inline uint32_t MakeObject(Fake &, const uint32_t *a)
{
    void **const out = filebrowserfx::At<void *>(a[2]);
    if (a[0] == 0xa2ffb5d3) { // the image loader
        if (!gHasLoader) return Bool(false);
        ++gLoader.refs;
        *out = &gLoader;
        return Bool(true);
    }
    const bool isImage = a[0] == 0xc470d325; // else its draw context
    uint32_t &made = isImage ? gBulletsMade : gContextsMade;
    if (made == kBulletCount) return Bool(false);
    Fake &object = (isImage ? gBullets : gContexts)[made++];
    ++object.refs;
    *out = &object;
    return Bool(true);
}

inline uint32_t NativeColor(Fake &, const uint32_t *a) { return (a[0] & 0xff) << 3 | (a[1] & 0xff) << 11 | (a[2] & 0xff) << 19 | 5; }

// The fakes, all as `rng` says; both sides pass one with the same seed.
inline void MakeWorld(std::mt19937 &rng)
{
    FontService::Reset();
    gFontSys.On(11, [](Fake &, const uint32_t *a) -> uint32_t { // there is no "none"; for all else that is not known it has a font
        const std::string face = filebrowserfx::At<const cIGZString>(a[0])->ToChar();
        if (face == "none") return 0;
        Fake &font = face.find("other") != std::string::npos ? gOtherFont : gFont;
        ++font.refs;
        return drawfx::P(&font);
    });
    gLineSpacing = 1 + int32_t(rng() % 16);
    gLineHeight = 1 + int32_t(rng() % 16);
    gAscent = int32_t(rng() % 18);
    gClock = rng();

    gServer.Reset<kServer>(0x500);
    gServer.On(7, &PostToPage);

    gWeb.Reset<kWeb>(0x501);
    gWeb.On(19, &RequestFromWeb);
    gWeb.On(24, [](Fake &, const uint32_t *a) -> uint32_t {
        NoteLock();
        difftest::NotCounted bookkeeping;
        return Bool(std::erase_if(gRequests, [&](const Request &request) { return request.id == a[0]; }) != 0);
    });
    gWeb.On(26, [](Fake &, const uint32_t *a) -> uint32_t {
        return Bool(filebrowserfx::At<const cRZString>(a[0])->mString.find("seen") != std::string::npos);
    });

    gLoader.Reset<kLoader>(0x502);
    gLoader.On(4, &LoadPicture);

    gGraphics.Reset<fx_slots::cIGZGraphicSystem>(0x503);
    gGraphics.Settle<34, 3>("bbb");
    gGraphics.On(34, &NativeColor);
    gGraphics.Settle<36, 4>("uaaa");
    gGraphics.On(36, [](Fake &, const uint32_t *a) {
        for (uint32_t k = 0; k < 3; ++k) *filebrowserfx::At<uint8_t>(a[1 + k]) = uint8_t(a[0] >> (3 + 8 * k));
        return Bool(true);
    });

    gWindow.Reset<fx_slots::cIGZWin>(0x504);
    gWindow.On(121, &NativeColor);

    gScreenBounds = {0, 0, 640, 480};
    MakeImage(gScreen, 0x505, gScreenBounds, rng() % 8 != 0);
    gScreen.Settle<28, 6>("uuuuuu"); // DrawLine
    for (uint32_t i = 0; i < kPictureCount; ++i) {
        gPictureBounds[i] = {0, 0, int32_t(rng() % 60), int32_t(rng() % 40)};
        MakeImage(gPictures[i], 0x510 + i, gPictureBounds[i]);
    }

    gBulletsMade = gContextsMade = 0;
    gBulletBounds = {0, 0, 6, 9};
    gClasses.Reset<kClasses>(0x506);
    gHasLoader = rng() % 12 != 0;
    gClasses.On(3, &MakeObject);
    for (uint32_t i = 0; i < kBulletCount; ++i) {
        MakeImage(gBullets[i], kFirstBullet + i, gBulletBounds);
        gBullets[i].Returns(3, Bool(true));
        gContexts[i].Reset<fx_slots::cIGZDrawContext>(0x540 + i);
        gContexts[i].Settle<45, 3>("uF4u");
    }
    gRequests.clear();
    gPosts.clear();
    gLastRequest = 0;
    gTempFile.clear();
}

inline void NoteWorld()
{
    Note("references", {uint32_t(gServer.refs), uint32_t(gWeb.refs), uint32_t(gLoader.refs), uint32_t(gWindow.refs), uint32_t(gScreen.refs),
                        uint32_t(gFont.refs), uint32_t(gOtherFont.refs), uint32_t(gFontSys.refs)});
    for (const Fake &picture : gPictures) Note("picture", uint32_t(picture.refs));
    for (const Fake &bullet : gBullets) Note("bullet", uint32_t(bullet.refs));
    for (const Fake &context : gContexts) Note("context", uint32_t(context.refs));
    for (const Request &request : gRequests) Note("still waits", request.id);
}

// The statics that pages share, as before the first page is made, for as long as this lives.
class SharedStatics {
public:
    explicit SharedStatics(difftest::Context &ctx)
        : mTags(ctx), mMade(ctx.image.At<uint8_t>(kDefaultsMade), 0), mGraphicSystem(ctx.image.At<void *>(kGraphicSystem), &gGraphics),
          mText(&cHTMLDocument::TextColor(), 0), mVisited(&cHTMLDocument::VisitedLinkColor(), 0), mLink(&cHTMLDocument::LinkColor(), 0),
          mActive(&cHTMLDocument::ActiveLinkColor(), 0)
    {
        std::memcpy(mBullets, &cHTMLDocument::Bullets(), sizeof(mBullets));
        ::new (&cHTMLDocument::Bullets()) std::vector<cHTMLDocument::Bullet>;
    }
    ~SharedStatics()
    {
        std::destroy_at(&cHTMLDocument::Bullets());
        std::memcpy(static_cast<void *>(&cHTMLDocument::Bullets()), mBullets, sizeof(mBullets));
    }
    SharedStatics(const SharedStatics &) = delete;
    SharedStatics &operator=(const SharedStatics &) = delete;

private:
    TagStatics mTags;
    Restored<uint8_t> mMade;
    Restored<void *> mGraphicSystem;
    Restored<uint32_t> mText, mVisited, mLink, mActive;
    uint8_t mBullets[sizeof(std::vector<cHTMLDocument::Bullet>)];
};

// All but the counting of the bullets' images, which 0x97ed75 hands on with a count of its own (gz_html_entities.cpp has
// it); NoteWorld compares what comes of it.
inline drawfx::Log WithoutBulletCounts(drawfx::Log log)
{
    std::erase_if(static_cast<std::vector<drawfx::Call> &>(log), [](const drawfx::Call &call) {
        return call.iface == &kImage && call.object >= kFirstBullet && (call.slot == 1 || call.slot == 2);
    });
    return log;
}

// Runs `run(ours)` in a world made anew for each side, and compares what the sides wrote down, without the calls for which
// `isLeftOut` is true.
template <class Run>
void InBothWorlds(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run, bool (*isLeftOut)(const drawfx::Call &) = nullptr)
{
    const auto side = [&](bool ours) {
        const SharedStatics statics(ctx);
        return drawfx::Side(
            [&] {
                std::mt19937 rng(~seed);
                MakeWorld(rng);
            },
            [&] {
                run(ours);
                NoteWorld();
            });
    };
    auto [a, errorsA] = side(false);
    auto [b, errorsB] = side(true);
    if (isLeftOut) {
        for (drawfx::Log *const log : {&a, &b}) std::erase_if(static_cast<std::vector<drawfx::Call> &>(*log), isLeftOut);
    }
    if (!drawfx::Same(ctx, WithoutBulletCounts(a), WithoutBulletCounts(b), what, seed, errorsA)) {
        size_t i = 0;
        while (i < a.size() && i < b.size() && a[i].text == b[i].text) ++i;
        if (i < a.size() && i < b.size()) ctx.Fail("  the first text that differs, %s: %.110s | %.110s", a[i].note, a[i].text.c_str(), b[i].text.c_str());
    }
    for (const std::string &error : errorsB) ctx.Fail("%s seed %u, ours: %s", what, seed, error.c_str());
}

// ---- a page of either side ----

class LivePage {
public:
    LivePage(difftest::Context &context, bool isOurs) : ctx(context), ours(isOurs)
    {
        void *const memory = Garbage(sizeof(cHTMLDocument));
        drawfx::AddRange(memory, sizeof(cHTMLDocument), kPageTag);
        mPage = ours ? cHTMLDocumentAdapters::Construct(memory)
                     : ctx.Original<cHTMLDocument *(__thiscall *)(void *)>(0x97e0b2)(memory);
        if (!ours) { // the constructor leaves them out: 0x97e183, 0x97e1c6, 0x97e20d
            mPage->mTag.id = kUnknown;
            mPage->mPosition = 0;
            mPage->mStyle.useDocumentFont = mPage->mStyle.size = mPage->mStyle.color = mPage->mStyle.flags = 0;
            mPage->mStyle.keepSpace = mPage->mStyle.isLink = false;
        }
        mPage->AddRef(); // its maker's
        gPage = mPage;
    }
    LivePage(const LivePage &) = delete;
    LivePage &operator=(const LivePage &) = delete;

    // Virtual calls through this are the side's own; what is not virtual is below.
    cHTMLDocument *operator->() const { return mPage; }
    cHTMLDocument *Get() const { return mPage; }

    bool Init(Fake *web, const cRZString &url, const cRZString &proportional, const cRZString &fixed) const
    {
        using Call = bool(__thiscall *)(cHTMLDocument *, cGZWinHTML *, cIGZWWWSystem *, const cRZString *, const cRZString *,
                                        const cRZString *);
        auto *const window = reinterpret_cast<cGZWinHTML *>(&gWindow);
        auto *const system = reinterpret_cast<cIGZWWWSystem *>(web);
        return ours ? mPage->Init(window, system, url, proportional, fixed)
                    : ctx.Original<Call>(0x981431)(mPage, window, system, &url, &proportional, &fixed);
    }
    void SetURL(const cRZString &url) const
    {
        ours ? mPage->SetURL(url) : ctx.Original<void(__thiscall *)(cHTMLDocument *, const cRZString *)>(0x9870ea)(mPage, &url);
    }
    bool SetBaseURL(const cRZString &url) const
    {
        return ours ? mPage->SetBaseURL(url)
                    : ctx.Original<bool(__thiscall *)(cHTMLDocument *, const cRZString *)>(0x986f0d)(mPage, &url);
    }

    // Its end: by the destructor alone or, as in the game, by the last Release.
    void Destroy(bool byRelease)
    {
        if (byRelease) {
            Note("released", mPage->Release());
        } else {
            if (ours) {
                mPage->cHTMLDocument::~cHTMLDocument();
            } else {
                ctx.Original<void(__thiscall *)(cHTMLDocument *)>(0x97e3e8)(mPage);
            }
            ::operator delete(static_cast<void *>(mPage));
        }
        gPage = mPage = nullptr;
    }

    difftest::Context &ctx;
    const bool ours;

private:
    cHTMLDocument *mPage;
};

// ---- elements ----

// The class that an element's kind says it is.
template <class T> const T &As(const cHTMLElement &element) { return static_cast<const T &>(element); }

template <class F> void ForEachElement(cHTMLElement *element, F &&visit)
{
    visit(element);
    if (!element->IsContainer()) return;
    for (cHTMLElement *child : static_cast<cHTMLContainerElement *>(element)->mChildren) ForEachElement(child, visit);
}

// The vtable of an element's second face.
inline uint32_t SecondTable(const cHTMLElement &element, uint32_t offset)
{
    uint32_t word;
    std::memcpy(&word, reinterpret_cast<const uint8_t *>(&element) + offset, sizeof(word));
    return vtpair::ToGame(word);
}

inline void NoteLayoutState(const cHTMLLayout &layout)
{
    NoteRect("area", layout.mArea);
    NoteRect("view", layout.mView);
    Note("layout", {drawfx::Ptr(layout.mWindow), drawfx::Ptr(layout.mDocument), drawfx::Ptr(layout.mBuffer), uint32_t(layout.mLineHeight),
                    uint32_t(layout.mAscent), uint32_t(layout.mX), uint32_t(layout.mY), layout.mColor, uint32_t(layout.mLeft),
                    uint32_t(layout.mNextLeft), uint32_t(layout.mRight), uint32_t(layout.mLine.size())});
    for (const cHTMLLayout::LeftEdge &edge : layout.mLeftEdges) {
        Note("left edge", {edge.isImage, uint32_t(edge.bottom), uint32_t(edge.left), uint32_t(edge.nextLeft)});
    }
    for (const cHTMLLayout::RightEdge &edge : layout.mRightEdges) Note("right edge", {uint32_t(edge.bottom), uint32_t(edge.right)});
}

inline void NoteTable(const cHTMLTABLE &table)
{
    Note("table", {table.mBorder, table.mWidth.isPercent, table.mWidth.value, table.mCellPadding.isPercent, table.mCellPadding.value,
                   table.mCellSpacing.isPercent, table.mCellSpacing.value, table.mBackgroundColor, table.mHasBackgroundColor,
                   table.mLightBorderColor, table.mHasLightBorderColor, table.mDarkBorderColor, table.mHasDarkBorderColor,
                   drawfx::Ptr(table.mImage.Get()), drawfx::Ptr(table.mSource), uint32_t(table.mRows.size()),
                   uint32_t(table.mUnused78[0].size()), uint32_t(table.mUnused78[1].size())});
    NoteText("background", table.mBackgroundURL.Get());
    for (const cHTMLTR *row : table.mRows) {
        const auto at = std::find(table.mChildren.begin(), table.mChildren.end(), row);
        Note("row", uint32_t(at - table.mChildren.begin()));
    }
    for (const cHTMLTABLE::Column &column : table.mColumns) {
        // 0x98ad32 marks the columns it widens by a stretch of -1, which the next layout sets anew and nothing else reads.
        const bool isOpen = column.givenMaximum < column.givenMinimum;
        Note("column", {uint32_t(column.minimum), uint32_t(column.maximum), uint32_t(column.givenMaximum), uint32_t(column.givenMinimum),
                        uint32_t(column.content), uint32_t(column.left), uint32_t(column.right), uint32_t(isOpen ? 0 : column.stretch)});
    }
    for (const cHTMLTABLE::Row &row : table.mRowPlaces) Note("place", {uint32_t(row.top), uint32_t(row.bottom), uint32_t(row.height)});
}

// An element and all that is in it.
inline void NoteTree(const cHTMLElement &element, const cHTMLElement *parent = nullptr)
{
    switch (element.mKind) {
    case cHTMLElement::kText: NoteText(As<cHTMLTextSegment>(element)); return;
    case cHTMLElement::kImage:
        NoteImage(As<cHTMLIMG>(element));
        NoteText("alt", As<cHTMLIMG>(element).mAltText.Get());
        return;
    default: NoteElement(element); break;
    }
    switch (element.mKind) {
    case cHTMLElement::kBody: {
        const auto &body = As<cHTMLBODY>(element);
        Note("body", {SecondTable(element, 0x28), body.mLinkColor, body.mVisitedColor, body.mActiveColor, body.mBackgroundColor != nullptr,
                      body.mBackgroundColor ? *body.mBackgroundColor : 0, drawfx::Ptr(body.mImage.Get()), drawfx::Ptr(body.mSource),
                      body.mHasFixedBackground});
        break;
    }
    case cHTMLElement::kAnchor: {
        const auto &anchor = As<cHTMLAnchor>(element);
        NoteText("href", anchor.mHref.Get());
        NoteText("URL", anchor.mURL.Get());
        NoteText("name", anchor.mName.Get());
        break;
    }
    case cHTMLElement::kRule: {
        const auto &rule = As<cHTMLHR>(element);
        Note("rule", {uint32_t(rule.mAlignment), uint32_t(rule.mSize), uint32_t(rule.mWidth), rule.mIsPercent});
        break;
    }
    case cHTMLElement::kLineBreak: {
        const auto &lineBreak = As<cHTMLBR>(element);
        Note("break", {SecondTable(element, 0x1c), uint32_t(lineBreak.mHeight), uint32_t(lineBreak.mAscent), uint32_t(lineBreak.mAlignment)});
        break;
    }
    case cHTMLElement::kUnorderedList:
    case cHTMLElement::kOrderedList: Note("index", uint32_t(As<cHTMLList>(element).mIndex)); break;
    case cHTMLElement::kHeading: Note("heading", As<cHTMLHeading>(element).mUnused28); break;
    case cHTMLElement::kMap: NoteText("name", As<cHTMLMAP>(element).mName.get()); break;
    case cHTMLElement::kArea: Note("shape", uint32_t(As<cHTMLAREA>(element).mShape)); break;
    case cHTMLElement::kTable:
        Note("requester", SecondTable(element, 0x28));
        NoteTable(As<cHTMLTABLE>(element));
        break;
    case cHTMLElement::kTableRow: {
        const auto &row = As<cHTMLTR>(element);
        Note("row", {SecondTable(element, 0x28), row.mTable == parent, row.mBackgroundColor, row.mHasBackgroundColor,
                     drawfx::Ptr(row.mImage.Get()), drawfx::Ptr(row.mSource), uint32_t(row.mCells.size())});
        NoteText("background", row.mBackgroundURL.Get());
        NoteLayoutState(row.mLayout);
        break;
    }
    case cHTMLElement::kTableCell: {
        const auto &cell = As<cHTMLTD>(element);
        Note("cell", {SecondTable(element, 0x28), cell.mRow == parent, uint32_t(cell.mVerticalAlignment), cell.mWidth.isPercent,
                      cell.mWidth.value, cell.mBackgroundColor, cell.mHasBackgroundColor, cell.mNoWrap, drawfx::Ptr(cell.mImage.Get()),
                      drawfx::Ptr(cell.mSource)});
        NoteText("background", cell.mBackgroundURL.Get());
        break;
    }
    default: break;
    }
    if (!const_cast<cHTMLElement &>(element).IsContainer()) return;
    const auto &container = As<cHTMLContainerElement>(element);
    Note("children", uint32_t(container.mChildren.size()));
    for (const cHTMLElement *child : container.mChildren) NoteTree(*child, &element);
}

// The anchors in `anchors` that are in one of the bodies, each once, where it was added last. The image's parser leaves
// those of the elements it drops behind (0x9837df, 0x9869d2), and a later one may then stand at the same address.
inline std::vector<cHTMLAnchor *> LiveAnchors(const std::vector<cHTMLAnchor *> &anchors, const std::vector<cHTMLBODY *> &bodies)
{
    std::vector<cHTMLElement *> live;
    for (cHTMLBODY *body : bodies) {
        ForEachElement(body, [&](cHTMLElement *element) {
            if (element->mKind == cHTMLElement::kAnchor && As<cHTMLAnchor>(*element).mName.Get()) live.push_back(element);
        });
    }
    std::vector<cHTMLAnchor *> out;
    for (size_t i = 0; i < anchors.size(); ++i) {
        const bool isLast = std::find(anchors.begin() + i + 1, anchors.end(), anchors[i]) == anchors.end();
        if (isLast && std::find(live.begin(), live.end(), anchors[i]) != live.end()) out.push_back(anchors[i]);
    }
    return out;
}

// All of a page: what it holds, its facts, its images and its elements.
inline void NotePage(cHTMLDocument *page)
{
    NoteLock();
    const std::string whole = Describe(*page);
    for (size_t at = 0; at < whole.size(); at += 100) NoteString("page", whole.substr(at, 100)); // so that a difference shows
    Note("style", {page->mStyle.useDocumentFont, page->mStyle.size, page->mStyle.color, page->mStyle.flags, page->mStyle.keepSpace,
                   page->mStyle.isLink});
    NoteText("base", page->mBaseURL);
    NoteText("from", page->mURL);
    for (const cHTMLMETA *meta : page->mMetas) {
        NoteElement(*meta);
        NoteText("name", meta->mName);
        NoteText("content", meta->mContent);
        NoteText("equivalent", meta->mHTTPEquiv);
    }
    for (const cHTMLLink *link : page->mLinks) {
        NoteElement(*link);
        Note("forward", link->mIsForward);
        NoteText("title", link->mTitle);
        NoteText("href", link->mHref);
        NoteText("URL", link->mURL);
    }
    for (const cHTMLAnchor *anchor : page->mAnchors) NoteText("anchor", anchor->mName.Get());
    for (const auto &[url, image] : page->mImages) {
        NoteText("image of", &url);
        Note("image", {drawfx::Ptr(image.image), uint32_t(image.requesters.size()), image.request});
    }
    if (page->mBody) NoteTree(*page->mBody);
}
inline void NotePage(const LivePage &page) { NotePage(page.Get()); }

} // namespace htmlfx
