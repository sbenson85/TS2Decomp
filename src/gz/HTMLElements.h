#pragma once
// The elements of an HTML page that need no file of their own (RTTI names; RVAs 1.18.0.187): the element that holds others,
// the page's body, the blocks of text, lists, links, forms, and the two kinds of tag that only tell about the page. The
// parser (cHTMLDocument) makes them; Layout gives each its place, FinishLayout the bounds of those that hold others, and
// Draw puts them into the window's buffer.
//
// Tables are in HTMLTableElements.h, images in cHTMLIMG.h and text in cHTMLTextSegment.h.
#include "gz/HTMLText.h"
#include "gz/cHTMLImageRequester.h"
#include "gz/cHTMLInlineElement.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cHTMLElement.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

// An element with elements in it (0x28 bytes, vtable 0xe5bfcc, 12 slots).
class cHTMLContainerElement : public cHTMLElement {
public:
    explicit cHTMLContainerElement(Kind kind);     // 0x97e08c (__thiscall, ret 4)
    ~cHTMLContainerElement() override;             // slot 0, 0x97e5f6; destructor 0x988b0d
    void AddChild(cHTMLElement *child) override;   // slot 1, 0x989247
    bool IsContainer() override { return true; }   // slot 2, 0x144910 (folded)
    void Layout(cHTMLLayout *layout) override;     // slot 3, 0x98a7a2: in the lines around it
    void FinishLayout() override;                  // slot 4, 0x98b37e
    void Draw(cHTMLLayout *layout) override;       // slot 5, 0x989f06
    int32_t HitTest(cHTMLElement **hit, int32_t x, int32_t y) override; // slot 7, 0x98925a: the children's
    void SetLinkColor(uint32_t color) override;    // slot 10, 0x9895a0: the children's
    // Slot 11, 0x9890e0: what is in it, whichever way the element keeps it.
    virtual void ListChildren(std::vector<cHTMLElement *> *children);

    std::vector<cHTMLElement *> mChildren; // +0x1c owned

protected:
    // 0x98b2ce (__thiscall, ret 4)
    void LayoutChildren(cHTMLLayout *layout);
    // 0x98a559 (__thiscall, ret 4): the ones in view.
    void DrawChildren(cHTMLLayout *layout);
    // 0x98b383 (__thiscall): the bounds are those of the children that have their place.
    void FinishChildren();

    // What the virtuals of the elements that take whole lines share.
    // 0x98a7f0 (__thiscall, ret 4): the children, in lines of their own.
    void LayoutLines(cHTMLLayout *layout);
    // 0x98a7ab (__thiscall, ret 4): the same, indented.
    void LayoutIndented(cHTMLLayout *layout);
    // 0x989ee3 (__thiscall, ret 4): the children in view; lays the element out first when nothing has yet.
    void DrawBlock(cHTMLLayout *layout);
};
static_assert(sizeof(cHTMLContainerElement) == 0x28);

// BODY (0x48 bytes, vtables 0xe5cda0 and +0x28 0xe5cdd4). Its colours are the graphics system's.
class cHTMLBODY : public cHTMLContainerElement, public cHTMLImageRequester {
public:
    cHTMLBODY(uint32_t linkColor, uint32_t visitedColor, uint32_t activeColor); // 0x9884fd (__thiscall, ret 0xc)
    ~cHTMLBODY() noexcept override; // 0x988ac5

    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98a6fd: from the start of the page

    void SetImageSource(cHTMLImageSource *source) override { mSource = source; }            // slot 0, 0x988f04
    bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) override; // slot 1, 0x989469

    void SetBackgroundColor(const uint32_t &color); // 0x986ee0 (__thiscall, ret 4)
    // 0x989563, 0x989612, 0x989361 (__thiscall, ret 4): text that is no colour is black.
    void SetLinkColorText(const cRZString &text);
    void SetVisitedColorText(const cRZString &text);
    void SetActiveColorText(const cRZString &text);

    std::unique_ptr<uint32_t> mBackgroundColor; // +0x2c null: the window's own
    uint32_t mLinkColor;                 // +0x30
    uint32_t mVisitedColor;              // +0x34
    uint32_t mActiveColor;               // +0x38
    cRZAutoRefCount<cIGZBuffer> mImage;  // +0x3c the background
    cHTMLImageSource *mSource;           // +0x40 while the image is on its way
    bool mHasFixedBackground;            // +0x44 the image does not scroll with the page
};
static_assert(sizeof(cHTMLBODY) == 0x48);

