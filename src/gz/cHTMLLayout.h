#pragma once
// cHTMLLayout (0x6c bytes, a member of cGZWinHTML; the name is ours, RVAs 1.18.0.187): where the next element of a page
// goes, and the window it is drawn in. The elements of a line wait here until the line is full; images at the left and
// right edges push the lines beside them in.
#include "gz/cHTMLInlineElement.h"
#include "gz/cIGZBuffer.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

class cGZWinHTML;
class cIHTMLDocument;

class cHTMLLayout {
public:
    cHTMLLayout();                              // 0x97d054
    cHTMLLayout(const cHTMLLayout &) = default; // 0x989c32
    cHTMLLayout &operator=(const cHTMLLayout &) = delete;
    ~cHTMLLayout();                             // 0x978e09

    // 0x97d33e (__thiscall, ret 4): goes on where `other` is, with an empty line and no edges.
    void ContinueFrom(const cHTMLLayout &other);
    // 0x97d3c2 (__thiscall): to the start of the page.
    void Reset();

    // 0x97d0b1 (__thiscall, ret 4): adds an element to the line, and sets the lines that are full. An element that is
    // aligned otherwise than the last one starts a new line.
    void Append(cHTMLInlineElement *element);
    // 0x97d4c7 (__thiscall, ret 4): sets the lines that are full; with `finish` the last one as well.
    void Flush(bool finish);
    // 0x97d17e (__thiscall, ret 4): the size of the line that comes next; `rest` is the width left over. False when all
    // that waits fits in it.
    bool MeasureLine(int32_t *rest);
    // 0x97d2d0 (__thiscall, ret 4): goes on below a line, past the edges that end there.
    void EndLine(int32_t height);

    // 0x97d11a, 0x97d153 (__thiscall, ret 8): the lines above `bottom` start (end) at x, beside an image.
    void PushLeft(int32_t x, int32_t bottom);
    void PushRight(int32_t x, int32_t bottom);

    // 0x97d48d (__thiscall, ret 4), 0x97d46f (__thiscall): the lines start at x until the indent is taken away.
    void PushIndent(int32_t x);
    void PopIndent();
    // 0x97d0fe (__thiscall): the lines after the first start where what waits now ends: beside the bullet of a list item.
    void HangIndent();

    // What stays until it is taken away ends at (PushLeft, PushRight).
    static constexpr int32_t kForever = 0x3fffffff;

    // 0x97d5ec, 0x97d26b (__thiscall, ret 8): from the window's coordinates to the page's and back.
    void ToDocument(const cGZRect *rect, cGZRect *out) const;
    void ToWindow(const cGZRect *rect, cGZRect *out) const;
    // 0x97d248 (__thiscall, ret 0x10)
    void ToWindow(int32_t x, int32_t y, int32_t *outX, int32_t *outY) const;
    // 0x97d406 (__thiscall, ret 8): whether some of a rectangle of the page is in view; with `whole`, whether all of it
    // is, or it fills the view.
    bool IsVisible(const cGZRect *rect, bool whole) const;

    // An edge that ends at `bottom`, and the ones to go back to then.
    struct LeftEdge {
        bool isImage;     // +0 false for an indent, which stays until it is taken away
        int32_t bottom;   // +4
        int32_t left;     // +8
        int32_t nextLeft; // +0xc
    };
    struct RightEdge {
        int32_t bottom; // +0
        int32_t right;  // +4
    };

    cGZWinHTML *mWindow;        // +0x00
    cIHTMLDocument *mDocument;  // +0x04
    cIGZBuffer *mBuffer;        // +0x08 what is drawn into
    cGZRect mArea;              // +0x0c the window
    cGZRect mView;              // +0x1c the part of the page in it
    int32_t mLineHeight;        // +0x2c
    int32_t mAscent;            // +0x30 of the line
    int32_t mX;                 // +0x34
    int32_t mY;                 // +0x38
    uint32_t mColor;            // +0x3c the graphics system's: the background
    int32_t mLeft;              // +0x40 of the line
    int32_t mNextLeft;          // +0x44 of the lines after it
    int32_t mRight;             // +0x48
    std::list<cHTMLInlineElement *> mLine; // +0x4c waiting
    std::vector<LeftEdge> mLeftEdges;      // +0x54
    std::vector<RightEdge> mRightEdges;    // +0x60

private:
    bool HasNoImageAtLeft() const;  // 0x97d3ec
    bool HasNoImageAtRight() const; // 0x97d455
};
static_assert(sizeof(cHTMLLayout) == 0x6c && sizeof(cHTMLLayout::LeftEdge) == 0x10 && sizeof(cHTMLLayout::RightEdge) == 8);
static_assert(offsetof(cHTMLLayout, mBuffer) == 8 && offsetof(cHTMLLayout, mView) == 0x1c &&
              offsetof(cHTMLLayout, mLineHeight) == 0x2c && offsetof(cHTMLLayout, mColor) == 0x3c &&
              offsetof(cHTMLLayout, mRight) == 0x48 && offsetof(cHTMLLayout, mLine) == 0x4c &&
              offsetof(cHTMLLayout, mLeftEdges) == 0x54 && offsetof(cHTMLLayout, mRightEdges) == 0x60);

// The hooks' entry points (docs/standalone-shape.md).
struct cHTMLLayoutAdapters {
    static cHTMLLayout *__fastcall Construct(void *memory); // 0x97d054
    static void __fastcall Destruct(cHTMLLayout *self);     // 0x978e09
};
