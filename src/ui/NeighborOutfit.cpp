// 0x54a990, 0x54af30 (1.18.0.187).
#include "ui/NeighborOutfit.h"

#include "cas/cTSSimOutfitData.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPersistSystem.h"

namespace {
constexpr uint32_t kOutfitType = 0xac598eac;
constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kPersonModelIid = 0x1a34f3f4;
} // namespace

bool __cdecl OutfitOfNeighbor(cITSNeighbor *neighbor, void **out)
{
    if (!neighbor) return false;
    auto *const personData = static_cast<ifaces::cITSObjectSelector *>(neighbor->GetPersonData());
    if (!personData) return false;
    auto *const file = static_cast<ifaces::NbrOwnerInfo *>(personData->GetSourceFileRef());
    if (!file) return false;
    const cGZPersistResourceKey key{kOutfitType, file->GetValue(), 1, 0};
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return static_cast<uint8_t>(persist->GetResource(&key.type, nTSCASCore::cITSSimOutfitData::kInterfaceId, out, 0, 0)) != 0;
}

bool __cdecl ModelOfPerson(ifaces::cITSPerson *person, void **out)
{
    if (!person || !out) return false;
    return person->GetPersonObject()->FindModelInterface(kPersonModelClass, kPersonModelIid, out);
}
