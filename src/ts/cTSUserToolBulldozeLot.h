#pragma once
#include "ts/cTSNHoodUserToolBase.h"

#include <cstddef>
#include <cstdint>

class cRZString;

// cTSUserToolBulldozeLot (vtable 0xde8fcc, 38 slots, 0x80 bytes): neighbourhood tool for bulldozing lots.
// Slots 5 (0x68682e), 10 (0x686678), and 14 (0x6865bc, 4 B) are folded bodies in the original and are overridden
// directly in this class without hooking the shared bodies.
class cTSUserToolBulldozeLot : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xde8fcc; // 38 slots
    static constexpr uint32_t kClassId = 0x29638d09;

    cTSUserToolBulldozeLot();           // 0x68606f
    ~cTSUserToolBulldozeLot() override; // 0x68608b (deleting dtor slot 16: 0x686096)

    // 0x6865c0 (__cdecl): COM factory allocating 0x80 bytes.
    static cTSUserToolBulldozeLot *__cdecl Create();

    // Overridden cITSUserTool / cTSNHoodUserToolBase slots
    bool Shutdown() override;                                            // 5: folded 0x68682e (unhooked)
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;      // 10: folded 0x686678 (unhooked)
    bool UnidentifiedSlot14() override;                                  // 14: folded 0x6865bc (4 B, unhooked)
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x6865f5
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;          // 17: 0x686723

    // Private helpers
    static void __stdcall ConfirmAndBulldozeLot(int32_t lotId);          // 0x6860b8
    static bool __stdcall GetLotHighlightStyle(int32_t lotId,
                                               cRZString *outStyle);     // 0x6865fb

    int32_t mHoveredLotId; // +0x78 (uninitialized in ctor)
    bool mCanceled;        // +0x7c (cleared in ctor; set on msg 0x8ca297e2; returned by slot 14)
};
static_assert(offsetof(cTSUserToolBulldozeLot, mHoveredLotId) == 0x78, "mHoveredLotId offset");
static_assert(offsetof(cTSUserToolBulldozeLot, mCanceled) == 0x7c, "mCanceled offset");
static_assert(sizeof(cTSUserToolBulldozeLot) == 0x80, "cTSUserToolBulldozeLot size");

struct cTSUserToolBulldozeLotAdapters {
    static cTSUserToolBulldozeLot *__fastcall Construct(cTSUserToolBulldozeLot *self, void *);
    static void __fastcall Destruct(cTSUserToolBulldozeLot *self, void *);
    static cTSUserToolBulldozeLot *__fastcall DeletingDestructor(cTSUserToolBulldozeLot *self, void *,
                                                                  uint32_t flags);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolBulldozeLot *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolBulldozeLot *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
};
