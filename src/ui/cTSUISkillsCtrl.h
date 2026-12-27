#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cITSWinProcFillBar.h"

#include <cstdint>

class cITSNeighbor;
namespace ifaces {
class cIGZWin;
class cITSPerson;
} // namespace ifaces

// cTSUISkillsCtrl (0x2c bytes, vtable 0xe0101c with the deleting destructor only; RVAs 1.18.0.187): the bars that show a
// Sim's skills in a window. Every child whose id is the first skill's plus the skill's number gets one.
class cTSUISkillsCtrl {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xe0101c;

    // The skills' person data and neighbour attributes, which follow each other.
    static constexpr uint32_t kFirstSkill = 9;
    static constexpr uint32_t kSkillCount = 10;
    static constexpr int32_t kMaxSkill = 1000;
    static constexpr int32_t kSkillLevels = 10;

    // Attach's flags. The low two bits are the end a bar grows from, in another order than cITSWinProcFillBar::Style.
    enum Flags : uint32_t {
        kGrowsMask = 0x3,
        kGrowsFromLeft = 0,
        kGrowsFromRight = 1,
        kGrowsFromTop = 2,
        kGrowsFromBottom = 3,
        kHorizontal = 0x4,
        kEditable = 0x8,
    };

    static const void *OwnVTable();

    cTSUISkillsCtrl();          // 0x7c34ea
    virtual ~cTSUISkillsCtrl(); // 0x7c3514 (deleting: 0x7c3555)
    cTSUISkillsCtrl(const cTSUISkillsCtrl &) = delete;
    cTSUISkillsCtrl &operator=(const cTSUISkillsCtrl &) = delete;

    // 0x7c3574: finds the children of `window`, which is told when the player changes one; how many there are, or -1
    // without a window. The bars start empty.
    int32_t Attach(ifaces::cIGZWin *window, uint32_t firstId, uint32_t flags);
    void Clear();                            // 0x7c36e5: every bar to its minimum
    void Detach();                           // 0x7c371c
    void ShowNeighbor(cITSNeighbor *neighbor); // 0x7c3738: clears them for null
    void ShowPerson(ifaces::cITSPerson *person); // 0x7c3789: the same

    cRZAutoRefCount<cITSWinProcStepFillBar> mBars[kSkillCount]; // +0x04: null for a skill the window does not show
};
static_assert(sizeof(cTSUISkillsCtrl) == cTSUISkillsCtrl::kSize, "size");

extern "C" const uint8_t cTSUISkillsCtrl_Constructor; // 0x7c34ea
extern "C" const uint8_t cTSUISkillsCtrl_Destructor;  // 0x7c3514
extern "C" const OwnedVTable ts2_cTSUISkillsCtrl_vftable;
inline const void *cTSUISkillsCtrl::OwnVTable() { return &ts2_cTSUISkillsCtrl_vftable; }

// The game's RVAs (src/hook/tables/BusinessUI.cpp): each runs the member.
struct cTSUISkillsCtrlAdapters {
    using Self = cTSUISkillsCtrl;
    static int32_t __fastcall Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t firstId, uint32_t flags);
    static void __fastcall Clear(Self *self);
    static void __fastcall Detach(Self *self);
    static void __fastcall ShowNeighbor(Self *self, void *, cITSNeighbor *neighbor);
    static void __fastcall ShowPerson(Self *self, void *, ifaces::cITSPerson *person);
};