// A, a link or the target of one (0x34 bytes, vtable 0xe5cd6c).
class cHTMLAnchor : public cHTMLContainerElement {
public:
    cHTMLAnchor();                             // 0x9884de
    ~cHTMLAnchor() noexcept override;          // 0x988a90
    bool AcceptsHits() override;               // slot 6, 0x989352
    void ShowActive(cHTMLLayout *layout) override;  // slot 8, 0x98b2f6
    void ShowVisited(cHTMLLayout *layout) override; // slot 9, 0x98b33a

    void SetHref(const cRZString &text) { mHref = new cRZString(text); } // 0x986eae (__thiscall, ret 4)
    void SetURL(const cRZString &text) { mURL = new cRZString(text); }   // 0x986fe4 (__thiscall, ret 4)
    void SetName(const cRZString &text) { mName = new cRZString(text); } // 0x98704c (__thiscall, ret 4)

    cRZAutoRefCount<cRZString> mHref; // +0x28 as the page has it; null when it is only a target
    cRZAutoRefCount<cRZString> mURL;  // +0x2c complete; null when the page has no URL
    cRZAutoRefCount<cRZString> mName; // +0x30
};
static_assert(sizeof(cHTMLAnchor) == 0x34);

// H1 to H6 (0x2c bytes, vtable 0xe5c1b4).
class cHTMLHeading : public cHTMLContainerElement {
public:
    cHTMLHeading() : cHTMLContainerElement(kHeading), mUnused28(0) {}
    // Slot 0: 0x97e5d4, one body with cHTMLList, cHTMLMAP and cHTMLAREA.
    void Layout(cHTMLLayout *layout) override { LayoutLines(layout); } // slot 3
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); }     // slot 5
    uint32_t mUnused28; // +0x28 unused: 0 from the only maker (0x984d48), never read
};
static_assert(sizeof(cHTMLHeading) == 0x2c);

// DIV and CENTER (0x28 bytes, vtable 0xe5c118).
class cHTMLDIV : public cHTMLContainerElement {
public:
    cHTMLDIV() : cHTMLContainerElement(kDivision) {}
    void Layout(cHTMLLayout *layout) override { LayoutLines(layout); } // slot 3
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); }     // slot 5
};

// DT (0x28 bytes, vtable 0xe5c14c).
class cHTMLDT : public cHTMLContainerElement {
public:
    cHTMLDT() : cHTMLContainerElement(kDefinitionTerm) {}
    void Layout(cHTMLLayout *layout) override { LayoutLines(layout); } // slot 3
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); }     // slot 5
};

// P (0x28 bytes, vtable 0xe5c318): with a gap above and below.
class cHTMLP : public cHTMLContainerElement {
public:
    cHTMLP() : cHTMLContainerElement(kParagraph) {}
    void Layout(cHTMLLayout *layout) override;                     // slot 3, 0x98aa3f
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); } // slot 5
};

// DD (0x28 bytes, vtable 0xe5c0e4): indented.
class cHTMLDD : public cHTMLContainerElement {
public:
    cHTMLDD() : cHTMLContainerElement(kDefinitionDescription) {}
    void Layout(cHTMLLayout *layout) override { LayoutIndented(layout); } // slot 3
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); }        // slot 5
};

// OL and UL (0x2c bytes, vtable 0xe5ce68): indented.
class cHTMLList : public cHTMLContainerElement {
public:
    cHTMLList(Kind kind, int32_t index) : cHTMLContainerElement(kind), mIndex(index) {} // 0x9885c5 (__thiscall, ret 8)
    // Slot 0: 0x97e5d4, as cHTMLHeading's.
    void Layout(cHTMLLayout *layout) override { LayoutIndented(layout); } // slot 3
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); }        // slot 5

    // ORIGINAL-BUG: 0x9856ad and 0x986a5f count the page's lists of its kind and never count back, so this is not how deep
    // it stands. Nothing reads it.
    int32_t mIndex; // +0x28
};
static_assert(sizeof(cHTMLList) == 0x2c);

// BLOCKQUOTE (0x28 bytes, vtable 0xe5c068): indented, with a gap above and below.
class cHTMLBlockQuote : public cHTMLContainerElement {
public:
    cHTMLBlockQuote() : cHTMLContainerElement(kBlockQuote) {}
    void Layout(cHTMLLayout *layout) override;                     // slot 3, 0x98a74b
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); } // slot 5
};

