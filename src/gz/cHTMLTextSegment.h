#pragma once
// cHTMLTextSegment (0x70 bytes, RVAs 1.18.0.187): a run of text of an HTML page in one style, broken into as many pieces as
// it takes lines. Two faces: cHTMLElement (vtable 0xe5cf8c) and cHTMLInlineElement +0x1c (0xe5cfbc).
#include "gz/HTMLText.h"
#include "gz/cHTMLDocument.h"
#include "gz/cHTMLInlineElement.h"
#include "gz/cIGZFont.h"
#include "rz/cRZString.h"
#include "ui/cHTMLElement.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cHTMLTextSegment : public cHTMLElement, public cHTMLInlineElement {
public:
    // 0x988715 (__thiscall, ret 0x10): `text` as it stands in the source, its character references still in it.
    cHTMLTextSegment(cHTMLDocument *document, const cRZString &text, const cHTMLDocument::TextStyle &style,
                     htmltext::HorizontalAlignment alignment);
    ~cHTMLTextSegment() override; // 0x988d20; slot 0, 0x988ea3

    void Layout(cHTMLLayout *layout) override;                              // slot 3, 0x98b2a1
    void Draw(cHTMLLayout *layout) override;                                // slot 5, 0x98a4c2
    int32_t HitTest(cHTMLElement **hit, int32_t x, int32_t y) override;     // slot 7, 0x9892f9: one of the pieces
    void SetLinkColor(uint32_t color) override;                             // slot 10, 0x9895c4

    htmltext::HorizontalAlignment GetAlignment() override { return mAlignment; } // slot 0 (folded)
    void GetMetrics(int32_t *ascent, int32_t *height) override;                  // slot 1, 0x9891fd
    bool MeasurePart(int32_t available, int32_t *width, bool force) override;    // slot 2, 0x989dd3
    bool Place(cHTMLLayout *layout) override;                                    // slot 3, 0x98b4c8
    Rest GetRest() override;                                                     // slot 4, 0x98b5ce

    struct Piece {
        HTMLRect bounds; // +0x00 in the page
        uint32_t begin;  // +0x10 in the text
        uint32_t length; // +0x14
    };

    cRZString mText;                // +0x20
    cIGZFont *mFont;                // +0x40 counted
    uint32_t mColor;                // +0x44 the graphics system's
    bool mKeepSpace;                // +0x48 inside PRE: lines end where the text says
    bool mIsLink;                   // +0x49
    htmltext::HorizontalAlignment mAlignment; // +0x4c
    int32_t mPosition;              // +0x50 what is before it has its place
    int32_t mPartLength;            // +0x54 of the part measured last
    std::vector<int32_t> mOffsets;  // +0x58 where each byte's character starts, and the end
    std::vector<Piece> mPieces;     // +0x64

private:
    int32_t WidthOf(int32_t begin, int32_t length) const { return mOffsets[begin + length] - mOffsets[begin]; }
};
static_assert(sizeof(cHTMLTextSegment) == 0x70 && sizeof(cHTMLTextSegment::Piece) == 0x18);

struct cHTMLTextSegmentLayout {
    static_assert(offsetof(cHTMLTextSegment, mText) == 0x20 && offsetof(cHTMLTextSegment, mFont) == 0x40 &&
                  offsetof(cHTMLTextSegment, mAlignment) == 0x4c && offsetof(cHTMLTextSegment, mOffsets) == 0x58 &&
                  offsetof(cHTMLTextSegment, mPieces) == 0x64);
};

struct cHTMLTextSegmentAdapters {
    static cHTMLTextSegment *__fastcall Construct(void *memory, void *edx, cHTMLDocument *document, const cRZString *text,
                                                  const cHTMLDocument::TextStyle *style,
                                                  htmltext::HorizontalAlignment alignment);
};
