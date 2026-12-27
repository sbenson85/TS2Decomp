#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSInteraction;

// The interactions a pie menu shows (iid 0xdacfb8d5, class 0xdacfb8d6: ts/cTSInteractionContainer.h). The class adds its
// destructor as slot 7.
class cITSInteractionContainer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdacfb8d5;
    static constexpr uint32_t kClassId = 0xdacfb8d6;

    // What Sort puts the highest of first.
    enum SortKey : uint32_t {
        // The interaction's word +0x34 (slot 76), which its check tree leaves in the actor's attribute 0x68
        // (simantics/EdithObjectTestSim.cpp). The pie menu's order, hence the name.
        kMenuOrder = 0,
        kPriority = 1, // slot 22, compared signed; no caller found
    };

    virtual void Add(cITSInteraction *interaction) = 0; // slot 3
    virtual cITSInteraction *Get(uint32_t index) = 0;   // slot 4: not counted, the index not checked
    virtual uint32_t GetCount() = 0;                    // slot 5
    virtual void Sort(SortKey key) = 0;                 // slot 6: equal ones keep their order; nothing for another key
};
