// nRZSTD::cNotificationHelp1: see cNotificationHelp1.h. Built for speed, as the game's (matchcheck: /O2).
#include "rz/cNotificationHelp1.h"

#include "gz/cGZMessageServer.h" // cIGZMessageServer
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef

namespace nRZSTD {
namespace {

using Each = bool (cIGZMessageServer::*)(cIGZMessageTarget *, uint32_t);

// A counted face of `holder` (the original's RZAutoRef copy: AddRef, QueryInterface, Release), or null.
template <class T> __forceinline T *FaceOf(cIGZUnknown *holder, uint32_t iid)
{
    void *face = nullptr;
    if (holder) {
        holder->AddRef();
        holder->QueryInterface(iid, &face);
        holder->Release();
    }
    return static_cast<T *>(face);
}

__forceinline bool ForEachId(const std::set<uint32_t> &ids, cIGZUnknown *server, cIGZUnknown *target, Each each)
{
    ScopedRef held{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(cGZMessageServer::kServiceId, cIGZMessageServer::kIid, &held.mObject);
    auto *const servers = FaceOf<cIGZMessageServer>(server ? server : static_cast<cIGZUnknown *>(held.mObject),
                                                    cIGZMessageServer::kIid);
    bool done = false;
    if (servers) {
        auto *const targets = FaceOf<cIGZMessageTarget>(target, cIGZMessageTarget::kIid);
        if (targets) {
            for (const uint32_t id : ids) (servers->*each)(targets, id);
            done = true;
            targets->Release();
        }
        servers->Release();
    }
    held.ReleaseObject();
    return done;
}

} // namespace

cNotificationHelp1::cNotificationHelp1() = default;

cNotificationHelp1::~cNotificationHelp1() = default;

bool cNotificationHelp1::AddNotifications(cIGZUnknown *server, cIGZUnknown *target)
{
    return ForEachId(mIds, server, target, &cIGZMessageServer::AddNotification);
}

bool cNotificationHelp1::RemoveNotifications(cIGZUnknown *server, cIGZUnknown *target)
{
    return ForEachId(mIds, server, target, &cIGZMessageServer::RemoveNotification);
}

bool __fastcall cNotificationHelp1Adapters::AddNotifications(cNotificationHelp1 *help, void *, cIGZUnknown *server, cIGZUnknown *target)
{
    [[msvc::forceinline_calls]] return help->cNotificationHelp1::AddNotifications(server, target);
}

bool __fastcall cNotificationHelp1Adapters::RemoveNotifications(cNotificationHelp1 *help, void *, cIGZUnknown *server, cIGZUnknown *target)
{
    [[msvc::forceinline_calls]] return help->cNotificationHelp1::RemoveNotifications(server, target);
}

} // namespace nRZSTD
