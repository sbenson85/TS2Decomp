#include "hook/hooks.h"
#include "sg/cChoreoHandlerAnim.h"

namespace {

using nGZSceneDBAnim::cChoreoHandlerAnim;
using nGZSceneDBAnim::cChoreoHandlerAnimAdapters;

// cChoreoHandlerAnim (lane 261124n, row CH-2). QueryInterface is hooked at its body 0xa23810, behind the image's fused
// vtordisp thunk 0xa23802; Handle at its body 0xa23550 (thunk 0xa23546). Kind is a constant body folded across unrelated
// classes and stays unhooked.
const HookSpec kHooks[] = {
    {"cChoreoHandlerAnim_Construct", 0xa23380, 32, 0x7ffe95fe,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoHandlerAnim_Constructor)},
    {"cChoreoHandlerAnim_Destruct", 0xa23430, 32, 0x2458df27, reinterpret_cast<void *>(&cChoreoHandlerAnimAdapters::Destruct)},
    {"cChoreoHandlerAnim_DeletingDestructor", 0xa23480, 32, 0x4f5f0ab7,
     reinterpret_cast<void *>(&cChoreoHandlerAnimAdapters::DeletingDestructor)},
    {"cChoreoHandlerAnim_Factory", 0xa234d0, 32, 0x856d0d84, reinterpret_cast<void *>(&cChoreoHandlerAnim::Create)},
    {"cChoreoHandlerAnim_ClassId", 0xa23540, 6, 0xd8e23e81, reinterpret_cast<void *>(&cChoreoHandlerAnim::ClassId)},
    {"cChoreoHandlerAnimFace_Handle", 0xa23550, 32, 0x05e7ee6a, reinterpret_cast<void *>(&cChoreoHandlerAnimAdapters::Handle)},
    {"cChoreoHandlerAnimUnknown_QueryInterface", 0xa23810, 32, 0x4eeb085c,
     reinterpret_cast<void *>(&cChoreoHandlerAnimAdapters::QueryInterface)},
};
REGISTER_HOOKS(kHooks);

} // namespace
