#pragma once
// The elements of a table in an HTML page (RTTI names; RVAs 1.18.0.187): TABLE, its rows and their cells.
//
// The table lays itself out in passes: the first gives every cell all the width there is, to learn how wide its text would
// be; then the columns are spread over the table's width and the cells laid out again, until what is in each column fits.
// The last pass puts the cells where they stay, all of a row as high as the highest.
#include "gz/HTMLElements.h"
#include "gz/HTMLText.h"
#include "gz/cHTMLLayout.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cHTMLTD;
class cHTMLTR;

// Length::isPercent while the page gives no length.
constexpr uint32_t kNoLength = 2;

// TABLE (0xa8 bytes, vtables 0xe5cecc and +0x28 0xe5cf00). Its colours are the graphics system's.
class cHTMLTABLE : public cHTMLContainerElement, public cHTMLImageRequester {
public:
    cHTMLTABLE();                    // 0x988605
    ~cHTMLTABLE() noexcept override; // 0x988c28

    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98aa7b
    void Draw(cHTMLLayout *layout) override;   // slot 5, 0x98a0cc
    void ListChildren(std::vector<cHTMLElement *> *children) override; // slot 11, 0x9890f3: the rows

    void SetImageSource(cHTMLImageSource *source) override;                                 // slot 0
    bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) override; // slot 1

    void SetBorder(const cRZString &text); // 0x9893f0 (__thiscall, ret 4)
    void SetWidth(const cRZString &text);  // 0x98964f (__thiscall, ret 4)
    // 0x989522 (__thiscall, ret 0xc; `this` is not used): one of the table's colours. Text that is no colour is black.
    void SetColor(const cRZString &text, uint32_t *color, bool *isSet);
    void SetBackgroundURL(const cRZString &text); // 0x989405 (__thiscall, ret 4)

    // 0x9890cb (__thiscall): what stands between a cell's edge and its content.
    int32_t GetCellInset() const;
    // The two colours of the border's light and dark sides, or the ones it has when the page gives none.
    uint32_t GetLightBorderColor() const;
    uint32_t GetDarkBorderColor() const;

    // What LayoutCells learns about the columns and rows.
    void AddGivenWidth(int32_t column, int32_t width);   // 0x989ccc (__thiscall, ret 8): from a cell's WIDTH
    void AddContentWidth(int32_t column, int32_t width); // 0x989cf8 (__thiscall, ret 8): of a cell as it is now
    void RaiseMaximum(int32_t column, int32_t width);    // 0x989d18 (__thiscall, ret 8)
    void RaiseMinimum(int32_t column, int32_t width);    // 0x989d3d (__thiscall, ret 8)
    void AddRowHeight(int32_t row, int32_t height);      // 0x989d68 (__thiscall, ret 8)

    struct Column {
        int32_t minimum;      // +0x00
        int32_t maximum;      // +0x04 with everything in one line
        int32_t givenMaximum; // +0x08 of the cells' WIDTHs
        int32_t givenMinimum; // +0x0c
        int32_t content;      // +0x10 of the last pass
        int32_t left;         // +0x14 in the page
        int32_t right;        // +0x18
        int32_t stretch;      // +0x1c its share of the width left over
    };
    struct Row {
        int32_t top;    // +0x00 in the page
        int32_t bottom; // +0x04
        int32_t height; // +0x08
    };

    uint32_t mBorder;                 // +0x2c pixels
    htmltext::Length mWidth;          // +0x30
    htmltext::Length mCellPadding;    // +0x38 its isPercent is not looked at
    htmltext::Length mCellSpacing;    // +0x40 likewise
    uint32_t mBackgroundColor;        // +0x48
    bool mHasBackgroundColor;         // +0x4c
    uint32_t mLightBorderColor;       // +0x50
    bool mHasLightBorderColor;        // +0x54
    uint32_t mDarkBorderColor;        // +0x58
    bool mHasDarkBorderColor;         // +0x5c
    cRZAutoRefCount<cRZString> mBackgroundURL; // +0x60
    cRZAutoRefCount<cIGZBuffer> mImage; // +0x64 the background
    cHTMLImageSource *mSource;        // +0x68 while the image is on its way
    std::vector<cHTMLTR *> mRows;     // +0x6c among the children
    // Unused: made and freed with mRows (0x988650, 0x988c60), never filled or read
    std::vector<cHTMLTR *> mUnused78[2]; // +0x78
    std::vector<Column> mColumns;     // +0x90
    std::vector<Row> mRowPlaces;      // +0x9c

private:
    int32_t CountColumns() const; // 0x989165 (__thiscall): the most cells of a row
    // Gives the columns their places from `left` on, each its minimum and its share of `extra`; the width of all.
    int32_t SpreadColumns(int32_t left, int32_t extra, int32_t stretch);
    // Shares what is left of `width` among the columns without a WIDTH; the width of all.
    int32_t WidenColumns(int32_t width, int32_t used);
    void PlaceRows(int32_t top);
    bool ContentFits() const;
};
static_assert(sizeof(cHTMLTABLE) == 0xa8 && sizeof(cHTMLTABLE::Column) == 0x20 && sizeof(cHTMLTABLE::Row) == 0xc);

// TR (0xbc bytes, vtables 0xe5cf0c and +0x28 0xe5cf40).
class cHTMLTR : public cHTMLContainerElement, public cHTMLImageRequester {
public:
    cHTMLTR();                    // 0x9886d5
    ~cHTMLTR() noexcept override; // 0x988cd2

    void Layout(cHTMLLayout *) override {}   // slot 3 (folded): the table does it, by LayoutCells
    void Draw(cHTMLLayout *layout) override; // slot 5, 0x98a417
    void ListChildren(std::vector<cHTMLElement *> *children) override; // slot 11, 0x98912c: the cells

