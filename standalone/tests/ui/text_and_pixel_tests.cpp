// The helpers around the controls: texts and paths cut to a width (ElideText, ElidePath), shaded colours, frames and bevels
// (GZWinHelpers), and parts of a picture tiled over a rectangle (TiledBlit).
#include "runtime.h"

#include "gz/TiledBlit.h"
#include "gz/cGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZDrawContextStub.h"
#include "ui/ElidePath.h"
#include "ui/ElideText.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinText.h"
#include "ui_tree_env.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace golden {

using namespace ui;

namespace {

// ---- texts ----

constexpr uint32_t kFont = 0x7000001; // the font below, in the control manager

// The headless font (8 by 12 pixels a character) that also says whether a text fits, and cuts one that does not: every line
// takes what fits of its width, and the suffix has its place at the end of the last.
class CuttingFont : public uitree::FontStandIn {
public:
    bool FitRect(const void *, uint32_t length, cGZRect *, int32_t, int32_t width, int32_t height) override
    {
        return length <= Room(width, height);
    }
    uint32_t ClipText(cIGZString *text, const cIGZString *suffix, const cGZRect *box, bool wrap) override
    {
        const uint32_t before = text->Strlen();
        const uint32_t room = Room(box->right, wrap ? box->bottom : static_cast<int32_t>(kLineHeight));
        const uint32_t kept = room > suffix->Strlen() ? room - suffix->Strlen() : 0;
        text->FromChar((std::string(text->ToChar(), (std::min)(kept, before)) + suffix->ToChar()).c_str());
        return before;
    }

private:
    static uint32_t Room(int32_t width, int32_t height)
    {
        return static_cast<uint32_t>(width) / kCharWidth * (static_cast<uint32_t>(height) / kLineHeight);
    }
};

void UseCuttingFont()
{
    static CuttingFont font;
    Controls().SetFont(kFont, &font);
}

void PathsCutToAWidth(Test &t)
{
    UseCuttingFont();
    const auto cut = [](const char *path, int32_t characters) {
        cRZString text(path);
        ui_text::ElidePath(&text, kFont, characters * 8);
        return Text(text);
    };
    const char *const path = "root/alpha/beta/gamma/file.txt"; // 30 characters
    t.Equal("it fits", cut(path, 30), path);
    t.Equal("without the middle directory", cut(path, 29), "root/alpha/.../gamma/file.txt");
    t.Equal("without the one before it", cut(path, 28), "root/.../gamma/file.txt");
    t.Equal("the left end is cut", cut(path, 22), "root.../gamma/file.txt");
    t.Equal("then the right one", cut(path, 15), "...mma/file.txt");
    t.Equal("little of it is left", cut(path, 8), "...e.txt");
    // Of three separators the last is on the right from the start, so no directory is left to drop.
    t.Equal("the other separator", cut("one\\two\\three\\four", 15), "one\\two...\\four");
    t.Equal("no directories", cut("abcdefghijkl", 9), "...ghijkl");
    t.Equal("no width", cut(path, 0), path);

    cRZString other("root/alpha/beta");
    ui_text::ElidePath(&other, 0x7000002, 24);
    t.Equal("no such font", Text(other), "root/alpha/beta");
}

void TextsCutToABox(Test &t)
{
    UseCuttingFont();
    const auto cut = [](const char *text, int32_t characters, int32_t lines, bool wrap) {
        cRZString string(text);
        ui_text::ElideText(&string, kFont, characters * 8, lines * 12, wrap);
        return Text(string);
    };
    t.Equal("it fits", cut("some words", 10, 1, false), "some words");
    t.Equal("it does not", cut("some words", 9, 1, false), "some w...");
    t.Equal("it fits in two lines", cut("some words", 5, 2, true), "some words");
    t.Equal("nor in two shorter ones", cut("some words", 4, 2, true), "some ...");

    auto *const label = Add(Root(), new cGZWinText, 5, {0, 0, 80, 12});
    static_cast<cIGZWinText *>(label)->SetFontID(kFont);
    label->SetArea(0, 0, 80, 12);
    const cRZString caption("0123456789ab");
    ui_text::SetElidedCaption(label, &caption, 0);
    t.Equal("a label's caption", Text(*label->GetCaption()), "0123456...");
    ui_text::SetElidedCaption(label, &caption, 16);
    t.Equal("with a margin", Text(*label->GetCaption()), "01234...");
    cGZWin *const plain = AddWindow(Root(), 6, {0, 0, 8, 12});
    ui_text::SetElidedCaption(plain, &caption, 0);
    t.Equal("a window without a font", Text(*plain->GetCaption()), "0123456789ab");
}

// ---- drawing ----

void ShadedColours(Test &t)
{
    t.Equal("lighter", Hex(GZWinShadeColor(0x10, 0x20, 0x30, 0x20)), "0xff304050");
    t.Equal("darker", Hex(GZWinShadeColor(0x10, 0x20, 0x30, -0x20)), "0xff000010");
    t.Equal("not over white", Hex(GZWinShadeColor(0xf0, 0x80, 0, 0x7f)), "0xffffff7f");
    t.Equal("a byte of each", Hex(GZWinShadeColor(0x101, 0x202, 0x303, 0)), "0xff010203");
}

// A draw context whose rectangles are filled in a small picture of letters: each colour's name.
class LetterContext : public ifaces::cIGZDrawContextStub<LetterContext> {
public:
    static constexpr int32_t kWidth = 8, kHeight = 5;

