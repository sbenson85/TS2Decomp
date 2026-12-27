#include "hook/hooks.h"
#include "ts/NeighborQueries.h"

namespace {

const HookSpec kHooks[] = {
    {"FamilyOfNeighbor", 0x54a5e0, 32, 0xa7e6c90d, reinterpret_cast<void *>(&FamilyOfNeighbor)},
    {"NeighborOfPerson", 0x54a950, 32, 0x51823c0d, reinterpret_cast<void *>(&NeighborOfPerson)},
    {"NeighborExtraMembers", 0x54aa00, 32, 0x229b8367, reinterpret_cast<void *>(&NeighborExtraMembers)},
    {"PersonDataOf", 0x54aad0, 24, 0x1643563d, reinterpret_cast<void *>(&PersonDataOf)},
    {"PersonAttribute", 0x54ab60, 32, 0x47e2cb78, reinterpret_cast<void *>(&PersonAttribute)},
    {"PersonOfNeighbor", 0x54ac40, 32, 0x454e7b97, reinterpret_cast<void *>(&PersonOfNeighbor)},
    {"SecondaryAspirationOfNeighbor", 0x54ad00, 32, 0xf52673c7, // eax-width: the one caller, 0x7b7073, uses only ax
     reinterpret_cast<void *>(&SecondaryAspirationOfNeighbor)},
    {"IsBigfoot", 0x54b0b0, 27, 0x865559f5, reinterpret_cast<void *>(&IsBigfoot)},
    {"IsBigfootNeighbor", 0x54b050, 32, 0x7d7af0ef, reinterpret_cast<void *>(&IsBigfootNeighbor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
