#pragma once
#include "gz/cGZCommandParameterSet.h"
#include "gz/cIGZCommandGenerator.h"
#include "gz/cIGZLua5CommandGenerator.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

// cGZLua5CommandGenerator (class id 0x2bd13fb4, 0x74 bytes): turns the commands registered with it into functions of a global
// Lua table. A script's call becomes a parameter set for the command server; what the command answers comes back as the
// function's results: the returned number first, then the values of the result set in the order of their keys. RVAs are
// 1.18.0.187.
//
//   +0x00 cRZUnknown (game vtable 0xea0b94, 6 slots)    +0x08 cIGZCommandGenerator (0xea0bb0, 7 slots)
//   +0x0c cIGZLua5CommandGenerator (0xea0bd0, 5 slots)
//
// A registered function holds its command's index in mCommands, not its id, so an entry stays where it is until the command
// is unregistered; its index then goes to the front of the free list.
class cGZLua5CommandGenerator : public cRZUnknown, public cIGZCommandGenerator, public cIGZLua5CommandGenerator {
public:
    static constexpr uint32_t kClsid = 0x2bd13fb4;
    static constexpr uint32_t kOriginalVTable = 0xea0b94;
    static constexpr uint32_t kOriginalGeneratorVTable = 0xea0bb0;
    static constexpr uint32_t kOriginalLuaVTable = 0xea0bd0;
    static const void *OwnVTable(); // our vtables (tests)
    static const void *OwnGeneratorVTable();
    static const void *OwnLuaVTable();

    // The key of a result the script does not get.
    static constexpr int32_t kUnreturnedResult = 0x2b999d2b;

    cGZLua5CommandGenerator();                    // 0xc7aae0
    ~cGZLua5CommandGenerator() noexcept override {} // slot 3, the deleting destructor 0xc7ac20

    // 0xc76d90: the COM director's factory. A new object queried for `iid`.
    static bool __cdecl Create(uint32_t iid, void **out);

    // cIGZUnknown, on the three faces.
    bool QueryInterface(uint32_t iid, void **out) override; // 0xc7b3c0
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cIGZCommandGenerator.
    bool Init() override; // does nothing and answers false: the Lua interface's Init is the one to call
    bool Shutdown() override;
    bool RegisterCommand(uint32_t id, const cIGZString &name, const cIGZString &description) override;
    bool UnregisterCommand(uint32_t id, uint32_t unidentified2, uint32_t unidentified3) override;

    // cIGZLua5CommandGenerator.
    cIGZCommandGenerator *GetCommandGenerator() override { return this; }
    bool Init(cIGZCommandServer *server, cIGZLua5 *lua5, const cIGZString &tableName) override;

    // 0xc7b5f0: every command's function in Lua. Upvalues: the command's index, the generator, its thread.
    static int __cdecl CallCommand(lua_State *state);

private:
    struct Command {
        uint32_t id = 0;
        cRZString name;
        cRZString description;
    };
    static_assert(sizeof(Command) == 0x44);

    static constexpr int32_t kNoCommand = -1;

    // The index of a registered command, or kNoCommand.
    int32_t FindCommand(uint32_t id) const;
    // The table's functions; the running command's arguments and results.
    int PushResults(cIGZLua5Thread *thread, int32_t answer);
    void TakeArguments(cIGZLua5Thread *thread);
    void ForgetCommands();

    cRZAutoRefCount<cIGZLua5Thread> mThread;               // +0x10: the interpreter's main thread
    std::vector<Command> mCommands;                        // +0x14
    std::list<int32_t> mFreeIndices;                       // +0x20: entries of mCommands with no command
    std::unordered_map<uint32_t, int32_t> mIndexById;      // +0x28
    cRZAutoRefCount<cIGZCommandParameterSet> mArguments;   // +0x48
    cRZAutoRefCount<cIGZCommandParameterSet> mResults;     // +0x4c
    cRZAutoRefCount<cIGZCommandServer> mServer;            // +0x50
    cRZString mTableName;                                  // +0x54
};
static_assert(sizeof(cGZLua5CommandGenerator) == 0x74);
