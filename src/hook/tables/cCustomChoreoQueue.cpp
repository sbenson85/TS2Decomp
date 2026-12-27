#include "hook/hooks.h"
#include "sg/cCustomChoreoQueue.h"

namespace {

using nTSSG::cCustomChoreoQueue;
using nTSSG::cCustomChoreoQueueAdapters;

#define CCQ_ADAPTER(name) reinterpret_cast<void *>(&cCustomChoreoQueueAdapters::name)

// nTSSG::cCustomChoreoQueue (lane 261125f). The constructor is the compiler's (named by /alternatename in
// src/sg/cCustomChoreoQueue.cpp). The face bodies run after the image's vtordisp thunks (this = the cICustomChoreoQueue
// face, +0x164), the referent's QueryInterface with this = +0xc. ClearKeys 0x2bbd90 (8 bytes: the face moved to the
// vector, then the vector's clear) is listed in db/missed-functions.jsonl. Unhooked: KeyCount 0x2bbcb0 (folded with
// cChoreoHandlerLoco's body) and the thunks.
const HookSpec kHooks[] = {
    {"cCustomChoreoQueue_Construct", 0x2bb520, 32, 0x0703de5e,
     const_cast<uint8_t *>(&nTSSG::TS_cCustomChoreoQueue_Constructor)},
    {"cCustomChoreoQueue_Destruct", 0x2bb640, 32, 0xfa936fdb, CCQ_ADAPTER(Destruct)},
    {"cCustomChoreoQueue_DeletingDestructor", 0x2bb6d0, 32, 0xc86c8cfa, CCQ_ADAPTER(DeletingDestructor)},
    {"cCustomChoreoQueue_Create", 0x2bbaa0, 32, 0x5b30bdce, reinterpret_cast<void *>(&cCustomChoreoQueue::Create)},
    {"cCustomChoreoQueue_ClassId", 0x2bbb20, 6, 0x3d2bab78, reinterpret_cast<void *>(&cCustomChoreoQueue::ClassId)},
    {"cCustomChoreoQueue_QueryInterface", 0x2bbd00, 32, 0x20e6432e, CCQ_ADAPTER(QueryInterface)},
    {"cCustomChoreoQueue_PushKey", 0x2bb920, 32, 0x12f579cf, CCQ_ADAPTER(PushKey)},
    {"cCustomChoreoQueue_PushKeys", 0x2bb9b0, 32, 0xf6f4f864, CCQ_ADAPTER(PushKeys)},
    {"cCustomChoreoQueue_PopKey", 0x2bb820, 32, 0x0ec901fe, CCQ_ADAPTER(PopKey)},
    {"cCustomChoreoQueue_ClearKeys", 0x2bbd90, 8, 0x38423ef4, CCQ_ADAPTER(ClearKeys)},
};

#undef CCQ_ADAPTER

REGISTER_HOOKS(kHooks);

} // namespace
