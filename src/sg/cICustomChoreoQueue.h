#pragma once
// nTSSG::cICustomChoreoQueue (lane 261125f): the interface of the game's own choreography queue (sg/cCustomChoreoQueue.h),
// a cIChoreoQueue that also keeps a first-in first-out list of event keys (cIEventKey, sg/cEventKey.h) for the game to
// take back. Interface id 0xfb87c2b9; its cIChoreoQueue is a virtual base. Its own five slots (the image's table 0xdb4684;
// the class's 0xdb4a54), declared in slot order. Names are ours (the RTTI has none), from the bodies and the one producer
// we know: the event dispatch 0x2b7af0, which pushes the keys of value 0x3ed it walks to the node's queue (slot 0).
// RVAs are 1.18.0.187.
#include "sg/cIChoreoQueue.h"

#include <cstdint>

namespace nGZSceneDBAnim {
class cIEventKey;
class cIEventKeyList;
} // namespace nGZSceneDBAnim

namespace nTSSG {

class cICustomChoreoQueue : public virtual nGZSceneDBAnim::cIChoreoQueue {
public:
    static constexpr uint32_t kIid = 0xfb87c2b9;

    // 0: the key at the back (counted by the list).
    virtual void PushKey(nGZSceneDBAnim::cIEventKey *key) = 0;
    // 1: each of the list's keys in order (its Count read once, signed: a negative count pushes none).
    virtual void PushKeys(nGZSceneDBAnim::cIEventKeyList *list) = 0;
    // 2: false and *out null when the list is empty, else the front key taken off into *out (the caller's count).
    virtual bool PopKey(nGZSceneDBAnim::cIEventKey **out) = 0;
    // 3: every key released.
    virtual void ClearKeys() = 0;
    // 4: how many keys (the vector's length, signed).
    virtual int32_t KeyCount() = 0;
};

} // namespace nTSSG
