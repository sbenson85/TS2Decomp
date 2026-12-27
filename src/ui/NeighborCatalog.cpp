// The neighbour's name and a pet's value (src/ui/NeighborCatalog.h).
#include "ui/NeighborCatalog.h"

#include "game/vtable.h" // As
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"

namespace {

cITSObjectSelector *DefinitionOf(cITSNeighbor *neighbor)
{
    return neighbor ? static_cast<cITSObjectSelector *>(neighbor->GetPersonData()) : nullptr;
}

} // namespace

bool __cdecl GetNeighborName(cITSNeighbor *neighbor, cIGZString *name)
{
    cITSObjectSelector *const definition = DefinitionOf(neighbor);
    return definition && definition->CopyCatalogName(name);
}

bool __cdecl SetNeighborName(cITSNeighbor *neighbor, const cIGZString *name)
{
    cITSObjectSelector *const definition = DefinitionOf(neighbor);
    auto *const texts = definition ? As<cITSCatalogResource>(definition->GetCatalogResource()) : nullptr;
    return texts && texts->SetName(name);
}

int32_t __cdecl GetPetValue(cITSNeighbor *neighbor)
{
    constexpr uint32_t kGlobalSimObject = 0x2a; // the definition's field
    constexpr int32_t kOnLots = 1;

    if (!neighbor) return 0;
    auto *const module = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable());
    const auto &objects = *static_cast<const RefPtrVector *>(module->GetAllObjectsVector());
    for (void *const *entry = objects.mFirst; entry != objects.mLast; ++entry) {
        auto *const object = static_cast<cITSObject *>(*entry);
        if (!object || !object->GetAttributeTable()) continue;
        if (object->GetAttributeTable()->GetField(kGlobalSimObject) != kOnLots) continue;

        uint16_t arguments[4] = {neighbor->GetId2(), 0, 0, 0};
        if (!object->RunTreeByName(reinterpret_cast<ifaces::TreeOwner *>(object->GetTreeOwner()), object->GetObjectId(),
                                   "Pet - Calculate Value (in Temp 0)", arguments, 0, 0, 0)) {
            return 0;
        }
        return object->GetArgument(0);
    }
    return 0;
}
