// What the tests of the HTML window's elements share: a font, a font system, buffers, a draw context and a class factory
// that write down every call (tests/drawfx_core.h), and elements made by either side's constructor.
// fakes: cIGZFont, cIGZFontSys, cIGZBuffer, cIGZDrawContext, cIGZDrawContextAsBuffer, cIGZCOM, cIGZGraphicSystem
#pragma once
#include "code_patch.h"
#include "drawfx_core.h"
#include "fx_slots.h"
#include "gz_html_fixture.h"
#include "gz_win_file_browser_fx.h" // Table, Of, Bool
#include "vt_pairs.h"

#include "gz/cHTMLIMG.h"
#include "gz/cHTMLLayout.h"
#include "gz/cHTMLTextSegment.h"
#include "rz/RZTextBreak.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ui/cTSUIServiceManager.h"

#include <random>
#include <string>
#include <vector>

namespace htmlfx {

using drawfx::Fake;
using drawfx::Note;
using filebrowserfx::Bool;
using filebrowserfx::Of;

inline constexpr auto kImageSlots = filebrowserfx::Table<40>({
    {3, Of(4, "Init", "uuuu")},
    {6, Of(1, "Lock", "u")},
    {7, Of(1, "Unlock", "u")},
    {9, Of(0, "GetWidth", "")},
    {10, Of(0, "GetHeight", "")},
    {12, Of(0, "GetBoundsPtr", "")},
    {20, Of(3, "FillRect", "urr")},
    {21, Of(2, "GetPixel", "uu")},
    {22, Of(3, "SetPixel", "uuu")},
    {29, Of(4, "Blt", "arrr")},
    {32, Of(4, "ConvertRGBAValueToNative", "bbbb")},
    {33, Of(5, "ConvertNativeValueToRGBA", "uaaaa")},
});
inline constexpr drawfx::Iface kImage{"cIGZBuffer", 40, kImageSlots.data(), false, drawfx::kTestTable};

inline constexpr auto kDrawBufferSlots = filebrowserfx::Table<10>({
    {4, Of(0, "GetContext", "")},
    {9, Of(1, "SetColorFromShader", "a")},
});
inline constexpr drawfx::Iface kDrawBuffer{"cIGZDrawContextAsBuffer", 10, kDrawBufferSlots.data(), false,
                                           drawfx::kTestTable};

inline constexpr auto kFontSysSlots = filebrowserfx::Table<24>({
    {11, Of(5, "FindFont", "Suuub")},
});
inline constexpr drawfx::Iface kFontSys{"cIGZFontSys", 24, kFontSysSlots.data(), false, drawfx::kTestTable};

inline constexpr auto kFactorySlots = filebrowserfx::Table<8>({
    {3, Of(3, "GetClassObject", "uua")},
});
inline constexpr drawfx::Iface kFactory{"cIGZCOM", 8, kFactorySlots.data(), false, drawfx::kTestTable};

// ---- the font: every character's width follows from its bytes ----

inline int32_t gLineSpacing = 12, gLineHeight = 10, gAscent = 8;

inline int32_t AdvanceOf(const char *text, uint32_t length)
{
    return length == 0 ? 0 : 2 + static_cast<uint8_t>(*text) % 7;
}
inline uint32_t UnitsOf(const char *text, uint32_t length)
{
    const uint32_t units = RZText::CharUnits(text, length, RZText::DefaultEncoding());
    return units ? units : 1;
}
// As many characters as fit.
inline uint32_t FitChars(const char *text, uint32_t length, int32_t width, uint32_t *used)
{
    uint32_t count = 0;
    int32_t x = 0;
    while (count < length) {
        const int32_t next = x + AdvanceOf(text + count, length - count);
        if (next > width) break;
        x = next;
        count += UnitsOf(text + count, length - count);
    }
    if (used) *used = x;
    return count < length ? count : length;
}
// As many words as fit, with the blanks after them.
inline uint32_t BreakLine(const char *text, uint32_t length, int32_t width)
{
    uint32_t end = FitChars(text, length, width, nullptr);
    if (end == length) return end;
    if (text[end] != ' ') {
        while (end && text[end - 1] != ' ') --end;
    }
    while (end && end < length && text[end] == ' ') ++end;
    return end;
}

inline void MakeFont(Fake &font, uint32_t id)
{
    font.Reset<fx_slots::cIGZFont>(id);
    // Texts by what they say; the rest of the text follows a part, so both ends of it show.
    font.Settle<40, 2>("su");
    font.Settle<41, 5>("suuau");
    font.Settle<42, 4>("suuW1");
    font.Settle<52, 9>("auusuuura");
    font.On(35, [](Fake &, const uint32_t *) { return static_cast<uint32_t>(gLineSpacing); });
    font.On(37, [](Fake &, const uint32_t *) { return static_cast<uint32_t>(gLineHeight); });
    font.On(38, [](Fake &, const uint32_t *) { return static_cast<uint32_t>(gAscent); });
    font.On(40, [](Fake &, const uint32_t *a) {
        return static_cast<uint32_t>(AdvanceOf(filebrowserfx::At<const char>(a[0]), a[1]));
    });
    font.On(41, [](Fake &, const uint32_t *a) {
        return BreakLine(filebrowserfx::At<const char>(a[0]), a[1], static_cast<int32_t>(a[2]));
    });
    font.On(42, [](Fake &, const uint32_t *a) {
        return FitChars(filebrowserfx::At<const char>(a[0]), a[1], static_cast<int32_t>(a[2]),
                        filebrowserfx::At<uint32_t>(a[3]));
    });
}

// ---- buffers ----

// value[0] and [1]: the size; [2]: whether it can be locked; owner: the bounds.
inline void MakeImage(Fake &image, uint32_t id, cGZRect &bounds, bool canLock = true)
{
    image.Reset<kImage>(id);
    image.owner = &bounds;
    image.value[2] = canLock;
    image.On(6, [](Fake &self, const uint32_t *) { return Bool(self.value[2] != 0); });
    image.On(9, [](Fake &self, const uint32_t *) {
        const auto &size = *static_cast<cGZRect *>(self.owner);
        return static_cast<uint32_t>(size.right - size.left);
    });
    image.On(10, [](Fake &self, const uint32_t *) {
        const auto &size = *static_cast<cGZRect *>(self.owner);
        return static_cast<uint32_t>(size.bottom - size.top);
    });
    image.On(12, [](Fake &self, const uint32_t *) { return drawfx::P(self.owner); });
    image.On(21, [](Fake &self, const uint32_t *a) { return (a[0] * 0x1f3d + a[1] * 0x5b17) ^ self.id; });
    image.On(32, [](Fake &, const uint32_t *a) {
        return (a[0] & 0xff) << 24 | (a[1] & 0xff) << 16 | (a[2] & 0xff) << 8 | (a[3] & 0xff);
    });
    image.On(33, [](Fake &, const uint32_t *a) {
        for (uint32_t i = 0; i < 4; ++i) *filebrowserfx::At<uint8_t>(a[1 + i]) = static_cast<uint8_t>((a[0] >> (8 * i)) + i);
        return Bool(true);
    });
}

// ---- the font system, for as long as this lives ----

inline Fake gFontSys, gFont, gOtherFont;

inline ScopedRef *__fastcall StandFontSysService(ScopedRef *ref, void *)
{
    ref->mObject = &gFontSys;
    ++gFontSys.refs;
    return ref;
}

struct FontService {
    shape::StandIn service{0x20db1f, &AcquireFontSysService, &StandFontSysService};

