#pragma once
#include "ts/cTSNHoodUserToolBase.h"

#include <cstddef>
#include <cstdint>

class cITSFamilyManager;
class cITSNeighborhood;
class cRZString;

// cTSUserToolEvictFamily (vtable 0xde9154, 38 slots, 0x8c bytes): neighbourhood tool for evicting families from lots.
// Slot 14 (0x6865bc, 4 B) is a folded body in the original shared with cTSUserToolBulldozeLot and is overridden
// directly in this class without hooking the shared body.
class cTSUserToolEvictFamily : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xde9154; // 38 slots
    static constexpr uint32_t kClassId = 0x8d13b684;

    cTSUserToolEvictFamily();           // 0x689fda
    ~cTSUserToolEvictFamily() override; // 0x68a020 (deleting dtor slot 16: 0x68a08b)

    // 0x68a803 (__cdecl): COM factory allocating 0x8c bytes.
    static cTSUserToolEvictFamily *__cdecl Create();

    // Overridden cITSUserTool / cTSNHoodUserToolBase slots
    bool Init(uint32_t a1) override;                                     // 4: 0x68a971
    bool Shutdown() override;                                            // 5: 0x68abbc
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;      // 10: 0x68a9f1
    bool UnidentifiedSlot14() override;                                  // 14: folded 0x6865bc (4 B, unhooked)
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x68a838
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;          // 17: 0x68aab1

    // Private helpers
    void ConfirmAndEvictFamily(int32_t lotId);                           // 0x68a0ad
    bool GetLotHighlightStyle(int32_t lotId, cRZString *outStyle);       // 0x68a83e

    int32_t mHoveredLotId;             // +0x78 (zeroed in ctor)
    bool mCanceled;                    // +0x7c (cleared in ctor; set on msg 0x8ca297e2; returned by slot 14)
    bool mIsUniversity;                // +0x7d (cleared in ctor; set in Init when hood info kind == 2)
    cITSNeighborhood *mEvictNeighborhood; // +0x80 (counted; released before mEvictFamilyManager in dtor)
    cITSFamilyManager *mEvictFamilyManager; // +0x84 (counted)
    cIGZUnknown *mApartmentPicker;     // +0x88 (counted; slot 4 picks apartment, slot 5 cancels/dismisses)
};
static_assert(offsetof(cTSUserToolEvictFamily, mHoveredLotId) == 0x78, "mHoveredLotId offset");
static_assert(offsetof(cTSUserToolEvictFamily, mCanceled) == 0x7c, "mCanceled offset");
static_assert(offsetof(cTSUserToolEvictFamily, mIsUniversity) == 0x7d, "mIsUniversity offset");
static_assert(offsetof(cTSUserToolEvictFamily, mEvictNeighborhood) == 0x80, "mEvictNeighborhood offset");
static_assert(offsetof(cTSUserToolEvictFamily, mEvictFamilyManager) == 0x84, "mEvictFamilyManager offset");
static_assert(offsetof(cTSUserToolEvictFamily, mApartmentPicker) == 0x88, "mApartmentPicker offset");
static_assert(sizeof(cTSUserToolEvictFamily) == 0x8c, "cTSUserToolEvictFamily size");

struct cTSUserToolEvictFamilyAdapters {
    static cTSUserToolEvictFamily *__fastcall Construct(cTSUserToolEvictFamily *self, void *);
    static void __fastcall Destruct(cTSUserToolEvictFamily *self, void *);
    static cTSUserToolEvictFamily *__fastcall DeletingDestructor(cTSUserToolEvictFamily *self, void *,
                                                                  uint32_t flags);
    static bool __fastcall Init(cTSUserToolEvictFamily *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolEvictFamily *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolEvictFamily *self, void *, uint32_t a1, uint32_t a2);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolEvictFamily *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolEvictFamily *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall ConfirmAndEvictFamily(cTSUserToolEvictFamily *self, void *, int32_t lotId);
    static bool __fastcall GetLotHighlightStyle(cTSUserToolEvictFamily *self, void *, int32_t lotId,
                                                cRZString *outStyle);
};
