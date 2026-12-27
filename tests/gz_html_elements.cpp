// The elements of an HTML page and their layout (src/ui/cHTMLElement.size.cpp, src/gz/cHTMLLayout.size.cpp,
// cHTMLIMG.size.cpp, cHTMLTextSegment.size.cpp, StretchBlit.cpp).
//
// Each side has a layout of its own and elements made by its own constructors, so a call goes through the image's vtable
// there and through ours here: Layout, the five slots of the inline face and Draw are reached as the window reaches them.
// The slots of the image (0x988dd1, 0x98a8de, 0x98a081, 0x989194, 0x9891bb, 0x989d97, 0x98b431, 0x988f11, 0x98947d) and of
// the text (0x988ea3, 0x98b2a1, 0x98a4c2, 0x9892f9, 0x9895c4, 0x9891fd, 0x989dd3, 0x98b4c8, 0x98b5ce) are also called one by
// one, with their destructors (0x988b5b, 0x988d20) and helpers (0x98a591, 0x97d3ec, 0x97d455) under them. The font and the
// buffers are fakes that write down every call, with their arguments (gz_html_elements_fx.h).
//
// Narrowings:
// - 0x988715: the font system always finds a font: 0x9889d0 uses it unchecked.
// - 0x989dd3: a text with nothing left is not measured: 0x989e6a would add to the width for ever. The layout takes such
//   an element out of the line first (0x97d4c7).
#include "gz_html_elements_fx.h"

#include "free_recorder.h"
#include "gz/StretchBlit.h"
#include "gz/cGZDrawContextAsBuffer.h"

using namespace htmlfx;
using htmltext::Alignment;
using htmltext::HorizontalAlignment;

extern "C" const uint8_t ts2_cHTMLIMG_element, ts2_cHTMLIMG_inline, ts2_cHTMLIMG_requester;
extern "C" const uint8_t ts2_cHTMLTextSegment_element, ts2_cHTMLTextSegment_inline;
#pragma comment(linker, "/alternatename:_ts2_cHTMLIMG_element=??_7cHTMLIMG@@6BcHTMLElement@@@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLIMG_inline=??_7cHTMLIMG@@6BcHTMLInlineElement@@@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLIMG_requester=??_7cHTMLIMG@@6BcHTMLImageRequester@@@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLTextSegment_element=??_7cHTMLTextSegment@@6BcHTMLElement@@@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLTextSegment_inline=??_7cHTMLTextSegment@@6BcHTMLInlineElement@@@")

namespace {

constexpr vtpair::Entry kElementTables[] = {
    {"cHTMLIMG", 0xe5cde0u, []() -> const void * { return &ts2_cHTMLIMG_element; }},
    {"cHTMLIMG (cHTMLInlineElement)", 0xe5ce14u, []() -> const void * { return &ts2_cHTMLIMG_inline; }},
    {"cHTMLIMG (cHTMLImageRequester)", 0xe5ce2cu, []() -> const void * { return &ts2_cHTMLIMG_requester; }},
    {"cHTMLTextSegment", 0xe5cf8cu, []() -> const void * { return &ts2_cHTMLTextSegment_element; }},
    {"cHTMLTextSegment (cHTMLInlineElement)", 0xe5cfbcu, []() -> const void * { return &ts2_cHTMLTextSegment_inline; }},
};
REGISTER_VT_PAIRS(kElementTables);

int32_t Within(std::mt19937 &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }

cGZRect RandomRect(std::mt19937 &rng, int32_t most)
{
    const int32_t left = Within(rng, -most, most), top = Within(rng, -most, most);
    return {left, top, left + Within(rng, rng() % 8 ? 1 : -3, most), top + Within(rng, rng() % 8 ? 1 : -3, most)};
}

// Runs both sides and compares what they wrote down.
template <class Build, class Run> void BothSides(difftest::Context &ctx, const char *what, uint32_t seed, Build &&build, Run &&run)
{
    const auto [a, errorsA] = drawfx::Side([&] { build(false); }, [&] { run(false); });
    const auto [b, errorsB] = drawfx::Side([&] { build(true); }, [&] { run(true); });
    drawfx::Same(ctx, a, b, what, seed, errorsA);
    for (const std::string &error : errorsB) ctx.Fail("ours: %s", error.c_str());
}

// ---- the layout's functions, of either side ----

struct LayoutCalls {
    difftest::Context &ctx;
    bool ours;

