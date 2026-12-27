#include "hook/hooks.h"
#include "ts/cTSPersistCacheStrategyGenerational.h"

#include <new>

namespace {

using CS = cTSPersistCacheStrategyGenerational;

// Hooked virtuals: the qualified call runs our body on the object it is given.
struct Adapters {
    static uint32_t __fastcall Release(CS *self)
    {
        [[msvc::forceinline_calls]] return self->CS::Release();
    }
    static void __fastcall Shutdown(CS *self)
    {
        [[msvc::forceinline_calls]] return self->CS::Shutdown();
    }
    static uint8_t __fastcall IsKeyAccepted(CS *self, int /*edx*/, const cGZPersistResourceKey *key)
    {
        [[msvc::forceinline_calls]] return self->CS::IsKeyAccepted(*key);
    }
    static uint8_t __fastcall OnAccess(CS *self, int /*edx*/, uint32_t unused)
    {
        [[msvc::forceinline_calls]] return self->CS::OnAccess(unused);
    }
    static uint8_t __fastcall AdvanceGeneration(CS *self)
    {
        [[msvc::forceinline_calls]] return self->CS::AdvanceGeneration();
    }
    static void __fastcall SetProfile(CS *self, int /*edx*/, uint32_t which)
    {
        [[msvc::forceinline_calls]] return self->CS::SetProfile(which);
    }
    static bool __fastcall AdvanceCounters(CS *self, int /*edx*/, uint8_t force)
    {
        [[msvc::forceinline_calls]] return self->CS::AdvanceCounters(force);
    }
    static uint8_t __fastcall Get(CS *self, int /*edx*/, const cGZPersistResourceKey *key, void **out)
    {
        [[msvc::forceinline_calls]] return self->CS::Get(*key, out);
    }
    static uint8_t __fastcall Add(CS *self, int /*edx*/, const cGZPersistResourceKey *key, cIGZUnknown *resource)
    {
        [[msvc::forceinline_calls]] return self->CS::Add(*key, resource);
    }
    static uint8_t __fastcall Remove(CS *self, int /*edx*/, const cGZPersistResourceKey *key)
    {
        [[msvc::forceinline_calls]] return self->CS::Remove(*key);
    }
    static uint8_t __fastcall Contains(CS *self, int /*edx*/, const cGZPersistResourceKey *key)
    {
        [[msvc::forceinline_calls]] return self->CS::Contains(*key);
    }
    static uint32_t __fastcall GetKeys(CS *self, int /*edx*/, cIGZPersistResourceKeyList *keys, cIGZPersistResourceKeyFilter *filter)
    {
        [[msvc::forceinline_calls]] return self->CS::GetKeys(keys, filter);
    }
    static uint32_t __fastcall GetKeysOfType(CS *self, int /*edx*/, cIGZPersistResourceKeyList *keys, uint32_t type)
    {
        [[msvc::forceinline_calls]] return self->CS::GetKeysOfType(keys, type);
    }
    static void __fastcall Clear(CS *self)
    {
        [[msvc::forceinline_calls]] return self->CS::Clear();
    }
    static bool __fastcall Evict(CS *self, int /*edx*/, int32_t levels, uint8_t force, uint32_t budget)
    {
        [[msvc::forceinline_calls]] return self->CS::Evict(levels, force, budget);
    }
    static CS *__fastcall DeletingDestructor(CS *self, int /*edx*/, uint32_t flags)
    {
        self->CS::~CS();
        if (flags & 1) ::operator delete(self, sizeof(CS));
        return self;
    }
};

const HookSpec kHooks[] = {
    {"FUN_a01fb300", 0x1fb300, 32, 0x8864c960, reinterpret_cast<void *>(&CS::Construct)},
    {"cTSPersistCacheStrategyGenerational_Release", 0x1fc090, 8, 0x6e3b1323, reinterpret_cast<void *>(&Adapters::Release)},
    {"cTSPersistCacheStrategyGenerational_vf4", 0x1fc140, 22, 0x180725f9, reinterpret_cast<void *>(&Adapters::Shutdown)},
    {"cTSPersistCacheStrategyGenerational_vf11", 0x1fb790, 30, 0xd9643b1c, reinterpret_cast<void *>(&Adapters::IsKeyAccepted)},
    {"cTSPersistCacheStrategyGenerational_vf14", 0x1fc040, 18, 0x30c5e77a, reinterpret_cast<void *>(&Adapters::OnAccess)},
    {"cTSPersistCacheStrategyGenerational_vf17", 0x1fb830, 32, 0x2e5f0ecf, reinterpret_cast<void *>(&Adapters::AdvanceGeneration)},
    {"cTSPersistCacheStrategyGenerational_vf21", 0x1fc0a0, 32, 0xfe5589cd, reinterpret_cast<void *>(&Adapters::SetProfile)},
    {"cTSPersistCacheStrategyGenerational_vf22", 0x1fbd90, 32, 0x4ba9b109, reinterpret_cast<void *>(&Adapters::AdvanceCounters)},
    {"cTSPersistCacheStrategyGenerational_vf7", 0x1fbf00, 32, 0x1cd3ed87, reinterpret_cast<void *>(&Adapters::Get)},
    {"cTSPersistCacheStrategyGenerational_vf8", 0x1fb580, 32, 0x4378af0e, reinterpret_cast<void *>(&Adapters::Add)},
    {"cTSPersistCacheStrategyGenerational_vf9", 0x1fc160, 32, 0x0337204e, reinterpret_cast<void *>(&Adapters::Remove)},
    {"cTSPersistCacheStrategyGenerational_vf10", 0x1fbff0, 32, 0x38405913, reinterpret_cast<void *>(&Adapters::Contains)},
    {"cTSPersistCacheStrategyGenerational_vf12", 0x1fbde0, 32, 0xb4121cc6, reinterpret_cast<void *>(&Adapters::GetKeys)},
    {"cTSPersistCacheStrategyGenerational_vf13", 0x1fbe70, 32, 0x01a971c2, reinterpret_cast<void *>(&Adapters::GetKeysOfType)},
    {"cTSPersistCacheStrategyGenerational_vf18", 0x1fb7b0, 32, 0x4846f136, reinterpret_cast<void *>(&Adapters::Clear)},
    {"cTSPersistCacheStrategyGenerational_vf23", 0x1fb870, 32, 0xeab99960, reinterpret_cast<void *>(&Adapters::Evict)},
    {"FUN_a01fb4f0", 0x1fb4f0, 32, 0x13875718, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
