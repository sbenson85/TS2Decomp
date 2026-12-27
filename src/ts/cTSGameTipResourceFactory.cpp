// cTSGameTipResourceFactory (lane KX). Layout and slots: src/ts/cTSGameTipResourceFactory.h.
#include "ts/cTSGameTipResourceFactory.h"

#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "ts/cTSGameTip.h"

#include <new>

namespace {

// 0xcb6c20 / 0xcb6cf0: a game tip (by its key type) reads / writes itself (cIGZSerializable slot 4 / 3) on the record's
// stream; false for another type, or when the resource has no cIGZSerializable or the record no stream. Both are asked
// whatever the first answered, and released afterwards (the stream first).
bool Transfer(bool reading, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    if (As<cIGZPersistResource>(resource)->GetType() != cTSGameTip::kType) return false;
    cRZAutoRefCount<cIGZSerializable> serializable;
    resource->QueryInterface(cTSGameTip::kSerializableIid, serializable.AsPPVoid());
    cRZAutoRefCount<cIGZUnknown> stream;
    As<cIGZUnknown>(record)->QueryInterface(reading ? cTSGameTipResourceFactory::kIStreamId : cTSGameTipResourceFactory::kOStreamId,
                                            stream.AsPPVoid());
    bool result = false;
    if (serializable && stream) {
        result = reading ? serializable->Read(reinterpret_cast<ifaces::cIGZIStream *>(stream.Get()))
                         : serializable->Write(reinterpret_cast<ifaces::cIGZOStream *>(stream.Get()));
    }
    return result;
}

} // namespace

// 0xcb5bb0: a new game tip for the tip type, counted while it is asked for `riid` (its +0 face's slots 1, 0, 2); for
// another type a null out and false.
bool cTSGameTipResourceFactory::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    if (type != cTSGameTip::kType) {
        *out = nullptr;
        return false;
    }
    // ORIGINAL-BUG: when the allocation fails the AddRef is skipped but QueryInterface is still called on the null tip.
    cIGZPersistResource *tip = new (std::nothrow) cTSGameTip;
    if (tip) tip->AddRef();
    const bool result = tip->QueryInterface(riid, out);
    if (tip) tip->Release();
    return result;
}

// 0xcb6c20
bool cTSGameTipResourceFactory::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return Transfer(true, resource, record);
}

// 0xcb6cf0
bool cTSGameTipResourceFactory::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return Transfer(false, resource, record);
}