    template <class... A> void Original(uint32_t rva, const cHTMLLayout &layout, A... a) const
    {
        ctx.Original<void(__thiscall *)(const cHTMLLayout *, A...)>(rva)(&layout, a...);
    }
    void Append(cHTMLLayout &layout, cHTMLInlineElement *element) const
    {
        ours ? layout.Append(element) : Original(0x97d0b1, layout, element);
    }
    void Flush(cHTMLLayout &layout, bool finish) const { ours ? layout.Flush(finish) : Original(0x97d4c7, layout, finish); }
    void EndLine(cHTMLLayout &layout, int32_t height) const { ours ? layout.EndLine(height) : Original(0x97d2d0, layout, height); }
    void PushLeft(cHTMLLayout &layout, int32_t x, int32_t bottom) const
    {
        ours ? layout.PushLeft(x, bottom) : Original(0x97d11a, layout, x, bottom);
    }
    void PushRight(cHTMLLayout &layout, int32_t x, int32_t bottom) const
    {
        ours ? layout.PushRight(x, bottom) : Original(0x97d153, layout, x, bottom);
    }
    bool MeasureLine(cHTMLLayout &layout, int32_t *rest) const
    {
        return ours ? layout.MeasureLine(rest) : ctx.Original<bool(__thiscall *)(cHTMLLayout *, int32_t *)>(0x97d17e)(&layout, rest);
    }
};

constexpr int32_t kForever = 0x3fffffff;

void RandomLayout(cHTMLLayout &layout, std::mt19937 &rng, Fake &buffer)
{
    layout.mWindow = nullptr;
    layout.mDocument = nullptr;
    layout.mBuffer = reinterpret_cast<cIGZBuffer *>(&buffer);
    layout.mArea = RandomRect(rng, 300);
    layout.mView = RandomRect(rng, 300);
    layout.mLineHeight = layout.mAscent = 0;
    layout.mX = layout.mLeft = Within(rng, -5, 40);
    layout.mNextLeft = layout.mLeft + (rng() % 3 ? 0 : Within(rng, -5, 15)); // as below the first line of a list item
    layout.mY = Within(rng, 0, 100);
    layout.mColor = 0x5a5a00;
    layout.mRight = layout.mLeft + Within(rng, 1, 160);
    if (rng() % 4 == 0) layout.mLeftEdges.push_back({false, kForever, layout.mLeft - 4, layout.mLeft - 8});
}

void NoteLayout(const cHTMLLayout &layout)
{
    NoteRect("area", layout.mArea);
    NoteRect("view", layout.mView);
    Note("layout", {uint32_t(layout.mLineHeight), uint32_t(layout.mAscent), uint32_t(layout.mX), uint32_t(layout.mY), layout.mColor,
                    uint32_t(layout.mLeft), uint32_t(layout.mNextLeft), uint32_t(layout.mRight), uint32_t(layout.mLine.size())});
    for (const cHTMLLayout::LeftEdge &edge : layout.mLeftEdges) {
        Note("left edge", {edge.isImage, uint32_t(edge.bottom), uint32_t(edge.left), uint32_t(edge.nextLeft)});
    }
    for (const cHTMLLayout::RightEdge &edge : layout.mRightEdges) Note("right edge", {uint32_t(edge.bottom), uint32_t(edge.right)});
}

// An element in the line that does as it is told and writes down what it is asked.
class ScriptedElement : public cHTMLInlineElement {
public:
    ScriptedElement(uint32_t number, uint32_t seed) : mNumber(number), mRandom(seed)
    {
        mAlignment = HorizontalAlignment(mRandom() % 4); // the last is none there is
        mParts = mRandom() % 4;
        mIsBreak = mRandom() % 5 == 0;
    }

