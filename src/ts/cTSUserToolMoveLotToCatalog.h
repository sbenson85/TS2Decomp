#pragma once
#include "ts/cTSNHoodUserToolBase.h"

#include <cstddef>
#include <cstdint>

class cITSNeighborhood;
class cRZString;

// cTSUserToolMoveLotToCatalog (vtable 0xde920c, 38 slots, 0x84 bytes): neighbourhood tool for moving a lot to the
// lot catalog. Slots 5 (0x68682e), 10 (0x686678), and 14 (0x6865bc, 4 B) are folded bodies shared with
// cTSUserToolBulldozeLot and are overridden directly here without hooking those shared bodies.
class cTSUserToolMoveLotToCatalog : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xde920c; // 38 slots
    static constexpr uint32_t kClassId = 0xcd752414;

    cTSUserToolMoveLotToCatalog();           // 0x68ac0d
    ~cTSUserToolMoveLotToCatalog() override; // 0x68ac46 (deleting dtor slot 16: 0x68ac85)

    // 0x68aca7 (__cdecl): COM factory allocating 0x84 bytes.
    static cTSUserToolMoveLotToCatalog *__cdecl Create();

    // Overridden cITSUserTool / cTSNHoodUserToolBase slots
    bool Init(uint32_t a1) override;                                     // 4: 0x68add1
    bool Shutdown() override;                                            // 5: folded 0x68682e (unhooked)
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;      // 10: folded 0x686678 (unhooked)
    bool UnidentifiedSlot14() override;                                  // 14: folded 0x6865bc (4 B, unhooked)
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x68acdc
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;          // 17: 0x68ae38

    // Helpers
    static bool __stdcall GetLotHighlightStyle(int32_t lotId,
                                               cRZString *outStyle);     // 0x68ace2
    void ConfirmAndMoveLotToCatalog(int32_t lotId);                      // 0x68af29

    int32_t mHoveredLotId;                 // +0x78 (cleared in ctor)
    bool mCanceled;                        // +0x7c (cleared in ctor; returned by slot 14)
    bool mIsUniversityHood;                // +0x7d (uninitialized in ctor; set in Init)
    cITSNeighborhood *mCatalogNeighborhood; // +0x80 (counted; released in dtor if non-null)
};
static_assert(offsetof(cTSUserToolMoveLotToCatalog, mHoveredLotId) == 0x78, "mHoveredLotId offset");
static_assert(offsetof(cTSUserToolMoveLotToCatalog, mCanceled) == 0x7c, "mCanceled offset");
static_assert(offsetof(cTSUserToolMoveLotToCatalog, mIsUniversityHood) == 0x7d, "mIsUniversityHood offset");
static_assert(offsetof(cTSUserToolMoveLotToCatalog, mCatalogNeighborhood) == 0x80, "mCatalogNeighborhood offset");
static_assert(sizeof(cTSUserToolMoveLotToCatalog) == 0x84, "cTSUserToolMoveLotToCatalog size");

struct cTSUserToolMoveLotToCatalogAdapters {
    static cTSUserToolMoveLotToCatalog *__fastcall Construct(cTSUserToolMoveLotToCatalog *self, void *);
    static void __fastcall Destruct(cTSUserToolMoveLotToCatalog *self, void *);
    static cTSUserToolMoveLotToCatalog *__fastcall DeletingDestructor(cTSUserToolMoveLotToCatalog *self, void *,
                                                                       uint32_t flags);
    static bool __fastcall Init(cTSUserToolMoveLotToCatalog *self, void *, uint32_t a1);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolMoveLotToCatalog *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolMoveLotToCatalog *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall ConfirmAndMoveLotToCatalog(cTSUserToolMoveLotToCatalog *self, void *, int32_t lotId);
};
