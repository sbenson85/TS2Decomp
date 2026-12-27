// The questions about Sims that the user interface's cheats ask (ToolbarCheats.h); others in the game ask two of them, too.
#include "game/vtable.h" // As
#include "gz/cGZPersistResourceManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/ToolbarCheats.h"

cITSPerson *__cdecl toolbarcheats::FindPersonByName(const char *name)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const objects = globals ? As<cIEdithObjectModule>(globals->GetObjectTable()) : nullptr;
    if (!objects) return nullptr;
    const auto *const persons = objects->GetPersons();
    for (auto *const *entry = persons->mBegin; entry != persons->mEnd; ++entry) {
        auto *const person = As<cITSPerson>(*entry);
        if (!person) continue;
        cRZString personName;
        GetPersonName(person, &personName);
        if (personName.IsEqual(name, false)) return person;
    }
    return nullptr;
}

bool __cdecl toolbarcheats::GetPersonName(cITSPerson *person, cIGZString *name)
{
    cITSObjectSelector *const definition = person ? person->GetSimObject()->GetObjectInfo() : nullptr;
    return definition && definition->CopyCatalogName(name);
}

bool __cdecl toolbarcheats::IsWorkOutfitKey(const cGZPersistResourceKey *key)
{
    constexpr uint32_t kOutfitType = 0xac598eac;
    constexpr uint32_t kWorkOutfit = 0xb0858c5f; // where a key has its resource part
    return key->type == kOutfitType && key->resource == kWorkOutfit;
}
