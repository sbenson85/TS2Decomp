#include "ui/NeighborLookup.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"

namespace {

ifaces::cITSNeighborManager *NeighborManager()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetNeighborManager() : nullptr;
}

} // namespace

cITSNeighbor *__cdecl NeighborOfPersonData(uint32_t personDataId)
{
    ifaces::cITSNeighborManager *const neighbors = NeighborManager();
    return neighbors ? As<cITSNeighbor>(neighbors->FindNeighborByKey(personDataId)) : nullptr;
}

ifaces::cTSObject *__cdecl SimObjectOfPersonData(uint32_t personDataId)
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    return objects ? static_cast<ifaces::cTSObject *>(objects->FindObjectByHandle(personDataId)) : nullptr;
}

cITSNeighbor *__cdecl NeighborById(int32_t neighborId)
{
    ifaces::cITSNeighborManager *const neighbors = NeighborManager();
    return neighbors ? As<cITSNeighbor>(neighbors->GetNeighbor(neighborId, 1)) : nullptr;
}
