#pragma once
#include "ts/cTSNHoodUserToolBase.h"

#include <cstddef>
#include <cstdint>

class cITSNHoodOccupant;
class cITSNHoodTerrain;

// cTSUserToolNHoodEyedropper (vtable 0xdec65c, 38 slots, 0x84 bytes): neighbourhood eyedropper tool for picking
// existing neighbourhood decoration occupants.
class cTSUserToolNHoodEyedropper : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xdec65c; // 38 slots
    static constexpr uint32_t kClassId = 0x4d584144;

    cTSUserToolNHoodEyedropper();           // 0x6c0638
    ~cTSUserToolNHoodEyedropper() override; // 0x6c0675 (deleting dtor slot 16: 0x6c06c7)

    // 0x6c083e (__cdecl): COM factory allocating 0x84 bytes.
    static cTSUserToolNHoodEyedropper *__cdecl Create();

    // Overridden cITSUserTool / cTSNHoodUserToolBase slots
    bool Init(uint32_t a1) override;                                     // 4: 0x6c0879
    bool Shutdown() override;                                            // 5: 0x6c0afc
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;      // 10: 0x6c08b4
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x6c0873
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;          // 17: 0x6c08d8

    // Private helpers
    void CancelTool();                        // 0x6c06e9
    void UnhighlightTarget();                 // 0x6c079e
    void HighlightTarget();                   // 0x6c0a48
    void OnMouseDown(const int32_t *pos);     // 0x6c0913
    void OnMouseMove(const int32_t *pos);     // 0x6c0936
    void OnMouseUp(const int32_t *pos);       // 0x6c095b
    void UpdateTarget(const int32_t *pos);    // 0x6c0b3e

    bool mActive;                        // +0x78 (cleared in ctor; set in Init; cleared in Shutdown)
    bool mHasTarget;                     // +0x79 (cleared in ctor)
    bool mShowTooltip;                   // +0x7a (set to true in ctor)
    bool mMouseDown;                     // +0x7b (cleared in ctor)
    cITSNHoodOccupant *mTargetOccupant;  // +0x7c (counted)
    cITSNHoodTerrain *mEyedropperTerrain; // +0x80 (counted; released before mTargetOccupant in dtor)
};
static_assert(offsetof(cTSUserToolNHoodEyedropper, mActive) == 0x78, "mActive offset");
static_assert(offsetof(cTSUserToolNHoodEyedropper, mHasTarget) == 0x79, "mHasTarget offset");
static_assert(offsetof(cTSUserToolNHoodEyedropper, mShowTooltip) == 0x7a, "mShowTooltip offset");
static_assert(offsetof(cTSUserToolNHoodEyedropper, mMouseDown) == 0x7b, "mMouseDown offset");
static_assert(offsetof(cTSUserToolNHoodEyedropper, mTargetOccupant) == 0x7c, "mTargetOccupant offset");
static_assert(offsetof(cTSUserToolNHoodEyedropper, mEyedropperTerrain) == 0x80, "mEyedropperTerrain offset");
static_assert(sizeof(cTSUserToolNHoodEyedropper) == 0x84, "cTSUserToolNHoodEyedropper size");

struct cTSUserToolNHoodEyedropperAdapters {
    static cTSUserToolNHoodEyedropper *__fastcall Construct(cTSUserToolNHoodEyedropper *self, void *);
    static void __fastcall Destruct(cTSUserToolNHoodEyedropper *self, void *);
    static cTSUserToolNHoodEyedropper *__fastcall DeletingDestructor(cTSUserToolNHoodEyedropper *self, void *,
                                                                      uint32_t flags);
    static bool __fastcall Init(cTSUserToolNHoodEyedropper *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolNHoodEyedropper *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolNHoodEyedropper *self, void *, uint32_t a1, uint32_t a2);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolNHoodEyedropper *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolNHoodEyedropper *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall CancelTool(cTSUserToolNHoodEyedropper *self, void *);
    static void __fastcall UnhighlightTarget(cTSUserToolNHoodEyedropper *self, void *);
    static void __fastcall HighlightTarget(cTSUserToolNHoodEyedropper *self, void *);
    static void __fastcall OnMouseDown(cTSUserToolNHoodEyedropper *self, void *, const int32_t *pos);
    static void __fastcall OnMouseMove(cTSUserToolNHoodEyedropper *self, void *, const int32_t *pos);
    static void __fastcall OnMouseUp(cTSUserToolNHoodEyedropper *self, void *, const int32_t *pos);
    static void __fastcall UpdateTarget(cTSUserToolNHoodEyedropper *self, void *, const int32_t *pos);
};