// LI (0x28 bytes, vtable 0xe5c248).
class cHTMLListItem : public cHTMLContainerElement {
public:
    cHTMLListItem() : cHTMLContainerElement(kListItem) {}
    void Layout(cHTMLLayout *layout) override;                     // slot 3, 0x98a9f5
    void Draw(cHTMLLayout *layout) override { DrawBlock(layout); } // slot 5
};

// What follows the bullet or number of an LI (0x28 bytes, vtable 0xe5c27c): the lines after the first start beside it.
class cHTMLListItemHangingIndent : public cHTMLContainerElement {
public:
    cHTMLListItemHangingIndent() : cHTMLContainerElement(kListItem) {}
    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98aa30
    void Draw(cHTMLLayout *) override {}       // slot 5 (folded)
};

// MAP (0x2c bytes, vtable 0xe5c2b0).
class cHTMLMAP : public cHTMLContainerElement {
public:
    cHTMLMAP() : cHTMLContainerElement(kMap) {}
    void SetName(const cRZString &text); // 0x98707e (__thiscall, ret 4)

    // DEVIATION(leak-fix): 0x97e5d4, the image's destructor (one body with AREA's), leaves the name behind.
    std::unique_ptr<cRZString> mName; // +0x28
};
static_assert(sizeof(cHTMLMAP) == 0x2c);

// AREA of a MAP (0x2c bytes, vtable 0xe5c000).
class cHTMLAREA : public cHTMLContainerElement {
public:
    enum class Shape : uint32_t { kNone = 0, kDefault = 1, kRectangle = 2, kCircle = 3, kPolygon = 4 };

    cHTMLAREA() : cHTMLContainerElement(kArea), mShape(Shape::kNone) {}
    Shape mShape; // +0x28
};
static_assert(sizeof(cHTMLAREA) == 0x2c);

// BLINK (0x28 bytes, vtable 0xe5c034).
class cHTMLBLINK : public cHTMLContainerElement {
public:
    cHTMLBLINK() : cHTMLContainerElement(kBlink) {}
    void Draw(cHTMLLayout *layout) override; // slot 5, 0x989eb8: the second half of every second
};

// SPAN (0x28 bytes, vtable 0xe5c380).
class cHTMLSPAN : public cHTMLContainerElement {
public:
    cHTMLSPAN() : cHTMLContainerElement(kSpan) {}
};

// TH (0x28 bytes, vtable 0xe5c3b4).
// ORIGINAL-BUG: 0x98671b does not make it a cell of its row (as 0x986432 does a TD), so what is in it is never shown.
class cHTMLTH : public cHTMLContainerElement {
public:
    cHTMLTH() : cHTMLContainerElement(kTableHeading) {}
};

// FORM (0x28 bytes, vtable 0xe5c180). The controls in it are read, but nothing of them is shown.
class cHTMLFORM : public cHTMLContainerElement {
public:
    cHTMLFORM() : cHTMLContainerElement(kForm) {}
};

// SELECT (0x28 bytes, vtable 0xe5c34c).
class cHTMLSELECT : public cHTMLContainerElement {
public:
    cHTMLSELECT() : cHTMLContainerElement(kSelect) {}
};

// OPTION of a SELECT (0x28 bytes, vtable 0xe5c2e4).
class cHTMLOPTION : public cHTMLContainerElement {
public:
    cHTMLOPTION() : cHTMLContainerElement(kOption) {}
};

// INPUT (0x1c bytes, vtable 0xe5c218).
class cHTMLINPUT : public cHTMLElement {
public:
    cHTMLINPUT() : cHTMLElement(kInput) {}
};

// BR (0x2c bytes, vtables 0xe5c09c and +0x1c 0xe5c0cc): an empty line of the height of the text around it, unless
// something stands before it.
class cHTMLBR : public cHTMLElement, public cHTMLInlineElement {
public:
    cHTMLBR(int32_t height, int32_t ascent, htmltext::HorizontalAlignment alignment); // 0x97e059 (__thiscall, ret 0xc)
    // Slot 0: 0x97e618, one body with cHTMLHR.

    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98a724

    htmltext::HorizontalAlignment GetAlignment() override { return mAlignment; } // slot 0 (folded)
    void GetMetrics(int32_t *ascent, int32_t *height) override;                  // slot 1, 0x98a6d1
    bool MeasurePart(int32_t available, int32_t *width, bool force) override;    // slot 2, 0x989d88
    bool Place(cHTMLLayout *layout) override;                                    // slot 3, 0x98b3e7
    Rest GetRest() override { return Rest::kLineBreak; }                         // slot 4 (folded)

