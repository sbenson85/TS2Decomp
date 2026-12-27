#include "simantics/cEdithMTObject.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cTSObject.h"

cIEdithMTObject *cEdithMTObject::GetHost()
{
    return mHost ? mHost : static_cast<cIEdithMTObject *>(this);
}

bool cEdithMTObject::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIidEdithMTObjectFace) {
        *out = static_cast<cIEdithMTObject *>(this);
        As<cIGZUnknown>(this)->AddRef();
        return true;
    }
    if (iid == kIidSerializable || iid == kIidEdithMTObject) {
        *out = this;
        As<cIGZUnknown>(this)->AddRef();
        return true;
    }
    return cTSObject::QueryInterface(iid, out);
}

uint32_t cEdithMTObject::UnidentifiedSlot232(uint32_t links)
{
    auto *const self = As<ifaces::cTSObject>(this);
    cIEdithMTObject *const lead = GetHost();
    ifaces::cTSObject *const whole =
        lead != static_cast<cIEdithMTObject *>(this) ? As<ifaces::cTSObject>(lead->GetPart()) : self;
    return whole->UnidentifiedSlot349(links, self->GetObjectId());
}
