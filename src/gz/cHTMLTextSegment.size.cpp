#include "gz/cHTMLTextSegment.h"

#include "gz/GZCOM.h"
#include "gz/cHTMLLayout.h"
#include "rz/RZTextBreak.h"
#include "rz/RZTextConvert.h"

#include <algorithm>
#include <cstdlib>
#include <new>

using htmltext::HorizontalAlignment;

namespace {

constexpr uint32_t kAllStyles = 0xffffffff;
constexpr uint32_t kFontColor = 0x8000000; // cIGZFont::DrawText: the font's own

// The character of "#233" or "#xe9" (what stands between '&' and ';').
cRZString NumberedCharacter(const cRZString &reference)
{
    const char *const digits = reference.ToChar();
    const bool isHex = htmltext::StartsWith(reference, 2, "#x") || htmltext::StartsWith(reference, 2, "#X");
    // ORIGINAL-BUG: only the low byte of the number is kept (0x988895), so "&#8364;" is not a euro sign but "\xac"
    const char character =
        static_cast<char>(isHex ? std::strtoul(digits + 2, nullptr, 16) : std::strtoul(digits + 1, nullptr, 10));
    cRZString text;
    ConvertBytesToString(&character, 1, htmltext::kLatin1, &text);
    return text;
}

// The text with the characters its references ("&amp;", "&#38;") stand for.
std::string ResolveReferences(cHTMLDocument *document, const std::string &source)
{
    std::string text;
    size_t position = 0;
    for (;;) {
        const size_t begin = source.find('&', position);
        if (begin == std::string::npos) break;
        text.append(source, position, begin - position);
        position = begin;
        // ORIGINAL-BUG: the ';' may be anywhere after the '&' (0x9887d5), so in "this & that; and" the text between them is
        // taken for a name and becomes a '?'
        const size_t end = source.find(';', begin);
        if (end == std::string::npos) break;

        const cRZString reference(source.substr(begin + 1, end - begin - 1));
        text += htmltext::StartsWith(reference, '#') ? NumberedCharacter(reference).mString
                                                     : document->GetEntity(reference).mString;
        position = end + 1;
    }
    return text.append(source, position);
}

} // namespace

cHTMLTextSegment::cHTMLTextSegment(cHTMLDocument *document, const cRZString &text, const cHTMLDocument::TextStyle &style,
                                   HorizontalAlignment alignment)
    : cHTMLElement(kText), mFont(nullptr), mColor(style.color), mKeepSpace(style.keepSpace), mIsLink(style.isLink),
      mAlignment(alignment), mPosition(0), mPartLength(0)
{
    mText.mString = ResolveReferences(document, text.mString);
    htmltext::NormalizeSpace(mText, style.keepSpace);

    mFont = document->GetFont(style);
    mFont->SetStyle(kAllStyles, false);
    mFont->SetStyle(style.flags, true);

    const std::string &characters = mText.mString;
    const int32_t encoding = RZText::DefaultEncoding();
    mOffsets.resize(characters.size() + 1, 0);
    int32_t x = 0;
    for (size_t position = 0; position < characters.size();) {
        const char *const rest = characters.c_str() + position;
        const uint32_t length = static_cast<uint32_t>(characters.size() - position);
        x += mFont->GetCharAdvance(rest, length);
        // Every byte of a character but its first already stands at its end.
        size_t units = std::max(RZText::CharUnits(rest, length, encoding), 1u);
        for (; units != 0 && position < characters.size(); --units) mOffsets[++position] = x;
    }
}

cHTMLTextSegment::~cHTMLTextSegment()
{
    if (mFont) {
        mFont->Release();
        mFont = nullptr;
    }
}

void cHTMLTextSegment::Layout(cHTMLLayout *layout)
{
    mPieces.clear();
    mPosition = 0;
    mHasBounds = false;
    mLaidOut = false;
    layout->Append(this);
}

void cHTMLTextSegment::Draw(cHTMLLayout *layout)
{
    if (!mLaidOut) Layout(layout);
    for (const Piece &piece : mPieces) {
        int32_t x;
        int32_t y;
        layout->ToWindow(piece.bounds.left, piece.bounds.top, &x, &y);
        mFont->DrawText(layout->mBuffer, x, y, mText.ToChar() + piece.begin, piece.length, mColor, kFontColor,
                        &layout->mArea, nullptr);
    }
}

