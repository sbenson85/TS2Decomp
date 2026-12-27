// Objects made for another one (src/ts/OwnedObjects.h). Built for size, as the original is.
#include "ts/OwnedObjects.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "ts/cITSGlobals.h"
#include "world/WorldService.h"

namespace objecttool {

// 0x7979df
void __cdecl CreateOwnedObject(uint32_t guid, ifaces::cTSObject *owner, const nTSWorld::WorldPoint *position)
{
    if (!owner) return;
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world || !world->IsInWorldPoint(position)) return;

    void *const definition = TSGlobals()->GetObjectDefTable()->FindRecord(guid);
    if (!definition) return;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const int16_t id = objects->CreateObject(definition, 0, 0, 0);
    auto *const object = static_cast<ifaces::cTSObject *>(objects->FindObject(id));
    if (!object) return;

    object->NoteWorldPosition(&position->x, 0.0f);
    uint16_t arguments[4] = {owner->GetObjectId(), 0, 0, 0};
    object->RunTreeByName(object->GetTreeOwner(), static_cast<uint16_t>(id), const_cast<char *>(ts2_rva_10ded58), arguments,
                          0, 0, 0);
}

} // namespace objecttool
