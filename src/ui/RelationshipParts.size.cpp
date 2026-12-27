// The relationship panel's shared functions (src/ui/RelationshipParts.h). Built /O1 as the game's.
#include "ui/RelationshipParts.h"

#include "rz/Singleton_20ddfb.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"

namespace relationship_ui {

cITSPerson *__cdecl SelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return nullptr;
    cITSUIBridge *const bridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    return bridge ? bridge->GetSelectedPerson() : nullptr;
}

int32_t __cdecl SelectedSpecies()
{
    cITSPerson *const person = SelectedPerson();
    return person ? static_cast<int16_t>(person->GetPersonData(kSpeciesData, 1)) : kNoSpecies;
}

} // namespace relationship_ui
