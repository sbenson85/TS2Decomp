#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUIWinListBox.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}
class cITSPerson;

// cTSUILearnedBehaviorsListCtrl (0x3c bytes, vtable 0xdfcc00 with the deleting destructor only; RVAs 1.18.0.187): the
// list of what a pet has learned, or, when it is nothing, a sentence that says so with the pet's name.
class cTSUILearnedBehaviorsListCtrl {
public:
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kOriginalVTable = 0xdfcc00;

    // The children, added to Attach's id.
    enum Control : uint32_t { kNothingText = 1, kList = 2 };

    static const void *OwnVTable();

    cTSUILearnedBehaviorsListCtrl();          // 0x77ffe2
    virtual ~cTSUILearnedBehaviorsListCtrl(); // 0x780021 (deleting: 0x78007b)
    cTSUILearnedBehaviorsListCtrl(const cTSUILearnedBehaviorsListCtrl &) = delete;
    cTSUILearnedBehaviorsListCtrl &operator=(const cTSUILearnedBehaviorsListCtrl &) = delete;

    bool Attach(ifaces::cIGZWin *window, uint32_t id);       // 0x78009a: false without a window
    void SetSim(cIGZUnknown *personOrNeighbor, bool refresh); // 0x780251
    void SetPerson(cITSPerson *person, bool refresh);        // 0x780274
    void Refresh();                                          // 0x780156

    cRZAutoRefCount<ifaces::cIGZWin> mNothingText;  // +0x04
    cTSWinLearnedBehaviorsListBox mList{nullptr};   // +0x08
    cRZString mNothingFormat;                       // +0x1c: the text as the script has it, a format of the name
};
static_assert(sizeof(cTSUILearnedBehaviorsListCtrl) == cTSUILearnedBehaviorsListCtrl::kSize, "size");
static_assert(offsetof(cTSUILearnedBehaviorsListCtrl, mNothingText) == 0x04, "layout");
static_assert(offsetof(cTSUILearnedBehaviorsListCtrl, mList) == 0x08, "layout");
static_assert(offsetof(cTSUILearnedBehaviorsListCtrl, mNothingFormat) == 0x1c, "layout");

extern "C" const uint8_t cTSUILearnedBehaviorsListCtrl_Constructor; // 0x77ffe2
extern "C" const uint8_t cTSUILearnedBehaviorsListCtrl_Destructor;  // 0x780021
extern "C" const OwnedVTable ts2_cTSUILearnedBehaviorsListCtrl_vftable;
inline const void *cTSUILearnedBehaviorsListCtrl::OwnVTable() { return &ts2_cTSUILearnedBehaviorsListCtrl_vftable; }

// Puts the name of the Sim that `control` shows into `format`, the text of a learned-behaviour window that has nothing
// else to show. The game has this inlined.
cRZString FormatShownSimName(const cRZString &format, cTSUISimCtrl *control);

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member.
struct cTSUILearnedBehaviorsListCtrlAdapters {
    using Self = cTSUILearnedBehaviorsListCtrl;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t id);
    static void __fastcall SetSim(Self *self, void *, cIGZUnknown *personOrNeighbor, bool refresh);
    static void __fastcall Refresh(Self *self);
};
