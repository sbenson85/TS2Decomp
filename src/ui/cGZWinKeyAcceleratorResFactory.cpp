#include "ui/cGZWinKeyAcceleratorResFactory.h"

#include "game/vtable.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "ui/cRZWinKeyAcceleratorRes.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinKeyAcceleratorResFactory_vftable=??_7cGZWinKeyAcceleratorResFactory@@6B@")

namespace {

cRZWinKeyAcceleratorRes *AcceleratorTable(cIGZUnknown *resource)
{
    return cRZWinKeyAcceleratorRes::FromResource(static_cast<cGZPersistResource *>(resource));
}

} // namespace

cGZWinKeyAcceleratorResFactory::~cGZWinKeyAcceleratorResFactory() = default;

cGZWinKeyAcceleratorResFactory *__cdecl cGZWinKeyAcceleratorResFactory::Create()
{
    return new cGZWinKeyAcceleratorResFactory;
}

bool cGZWinKeyAcceleratorResFactory::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    if (type != kResourceType) {
        *out = nullptr;
        return false;
    }
    // ORIGINAL-BUG: a resource that does not answer riid is not released (0x9bd3c0).
    return (new cRZWinKeyAcceleratorRes)->QueryInterface(riid, out);
}

bool cGZWinKeyAcceleratorResFactory::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return AcceleratorTable(resource)->Read(As<cIGZPersistDBSerialRecord>(record));
}

bool cGZWinKeyAcceleratorResFactory::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    return AcceleratorTable(resource)->Write(As<cIGZPersistDBSerialRecord>(record));
}
