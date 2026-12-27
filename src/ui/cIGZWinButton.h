#pragma once

#include <cstdint>

#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cRZString;

namespace gz_win_button_detail {
class FlagsBase : public cIGZUnknown {
public:
    virtual void *GetWindow() = 0;                // 3
    virtual bool IsFlagSet(uint32_t mask) = 0;    // 4
    virtual void SetFlag(uint32_t mask, bool on) = 0; // 5
};

class ImageBase : public padslots::PadAfter<FlagsBase, 5> {
public:
    virtual uint32_t GetLook() = 0; // 11 (SetImage's look)
    // 12: the look (1 label, 2 standard, 3 toggle, 4 check box / radio button, 0 none) with its image and the image's
    // own rectangle (both null without an image).
    virtual void SetImage(uint32_t look, cIGZLegacyImage *image, const int32_t *rect) = 0;
};

class FontBase : public padslots::PadAfter<ImageBase, 6> {
public:
    virtual void SetFontObject(cIGZFont *font) = 0; // 19: the default font's object
    virtual void SetFontId(uint32_t font) = 0;     // 20: the font attribute's number as given
    virtual bool GetFontId(uint32_t *font) = 0;    // 21
};

class SetColorBase : public padslots::PadAfter<FontBase, 1> {
public:
    virtual void SetColor(uint32_t index, uint32_t color) = 0; // 23
};

class GetColorBase : public padslots::PadAfter<SetColorBase, 1> {
public:
    virtual bool GetColor(uint32_t index, uint32_t *native) = 0; // 25
};

class LayoutBase : public padslots::PadAfter<GetColorBase, 1> {
public:
    virtual void SetAlign(uint32_t align) = 0;                                  // 27 (0 centre, 1 left, 2 right)
    virtual bool GetAlign(uint32_t *align) = 0;                                 // 28
    virtual void SetGutterRect(int32_t a, int32_t b, int32_t c, int32_t d) = 0; // 29
    virtual void SetGutters(int32_t x, int32_t y) = 0;                          // 30
    virtual bool GetGutterRect(int32_t *a, int32_t *b, int32_t *c, int32_t *d) = 0; // 31
};

class TipTextBase : public padslots::PadAfter<LayoutBase, 3> {
public:
    virtual void SetTipText(const cRZString *text) = 0; // 35
    virtual bool GetTipText(cRZString *text) = 0;       // 36
};

class TipPropsBase : public padslots::PadAfter<TipTextBase, 1> {
public:
    virtual void SetTipFlags(uint32_t flags) = 0;          // 38
    virtual bool GetTipFlags(uint32_t *flags) = 0;         // 39
    virtual void SetTipOffsets(int32_t x, int32_t y) = 0;  // 40
    virtual bool GetTipOffsets(int32_t *x, int32_t *y) = 0; // 41
};
} // namespace gz_win_button_detail

// The button window class's face (GZWinBtn, iid 0x8810).
class cIGZWinButton : public padslots::PadAfter<gz_win_button_detail::TipPropsBase, 3> {
public:
    static constexpr uint32_t kIID = 0x8810;
    static constexpr uint32_t kFlagToggle = 0x1;          // slot 5's masks (the attribute names are the lower case ones)
    static constexpr uint32_t kFlagTriggerOnDown = 0x2;
    static constexpr uint32_t kFlagShowCaption = 0x4;
    static constexpr uint32_t kFlagNoFill = 0x10;         // set when the fill attribute (0xf00d) is 0
    static constexpr uint32_t kFlagAutoSize = 0x20;
    static constexpr uint32_t kFlagWrapCaption = 0x40;
    static constexpr uint32_t kFlagShiftCaption = 0x80;
    static constexpr uint32_t kFlagTips = 0x100;
    static constexpr uint32_t kFlagNoTipsDelay = 0x200;   // set when tipsdelay is 0
    static constexpr uint32_t kFlagNoTipsTimeout = 0x400; // set when tipstimeout is 0
    virtual void SetSound(uint32_t which, uint32_t instance) = 0; // 45 (0 the click sound, 1 the release sound)
    virtual uint32_t GetSound(uint32_t which) = 0;                // 46
};