    HorizontalAlignment GetAlignment() override
    {
        Note("GetAlignment", mNumber);
        return mAlignment;
    }
    void GetMetrics(int32_t *ascent, int32_t *height) override
    {
        *height = mRandom() % 4 ? Within(mRandom, 1, 20) : 0;
        *ascent = Within(mRandom, 0, *height);
        Note("GetMetrics", mNumber);
    }
    bool MeasurePart(int32_t available, int32_t *width, bool force) override
    {
        Note("MeasurePart", {mNumber, uint32_t(available), force});
        *width = mRandom() % 3 && !force ? 0 : Within(mRandom, 1, 60);
        mWidth = *width;
        return mRandom() % 2;
    }
    bool Place(cHTMLLayout *layout) override
    {
        Note("Place", mNumber);
        NoteLayout(*layout);
        layout->mX += mWidth;
        if (mParts) --mParts;
        return mParts == 0;
    }
    Rest GetRest() override
    {
        Note("GetRest", mNumber);
        return mParts == 0 ? Rest::kNothing : mIsBreak ? Rest::kLineBreak : Rest::kContent;
    }

private:
    uint32_t mNumber;
    std::mt19937 mRandom;
    HorizontalAlignment mAlignment;
    uint32_t mParts;
    bool mIsBreak;
    int32_t mWidth = 0;
};

// ---- texts and images ----

const char *const kTextPieces[] = {
    "a", "word", "words of text ", " ", "  ", "\n", "\r\n", "\t", "&amp;", "&eacute;", "&bogus;", "&#65;", "&#233;", "&#x41;", "&#Xe9;",
    "&#8364;", "&#;", "&#x;", "&;", "&", ";", "#", "\xc3\xa9", "\xe2\x82\xac", "\xc3", "averyverylongword",
};

std::string RandomText(std::mt19937 &rng, uint32_t most)
{
    std::string out;
    for (uint32_t n = rng() % (most + 1); n; --n) out += Pick(rng, kTextPieces);
    return out;
}

cHTMLTextSegment *RandomSegment(difftest::Context &ctx, bool ours, cHTMLDocument *page, std::mt19937 &rng)
{
    cHTMLDocument::TextStyle style{};
    if (rng() % 2) style.face.mString = "Arial";
    style.size = rng() % 30;
    style.color = rng();
    style.flags = rng() % 16;
    style.keepSpace = rng() % 4 == 0;
    style.isLink = rng() % 2;
    const cRZString text(RandomText(rng, 8));
    return NewText(ctx, ours, page, text, style, HorizontalAlignment(rng() % 3));
}

Fake gScreen, gPicture;
cGZRect gScreenBounds, gPictureBounds;

void MakeScreen(std::mt19937 &rng)
{
    FontService::Reset();
    gLineSpacing = Within(rng, 1, 16);
    gLineHeight = Within(rng, 1, 16);
    gAscent = Within(rng, 0, 18);
    gScreenBounds = {0, 0, 200, 200};
    gPictureBounds = {0, 0, Within(rng, 0, 40), Within(rng, 0, 40)};
    MakeImage(gScreen, 0x200, gScreenBounds, rng() % 6 != 0);
    MakeImage(gPicture, 0x201, gPictureBounds);
}

cHTMLIMG *RandomImage(difftest::Context &ctx, bool ours, std::mt19937 &rng)
{
    cHTMLIMG *const image = NewImage(ctx, ours);
    if (rng() % 3 == 0) image->mWidth = uint16_t(rng() % 50);
    if (rng() % 3 == 0) image->mHeight = uint16_t(rng() % 50);
    image->mHorizontalSpace = uint16_t(rng() % 3);
    image->mVerticalSpace = uint16_t(rng() % 3);
    image->mAlignment = Alignment(rng() % 5);
    image->mLineAlignment = HorizontalAlignment(rng() % 3);
    if (rng() % 3) image->SetImage(reinterpret_cast<cIGZBuffer *>(&gPicture), nullptr, 0);
    return image;
}

// The page an image came from: told when the image goes first.
class NotedSource : public cHTMLImageSource {
public:
    explicit NotedSource(cHTMLIMG *image) : mRequester(image) {}
    void CancelImage(cHTMLImageRequester *requester) override { Note("CancelImage", requester == mRequester); }

private:
    cHTMLImageRequester *mRequester;
};

} // namespace

