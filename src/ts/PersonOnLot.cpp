#include "ts/PersonOnLot.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"

namespace {

constexpr uint32_t kDataSupernatural = 0x54;
constexpr uint16_t kWitchBit = 1 << 10;

} // namespace

ifaces::cITSPerson *__cdecl FindPersonOnLot(int32_t neighborId)
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals ? globals->GetNeighborManager() : nullptr;
    ifaces::cITSNeighbor *const neighbor = neighbors ? neighbors->GetNeighbor(neighborId, 1) : nullptr;
    if (neighbor == nullptr) return nullptr;
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    return objects ? As<ifaces::cITSPerson>(objects->FindObjectByHandle(neighbor->GetPersonDataId())) : nullptr;
}

bool __cdecl IsWitch(ifaces::cITSPerson *person)
{
    return person != nullptr && (person->GetPersonData(kDataSupernatural, 1) & kWitchBit) != 0;
}
