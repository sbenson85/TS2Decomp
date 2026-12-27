#pragma once
// Small views and tuning values the find-object (opcode 0x0e, PrimRFind.cpp) and delete-object (opcode 0x12,
// PrimRDelete.cpp) handlers share. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cIGZUnknown.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

// The distance divisor Prim0E scores with (game data, 5.0f; owned static, standalone/owned_statics.cpp). The
// autonomy tuning's own distance (ts2_rva_1014404) sits right after it.
TS2_OWNED_STATIC(float, 1014400);

namespace primr {

// A node of the game's std::list (the toolchain of the original build: a sentinel head node, a proxy word in front of
// it in the container, the element after the two links).
struct ObjectListNode {
    ObjectListNode *mNext;
    ObjectListNode *mPrev;
    void *mElement;
};

// One list iterator, a node pointer.
class ObjectListIterator {
public:
    explicit ObjectListIterator(ObjectListNode *node) : mNode(node) {}
    void *Element() const { return mNode->mElement; }
    ObjectListIterator &operator++() { mNode = mNode->mNext; return *this; }
    bool operator==(const ObjectListIterator &other) const { return mNode == other.mNode; }
    bool operator!=(const ObjectListIterator &other) const { return mNode != other.mNode; }

private:
    ObjectListNode *mNode;
};

// The std::list of counted object pointers the object registry hands out (GetObjectsOfFunction): {proxy, head node,
// size}; the head's mNext is the first node and the head itself the end.
struct ObjectList {
    void *mProxy;
    ObjectListNode *mHead;
    uint32_t mSize;

    ObjectListIterator begin() const { return ObjectListIterator(mHead->mNext); }
    ObjectListIterator end() const { return ObjectListIterator(mHead); }
};

// A vector of 16-bit object numbers as the game lays it out ({first, last, end}); what an object's stack-object
// list (GetCinematicTarget) is made of.
struct ShortVector {
    const int16_t *mFirst;
    const int16_t *mLast;
    const int16_t *mEnd;

    bool Contains(int16_t value) const { return std::find(mFirst, mLast, value) != mLast; }
};

// A list element held for the length of one candidate's checks: AddRef'd on the way in (as the original's copy
// does through the object's slot 1), released on the way out.
class HeldElement {
public:
    explicit HeldElement(void *element) : mObject(element)
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->AddRef();
    }
    HeldElement(const HeldElement &) = delete;
    HeldElement &operator=(const HeldElement &) = delete;
    ~HeldElement() noexcept
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
    }
    void *Get() const { return mObject; }

private:
    void *mObject;
};

// The tail of the person-like object the delete handler reads the world clock from (+0x2c8; the clock's slot 18
// gives the tick, ifaces::WorldClock).
struct ObjectClockView {
    uint8_t mPad[0x2c8];
    void *mClock;
};
static_assert(offsetof(ObjectClockView, mClock) == 0x2c8, "the clock sits at +0x2c8");

} // namespace primr
