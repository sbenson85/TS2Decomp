#pragma once
#include "gz/CommandBase.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>


// The cheats every tool and the game share (the original's TSCheatCommon.cpp): `run`, `help` and `gameVersion`, and the
// profiling and test cheats, which this build only knows by name. cTSStartupController registers them with the cheat
// system's parser (RegisterGameCheats) and then runs the start-up cheat files. RVAs are 1.18.0.187.

// nGZCommandParser::cCommandT<cNullState>: a cheat that needs nothing of the parser's state.
class cStatelessCheat : public gzcmd::cCommand { // 9: the deleting destructor 0x247a60 (folded)
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3: 0x369510 (folded)
    void Execute(nGZCommandParser::cIArguments *) override {}                      // 4: nothing, unless overridden

    void *mState = nullptr; // +0x0c as SetContext was given it (not used)
};
static_assert(sizeof(cStatelessCheat) == 0x10, "cStatelessCheat size");

// cCommandStub (0x30 bytes, the game's vtable 0xeb5ea4): stands in for a cheat the build leaves out. It does nothing, and
// the help does not list it.
class cCommandStub : public cStatelessCheat {
public:
    explicit cCommandStub(const char *name); // 0xcac210

    const char *GetName() override { return mName.ToChar(); }                 // 5: 0xcaf370
    const char *GetHelp(uint32_t) override { return "*(unavailable)"; }       // 6: 0xcac690

    cRZString mName; // +0x10
};
static_assert(sizeof(cCommandStub) == 0x30 && offsetof(cCommandStub, mName) == 0x10, "cCommandStub layout");

// 0xcaf930: registers run, help and gameVersion, and stubs for assertResponse, argSpecTest and PITextCvt.
void __cdecl RegisterCommonCheats(nGZCommandParser::cIBaseParser *parser);
// 0xcafe80: registers stubs for the profiling cheats (metrics... and perf...).
void __cdecl RegisterMetricsCheats(nGZCommandParser::cIBaseParser *parser);
// 0xcafe60: registers the log's commands, which work on the program's log parser (appdebugger::CheatGlobal).
void __cdecl RegisterLogCheats(nGZCommandParser::cIBaseParser *parser);
// 0xcaf5f0: registers all of the above, the material settings' properties and the graphics cheats.
void __cdecl RegisterGameCheats(nGZCommandParser::cIBaseParser *parser);

// 0xcaee40: runs a file of cheats, if it exists, in the cheat system's parser. What a cheat throws is reported.
void __cdecl RunCheatFile(const cRZString &path);
// 0xcaef10: runs the two cheat files of the start-up, whose paths are options.
void __cdecl RunStartupCheats();