// ---- the base ----

DIFF_TEST(HTMLElement_Construct, 0x98853f)
{
    const auto original = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x98853f);
    std::mt19937 rng(0x98853f);
    for (int i = 0; i < 200; ++i) {
        uint8_t a[sizeof(cHTMLElement) + 4], b[sizeof(a)];
        std::memset(a, i, sizeof(a));
        std::memset(b, i, sizeof(b));
        const uint32_t kind = rng();
        const void *const x = original(a, kind);
        const void *const y = cHTMLElementAdapters::Construct(b, nullptr, cHTMLElement::Kind(kind));
        ++ctx.cases;
        if (x != a || y != b || !vtpair::SameBytes(a, b, sizeof(a))) ctx.Fail("kind %x: the elements differ", kind);
    }
}

DIFF_TEST(HTMLElement_AddBounds, 0x988ecd)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, const cGZRect *)>(0x988ecd);
    std::mt19937 rng(0x988ecd);
    for (int i = 0; i < 5000; ++i) {
        alignas(cHTMLElement) uint8_t memory[2][sizeof(cHTMLElement)] = {}; // so that the padding is the same
        cHTMLElement &a = *::new (memory[0]) cHTMLElement(cHTMLElement::kText),
                     &b = *::new (memory[1]) cHTMLElement(cHTMLElement::kText);
        for (int part = 0; part < 4; ++part) {
            const cGZRect rect = RandomRect(rng, 20);
            original(&a, &rect);
            cHTMLElementAdapters::AddBounds(&b, nullptr, &rect);
            ++ctx.cases;
            if (std::memcmp(memory[0], memory[1], sizeof(memory[0])) != 0) {
                ctx.Fail("part %d: %d,%d,%d,%d vs %d,%d,%d,%d", part, a.mBounds.left, a.mBounds.top, a.mBounds.right, a.mBounds.bottom,
                         b.mBounds.left, b.mBounds.top, b.mBounds.right, b.mBounds.bottom);
            }
        }
    }
}

// ---- the layout ----

DIFF_TEST(cHTMLLayout_Coordinates, 0x97d5ec)
{
    using Convert = void(__thiscall *)(const cHTMLLayout *, const cGZRect *, cGZRect *);
    const auto toDocument = ctx.Original<Convert>(0x97d5ec), toWindow = ctx.Original<Convert>(0x97d26b);
    const auto pointToWindow = ctx.Original<void(__thiscall *)(const cHTMLLayout *, int32_t, int32_t, int32_t *, int32_t *)>(0x97d248);
    const auto isVisible = ctx.Original<bool(__thiscall *)(const cHTMLLayout *, const cGZRect *, bool)>(0x97d406);
    std::mt19937 rng(0x97d5ec);
    uint32_t visible[2] = {};
    for (int i = 0; i < 20000; ++i) {
        cHTMLLayout layout;
        RandomLayout(layout, rng, gScreen);
        const cGZRect rect = rng() % 8 ? RandomRect(rng, rng() % 2 ? 300 : 40) : layout.mView;
        cGZRect a[3] = {rect, rect, rect}, b[3] = {rect, rect, rect};
        toDocument(&layout, &rect, &a[0]);
        layout.ToDocument(&rect, &b[0]);
        toWindow(&layout, &rect, &a[1]);
        layout.ToWindow(&rect, &b[1]);
        toWindow(&layout, &a[2], &a[2]); // in place
        layout.ToWindow(&b[2], &b[2]);
        int32_t x[2], y[2];
        pointToWindow(&layout, rect.left, rect.top, &x[0], &y[0]);
        layout.ToWindow(rect.left, rect.top, &x[1], &y[1]);
        const bool whole = rng() % 2;
        const bool seen = isVisible(&layout, &rect, whole), seenByOurs = layout.IsVisible(&rect, whole);
        if (seen) ++visible[whole];
        ++ctx.cases;
        if (std::memcmp(a, b, sizeof(a)) != 0 || x[0] != x[1] || y[0] != y[1]) ctx.Fail("case %d: the places differ", i);
        if (seen != seenByOurs) ctx.Fail("case %d: visible %d vs %d (whole %d)", i, seen, seenByOurs, whole);
    }
    if (!visible[0] || !visible[1]) ctx.Fail("%u in view, %u of them whole", visible[0], visible[1]);
}

