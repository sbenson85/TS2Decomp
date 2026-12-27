#include "gz/cGZMessageQueueManager2.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZMessageQueueManager2_Construct", 0xc66b38, 32, 0x6ca5c8ac,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::Construct)},
    {"cGZMessageQueueManager2_ConstructLock", 0xc66c16, 30, 0x616b0761,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::ConstructLock)},
    {"cGZMessageQueueManager2_Destruct", 0xc66cb3, 32, 0x45e64af2,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::Destruct)},
    {"cGZMessageQueueManager2_DeletingDestructor", 0xc66e78, 31, 0x6d6899ac,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::DeletingDestructor)},
    {"cGZMessageQueueManager2_CreateMessageQueue", 0xc66ff9, 32, 0x570dd09c,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::CreateMessageQueue)},
    {"cGZMessageQueueManager2_AddMessageQueue", 0xc6709f, 32, 0xa86abaaa,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::AddMessageQueue)},
    {"cGZMessageQueueManager2_GetMessageQueue", 0xc67604, 32, 0xae5026ee,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::GetMessageQueue)},
    {"cGZMessageQueueManager2_QueryInterface", 0xc67ad0, 32, 0x43845591,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::QueryInterface)},
    {"cGZMessageQueueManager2_RemoveAllMessageQueues", 0xc67c32, 32, 0xc399306f,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::RemoveAllMessageQueues)},
    {"cGZMessageQueueManager2_RemoveMessageQueueById", 0xc67eb1, 32, 0x00778878,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::RemoveMessageQueueById)},
    {"cGZMessageQueueManager2_RemoveMessageQueue", 0xc67efe, 32, 0x593b48e3,
     reinterpret_cast<void *>(&cGZMessageQueueManager2Adapters::RemoveMessageQueue)},
    {"cGZMessageQueueManager2_Create", 0xc673ad, 32, 0xe0cb4d72, reinterpret_cast<void *>(&cGZMessageQueueManager2::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
