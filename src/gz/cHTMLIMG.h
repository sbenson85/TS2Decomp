#pragma once
// cHTMLIMG (0x40 bytes, RVAs 1.18.0.187): an image in an HTML page, from an IMG tag (0x984efd) or drawn as the bullet of a
// list item (cHTMLDocument::MakeBullet). It stands in the line, or at the left or right edge with the lines beside it.
//
// Three faces: cHTMLElement (vtable 0xe5cde0, 12 slots), cHTMLInlineElement +0x1c (0xe5ce14) and cHTMLImageRequester +0x20
// (0xe5ce2c).
#include "gz/HTMLText.h"
#include "gz/cHTMLImageRequester.h"
#include "gz/cHTMLInlineElement.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cHTMLElement.h"

#include <cstddef>
#include <cstdint>

class cHTMLIMG : public cHTMLElement, public cHTMLInlineElement, public cHTMLImageRequester {
public:
    cHTMLIMG();           // 0x988566
    ~cHTMLIMG() noexcept override; // 0x988b5b; slot 0, 0x988dd1

    void Layout(cHTMLLayout *layout) override; // slot 3, 0x98a8de
    void Draw(cHTMLLayout *layout) override;   // slot 5, 0x98a081
    // Slot 11, 0x989194: with the space around the image.
    virtual void GetSize(int32_t *width, int32_t *height); // eax-ignored: none of its four calls (0x98a8f8, ...) reads it

    htmltext::HorizontalAlignment GetAlignment() override { return mLineAlignment; } // slot 0 (folded)
    void GetMetrics(int32_t *ascent, int32_t *height) override;                      // slot 1, 0x9891bb
    bool MeasurePart(int32_t available, int32_t *width, bool force) override;        // slot 2, 0x989d97
    bool Place(cHTMLLayout *layout) override;                                        // slot 3, 0x98b431
    Rest GetRest() override { return Rest::kContent; }                               // slot 4 (folded)

    void SetImageSource(cHTMLImageSource *source) override;                                    // slot 0, 0x988f11
    bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) override;    // slot 1, 0x98947d

    cRZAutoRefCount<cIGZBuffer> mImage;    // +0x24 none until it has come
    cRZAutoRefCount<cRZString> mAltText;   // +0x28 0x986eae sets it
    uint16_t mWidth;                       // +0x2c 0: the image's
    uint16_t mHorizontalSpace;             // +0x2e at either side
    uint16_t mHeight;                      // +0x30 0: the image's
    uint16_t mVerticalSpace;               // +0x32 above and below
    htmltext::Alignment mAlignment;        // +0x34 left and right: at the edge; else where the base line is
    htmltext::HorizontalAlignment mLineAlignment; // +0x38
    cHTMLImageSource *mSource;             // +0x3c while the image is on its way

private:
    // 0x98a591 (__thiscall, ret 8): `bounds` is in the window.
    void DrawImage(const cGZRect &bounds, cHTMLLayout *layout);
};
static_assert(sizeof(cHTMLIMG) == 0x40, "cHTMLIMG size: 0x97ef54");

struct cHTMLIMGLayout {
    static_assert(offsetof(cHTMLIMG, mImage) == 0x24 && offsetof(cHTMLIMG, mWidth) == 0x2c &&
                  offsetof(cHTMLIMG, mHeight) == 0x30 && offsetof(cHTMLIMG, mAlignment) == 0x34 &&
                  offsetof(cHTMLIMG, mSource) == 0x3c);
};

struct cHTMLIMGAdapters {
    static cHTMLIMG *__fastcall Construct(void *memory);
};