    LetterContext() : mRows(kHeight, std::string(kWidth, '.')) {}
    void Name(uint32_t colour, char letter) { mNames.push_back({colour, letter}); }
    std::string Picture() const
    {
        std::string picture;
        for (const std::string &row : mRows) picture += row + "/";
        return picture;
    }
    int StateDepth() const { return mStates; }

    void PushState() override { ++mStates; }
    void PopState() override { --mStates; }
    void SetColor(uint32_t colour) override
    {
        mLetter = '?';
        for (const auto &[named, letter] : mNames)
            if (named == colour) mLetter = letter;
    }
    void FillRect(int32_t *rect) override
    {
        for (int32_t y = (std::max)(rect[1], 0); y < (std::min)(rect[3], kHeight); ++y)
            for (int32_t x = (std::max)(rect[0], 0); x < (std::min)(rect[2], kWidth); ++x) mRows[y][x] = mLetter;
    }
    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "golden_ui: unexpected call of %s::%s\n", iface, slot);
        std::abort();
    }

private:
    std::vector<std::string> mRows;
    std::vector<std::pair<uint32_t, char>> mNames;
    char mLetter = '?';
    int mStates = 0;
};

void FramesAndBevels(Test &t)
{
    const int32_t rect[4] = {1, 0, 7, 5};
    LetterContext frame;
    frame.Name(0xff112233, 'f');
    GZWinDrawFrame(static_cast<ifaces::cIGZDrawContext *>(&frame), rect, 0xff112233, 1);
    t.Equal("frame", frame.Picture(), ".ffffff./.f....f./.f....f./.f....f./.ffffff./");
    t.Equal("the state is put back", frame.StateDepth(), 0);

    const auto bevel = [&](uint32_t raised) {
        LetterContext context;
        context.Name(0xff808080, 'm');
        context.Name(0xffb8b8b8, 'l'); // 0x38 lighter
        context.Name(0xff484848, 'd'); // 0x38 darker
        GZWinDrawBevel(static_cast<ifaces::cIGZDrawContext *>(&context), rect, 0x808080, raised);
        return context.Picture();
    };
    t.Equal("raised", bevel(1), ".llllll./.lmmmmd./.lmmmmd./.lmmmmd./.lddddd./");
    t.Equal("sunken", bevel(0), ".dddddd./.dmmmml./.dmmmml./.dmmmml./.dlllll./");

    LetterContext edges;
    edges.Name(1, 'a');
    edges.Name(2, 'b');
    const cGZRect area = {0, 1, 4, 4};
    // The two declarations of the draw context's interface have the same slots.
    GZWinDrawBevelRect(As<cIGZDrawContext>(static_cast<ifaces::cIGZDrawContext *>(&edges)), &area, 1, 2);
    t.Equal("edges only", edges.Picture(), "......../aaaa..../a..b..../abbb..../......../");
}

