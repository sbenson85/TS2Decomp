// The booking of a vacation (src/ts/VacationBooking.h).
#include "ts/VacationBooking.h"

#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"

uint16_t __cdecl BookedVacationDays()
{
    constexpr int16_t kCategory = 2; // UNKNOWN: what else has it; 0x54af60 tells a booking by the first property below
    constexpr int16_t kKindProperty = 1, kDaysProperty = 2;
    constexpr uint16_t kBooking = 1; // of kKindProperty
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighborhood) return 0;
    auto *const game = static_cast<cITSGameStateController *>(GetGameStateController());
    auto *const inventory = As<cITSInventory>(neighborhood->GetLotInventory(game ? game->GetCurrentLotNumber() : 0));
    if (!inventory) return 0;
    const auto end = inventory->TokensEnd();
    for (auto entry = inventory->TokensBegin(); entry != end; ++entry) {
        cITSInventoryToken *const token = entry->Get();
        if (token && token->GetCategory() == kCategory && token->GetProperty(kKindProperty) == kBooking)
            return token->GetProperty(kDaysProperty);
    }
    return 0;
}
