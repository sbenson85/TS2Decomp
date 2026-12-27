#pragma once
#include <cstdint>
#include <set>

class cIGZMessageServer2;
class cIGZMessageTarget2;

// The set of message ids an object listens to. The owners keep one (mMessageIds and kin) and subscribe their
// message face for every id on Init and unsubscribe on Shutdown. A plain std::set<uint32_t> with the two walks.
class MessageIdSet : public std::set<uint32_t> {
public:
    // 0x1c0458 (__thiscall, ret 8): when server is null it gets the message server from the service
    // (ServiceHolder::QueryFromService, released through 0x1466e0 right after) without a null check after that.
    // For each id, in ascending order, it calls the server's AddNotification (slot 5) as (target, id).
    // The set is not changed. ORIGINAL-BUG: with no service object and a non-empty set, the walk
    // calls through a null pointer; see the note in UtilitiesC.size.cpp.
    void AddNotifications(cIGZMessageTarget2 *target, cIGZMessageServer2 *server);

    // 0x1c081e (__thiscall, ret 8): does nothing when target is null. Otherwise, when server is null, it gets the
    // message server from the service (ServiceHolder::QueryFromService with the holder released through 0x1466e0
    // right after) and does nothing when that is null too. For each id, in ascending order, it calls the
    // server's RemoveNotification (slot 6) as (target, id). The set is not changed.
    void RemoveNotifications(cIGZMessageTarget2 *target, cIGZMessageServer2 *server);
};

static_assert(sizeof(MessageIdSet) == sizeof(std::set<uint32_t>), "MessageIdSet layout");
