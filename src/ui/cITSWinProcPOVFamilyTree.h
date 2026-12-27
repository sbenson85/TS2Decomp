#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZWinProc;

// cITSWinProcPOVFamilyTree (iid 0xccd9b4e0, 6 slots): the +8 face of the family tree as one person sees it
// (cTSWinProcPOVFamilyTree), through which the relationship panel shows it.
class cITSWinProcPOVFamilyTree : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xccd9b4e0;
    static constexpr uint32_t kClassId = 0xecd9b4e6;

    virtual cIGZWinProc *AsWinProc() = 0; // slot 3
    // Slot 4: draws this person's tree (a person data id) in the attached window. False whatever it finds.
    virtual bool ShowPerson(uint32_t personDataId) = 0;
    // Slot 5: the window the tree is drawn in (null keeps the one it has; without any it is the attached one), and
    // whose tree the attached window starts with.
    virtual void SetView(cIGZUnknown *window, uint32_t personDataId) = 0;
};
