// What the kissing points' dialogs share (src/ui/cTSKissingPointsParts.h). Built /O1 as the game's.
#include "ui/cTSKissingPointsParts.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/NeighborhoodDialogParts.h" // TableText
#include "ui/cTSMainToolbar.h"

namespace kissing_points {

cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id) { return As<cIGZWin>(window->GetChildWindowFromIDRecursive(id)); }

cRZAutoRefCount<cITSTradeableRewardsService> Rewards()
{
    using Service = cTSTradeableRewardsService;
    return cRZAutoRefCount<cITSTradeableRewardsService>(
        CachedService<cITSTradeableRewardsService, ts2_rva_10faf90, Service::kServiceId, Service::kIid>());
}

bool __stdcall ShowMessage(uint32_t bodyTable, uint32_t bodyEntry, uint32_t bodyGroup, uint32_t titleTable,
                           uint32_t titleEntry, uint32_t titleGroup)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar) return false;
    const nhood_ui::TableText title(static_cast<uint16_t>(titleTable), static_cast<uint16_t>(titleEntry), titleGroup);
    const nhood_ui::TableText body(static_cast<uint16_t>(bodyTable), static_cast<uint16_t>(bodyEntry), bodyGroup);
    toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, nullptr);
    return true;
}

} // namespace kissing_points
