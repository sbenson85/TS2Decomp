#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "ui/cIGZWinFlatRect.h"
#include "gz/cGZWin.h"

// Disambiguates cIGZWinFlatRect::SetStyle / GetStyle (+0xf8 slots 12, 13) from cGZWin::SetStyle / GetStyle (+0 slots
// 81, 80, which have a different return type and meaning) without adding vtable slots or bytes to the +0xf8 face.
class cGZWinFlatRectFace : public cIGZWinFlatRect {
public:
    bool SetStyle(uint32_t bits) override; // slot 12, 0x93aa2d
    uint8_t GetStyle() override;           // slot 13, 0x93a7e8
};

// cGZWinFlatRect: a filled rectangle window with independent left/top/right/bottom border colours, raised/sunken bevel
// styles, and parent-relative fit modes (RVAs 1.18.0.187).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe54b18, 173 slots), cIGZWinFlatRect at +0xf8 (vtable 0xe54dd0, 20 slots).
// Size 0x110 (COM factory 0x92f793 allocates 0x110; deleting destructor 0x93a456 frees 0x110).
class cGZWinFlatRect : public cGZWin, public cGZWinFlatRectFace {
public:
    static constexpr uint32_t kVTable = 0xe54b18;         // cGZWin face (+0)
    static constexpr uint32_t kFlatRectVTable = 0xe54dd0; // cIGZWinFlatRect face (+0xf8)
    static constexpr uint32_t kSize = 0x110;
    static const void *OwnVTable();
    static const void *OwnFlatRectVTable();

    // Control manager named colour IDs for raised/sunken bevels (SetFlatRectStyle 0x93aa2d).
    static constexpr uint32_t kBevelDarkColorId = 0xa8963fad;
    static constexpr uint32_t kBevelLightColorId = 0x08963faf;

    // 0x92f793: COM class factory for cIGZWinFlatRect::kClassID (0xc2afa76e).
    static cGZWinFlatRect *__cdecl Create();

    cGZWinFlatRect();                    // 0x93a3f9
    ~cGZWinFlatRect() noexcept override; // 0x93a436 (deleting: slot 170, 0x93a456)
    cGZWinFlatRect(const cGZWinFlatRect &) = delete;
    cGZWinFlatRect &operator=(const cGZWinFlatRect &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +0xf8 adjustor thunks).
    using cGZWin::Self;
    bool QueryInterface(uint32_t riid, void **ppv) override;  // slot 0, 0x93a7f2 (+0xf8 thunk 0x62a59d)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    // cGZWin overrides (+0).
    bool DoMessage(cGZMessage *message) override; // slot 3, 0x93a51c
    bool Draw() override;                         // slot 101, 0x93a56e

    // cIGZWinFlatRect (+0xf8).
    cIGZWin *GetWindow() override { return this; } // slot 3 (folded 0x5b8509)
    // Slots 4..7 (+0xf8) share bodies with cGZWin slots 119, 120, 116, 117 via adjustor thunks.
    void SetNativeBackgroundColor(uint32_t native) override { cGZWin::SetNativeBackgroundColor(native); }
    void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) override
    {
        cGZWin::SetBackgroundColor(red, green, blue);
    }
    uint32_t GetNativeBackgroundColor() override { return cGZWin::GetNativeBackgroundColor(); }
    void GetBackgroundRGB(uint8_t *red, uint8_t *green, uint8_t *blue) override
    {
        cGZWin::GetBackgroundRGB(red, green, blue);
    }
    void SetNativeBorderColor(uint32_t native) override;                              // slot 8, 0x93a8fd
    void SetBorderColor(uint8_t red, uint8_t green, uint8_t blue) override;           // slot 9, 0x93a829
    void SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue) override; // slot 10, 0x93a857
    void GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue) override; // slot 11, 0x93a6d2
    bool SetFlatRectStyle(uint32_t bits);                                             // slot 12, 0x93aa2d
    uint8_t GetFlatRectStyle() const { return mFlatRectStyle; }                       // slot 13, 0x93a7e8
    bool IsStyleSet(uint32_t mask) override;                                          // slot 14, 0x93a7db
    void SetNativeBorderColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) override; // slot 15, 0x93a939
    void GetNativeBorderColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) override; // slot 16, 0x93a749
    bool FitToArea(const cGZRect *area) override;                                     // slot 17, 0x93a478
    bool SetFitMode(uint8_t mode) override;                                           // slot 18, 0x93ab40
    uint8_t GetFitMode() override { return mFitMode; }                                // slot 19, 0x93a7ed

    uint8_t mFitMode;          // +0xfc kFit* mode used by FitToArea
    uint8_t mFlatRectStyle;    // +0xfd kBorder* / kRaised / kSunken / kNoFill bits
    uint32_t mBorderColors[4]; // +0x100 opaque 0xffrrggbb: 0=left, 1=top, 2=right, 3=bottom
};
static_assert(offsetof(cGZWinFlatRect, mFitMode) == 0xfc, "cGZWinFlatRect layout");
static_assert(offsetof(cGZWinFlatRect, mFlatRectStyle) == 0xfd, "cGZWinFlatRect layout");
static_assert(offsetof(cGZWinFlatRect, mBorderColors) == 0x100, "cGZWinFlatRect layout");
static_assert(sizeof(cGZWinFlatRect) == cGZWinFlatRect::kSize, "cGZWinFlatRect is 0x110 bytes");

extern "C" const OwnedVTable ts2_cGZWinFlatRect_vftable;
extern "C" const OwnedVTable ts2_cGZWinFlatRect_cIGZWinFlatRect_vftable;
inline const void *cGZWinFlatRect::OwnVTable() { return &ts2_cGZWinFlatRect_vftable; }
inline const void *cGZWinFlatRect::OwnFlatRectVTable() { return &ts2_cGZWinFlatRect_cIGZWinFlatRect_vftable; }
