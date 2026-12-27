#pragma once
#include "gz/cGZLua5Api.h"

#include <cstddef>
#include <cstdint>

class cIGZLua5Thread;

// The parts of Lua 5.0's internal structures (lobject.h, lstate.h) that EA's code reads, and the user state the game's Lua
// build keeps in front of every lua_State (LUA_USERSTATE). gz/lua50/ts2_lualayout.c checks them against the library's own headers.
namespace nGZLua5 {

struct GcHeader {
    void *next;
    uint8_t type;
    uint8_t marked;
};

struct TString {
    GcHeader header;
    size_t hash;
    size_t length;
    // the characters follow
    const char *Text() const { return reinterpret_cast<const char *>(this + 1); }
};
static_assert(sizeof(TString) == 0x10);

struct TObject {
    int type;
    union {
        const TString *string;
        void *pointer;
        lua_Number number;
    } value;
};
static_assert(sizeof(TObject) == 0x10);

using Instruction = uint32_t;
constexpr uint32_t OpcodeOf(Instruction instruction) { return instruction & 0x3f; }
constexpr uint32_t ConstantIndexOf(Instruction instruction) { return (instruction >> 6) & 0x3ffff; } // the Bx operand
constexpr uint32_t OP_GETGLOBAL = 5;
constexpr uint32_t OP_SETGLOBAL = 7;

// A compiled function.
struct Proto {
    GcHeader header;
    const TObject *constants;      // +0x08
    const Instruction *code;       // +0x0c
    Proto **nested;                // +0x10
    const int *lines;              // +0x14: the source line of each instruction; null when stripped
    void *localVariables;          // +0x18
    void *upvalueNames;            // +0x1c
    const TString *source;         // +0x20
    int upvalueNameCount;          // +0x24
    int constantCount;             // +0x28
    int instructionCount;          // +0x2c
    int lineCount;                 // +0x30
    int nestedCount;               // +0x34
    int localVariableCount;        // +0x38
    int lineDefined;               // +0x3c
};
static_assert(offsetof(Proto, instructionCount) == 0x2c && offsetof(Proto, lineDefined) == 0x3c);

// A Lua function value. A C function has the same header but its code pointer where `proto` is.
struct LuaClosure {
    GcHeader header;
    void *gcList;
    const Proto *proto; // +0x0c
};
static_assert(offsetof(LuaClosure, proto) == 0x0c);

struct GlobalState {
    uint8_t stringTableAndCollector[0x30];
    TObject registry;
    TObject defaultMetatable;
    lua_State *mainThread; // +0x50
};
static_assert(offsetof(GlobalState, mainThread) == 0x50);

// What Lua keeps in front of a lua_State for its host: the thread object that owns the state.
struct UserState {
    // Unused: Lua reserves 8 bytes (its alignment unit), and no function of the Lua classes reads or writes the first
    // word.
    uint32_t mUnused0;
    cIGZLua5Thread *thread;
};
static_assert(sizeof(UserState) == 8);

} // namespace nGZLua5

struct lua_State {
    nGZLua5::GcHeader header;
    nGZLua5::TObject *top;
    nGZLua5::TObject *base;
    nGZLua5::GlobalState *global; // +0x10
    void *callInfo;
    nGZLua5::TObject *stackLast;
    nGZLua5::TObject *stack;
    int stackSize;
    void *callInfoEnd;
    void *callInfoBase;
    uint16_t callInfoSize;
    uint16_t cCallDepth; // +0x2e: C functions (and metamethods) currently between this state and its resume
    // more follows
};
static_assert(offsetof(lua_State, global) == 0x10 && offsetof(lua_State, cCallDepth) == 0x2e);

namespace nGZLua5 {

inline UserState &UserStateOf(lua_State *state) { return reinterpret_cast<UserState *>(state)[-1]; }

// The thread object of `state`; null for a null state and for one no thread object owns (any more).
inline cIGZLua5Thread *ThreadOf(lua_State *state) { return state ? UserStateOf(state).thread : nullptr; }

} // namespace nGZLua5
