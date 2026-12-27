#include "hook/hooks.h"
#include "sg/cMaterialIterators.h"

namespace {

// 0xacc480 is the Next (slot 6) of the material, texture and string handle iterators: one family (the same layout,
// +8 index, +0xc the vector), every reference in the image from their own vtables and constructors, all of them built
// by our code (cMaterialManager, cTextureManager and the string table's NewHandleIterator). The single-family audit of
// docs/verification.md holds, so the shared body is hooked to ours (lane 261127h).
// A virtual member's pointer is a vcall thunk (it would call back through the game's vtable into the hook): an adapter
// calls our body directly (plain ret, as the original).
void __fastcall HandleIteratorNext(nGZSceneGraph::cMaterialHandleIterator *self, void *)
{
    self->nGZSceneGraph::cMaterialHandleIterator::Next();
}

const HookSpec kHooks[] = {
    {"nGZSceneGraph_HandleIterator_Next", 0xacc480, 32, 0x20412b1f, reinterpret_cast<void *>(&HandleIteratorNext)},
};

REGISTER_HOOKS(kHooks);

} // namespace