// The edges and the ends of lines, one after the other.
DIFF_TEST(cHTMLLayout_Edges, 0x97d2d0)
{
    for (uint32_t i = 0; i < 1500; ++i) {
        BothSides(ctx, "edges", i, [](bool) {}, [&](bool ours) {
            const LayoutCalls calls{ctx, ours};
            std::mt19937 rng(i);
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            layout.mLineHeight = layout.mAscent = 7;
            // What is no image stays, whatever its bottom. (Lines beside one that ends would be tried for ever.)
            if (rng() % 3 == 0) layout.mLeftEdges.push_back({false, layout.mY + Within(rng, 0, 30), layout.mLeft - 4, layout.mLeft - 8});
            for (int step = 0; step < 12; ++step) {
                const int32_t x = Within(rng, 0, 100), bottom = layout.mY + (rng() % 6 ? Within(rng, -5, 40) : kForever);
                switch (rng() % 4) {
                case 0: calls.PushLeft(layout, x, bottom); break;
                case 1: calls.PushRight(layout, x, bottom); break;
                default: calls.EndLine(layout, Within(rng, 0, 25)); break;
                }
                NoteLayout(layout);
            }
        });
    }
}

// Lines of elements that answer anything, so that every way through the filling of a line is taken.
DIFF_TEST(cHTMLLayout_Lines, 0x97d4c7)
{
    for (uint32_t i = 0; i < 6000; ++i) {
        BothSides(ctx, "lines", i, [](bool) {}, [&](bool ours) {
            const LayoutCalls calls{ctx, ours};
            std::mt19937 rng(i);
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            if (rng() % 3 == 0) calls.PushLeft(layout, layout.mLeft + 5, layout.mY + Within(rng, 1, 30));
            if (rng() % 3 == 0) calls.PushRight(layout, layout.mRight - 5, rng() % 2 ? kForever : layout.mY + Within(rng, 1, 30));
            std::vector<ScriptedElement> elements;
            const uint32_t count = rng() % 7;
            for (uint32_t n = 0; n < count; ++n) elements.emplace_back(n, rng());
            for (ScriptedElement &element : elements) {
                calls.Append(layout, &element);
                Note("appended", uint32_t(layout.mLine.size()));
                if (rng() % 8 == 0) calls.Flush(layout, false);
            }
            calls.Flush(layout, true);
            NoteLayout(layout);
        });
    }
}

DIFF_TEST(cHTMLLayout_MeasureLine, 0x97d17e)
{
    uint32_t full = 0, open = 0;
    for (uint32_t i = 0; i < 4000; ++i) {
        BothSides(ctx, "line", i, [](bool) {}, [&](bool ours) {
            const LayoutCalls calls{ctx, ours};
            std::mt19937 rng(i);
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            if (rng() % 3 == 0) calls.PushLeft(layout, layout.mLeft + 5, rng() % 2 ? kForever : 50);
            if (rng() % 3 == 0) calls.PushRight(layout, layout.mRight - 5, rng() % 2 ? kForever : 50);
            std::vector<ScriptedElement> elements;
            const uint32_t count = rng() % 5;
            for (uint32_t n = 0; n < count; ++n) elements.emplace_back(n, rng());
            for (ScriptedElement &element : elements) layout.mLine.push_back(&element);
            int32_t rest = 0x7777;
            const bool isFull = calls.MeasureLine(layout, &rest);
            ++(isFull ? full : open);
            Note("full", {isFull, uint32_t(rest)});
            NoteLayout(layout);
        });
    }
    if (!full || !open) ctx.Fail("%u full lines, %u open ones", full, open);
}

// ---- images ----

DIFF_TEST(cHTMLIMG_Construct, 0x988566)
{
    BothSides(ctx, "image", 0, [](bool) {}, [&](bool ours) {
        cHTMLIMG *const image = NewImage(ctx, ours);
        NoteImage(*image);
        const auto *const bytes = reinterpret_cast<const uint8_t *>(image);
        Note("untouched", {bytes[0xa], bytes[0xb]});
        delete image;
    });
}

