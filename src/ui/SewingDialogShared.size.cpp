// What the sewing machine's dialogs share (src/ui/SewingDialogShared.h). Built /O1 as the game's.
#include "ui/SewingDialogShared.h"

#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimulator.h"

namespace sewing {

void CreateOutfit(cRZAutoRefCount<clothing::Outfit> &outfit)
{
    GZCOM()->GetClassObject(clothing::kOutfitTypeId, clothing::kOutfitIid, outfit.AsPPVoid());
}

void StoreSkinKey(cTSObject *target, const clothing::Key &key)
{
    uint32_t argument = 2;
    for (const uint32_t word : {key.instance, key.group, key.type}) {
        target->SetArgument(argument++, word >> 16);
        target->SetArgument(argument++, word & 0xffff);
    }
}

int32_t FamilyFunds()
{
    cITSGlobals *globals = TSGlobals();
    auto *simulator = globals != nullptr ? static_cast<cITSSimulator *>(globals->GetSimulator()) : nullptr;
    return simulator != nullptr ? simulator->GetFamilyFunds() : 0;
}

} // namespace sewing
