#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cITSLotInfo;           // ts/cTSLotInfo.h
class cITSNeighborhoodInfo;  // ts/cTSNeighborhoodInfo.h
class cITSPersistContext;    // ts/cITSPersistContext.h
namespace ifaces {
class cITSFamily;
}

// What a lot load, or a lot transition, carries from one game state to the next. Copied whole (20 bytes) by
// GetLotTransitionInfo / SetLotTransitionInfo.
struct LotTransitionInfo {
    bool mActive;           // +0x00: a transition is under way; the active family is the one of mLotNumber
    // The family visits its own lot there: a residential lot its owner lives off, a vacation home or a hotel with the family in
    // it (0xc3b20a, 0xc3b324). The lot becomes the family's business lot once it is entered. While false, a community lot blocks the reset (slot 25).
    bool mUnidentified01;   // +0x01
    uint8_t mPadding02[2];
    uint32_t mUnidentified04; // +0x04: the number of the neighbourhood the family comes from (GetById's key)
    int32_t mLotNumber;     // +0x08: the lot the transition's family lives on
    uint32_t mUnidentified0c; // +0x0c: the simulator's clock state there, set again when the family is back (0xc3671c)
    uint8_t mUnidentified10;  // +0x10: the free will setting there (cITSSimSystem::GetFreeWill)
    uint8_t mPadding11[3];
};
static_assert(sizeof(LotTransitionInfo) == 0x14);

// The game state controller's own interface (cITSGlobals slot 23; iid 0xabea1c19). The object knows the game's mode, the
// current lot and neighbourhood, and the controllers that move between them. Implemented by cTSGameStateController
// (vtable 0xe9996c). Callers in other groups still call it through the generated ifaces::cITSGameStateController.
class cITSGameStateController : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xabea1c19;

    virtual bool Init() = 0;                                              // slot 3, 0xc39427
    virtual bool Shutdown() = 0;                                          // slot 4, 0xc3a6a1
    virtual uint32_t GetModeId() = 0;                                     // slot 5, folded 0x149d00
    virtual cITSNeighborhoodInfo *GetNeighborhoodInfo() = 0;              // slot 6, folded 0x15e550
    virtual cITSNeighborhoodInfo *GetSeasonController() = 0;              // slot 7, folded 0x15e550
    virtual cITSNeighborhoodInfo *GetUnidentifiedNeighborhoodInfo() = 0;  // slot 8, folded 0x15f390
    virtual cITSLotInfo *CurrentLot() = 0;                                // slot 9, folded 0x148ba0
    virtual cITSLotInfo *GetCurrentLotInfo() = 0;                         // slot 10, folded 0x148ba0
    virtual uint32_t GetCurrentLotGroupId() = 0;                          // slot 11, 0xc37538
    virtual int32_t GetCurrentLotNumber() = 0;                            // slot 12, 0xc37572
    virtual cITSLotInfo *GetUnidentifiedLotInfo() = 0;                    // slot 13, folded 0x147d00
    virtual ifaces::cITSFamily *GetActiveFamily() = 0;                    // slot 14, 0xc31912
    virtual int32_t GetUnidentified5c() = 0;                              // slot 15, folded 0x229b60
    virtual ifaces::cITSFamily *GetCurrentFamily() = 0;                   // slot 16, 0xc31964
    virtual cITSNeighborhoodInfo *GetSecondaryNeighborhoodInfo() = 0;     // slot 17, folded 0x15e970
    virtual bool IsCommunityLot() = 0;                                    // slot 18, 0xc39331
    virtual bool IsCasLot() = 0;                                          // slot 19, 0xc392e1
    virtual bool IsHiddenLot() = 0;                                       // slot 20, 0xc393b0
    virtual bool IsHotelLot() = 0;                                        // slot 21, 0xc39371
    virtual bool ShouldDeferLoadStep() = 0;                               // slot 22, folded 0x7263e4
    virtual void SetDeferLoadStep(bool defer) = 0;                        // slot 23, folded 0x72c497
    virtual bool HasPendingSaveTransition() = 0;                          // slot 24, 0xc3c264
    virtual bool CanResetNeighborhood() = 0;                              // slot 25, 0xc3a3cd
    virtual bool IsLotFlagsLocked() = 0;                                  // slot 26, folded 0x6729e0
    virtual int32_t GetTransitionFamilyLotId() = 0;                       // slot 27, folded 0x255730
    virtual void GetLotTransitionInfo(LotTransitionInfo *out) = 0;        // slot 28, 0xc3759b
    virtual void SetLotTransitionInfo(const LotTransitionInfo *info) = 0; // slot 29, 0xc3a68e
    virtual void ReadActiveFamilyName() = 0;                              // slot 30, 0xc360f7
    // Slot 31 (0xc3a58f): keeps `item` and the object its slot 19 gives. The reference passes to the callee.
    virtual void AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown> item) = 0;
    virtual void SetNeighborhoodInfo(cITSNeighborhoodInfo *info) = 0;     // slot 32, 0xc3a63a
    virtual void SetPersistContext(uint32_t id, cITSPersistContext *context) = 0; // slot 33, 0xc3a67f
    virtual cITSPersistContext *GetPersistContext(uint32_t id) = 0;       // slot 34, 0xc3758c
    virtual void SendToUnidentifiedListener(uint32_t value) = 0;          // slot 35, 0xc3757a
    virtual ~cITSGameStateController() = default;                         // slot 36, 0xc2ee1d
};