// A buffer of pixels, each one a letter.
class Picture {
public:
    Picture(uint32_t width, uint32_t height, const char *letters) : mBuffer(cGZBuffer::Create())
    {
        mBuffer->Init(width, height, kArgb, 32);
        mBuffer->Lock(kReadAndWrite);
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t x = 0; x < width; ++x)
                mBuffer->SetPixel(x, y, 0xff000000u | static_cast<uint8_t>(*letters ? *letters++ : '.'));
        mBuffer->Unlock(kReadAndWrite);
    }
    cIGZBuffer *Buffer() const { return mBuffer.Get(); }
    std::string Letters() const
    {
        std::string letters;
        mBuffer->Lock(cGZBuffer::kLockRead);
        for (uint32_t y = 0; y < mBuffer->GetHeight(); ++y) {
            for (uint32_t x = 0; x < mBuffer->GetWidth(); ++x)
                letters += static_cast<char>(mBuffer->GetPixel(x, y) & 0xff);
            letters += '/';
        }
        mBuffer->Unlock(cGZBuffer::kLockRead);
        return letters;
    }

private:
    static constexpr uint32_t kArgb = 8; // the format with 8 bits of alpha and of each colour
    static constexpr uint32_t kReadAndWrite = cGZBuffer::kLockCountsChange | cGZBuffer::kLockRead;
    cRZAutoRefCount<cIGZBuffer> mBuffer;
};

void TilesOverARectangle(Test &t)
{
    const Picture tile(4, 2, "abc-def-");
    const cGZRect source = {0, 0, 3, 2};
    const auto tiled = [&](cGZRect area, int32_t offsetX, int32_t offsetY, const cGZRect *clip = nullptr) {
        const Picture picture(8, 4, "");
        TileBlit(picture.Buffer(), tile.Buffer(), &source, &area, offsetX, offsetY, clip);
        return picture.Letters();
    };
    t.Equal("from the corner", tiled({0, 0, 8, 4}, 0, 0), "abcabcab/defdefde/abcabcab/defdefde/");
    t.Equal("in the middle", tiled({2, 1, 6, 4}, 0, 0), "......../..abca../..defd../..abca../");
    t.Equal("a pixel to the right", tiled({0, 0, 8, 4}, 1, 0), "cabcabca/fdefdefd/cabcabca/fdefdefd/");
    t.Equal("a pixel up", tiled({0, 0, 8, 4}, 0, -1), "defdefde/abcabcab/defdefde/abcabcab/");
    const cGZRect right = {0, 0, 5, 3};
    t.Equal("clipped at the end", tiled({0, 0, 8, 4}, 0, 0, &right), "abcab.../defde.../abcab.../......../");
    t.Equal("nothing", tiled({5, 1, 5, 3}, 0, 0), "......../......../......../......../");

    // One pixel is a colour to fill with.
    const Picture filled(4, 2, "");
    const cGZRect pixel = {1, 1, 2, 2}, area = {1, 0, 3, 2}, outside = {9, 9, 10, 10};
    t.True("one pixel", TileBlit(filled.Buffer(), tile.Buffer(), &pixel, &area, 0, 0, nullptr));
    t.Equal("fills", filled.Letters(), ".ee./.ee./");
    t.Equal("a pixel outside", TileBlit(filled.Buffer(), tile.Buffer(), &outside, &area, 0, 0, nullptr), false);
}

void NinePieces(Test &t)
{
    const Picture pieces(3, 3, "123456789");
    const cGZRect piece = {0, 0, 1, 1};
    const auto framed = [&](cGZRect area, bool middle) {
        const Picture picture(6, 5, "");
        BlitNinePieces(picture.Buffer(), pieces.Buffer(), &piece, &area, middle);
        return picture.Letters();
    };
    t.Equal("with the middle", framed({0, 0, 6, 5}, true), "122223/455556/455556/455556/788889/");
    t.Equal("without it", framed({1, 1, 5, 4}, false), "....../.1223./.4..6./.7889./....../");
    t.Equal("only corners", framed({2, 2, 4, 4}, true), "....../....../..13../..79../....../");

    const Picture wide(6, 3, "abcdefghijklmnopqr");
    const cGZRect two = {0, 0, 2, 1}, all = {0, 0, 7, 3};
    const Picture picture(7, 3, "");
    BlitNinePieces(picture.Buffer(), wide.Buffer(), &two, &all, true);
    t.Equal("pieces two wide", picture.Letters(), "abcdcef/ghijikl/mnopoqr/");
}

} // namespace

Area TextAndPixelTests()
{
    return {"texts and pixels",
            {{"paths cut to a width", PathsCutToAWidth},
             {"texts cut to a box", TextsCutToABox},
             {"shaded colours", ShadedColours},
             {"frames and bevels", FramesAndBevels},
             {"tiles over a rectangle", TilesOverARectangle},
             {"nine pieces", NinePieces}}};
}

} // namespace golden
