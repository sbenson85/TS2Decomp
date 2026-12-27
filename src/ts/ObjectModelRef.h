#pragma once
// A counted hold of an object's scene model. A cIObject counts through its aggregate (a virtual base), which
// cRZAutoRefCount does not reach; the original's own helper for it is RZAutoRef::ResetVirtualBase (0x2296b4).
#include "ifaces/cTSObject.h"
#include "sg/cObject.h"

#include <cstdint>

class ObjectModelRef {
public:
    ObjectModelRef() = default;
    ObjectModelRef(const ObjectModelRef &) = delete;
    ObjectModelRef &operator=(const ObjectModelRef &) = delete;
    ~ObjectModelRef() { Reset(); }

    nTSSG::cIObject *Get() const { return mModel; }
    nTSSG::cIObject *operator->() const { return mModel; }
    explicit operator bool() const { return mModel != nullptr; }

    void Reset()
    {
        nTSSG::cIObject *const old = mModel;
        mModel = nullptr;
        if (old) static_cast<cIEdithObjectAggregate *>(old)->Release();
    }

    // Lets go of the model held and takes the object's. False when it has none.
    bool Find(ifaces::cTSObject *object)
    {
        Reset();
        void *model = nullptr;
        const bool found = object->FindModelInterface(kModelClassId, nTSSG::cIObject::kIid, &model) != 0;
        mModel = static_cast<nTSSG::cIObject *>(model);
        return found;
    }

private:
    static constexpr uint32_t kModelClassId = 0xfa1c39f7;

    nTSSG::cIObject *mModel = nullptr;
};
