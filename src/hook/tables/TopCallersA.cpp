#include "hook/hooks.h"
#include "rz/TopCallersA.h"
#include "sg/cGeometryIterators.h"

namespace {

// Hooked virtuals: the qualified call runs our body on an object that carries the game's vtable.
struct Adapters {
    static uint32_t __fastcall ReleaseMessageData(nTSWorld::cWorldDBMessageData *self)
    {
        [[msvc::forceinline_calls]] return self->nTSWorld::cWorldDBMessageData::Release();
    }
    template <typename T>
    static nGZSceneGraph::cIGeometryIterator<T> *__fastcall CloneIterator(nGZSceneGraph::cGeometryMemPtrIterator<T> *self)
    {
        [[msvc::forceinline_calls]] return self->nGZSceneGraph::cGeometryMemPtrIterator<T>::Clone();
    }
};

const HookSpec kHooks[] = {
    {"SetWindowEnabled", 0x93526f, 32, 0x6595eb25, reinterpret_cast<void *>(&SetWindowEnabled)},
    {"nTSWorld_cWorldDBMessageData_Release", 0x5449e0, 31, 0x30ef402d, reinterpret_cast<void *>(&Adapters::ReleaseMessageData)},
    {"AV_cRZMemPtrIterator_GU_cGZElementByValue_G_vf3", 0xa70130, 32, 0x86379171, reinterpret_cast<void *>(&Adapters::CloneIterator<uint16_t>)},
    {"AV_cRZMemPtrIterator_KU_cGZElementByValue_K_vf3", 0xa70170, 32, 0x914a9b18, reinterpret_cast<void *>(&Adapters::CloneIterator<uint32_t>)},
    {"AV_cRZMemPtrIterator_V_cVector2_U_cGZElementByValue_V_cVector2_vf3", 0xa701f0, 32, 0x4ce177b8, reinterpret_cast<void *>(&Adapters::CloneIterator<nGZSceneGraph::cGeometryVector<2>>)},
    {"AV_cRZMemPtrIterator_V_cVector3_U_cGZElementByValue_V_cVector3_vf3", 0xa70230, 32, 0x3ed81943, reinterpret_cast<void *>(&Adapters::CloneIterator<nGZSceneGraph::cGeometryVector<3>>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