// Each slot of an image by itself, then its end: the source is told, the text and the image are let go of.
DIFF_TEST(cHTMLIMG_Slots, 0x98947d)
{
    for (uint32_t i = 0; i < 4000; ++i) {
        const auto build = [&](bool) {
            std::mt19937 rng(~i);
            MakeScreen(rng);
        };
        BothSides(ctx, "image", i, build, [&](bool ours) {
            std::mt19937 rng(i);
            cHTMLIMG *const image = RandomImage(ctx, ours, rng);
            NoteImage(*image);
            cHTMLInlineElement *const inLine = image;
            cHTMLImageRequester *const requester = image;
            NotedSource source(image);
            requester->SetImageSource(&source);
            NoteImage(*image);
            if (rng() % 2) {
                const cRZString url("url");
                Note("changed", requester->SetImage(rng() % 3 ? reinterpret_cast<cIGZBuffer *>(&gPicture) : nullptr, &url, 0));
                NoteImage(*image);
            }

            int32_t width = 0, height = 0, ascent = 0;
            image->GetSize(&width, &height);
            Note("size", {uint32_t(width), uint32_t(height)});
            inLine->GetMetrics(&ascent, &height);
            Note("metrics", {uint32_t(ascent), uint32_t(height)});
            const int32_t available = width + Within(rng, -2, 2);
            const bool isFull = inLine->MeasurePart(available, &width, rng() % 2);
            Note("part", {isFull, uint32_t(width)});
            Note("rest", {uint32_t(inLine->GetRest()), uint32_t(inLine->GetAlignment())});

            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            layout.mAscent = Within(rng, 0, 20);
            Note("placed", inLine->Place(&layout));
            NoteImage(*image);
            NoteLayout(layout);

            if (rng() % 2) image->mAltText = new cRZString("the image");
            difftest::FreeRecorder frees;
            delete image;
            frees.Stop();
            Note("frees", uint32_t(frees.Count()));
            Note("count", uint32_t(gPicture.refs));
        });
    }
}

// Images laid out and drawn, in view and out of it.
DIFF_TEST(cHTMLIMG_LayoutAndDraw, 0x98a8de)
{
    for (uint32_t i = 0; i < 4000; ++i) {
        const auto build = [&](bool) {
            std::mt19937 rng(~i);
            MakeScreen(rng);
        };
        BothSides(ctx, "image", i, build, [&](bool ours) {
            const LayoutCalls calls{ctx, ours};
            std::mt19937 rng(i);
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            if (rng() % 4) layout.mView = {-50, -50, 400, 400};
            std::vector<cHTMLIMG *> images;
            for (uint32_t n = 1 + rng() % 4; n; --n) images.push_back(RandomImage(ctx, ours, rng));
            const bool drawFirst = rng() % 4 == 0; // which lays it out
            for (cHTMLIMG *const image : images) {
                if (drawFirst) image->Draw(&layout);
                else image->Layout(&layout);
                NoteLayout(layout);
            }
            calls.Flush(layout, true);
            NoteLayout(layout);
            for (cHTMLIMG *const image : images) {
                NoteImage(*image);
                image->Draw(&layout);
                delete image;
            }
        });
    }
}

// ---- texts ----

DIFF_TEST(cHTMLTextSegment_Construct, 0x988715)
{
    const PageWorld world(ctx);
    const FontService service;
    for (uint32_t i = 0; i < 4000; ++i) {
        const auto build = [&](bool) {
            std::mt19937 rng(~i);
            MakeScreen(rng);
        };
        Page page(ctx);
        BothSides(ctx, "text", i, build, [&](bool ours) {
            std::mt19937 rng(i);
            cHTMLTextSegment *const text = RandomSegment(ctx, ours, &*page, rng);
            NoteText(*text);
            const auto *const bytes = reinterpret_cast<const uint8_t *>(text);
            Note("untouched", {bytes[0xa], bytes[0xb], bytes[0x4a], bytes[0x4b]});
            text->SetLinkColor(0x99);
            Note("color", text->mColor);
            difftest::FreeRecorder frees;
            delete text;
            frees.Stop();
            Note("frees", uint32_t(frees.Count()));
            Note("count", uint32_t(gFont.refs));
        });
    }
}

