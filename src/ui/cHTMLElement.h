#pragma once
#include "gz/cIGZBuffer.h"

#include <cstddef>
#include <cstdint>

// HTML layout elements of the in-game browser/help view (RVAs 1.18.0.187).

// An integer rectangle, edges inclusive at left/top and exclusive at right/bottom. Also used by the window code
// (cTSWinSceneGraph, cTSWinTextLabel).
struct HTMLRect : cGZRect {
    // 0x5bbc56 (__thiscall, ret 8): left <= x < right and top <= y < bottom (signed), in the original's order of tests.
    __declspec(noinline) bool Contains(int32_t x, int32_t y) const;
    // Grown to take in `rect` as well (0x930140).
    void Include(const cGZRect &rect);
};
static_assert(sizeof(HTMLRect) == 0x10, "layout");

class cHTMLElement;
class cHTMLLayout;

// Base class of the elements of an HTML page (0x1c bytes, vtable 0xe5bf9c, 11 slots; the elements themselves are in
// gz/HTMLElements.h, HTMLTableElements.h, cHTMLIMG.h and cHTMLTextSegment.h).
class cHTMLElement {
public:
    static constexpr uint32_t kVTable = 0xe5bf9c;

    // What an element is, as the classes' constructors say.
    enum Kind : uint32_t {
        kBody = 0,          // cHTMLBODY
        kText = 1,          // cHTMLTextSegment
        kHeading = 2,       // cHTMLHeading: H1 to H6
        kImage = 3,         // cHTMLIMG
        kAnchor = 4,        // cHTMLAnchor
        kRule = 5,          // cHTMLHR
        kUnorderedList = 6, // cHTMLList: UL
        kOrderedList = 7,   // cHTMLList: OL
        kDefinitionList = 8,         // DL
        kDefinitionTerm = 9,         // cHTMLDT
        kDefinitionDescription = 10, // cHTMLDD
        kLink = 0xb,        // cHTMLLink: LINK
        kListItem = 0xc,    // cHTMLListItem and cHTMLListItemHangingIndent
        kTable = 0xe,       // cHTMLTABLE
        kTableRow = 0xf,    // cHTMLTR
        kTableCell = 0x10,  // cHTMLTD
        kTableHeading = 0x11, // cHTMLTH
        kDivision = 0x13,   // cHTMLDIV
        kBlockQuote = 0x14, // cHTMLBlockQuote
        kParagraph = 0x15,  // cHTMLP
        kLineBreak = 0x16,  // cHTMLBR
        kMap = 0x17,        // cHTMLMAP
        kArea = 0x18,       // cHTMLAREA
        kForm = 0x1c,       // cHTMLFORM
        kInput = 0x1d,      // cHTMLINPUT
        kSelect = 0x1e,     // cHTMLSELECT
        kOption = 0x1f,     // cHTMLOPTION
        kMeta = 0x21,       // cHTMLMETA
        kBlink = 0x22,      // cHTMLBLINK
        kSpan = 0x23,       // cHTMLSPAN
    };

    explicit cHTMLElement(Kind kind); // 0x98853f (__thiscall, ret 4)
    // Slot 0, 0x97e660 (__thiscall, ret 4): deleting destructor (out-of-line so derived destructors store this
    // base's vtable last).
    virtual ~cHTMLElement();
    virtual void AddChild(cHTMLElement *) {}            // slot 1: containers only
    virtual bool IsContainer() { return false; }        // slot 2
    virtual void Layout(cHTMLLayout *) {}               // slot 3: gives the element its place in the page
    virtual void FinishLayout() {}                      // slot 4
    virtual void Draw(cHTMLLayout *) {}                 // slot 5: into the layout's buffer
    virtual bool AcceptsHits() { return false; }        // slot 6
    // Slot 7, 0x9892c0 (__thiscall, ret 0xc): hit test. 0 when (x, y) is outside the bounds; else asks slot 6 (a bool
    // "accepts hits" query; cHTMLLink and cHTMLMETA answer false): false gives 1, true stores this in *hit and gives 2.
    virtual int32_t HitTest(cHTMLElement **hit, int32_t x, int32_t y);
    virtual void ShowActive(cHTMLLayout *) {}           // slot 8: a link that is being clicked, in the page's colour
    virtual void ShowVisited(cHTMLLayout *) {}          // slot 9: a link that has been followed
    virtual void SetLinkColor(uint32_t) {}              // slot 10: the graphics system's colour, for what is in a link

    Kind mKind;       // +4
    bool mHasBounds;  // +8 mBounds holds something
    bool mLaidOut;    // +9
    HTMLRect mBounds; // +0xc in the page

    // 0x98a6e8 (__thiscall, ret 4): whether some of it is in the layout's view.
    bool IsVisible(const cHTMLLayout *layout) const;

protected:
    // 0x988ecd (__thiscall, ret 4): grows the bounds to take in one more part of the element, unless it is empty.
    void AddBounds(const cGZRect &part);

    friend struct cHTMLElementAdapters;
};
static_assert(offsetof(cHTMLElement, mHasBounds) == 8 && offsetof(cHTMLElement, mLaidOut) == 9 &&
                  offsetof(cHTMLElement, mBounds) == 0xc,
              "layout");
static_assert(sizeof(cHTMLElement) == 0x1c, "layout: the size the deleting destructor frees");

struct cHTMLElementAdapters {
    static cHTMLElement *__fastcall Construct(void *memory, void *edx, cHTMLElement::Kind kind);
    static void __fastcall AddBounds(cHTMLElement *self, void *edx, const cGZRect *part);
    static cHTMLElement *__fastcall DeletingDestructor(cHTMLElement *self, void *edx, uint32_t flags);
    static int32_t __fastcall HitTest(cHTMLElement *self, void *edx, cHTMLElement **hit, int32_t x, int32_t y);
};
