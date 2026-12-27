#include "hook/hooks.h"

#include "gz/FpuPrecision.h"
#include "gz/cGZLua5.h"
#include "gz/cGZLua5Numbers.h"
#include "gz/cGZLua5Thread.h"

namespace {

// Everything else of the two classes is reached from objects these factories make, whose vtables are ours. The last three are what
// EA gave its Lua library in place of strtod, realloc and free.
const HookSpec kHooks[] = {
    {"cGZLua5_Create", 0xc76d30, 32, 0xbcba0894, &cGZLua5::Create},
    {"cGZLua5Thread_Create", 0xc76de0, 32, 0x68198206, &cGZLua5Thread::Create},
    {"GetFpuPrecision", 0x9cfec4, 32, 0xf050ce7b, &GetFpuPrecision},
    {"SetFpuPrecision", 0x9cfeee, 32, 0xad680e3d, &SetFpuPrecision},
    {"nGZLua5_Reallocate", 0xc87e80, 17, 0x9f0e7d9d, &nGZLua5::Reallocate},
    {"nGZLua5_Free", 0xc87ea0, 11, 0x95482aa9, &nGZLua5::Free},
    {"GZLua5_StringToNumber", 0xc93250, 32, 0xea6e4ac2, &GZLua5_StringToNumber},
};
REGISTER_HOOKS(kHooks);

} // namespace
