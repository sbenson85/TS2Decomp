#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cIGZUnknown.h"

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// One element of a person's reaction stack (cTSPerson::cObjectRecord, game vtable 0xdced38; the vector at primary
// +0x5e0): an object the person is reacting to, the tree-sim frame count when the reaction was pushed, and whether the
// reaction hands the object to the person's interaction as its group object. The record holds one reference to the
// object: the constructors add it, the destructor (inlined into the vector's clear 0x524940 and the pops of slot 9 of
// the cTSTreeSim face) releases it.
class cTSPersonObjectRecord {
public:
    cTSPersonObjectRecord() : mObject(nullptr), mFrame(0), mSetsGroupObject(false) {}
    cTSPersonObjectRecord(cIGZUnknown *object, int16_t frame, bool setsGroupObject)
        : mObject(object), mFrame(frame), mSetsGroupObject(setsGroupObject)
    {
        if (mObject) mObject->AddRef();
    }
    cTSPersonObjectRecord(const cTSPersonObjectRecord &other)
        : mObject(other.mObject), mFrame(other.mFrame), mSetsGroupObject(other.mSetsGroupObject)
    {
        if (mObject) mObject->AddRef();
    }
    cTSPersonObjectRecord &operator=(const cTSPersonObjectRecord &other)
    {
        if (other.mObject != mObject) {
            cIGZUnknown *const old = mObject;
            mObject = other.mObject;
            if (mObject) mObject->AddRef();
            if (old) old->Release();
        }
        mFrame = other.mFrame;
        mSetsGroupObject = other.mSetsGroupObject;
        return *this;
    }
    ~cTSPersonObjectRecord()
    {
        if (mObject) mObject->Release();
    }

    virtual bool Write(ifaces::cIGZOStream *stream) const; // slot 0, 0x5243f0 (ret 4)
    virtual bool Read(ifaces::cIGZIStream *stream);        // slot 1, 0x51e930 (ret 4)
    // UNKNOWN: slot 2 is the shared "return 0" (0x6c6b0).
    virtual uint32_t UnidentifiedSlot2() { return 0; }

    cIGZUnknown *mObject;  // +4: a counted reference
    int16_t mFrame;        // +8: the person's tree-sim frame count (cTSTreeSim slot 23) when the record was pushed
    bool mSetsGroupObject; // +0xa: the reaction's object becomes the selected (else current) interaction's group object
};
static_assert(sizeof(cTSPersonObjectRecord) == 12, "cTSPersonObjectRecord layout");
static_assert(offsetof(cTSPersonObjectRecord, mSetsGroupObject) == 0xa, "cTSPersonObjectRecord layout");
