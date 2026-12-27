#pragma once
// cIHitControlGroup (iid 0xfb1c0050): a group of HIT sounds with one volume, the user's. Implemented by cHitControlGroup;
// cHitMan makes one for each group id that is asked for (0xb2d488). Slot names are tentative.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZSnd;

class cIHitControlGroup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfb1c0050;

    // Slot 3 (0xb2d397): the number goes into a set that no method of the class reads, so what it counts is not to be had. The
    // one caller is cHitMan::AddToControlGroup (0xb2d365), which nothing in the game calls (src/, tests/ and
    // standalone/ searched).
    virtual void AddNumber(int32_t number) = 0;
    virtual cIGZSnd *AsSnd() = 0; // slot 4: the group as a sound; the group's volume is this sound's
};