    int32_t mHeight;                          // +0x20
    int32_t mAscent;                          // +0x24
    htmltext::HorizontalAlignment mAlignment; // +0x28
};
static_assert(sizeof(cHTMLBR) == 0x2c);

// HR (0x2c bytes, vtable 0xe5c1e8).
class cHTMLHR : public cHTMLElement {
public:
    cHTMLHR(); // 0x97e2ed
    // Slot 0: 0x97e618, one body with cHTMLBR.
    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98a819
    void Draw(cHTMLLayout *layout) override;   // slot 5, 0x989f0f

    htmltext::Alignment mAlignment; // +0x1c read, but the rule always starts at the left
    int32_t mSize;                  // +0x20 pixels
    int32_t mWidth;                 // +0x24
    bool mIsPercent;                // +0x28
};
static_assert(sizeof(cHTMLHR) == 0x2c);

// META (0x28 bytes, vtable 0xe5ce9c): a fact about the page. Nothing reads them yet.
class cHTMLMETA : public cHTMLElement {
public:
    cHTMLMETA() : cHTMLElement(kMeta) {} // 0x9885e6
    ~cHTMLMETA() override; // 0x988be4

    void SetName(const cRZString &text) { mName = new cRZString(text); }           // 0x9870b4 (__thiscall, ret 4)
    void SetContent(const cRZString &text) { mContent = new cRZString(text); }     // 0x986f59 (__thiscall, ret 4)
    void SetHTTPEquiv(const cRZString &text) { mHTTPEquiv = new cRZString(text); } // 0x987016 (__thiscall, ret 4)

    cRZString *mName = nullptr;      // +0x1c owned
    cRZString *mContent = nullptr;   // +0x20 owned
    cRZString *mHTTPEquiv = nullptr; // +0x24 owned
};
static_assert(sizeof(cHTMLMETA) == 0x28);

// LINK (0x2c bytes, vtable 0xe5ce38): what the page goes with. Nothing reads them yet.
class cHTMLLink : public cHTMLElement {
public:
    static constexpr uint32_t kVTable = 0xe5ce38;
    static constexpr uint32_t kBaseVTable = cHTMLElement::kVTable;

    cHTMLLink() : cHTMLElement(kLink) {} // 0x9885a5
    ~cHTMLLink() override; // 0x988ba0; deleting slot 0, 0x988df3

    cRZString *mTitle = nullptr; // +0x1c owned
    bool mIsForward = true;      // +0x20 false with REV
    cRZString *mHref = nullptr;  // +0x24 owned, as the page has it
    // DEVIATION(init): 0x9885a5 leaves it alone, and a page without a URL never sets it (0x985378), so the destructor
    // (0x988bcb) deletes whatever the heap had there.
    cRZString *mURL = nullptr;   // +0x28 owned, complete
};
static_assert(sizeof(cHTMLLink) == 0x2c && offsetof(cHTMLLink, mURL) == 0x28, "layout");

struct cHTMLElementsLayout {
    static_assert(offsetof(cHTMLContainerElement, mChildren) == 0x1c);
    static_assert(offsetof(cHTMLBODY, mBackgroundColor) == 0x2c && offsetof(cHTMLBODY, mActiveColor) == 0x38 &&
                  offsetof(cHTMLBODY, mImage) == 0x3c && offsetof(cHTMLBODY, mSource) == 0x40 &&
                  offsetof(cHTMLBODY, mHasFixedBackground) == 0x44);
    static_assert(offsetof(cHTMLAnchor, mHref) == 0x28 && offsetof(cHTMLAnchor, mURL) == 0x2c &&
                  offsetof(cHTMLAnchor, mName) == 0x30);
    static_assert(offsetof(cHTMLList, mIndex) == 0x28 && offsetof(cHTMLMAP, mName) == 0x28 &&
                  offsetof(cHTMLAREA, mShape) == 0x28);
    static_assert(offsetof(cHTMLBR, mHeight) == 0x20 && offsetof(cHTMLBR, mAscent) == 0x24 &&
                  offsetof(cHTMLBR, mAlignment) == 0x28);
    static_assert(offsetof(cHTMLHR, mAlignment) == 0x1c && offsetof(cHTMLHR, mSize) == 0x20 &&
                  offsetof(cHTMLHR, mWidth) == 0x24 && offsetof(cHTMLHR, mIsPercent) == 0x28);
    static_assert(offsetof(cHTMLMETA, mName) == 0x1c && offsetof(cHTMLMETA, mHTTPEquiv) == 0x24);
};
