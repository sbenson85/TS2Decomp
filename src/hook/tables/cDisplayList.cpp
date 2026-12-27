#include "hook/hooks.h"
#include "sg/cFrameCache.h"
#include "sg/cDisplayList.h"

namespace {

using nGZSceneGraph::cDisplayListAdapters;

const HookSpec kHooks[] = {
    // The class: the factory makes ours (its slots, the item insertion and the sorts are in effect through it).
    {"cDisplayList_Create", 0xaa0e00, 32, 0xd268b1c4, reinterpret_cast<void *>(&cDisplayListAdapters::Create)},
    // The views' frame caches: the game's slot 0, and slot 3 (the destructor and Flip are ours through it).
    {"nGZSceneGraph_cFrameCache_QueryInterface", 0xaa21a0, 32, 0x9052e758, reinterpret_cast<void *>(&nGZSceneGraph::cFrameCacheAdapters::QueryInterface)},
    {"nGZSceneGraph_cFrameCache_vf3", 0xa9e5b0, 32, 0x56c2491b, reinterpret_cast<void *>(&nGZSceneGraph::cFrameCacheAdapters::DeletingDestructor)},
    // The director's factory (the constructor 0xa9d8b0, called only from it, is in effect through it).
    {"nGZSceneGraph_cFrameCache_Create", 0xaa0e60, 32, 0x554c990f, reinterpret_cast<void *>(&nGZSceneGraph::cFrameCache::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
