#pragma once
// cTSCursorDynamicW32: a mouse cursor drawn into a 32 by 32 bitmap pair and handed to Windows as an icon (the game's
// camera right-click tool makes one). Faces: +0 cIGZCursor (game vtable 0xde8a68), +4
// cRZRefCount (0xde8aa4: the count at +8, slot 0 the deleting destructor 0x682f17 behind the thunk 0x682f0f).
//
// The constructor 0x682cd4 has one caller, cTSUserToolCameraRightClick::vf4 (original code, `new 0x20`, then the
// constructor), so it is hooked to a placement adapter; every slot and the destructor 0x682e39 are reached through our
// vtables only and are trapped under that hook. The Win32 calls go through the game's import slots (game/import_slots.h).
#include "gz/cRZCursor.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>

class cTSCursorDynamicW32 : public cIGZCursor, public cRZRefCount {
public:
    static constexpr uint32_t kCursorVTable = 0xde8a68;
    static constexpr uint32_t kRefCountVTable = 0xde8aa4;
    static constexpr uint32_t kSize = 0x20;
    // The cursor's size and hot spot: the 32 by 32 bitmaps' centre, whatever SetCursorHotSpot is told.
    static constexpr int32_t kBitmapSide = 0x20;
    static constexpr int32_t kHotSpot = 0x10;

    cTSCursorDynamicW32();                // 0x682cd4: the mask (a 1-bit DIB section) and colour bitmaps from the screen's DC
    ~cTSCursorDynamicW32() override;      // 0x682e39; deleting slot 0 of +4, 0x682f17

    // slot 0, 0x683f82: ids 1 and 0x834c471e answer this (counted); anything else false, out untouched.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }   // slot 1 (the +0 thunk 0x1dab20 -> 0x148fb0)
    uint32_t Release() override { return cRZRefCount::Release(); } // slot 2 (the +0 thunk 0x5b7980 -> 0x1b94af)
    bool Slot3() override { return true; }
    bool Slot4() override { return true; }
    // slot 5, 0x683fb3: when set, a changed image becomes the icon (made from the two bitmaps, the old one destroyed),
    // and the icon, if there is one, becomes Windows' cursor.
    void SetCursor(bool set) override;
    void ShowCursor(bool) override {}                                  // slot 6
    void GetCursorHotSpot(int32_t *x, int32_t *y) override;            // slot 7, 0x6836d0
    void SetCursorHotSpot(int32_t, int32_t) override {}                // slot 8
    bool LoadCursor(const cIGZString &) override { return false; }     // slot 9
    void SetCursorHandle(void *) override {}                           // slot 10
    void SetCursorBuffer(cIGZBuffer *) override {}                     // slot 11
    bool UsesSystemCursor() override { return true; }                  // slot 12 (folded 0x144910)
    cIGZBuffer *GetCursorBuffer() override { return nullptr; }         // slot 13

    void *mCursor;   // +0xc the HICON made from the bitmaps (destroyed with the object)
    void *mMask;     // +0x10 HBITMAP, a 1 bit per pixel DIB section
    void *mColor;    // +0x14 HBITMAP, compatible with the screen
    bool mDirty;     // +0x18 the bitmaps changed since the icon was made.
                     // Set by CreateDIBSection as the mask is made; SetCursor (0x683fb3) reads and clears it.
    void *mBits;     // +0x1c the mask's pixels, as the DIB section gives them
};
static_assert(sizeof(cTSCursorDynamicW32) == cTSCursorDynamicW32::kSize, "cTSCursorDynamicW32 size");
static_assert(offsetof(cTSCursorDynamicW32, mCursor) == 0xc, "cTSCursorDynamicW32 layout");
static_assert(offsetof(cTSCursorDynamicW32, mMask) == 0x10, "cTSCursorDynamicW32 layout");
static_assert(offsetof(cTSCursorDynamicW32, mColor) == 0x14, "cTSCursorDynamicW32 layout");
static_assert(offsetof(cTSCursorDynamicW32, mDirty) == 0x18, "cTSCursorDynamicW32 layout");
static_assert(offsetof(cTSCursorDynamicW32, mBits) == 0x1c, "cTSCursorDynamicW32 layout");

struct cTSCursorDynamicW32Adapters {
    static cTSCursorDynamicW32 *__fastcall Construct(void *memory); // 0x682cd4
};