    // Every face there is gives gFont, save "other"; "none", the empty one and what is not known give nothing by name.
    static void Reset()
    {
        MakeFont(gFont, 0x300);
        MakeFont(gOtherFont, 0x301);
        gFontSys.Reset<kFontSys>(0x310);
        gFontSys.On(11, [](Fake &self, const uint32_t *a) -> uint32_t {
            const std::string face = filebrowserfx::At<const cIGZString>(a[0])->ToChar();
            Fake *const font = face == "other" ? &gOtherFont : face == "Arial" || face == " Arial" ? &gFont : nullptr;
            if (font) {
                ++font->refs;
                return drawfx::P(font);
            }
            if (!face.empty() || self.value[0]) return 0;
            ++gFont.refs;
            return drawfx::P(&gFont);
        });
    }
};

// ---- elements ----

inline void *Garbage(size_t size)
{
    void *const memory = ::operator new(size);
    std::memset(memory, 0xa5, size);
    return memory;
}

inline cHTMLIMG *NewImage(difftest::Context &ctx, bool ours)
{
    void *const memory = Garbage(sizeof(cHTMLIMG));
    return ours ? cHTMLIMGAdapters::Construct(memory)
                : ctx.Original<cHTMLIMG *(__thiscall *)(void *)>(0x988566)(memory);
}

inline cHTMLTextSegment *NewText(difftest::Context &ctx, bool ours, cHTMLDocument *page, const cRZString &text,
                                 const cHTMLDocument::TextStyle &style, htmltext::HorizontalAlignment alignment)
{
    using Construct = cHTMLTextSegment *(__thiscall *)(void *, cHTMLDocument *, const cRZString *,
                                                       const cHTMLDocument::TextStyle *, htmltext::HorizontalAlignment);
    void *const memory = Garbage(sizeof(cHTMLTextSegment));
    return ours ? cHTMLTextSegmentAdapters::Construct(memory, nullptr, page, &text, &style, alignment)
                : ctx.Original<Construct>(0x988715)(memory, page, &text, &style, alignment);
}

inline void NoteRect(const char *label, const cGZRect &rect)
{
    Note(label, {uint32_t(rect.left), uint32_t(rect.top), uint32_t(rect.right), uint32_t(rect.bottom)});
}

// The vtables count as the same when each is its own side's.
inline void NoteElement(const cHTMLElement &element)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(&element);
    Note("element", {vtpair::ToGame(words[0]), uint32_t(element.mKind), element.mHasBounds, element.mLaidOut});
    NoteRect("bounds", element.mBounds);
}

inline void NoteImage(const cHTMLIMG &image)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(&image);
    NoteElement(image);
    Note("image", {vtpair::ToGame(words[7]), vtpair::ToGame(words[8]), drawfx::Ptr(image.mImage.Get()),
                   image.mAltText.Get() != nullptr, image.mWidth, image.mHorizontalSpace, image.mHeight, image.mVerticalSpace,
                   uint32_t(image.mAlignment), uint32_t(image.mLineAlignment), image.mSource != nullptr});
}

inline void NoteText(const cHTMLTextSegment &text)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(&text);
    NoteElement(text);
    Note("text", {vtpair::ToGame(words[7]), text.mText.Strlen(), drawfx::Ptr(text.mFont), text.mColor, text.mKeepSpace,
                  text.mIsLink, uint32_t(text.mAlignment), uint32_t(text.mPosition), uint32_t(text.mPartLength)});
    for (const char c : text.mText.mString) Note("character", uint32_t(uint8_t(c)));
    for (const int32_t offset : text.mOffsets) Note("offset", uint32_t(offset));
    for (const cHTMLTextSegment::Piece &piece : text.mPieces) {
        NoteRect("piece", piece.bounds);
        Note("part", {piece.begin, piece.length});
    }
}

} // namespace htmlfx