// Each slot of the inline face by itself, at any place in the text.
DIFF_TEST(cHTMLTextSegment_Slots, 0x989dd3)
{
    const PageWorld world(ctx);
    const FontService service;
    Page page(ctx);
    for (uint32_t i = 0; i < 6000; ++i) {
        const auto build = [&](bool) {
            std::mt19937 rng(~i);
            MakeScreen(rng);
        };
        BothSides(ctx, "text", i, build, [&](bool ours) {
            std::mt19937 rng(i);
            cHTMLTextSegment *const text = RandomSegment(ctx, ours, &*page, rng);
            cHTMLInlineElement *const inLine = text;
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            layout.mAscent = Within(rng, 0, 20);
            layout.mLineHeight = Within(rng, 0, 20);
            Note("alignment", uint32_t(inLine->GetAlignment()));
            for (int part = 0; part < 6; ++part) {
                const cHTMLInlineElement::Rest rest = inLine->GetRest();
                Note("rest", uint32_t(rest));
                if (rest == cHTMLInlineElement::Rest::kNothing) break;
                int32_t ascent = 0, height = 0, width = 0;
                inLine->GetMetrics(&ascent, &height);
                Note("metrics", {uint32_t(ascent), uint32_t(height)});
                const bool isFull = inLine->MeasurePart(Within(rng, -5, 60), &width, rng() % 2);
                Note("part", {isFull, uint32_t(width), uint32_t(text->mPartLength)});
                const bool isDone = inLine->Place(&layout);
                Note("placed", isDone);
                NoteText(*text);
                NoteLayout(layout);
                if (isDone) break;
            }
            delete text;
        });
    }
}

// A text whose slot 6 says that it accepts hits, which no text of the game's does: a copy of its own side's vtable.
class HitVtable {
public:
    explicit HitVtable(cHTMLTextSegment *text) : mWord(*static_cast<const void **>(static_cast<void *>(text))), mSaved(mWord)
    {
        std::memcpy(mSlots, mSaved, sizeof(mSlots));
        mSlots[6] = reinterpret_cast<const void *>(&Yes);
        mWord = mSlots;
    }
    ~HitVtable() { mWord = mSaved; }

private:
    static bool __fastcall Yes(void *) { return true; }

    const void *&mWord;
    const void *mSaved;
    const void *mSlots[11];
};

// ---- a page of both ----

DIFF_TEST(HTMLElements_Page, 0x98a4c2)
{
    const PageWorld world(ctx);
    const FontService service;
    Page page(ctx);
    uint32_t hits[3] = {};
    for (uint32_t i = 0; i < 5000; ++i) {
        const auto build = [&](bool) {
            std::mt19937 rng(~i);
            MakeScreen(rng);
        };
        BothSides(ctx, "page", i, build, [&](bool ours) {
            const LayoutCalls calls{ctx, ours};
            std::mt19937 rng(i);
            cHTMLLayout layout;
            RandomLayout(layout, rng, gScreen);
            if (rng() % 4) layout.mView = {-50, -50, 400, 400};
            std::vector<cHTMLTextSegment *> texts;
            std::vector<cHTMLIMG *> images;
            std::vector<cHTMLElement *> elements;
            for (uint32_t n = 1 + rng() % 6; n; --n) {
                if (rng() % 3) {
                    texts.push_back(RandomSegment(ctx, ours, &*page, rng));
                    elements.push_back(texts.back());
                } else {
                    images.push_back(RandomImage(ctx, ours, rng));
                    elements.push_back(images.back());
                }
            }
            // The second time everything is laid out anew.
            for (int round = 0; round < 2; ++round) {
                for (cHTMLElement *const element : elements) {
                    element->Layout(&layout);
                    Note("laid out", element->mLaidOut);
                }
                calls.Flush(layout, true);
                NoteLayout(layout);
                for (const cHTMLTextSegment *const text : texts) NoteText(*text);
                for (const cHTMLIMG *const image : images) NoteImage(*image);
            }
            for (cHTMLElement *const element : elements) {
                element->Draw(&layout);
                const cGZRect &bounds = element->mBounds;
                for (int point = 0; point < 6; ++point) {
                    cHTMLElement *hit = nullptr;
                    const int32_t result = element->HitTest(&hit, Within(rng, bounds.left - 2, (std::max)(bounds.right, bounds.left) + 2),
                                                            Within(rng, bounds.top - 2, (std::max)(bounds.bottom, bounds.top) + 2));
                    ++hits[result];
                    Note("hit", {uint32_t(result), hit == element});
                }
            }
            for (cHTMLTextSegment *const text : texts) {
                const HitVtable accepts(text);
                const cGZRect &bounds = text->mBounds;
                cHTMLElement *hit = nullptr;
                cHTMLElement *const element = text;
                const int32_t result = element->HitTest(&hit, bounds.left, bounds.top);
                ++hits[result];
                Note("accepted", {uint32_t(result), hit == element});
            }
            // A text that has not been laid out is when it is drawn.
            for (cHTMLTextSegment *const text : texts) text->mLaidOut = false;
            if (!texts.empty()) {
                texts[0]->Draw(&layout);
                calls.Flush(layout, true);
                NoteText(*texts[0]);
            }
            for (cHTMLElement *const element : elements) delete element;
            Note("counts", {uint32_t(gFont.refs), uint32_t(gPicture.refs)});
        });
    }
    if (!hits[0] || !hits[1] || !hits[2]) ctx.Fail("%u misses, %u and %u hits", hits[0], hits[1], hits[2]);
}

