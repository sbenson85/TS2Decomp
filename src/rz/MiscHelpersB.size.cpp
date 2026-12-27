#include "rz/MiscHelpersB.h"

#include "game/owned.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZFrameWork.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"

namespace {

// Identifiers for 0x1c02bf, the message server (the first parameter is the last one pushed).
constexpr uint32_t kHolderFirstId = cGZMessageServer2::kServiceId;
constexpr uint32_t kHolderSecondId = cIGZMessageServer2::kIid;

// Identifiers for 0x9c5baa (0x20dbb3 pushes 0x22c2eb1f first, so 0xc2c2eb0f is the first parameter).
constexpr uint32_t kCachedFirstId = 0xc2c2eb0f;
constexpr uint32_t kCachedSecondId = 0x22c2eb1f;


// Asks the framework for a system service (GetSystemService), with the output in *out. *out is cleared first (the
// original clears its holder before asking; when there is no framework it stays null).
void QueryService(void **out, uint32_t first, uint32_t second)
{
    *out = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(first, second, out);
}

} // namespace

ServiceHolder *ServiceHolder::QueryFromService()
{
    QueryService(&mObject, kHolderFirstId, kHolderSecondId);
    return this;
}

void MessageIdSet::RemoveNotifications(cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    if (target == nullptr) return;
    if (server == nullptr) {
        // The holder is a temporary released right after the query, as the original does through
        // 0x1466e0 (try/catch(...), C++ exceptions swallowed).
        ServiceHolder holder{nullptr};
        holder.QueryFromService();
        server = static_cast<cIGZMessageServer2 *>(holder.mObject);
        ReleaseHeldObject(holder.mObject);
        if (server == nullptr) return;
    }
    // The iteration is the library's own (_Tree_unchecked_const_iterator::operator++), so the walk
    // is the same as the original's: begin() is the head's left link, end() is the head.
    for (uint32_t id : *this) server->RemoveNotification(target, id);
}

void *GetCachedServiceObjectB()
{
    void *&cache = ts2_rva_10f51b0;
    if (cache == nullptr) {
        ScopedRef held{nullptr};
        QueryService(&held.mObject, kCachedFirstId, kCachedSecondId);
        cache = held.mObject;
        held.ReleaseObject();
    }
    return cache;
}
