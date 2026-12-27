#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

class cITSNeighbor;
class cITSPerson;
namespace ifaces {
class cIGZWin;
}

// cTSUITraitsCtrl (0x18 bytes, vtable 0xe0149c with the deleting destructor only; RVAs 1.18.0.187): a pet's personality
// in a window: five traits, each either one way, the other way or neither.
class cTSUITraitsCtrl {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xe0149c;

    static constexpr int32_t kTraitCount = 5;
    // The neighbour's attribute, and the person's data: two bits for each trait, the first way and the other.
    static constexpr int32_t kTraitsAttribute = 199;

    // The children of a trait's window; the one that applies is shown.
    enum Mark : uint32_t { kFirstWay = 1, kNeither = 2, kOtherWay = 3 };

    static const void *OwnVTable();

    cTSUITraitsCtrl();          // 0x7c6a60
    virtual ~cTSUITraitsCtrl(); // 0x7c6a8a (deleting: 0x7c6acb)
    cTSUITraitsCtrl(const cTSUITraitsCtrl &) = delete;
    cTSUITraitsCtrl &operator=(const cTSUITraitsCtrl &) = delete;

    // 0x7c6aea: finds the traits' windows, whose ids follow `firstId`; how many there are, or -1 without a window.
    int32_t Attach(ifaces::cIGZWin *window, uint32_t firstId);
    void Clear();                             // 0x7c6b5a: hides every mark
    void ShowNeighbor(cITSNeighbor *neighbor); // 0x7c6bb6: clears them for null and for a human
    void ShowPerson(cITSPerson *person);      // 0x7c6c61: the same for a Sim on the lot
    void Detach();                            // 0x7c6b9a: lets go of the windows

    cRZAutoRefCount<ifaces::cIGZWin> mTraits[kTraitCount]; // +0x04
};
static_assert(sizeof(cTSUITraitsCtrl) == cTSUITraitsCtrl::kSize, "size");
static_assert(offsetof(cTSUITraitsCtrl, mTraits) == 0x04, "layout");

extern "C" const uint8_t cTSUITraitsCtrl_Constructor; // 0x7c6a60
extern "C" const uint8_t cTSUITraitsCtrl_Destructor;  // 0x7c6a8a
extern "C" const OwnedVTable ts2_cTSUITraitsCtrl_vftable;
inline const void *cTSUITraitsCtrl::OwnVTable() { return &ts2_cTSUITraitsCtrl_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member.
struct cTSUITraitsCtrlAdapters {
    using Self = cTSUITraitsCtrl;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static int32_t __fastcall Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t firstId);
    static void __fastcall Clear(Self *self);
    static void __fastcall ShowNeighbor(Self *self, void *, cITSNeighbor *neighbor);
};
