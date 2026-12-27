#include "ts/NeighborQueries.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/CountedRef.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"

namespace {
constexpr int32_t kFamilyAttribute = 0x3d;        // a neighbour's attribute: the id of its family
constexpr uint32_t kExtraMembersToken = 0xed4cb1a4; // the inventory token that counts for a family's size
constexpr int32_t kExtraMembersProperty = 3;      // its property with the number
constexpr uint32_t kSecondaryAspirationToken = 0x53d08989;
constexpr int16_t kNoSecondaryAspiration = -1;
constexpr uint32_t kMonsterFlags = 0x54;           // person data, and a neighbour's attribute
constexpr uint16_t kBigfoot = 0x200;

// Attributes and token properties are 16-bit words the game reads as signed numbers.
uint32_t SignExtend(uint16_t word) { return static_cast<uint32_t>(static_cast<int16_t>(word)); }

// An inventory's token iterators. The inventory fills in the iterator it is given and answers that iterator's address,
// which the generated interface can only type as void *: these two read it.
using TokenIterator = ifaces::cITSInventoryToken **;

TokenIterator FindFirstToken(ifaces::cITSInventory *inventory, uint32_t guid)
{
    TokenIterator found;
    return *static_cast<TokenIterator *>(inventory->FindToken(&found, guid, 0, 0, 0xffffffff, 0, 0));
}

TokenIterator EndOfTokens(ifaces::cITSInventory *inventory)
{
    TokenIterator end;
    return *static_cast<TokenIterator *>(inventory->TokensEnd(&end));
}
} // namespace

cITSFamily *__cdecl FamilyOfNeighbor(uint32_t neighborId)
{
    cITSGlobals *globals = TSGlobals();
    if (!globals) return nullptr;
    ifaces::cITSNeighborManager *neighbors = globals->GetNeighborManager();
    if (!neighbors) return nullptr;
    auto *neighbor = As<cITSNeighbor>(neighbors->GetNeighbor(neighborId, 1));
    if (!neighbor) return nullptr;
    ifaces::cITSFamilyManager *families = globals->GetFamilyManager();
    if (!families) return nullptr;
    return As<cITSFamily>(families->GetFamily(SignExtend(neighbor->GetAttribute(kFamilyAttribute))));
}

cITSNeighbor *__cdecl NeighborOfPerson(ifaces::cITSPerson *person)
{
    if (!person) return nullptr;
    const uint32_t id = SignExtend(person->GetSimRow());
    cITSGlobals *globals = TSGlobals();
    if (!globals) return nullptr;
    ifaces::cITSNeighborManager *neighbors = globals->GetNeighborManager();
    return neighbors ? As<cITSNeighbor>(neighbors->GetNeighbor(id, 1)) : nullptr;
}

uint32_t __cdecl NeighborExtraMembers(uint32_t personDataId)
{
    ifaces::cITSNeighborManager *neighbors = TSGlobals()->GetNeighborManager();
    cITSNeighborhood *neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighbors || !neighborhood) return 0;
    auto *neighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(personDataId));
    if (!neighbor) return 0;
    ifaces::cITSInventory *inventory = neighborhood->GetSimInventory(neighbor->GetId());
    if (!inventory) return 0;
    const TokenIterator token = FindFirstToken(inventory, kExtraMembersToken);
    if (token == EndOfTokens(inventory) || !*token) return 0;
    ifaces::cITSInventoryToken *const extra = *token;
    if (static_cast<uint16_t>(extra->GetPropertyCount()) <= kExtraMembersProperty) return 0;
    return SignExtend(extra->GetProperty(kExtraMembersProperty));
}

ifaces::cITSObjectSelector *__cdecl PersonDataOf(uint32_t personDataId)
{
    return As<ifaces::cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(personDataId));
}

uint32_t __cdecl PersonAttribute(uint32_t personDataId, uint32_t field)
{
    cITSGlobals *globals = TSGlobals();
    const fx::CountedRef person(As<ifaces::cITSPerson>(globals->GetObjectTable()->FindObjectByHandle(personDataId)));
    if (person.Get()) return SignExtend(person->GetPersonData(field, 1));
    const fx::CountedRef neighbor(As<cITSNeighbor>(globals->GetNeighborManager()->FindNeighborByKey(personDataId)));
    return neighbor.Get() ? SignExtend(neighbor->GetAttribute(field)) : 0;
}

ifaces::cITSPerson *__cdecl PersonOfNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return nullptr;
    const uint32_t handle = neighbor->GetPersonDataId();
    cITSGlobals *globals = TSGlobals();
    if (!globals) return nullptr;
    ifaces::GscObjectTable *people = globals->GetObjectTable();
    return people ? As<ifaces::cITSPerson>(people->FindObjectByHandle(handle)) : nullptr;
}

int16_t __cdecl SecondaryAspirationOfNeighbor(cITSNeighbor *neighbor)
{
    ifaces::cITSInventory *const inventory = TSGlobals()->GetNeighborhood()->GetSimInventory(neighbor->GetId());
    const TokenIterator found = FindFirstToken(inventory, kSecondaryAspirationToken);
    if (found == EndOfTokens(inventory)) return kNoSecondaryAspiration;
    const fx::CountedRef token(As<cITSInventoryToken>(*found));
    return static_cast<int16_t>(token->GetProperty(0));
}

bool __cdecl IsBigfoot(ifaces::cITSPerson *person)
{
    return person && (person->GetPersonData(kMonsterFlags, 1) & kBigfoot) != 0;
}

bool __cdecl IsBigfootNeighbor(cITSNeighbor *neighbor)
{
    if (!neighbor) return false;
    ifaces::GscObjectTable *const people = TSGlobals()->GetObjectTable();
    auto *const person = As<ifaces::cITSPerson>(people->FindObjectByHandle(neighbor->GetPersonDataId()));
    if (person) return IsBigfoot(person);
    return (neighbor->GetAttribute(kMonsterFlags) & kBigfoot) != 0;
}