    void SetImageSource(cHTMLImageSource *source) override;                                 // slot 0
    bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) override; // slot 1

    enum class Pass : uint32_t {
        kNaturalWidth = 0, // each cell as wide as it likes
        kFit = 1,          // in the columns as they are
        kPlace = 2,
    };
    // 0x98b03e (__thiscall, ret 0x10): lays the cells out in the table's columns. With `fillRow` each is as high as the row.
    void LayoutCells(cHTMLLayout *layout, int32_t row, bool fillRow, Pass pass);

    // 0x98939e (__thiscall, ret 4), one body with cHTMLTD's: text that is no colour is black.
    void SetBackgroundColor(const cRZString &text);
    void SetNativeBackgroundColor(uint32_t color);    // 0x9893df (__thiscall, ret 4), likewise: the graphics system's
    bool GetBackgroundColor(uint32_t *color) const;   // 0x9890b9 (__thiscall, ret 4), likewise: whether it has one
    void SetBackgroundURL(const cRZString &text);     // 0x989437 (__thiscall, ret 4), likewise

    cHTMLTABLE *mTable;           // +0x2c
    std::vector<cHTMLTD *> mCells; // +0x30 among the children
    uint32_t mBackgroundColor;    // +0x3c the graphics system's
    bool mHasBackgroundColor;     // +0x40
    cRZAutoRefCount<cRZString> mBackgroundURL; // +0x44
    cRZAutoRefCount<cIGZBuffer> mImage; // +0x48 the background
    cHTMLImageSource *mSource;    // +0x4c while the image is on its way
    cHTMLLayout mLayout;          // +0x50 the cells', one after the other
};
static_assert(sizeof(cHTMLTR) == 0xbc);

// TD (0x50 bytes, vtables 0xe5cf4c and +0x28 0xe5cf80).
class cHTMLTD : public cHTMLContainerElement, public cHTMLImageRequester {
public:
    enum class VerticalAlignment : uint32_t { kNone = 0, kTop = 1, kMiddle = 2, kBottom = 3, kBaseline = 4 };

    cHTMLTD();                    // 0x988698
    ~cHTMLTD() noexcept override; // 0x988c94

    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98afe1
    void FinishLayout() override {}            // slot 4, 0x140fe0 (folded): Layout has done it
    void Draw(cHTMLLayout *layout) override;   // slot 5, 0x98a239

    // 0x98af68 (__thiscall, ret 8): as Layout, and at least as large as `cell`, which is in the window.
    void LayoutIn(cHTMLLayout *layout, const cGZRect *cell);

    void SetImageSource(cHTMLImageSource *source) override;                                 // slot 0
    bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) override; // slot 1

    bool HasNoPixelWidth() const; // 0x988ec5: a percentage, or none given
    void SetBackgroundColor(const cRZString &text); // as cHTMLTR's
    void SetNativeBackgroundColor(uint32_t color);
    void SetBackgroundURL(const cRZString &text);
    void SetNoWrap(const cRZString &text); // 0x9895d7 (__thiscall, ret 4): whatever the text

    cHTMLTR *mRow;                         // +0x2c
    VerticalAlignment mVerticalAlignment;  // +0x30 nothing reads it
    htmltext::Length mWidth;               // +0x34
    uint32_t mBackgroundColor;             // +0x3c the graphics system's
    bool mHasBackgroundColor;              // +0x40
    bool mNoWrap;                          // +0x41 nothing reads it
    cRZAutoRefCount<cRZString> mBackgroundURL; // +0x44
    cRZAutoRefCount<cIGZBuffer> mImage;    // +0x48 the background
    cHTMLImageSource *mSource;             // +0x4c while the image is on its way

private:
    void LayoutContent(cHTMLLayout *layout);
    void FinishContent();                    // 0x98b3c2 (__thiscall): the inset is the cell's too
    void WidenToGiven(cHTMLLayout *layout);  // 0x98a663 (__thiscall, ret 4)
};
static_assert(sizeof(cHTMLTD) == 0x50);

struct cHTMLTableElementsLayout {
    static_assert(offsetof(cHTMLTABLE, mBorder) == 0x2c && offsetof(cHTMLTABLE, mWidth) == 0x30 &&
                  offsetof(cHTMLTABLE, mCellPadding) == 0x38 && offsetof(cHTMLTABLE, mCellSpacing) == 0x40 &&
                  offsetof(cHTMLTABLE, mBackgroundColor) == 0x48 && offsetof(cHTMLTABLE, mBackgroundURL) == 0x60 &&
                  offsetof(cHTMLTABLE, mSource) == 0x68 && offsetof(cHTMLTABLE, mRows) == 0x6c &&
                  offsetof(cHTMLTABLE, mColumns) == 0x90 && offsetof(cHTMLTABLE, mRowPlaces) == 0x9c);
    static_assert(offsetof(cHTMLTR, mTable) == 0x2c && offsetof(cHTMLTR, mCells) == 0x30 &&
                  offsetof(cHTMLTR, mBackgroundColor) == 0x3c && offsetof(cHTMLTR, mBackgroundURL) == 0x44 &&
                  offsetof(cHTMLTR, mSource) == 0x4c && offsetof(cHTMLTR, mLayout) == 0x50);
    static_assert(offsetof(cHTMLTD, mRow) == 0x2c && offsetof(cHTMLTD, mWidth) == 0x34 &&
                  offsetof(cHTMLTD, mBackgroundColor) == 0x3c && offsetof(cHTMLTD, mHasBackgroundColor) == 0x40 &&
                  offsetof(cHTMLTD, mNoWrap) == 0x41 && offsetof(cHTMLTD, mSource) == 0x4c);
};
