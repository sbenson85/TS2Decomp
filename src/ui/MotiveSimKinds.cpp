// Which Sims have motives of their own (src/ui/MotiveSimKinds.h).
#include "ui/MotiveSimKinds.h"

#include "app/AppInit.h"
#include "game/vtable.h" // As
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"

namespace {

// The bits of the option mask: the products that are installed.
constexpr uint32_t kOpenForBusinessBit = 1u << 3;
constexpr uint32_t kApartmentLifeBit = 1u << 16;

constexpr uint32_t kMarkerField = 0xcb; // of the object definition
constexpr auto kServoMarker = static_cast<int32_t>(0xd07b9ce9);

constexpr uint32_t kCatBody = 8;
constexpr uint32_t kBreedData = 0x9b;
constexpr int16_t kFamiliarBreed = 0x42;

} // namespace

bool __cdecl IsServo(cITSPerson *person)
{
    if (!person) return false;
    if (person->GetSimObject()->GetAttributeTable()->GetField(kMarkerField) != kServoMarker) return false;
    return (appinit::GetOptionMask() & kOpenForBusinessBit) != 0;
}

bool __cdecl IsServoNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return false;
    auto *const selector = As<ifaces::cITSObjectSelector>(neighbor->GetPersonData());
    if (!selector || selector->GetDefinition()->GetField(kMarkerField) != kServoMarker) return false;
    return (appinit::GetOptionMask() & kOpenForBusinessBit) != 0;
}

bool __cdecl IsFamiliar(cITSPerson *person)
{
    if (!person || (person->BodyKind() & kCatBody) == 0) return false;
    if (static_cast<int16_t>(person->GetPersonData(kBreedData, 1)) != kFamiliarBreed) return false;
    return (appinit::GetOptionMask() & kApartmentLifeBit) != 0;
}

bool __cdecl IsFamiliarNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return false;
    ifaces::GscObjectTable *const people = TSGlobals()->GetObjectTable();
    if (auto *const person = As<cITSPerson>(people->FindObjectByHandle(neighbor->GetPersonDataId()))) {
        return IsFamiliar(person);
    }
    if ((neighbor->GetSpeciesMask() & kCatBody) == 0) return false;
    if (static_cast<int16_t>(neighbor->GetAttribute(kBreedData)) != kFamiliarBreed) return false;
    return (appinit::GetOptionMask() & kApartmentLifeBit) != 0;
}
