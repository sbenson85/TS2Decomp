#pragma once
// nRZSTD::cNotificationHelp1 : a set of message ids a class registers with the message
// server in one call (game vtable 0xde21d8, 2 slots). The original derives it from a cNotificationHelp (vtable
// 0xde21cc, built by 0x6225c9); that base is the original's, ours does not model it. 25 classes
// build one inline as a member in the game image (its vtable stored by the game's own code), so the two slot bodies
// are also hooked at their RVAs (cNotificationHelp1Adapters). Ours is a real class: the compiler lays the vtable.
// 0xc bytes: the vtable, then a std::set<uint32_t> (MSVC: the head node at +4, the size at +8).
#include <cstddef>
#include <cstdint>
#include <set>

class cIGZUnknown;

namespace nRZSTD {

class cNotificationHelp1 {
public:
    static constexpr uint32_t kVTable = 0xde21d8; // the game's
    static constexpr uint32_t kSize = 0xc;

    cNotificationHelp1();
    ~cNotificationHelp1(); // not virtual: the table has the two slots only
    cNotificationHelp1(const cNotificationHelp1 &) = delete;
    cNotificationHelp1 &operator=(const cNotificationHelp1 &) = delete;

    // 0xb6d960 (slot 0, ret 8): every id in the set added for `target` (its cIGZMessageTarget face) on `server` (its
    // cIGZMessageServer face; null: the framework's message server, service 0x64063387), in the set's order. False,
    // nothing added, when either face is missing.
    virtual bool AddNotifications(cIGZUnknown *server, cIGZUnknown *target);
    // 0xb6e070 (slot 1, ret 8): the same, removing.
    virtual bool RemoveNotifications(cIGZUnknown *server, cIGZUnknown *target);

    std::set<uint32_t> mIds; // +4
};
static_assert(sizeof(cNotificationHelp1) == cNotificationHelp1::kSize, "cNotificationHelp1 size");
static_assert(offsetof(cNotificationHelp1, mIds) == 4, "cNotificationHelp1 layout");

// The hook-ABI forwarders (__thiscall as __fastcall), for the objects the game builds with its own vtable.
struct cNotificationHelp1Adapters {
    static bool __fastcall AddNotifications(cNotificationHelp1 *help, void *edx, cIGZUnknown *server, cIGZUnknown *target);    // 0xb6d960
    static bool __fastcall RemoveNotifications(cNotificationHelp1 *help, void *edx, cIGZUnknown *server, cIGZUnknown *target); // 0xb6e070
};

} // namespace nRZSTD