// ---- the stretching blit ----

DIFF_TEST(StretchBlit, 0x92c6b0)
{
    const auto original = ctx.Original<bool(__cdecl *)(cIGZBuffer *, cIGZBuffer *, const cGZRect *, const cGZRect *, const cGZRect *)>(0x92c6b0);
    static Fake drawBuffer, context;
    uint32_t drawn = 0, refused = 0;
    for (uint32_t i = 0; i < 6000; ++i) {
        std::mt19937 rng(i);
        const cGZRect destinationBounds = {0, 0, Within(rng, 1, 30), Within(rng, 1, 30)};
        const cGZRect sourceBounds = {0, 0, Within(rng, 1, 20), Within(rng, 1, 20)};
        const int32_t left = Within(rng, 0, sourceBounds.right), top = Within(rng, 0, sourceBounds.bottom);
        const cGZRect sourceRect = {left - (rng() % 12 == 0), top - (rng() % 12 == 0), Within(rng, left, sourceBounds.right + (rng() % 6 == 0)),
                                    Within(rng, top, sourceBounds.bottom + (rng() % 6 == 0))};
        const cGZRect destinationRect = RandomRect(rng, 24), clip = RandomRect(rng, 30);
        const bool isClipped = rng() % 2, canLock = rng() % 10 != 0, isDrawContext = rng() % 6 == 0;
        BothSides(
            ctx, "blit", i,
            [&](bool) {
                gScreenBounds = destinationBounds;
                gPictureBounds = sourceBounds;
                MakeImage(gScreen, 0x200, gScreenBounds);
                MakeImage(gPicture, 0x201, gPictureBounds, canLock);
                drawBuffer.Reset<kDrawBuffer>(0x202);
                context.Reset<fx_slots::cIGZDrawContext>(0x203);
                drawBuffer.Returns(4, &context);
                context.Settle<39, 3>("arr");
                context.Settle<5, 1>("r");
                if (isDrawContext) gScreen.AddFace(cIGZDrawContextAsBuffer::kIid, drawBuffer);
            },
            [&](bool ours) {
                auto *const to = reinterpret_cast<cIGZBuffer *>(&gScreen);
                auto *const from = reinterpret_cast<cIGZBuffer *>(&gPicture);
                const bool result = (ours ? &StretchBlit : original)(to, from, &sourceRect, &destinationRect, isClipped ? &clip : nullptr);
                ++(result ? drawn : refused);
                Note("result", result);
                Note("count", uint32_t(drawBuffer.refs));
            });
    }
    if (!drawn || !refused) ctx.Fail("%u drawn, %u refused", drawn, refused);
}
