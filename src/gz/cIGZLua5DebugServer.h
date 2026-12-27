#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

class cIGZLua5;
class cIGZLua5Thread;

// The Lua debug server: EA's script debugger, a separate library (GZLua5DebugServerD.dll) the game does not ship. Known only
// from cGZLua5's calls (class id 0xcd9ca86e, interface id 0x8d9ba9d7).
class cIGZLua5DebugServer : public cIGZUnknown {
public:
    static constexpr uint32_t kClsid = 0xcd9ca86e;
    static constexpr uint32_t kIid = 0x8d9ba9d7;

    // Lua's own allocation functions, which the server shares (0x1085d54).
    struct LuaAllocator {
        void *(__cdecl *reallocate)(void *block, size_t oldSize, size_t newSize);
        void (__cdecl *release)(void *block, size_t oldSize);
    };

    virtual bool Init(cIGZLua5 *lua5, const LuaAllocator *allocator) = 0;                  // slot 3
    virtual void Shutdown() = 0;                                                           // slot 4
    virtual cIGZLua5 *GetLua5() = 0;                                                       // slot 5: whose scripts it debugs
    virtual void OnThreadCreated(cIGZLua5Thread *thread, cIGZLua5Thread *parent) = 0;      // slot 6
    virtual void OnDebuggingStarted(cIGZLua5Thread *mainThread, uint32_t options) = 0;     // slot 7
    // Nothing in the game calls slots 8 to 12; the library that implements the interface is not shipped.
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void Break() = 0; // slot 13: what cIGZLua5::BreakIntoDebugger (0xc78b00) jumps to
};