int32_t cHTMLTextSegment::HitTest(cHTMLElement **hit, int32_t x, int32_t y)
{
    if (!mBounds.Contains(x, y)) return 0;
    for (const Piece &piece : mPieces) {
        if (!piece.bounds.Contains(x, y)) continue;
        if (!AcceptsHits()) return 1;
        *hit = this;
        return 2;
    }
    return 0;
}

void cHTMLTextSegment::SetLinkColor(uint32_t color)
{
    if (mIsLink) mColor = color;
}

void cHTMLTextSegment::GetMetrics(int32_t *ascent, int32_t *height)
{
    const int32_t lineHeight = static_cast<int32_t>(mFont->GetLineHeight(0, 0));
    *height = std::max(mFont->GetLineSpacing(), lineHeight);
    *ascent = std::min(mFont->GetAscent(), *height);
}

bool cHTMLTextSegment::MeasurePart(int32_t available, int32_t *width, bool force)
{
    const int32_t size = static_cast<int32_t>(mText.Strlen());
    const int32_t rest = size - mPosition;
    if (mKeepSpace) {
        const size_t lineEnd = mText.mString.find('\n', mPosition);
        *width = available;
        mPartLength = (lineEnd == std::string::npos ? size : static_cast<int32_t>(lineEnd) + 1) - mPosition;
        return rest > mPartLength;
    }

    const int32_t wanted = WidthOf(mPosition, rest);
    if (wanted <= available) {
        *width = wanted;
        mPartLength = rest;
        return false;
    }

    *width = 0;
    const char *const text = mText.ToChar() + mPosition;
    uint32_t used = available;
    for (int32_t space = available;; ++space) {
        mPartLength = mFont->BreakLine(text, rest, space, nullptr, 0);
        if (mPartLength != 0) {
            *width = std::min(WidthOf(mPosition, mPartLength), space);
            break;
        }
        if (!force) break;
        // No word fits: as many characters as do, or a little more space.
        mPartLength = mFont->FitChars(text, rest, space, &used);
        if (mPartLength != 0) {
            *width = std::min(space, static_cast<int32_t>(used));
            break;
        }
    }
    return rest > mPartLength;
}

bool cHTMLTextSegment::Place(cHTMLLayout *layout)
{
    const int32_t top = layout->mAscent - mFont->GetAscent() + layout->mY;
    const int32_t left = layout->mX;

    // The blanks at the end take their room but are not part of the bounds.
    const char *const text = mText.ToChar() + mPosition;
    int32_t length = mPartLength;
    while (length > 0) {
        // ORIGINAL-BUG: this steps back through the text from its start, not from the part's (0x98b516), so where the bytes
        // there are inside a character the wrong ones of the part are looked at
        const int32_t previous = htmltext::PreviousPosition(mText, length);
        if (text[previous] != ' ') break;
        length = previous;
    }
    const int32_t width = WidthOf(mPosition, length);
    layout->mX += WidthOf(mPosition, mPartLength);

    const cGZRect inWindow = {left, top, left + width, layout->mLineHeight + layout->mY};
    HTMLRect bounds;
    layout->ToDocument(&inWindow, &bounds);
    AddBounds(bounds);
    mPieces.push_back({bounds, static_cast<uint32_t>(mPosition), static_cast<uint32_t>(mPartLength)});
    mPosition += mPartLength;
    if (static_cast<uint32_t>(mPosition) < mText.Strlen()) return false;
    mLaidOut = true;
    return true;
}

cHTMLInlineElement::Rest cHTMLTextSegment::GetRest()
{
    if (mKeepSpace) return Rest::kContent;
    // The blanks a line starts with are dropped.
    const std::string &text = mText.mString;
    const int32_t size = static_cast<int32_t>(text.size());
    while (mPosition < size && text[mPosition] == ' ') ++mPosition;
    if (mPosition < size) return Rest::kContent;
    mLaidOut = true;
    return Rest::kNothing;
}

cHTMLTextSegment *__fastcall cHTMLTextSegmentAdapters::Construct(void *memory, void *, cHTMLDocument *document,
                                                                 const cRZString *text,
                                                                 const cHTMLDocument::TextStyle *style,
                                                                 HorizontalAlignment alignment)
{
    return ::new (memory) cHTMLTextSegment(document, *text, *style, alignment);
}
