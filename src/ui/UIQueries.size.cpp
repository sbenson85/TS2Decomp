// The user interface's small queries (src/ui/UIQueries.h).
#include "ui/UIQueries.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cGZAllocatorService.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"

#include <vector>

bool __cdecl GetWindowFlagProperty(ifaces::cIGZWin *window, uint32_t id, bool *value)
{
    if (!window) return false;
    cRZAutoRefCount<ifaces::cIGZVariant> property;
    if (!window->GetProperty(id, property.AsPPVoid())) return false;
    uint8_t flag;
    if (!property->GetValBool(&flag)) return false;
    *value = flag != 0;
    return true;
}

bool __cdecl GetWindowKeyProperty(ifaces::cIGZWin *window, uint32_t id, cGZPersistResourceKey *key)
{
    if (!window) return false;
    cRZAutoRefCount<ifaces::cIGZVariant> property;
    if (!window->GetProperty(id, property.AsPPVoid())) return false;
    uint32_t size = sizeof *key;
    if (property->GetCount() != size) return false;
    property->GetValVoid(key, &size);
    return true;
}

cITSObject *__cdecl FindGlobalSimulationObject()
{
    constexpr uint32_t kIsGlobalSimulationObject = 0x2a;
    using Objects = std::vector<cITSObject *, GZServiceAllocator<cITSObject *>>;
    const auto &objects = *static_cast<const Objects *>(TSGlobals()->GetObjectTable()->GetAllObjectsVector());
    for (cITSObject *const object : objects) {
        if (object && object->GetAttributeTable() &&
            object->GetAttributeTable()->GetField(kIsGlobalSimulationObject) == 1)
            return object;
    }
    return nullptr;
}
