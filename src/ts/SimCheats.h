#pragma once
// The cheat commands of the simulation. cTSSimSystem::Init has the cheat console take them on (ts/cTSSimSystem.cpp). All
// keep cCheatCommand's fields and slots; only slots 4 (Execute), 5 (GetName) and 10 (GetDescription) are theirs, and the
// deleting destructor (9), whose body most share with cheats of other systems. Those that take a value do nothing when it
// is missing. RVAs are 1.18.0.187; docs/subsystems/command-parser.md.
#include "ts/cCheatCommand.h"

#include <cstdint>

struct SimTraceLog;

// `money <value>` (0xc bytes, vtable 0xdc30fc): sets the played household's funds, or changes them by +value / -value.
class cMoneyCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x4185b0
    const char *GetName() override;                             // slot 5: 0x419f40
    ~cMoneyCheat() override = default;                          // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417230
};
static_assert(sizeof(cMoneyCheat) == 0xc);

// `kaChing`, `motherLode` (0x14 bytes, vtable 0xdc31ac): adds a fixed amount to the played household's funds. The
// command's name is given with the amount.
class cFixedMoneyCheat : public cCheatCommand {
public:
    cFixedMoneyCheat(int32_t amount, const char *name) : mAmount(amount), mName(name) {}

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x4181a0
    const char *GetName() override;                             // slot 5: 0x149cf0 (shared)
    ~cFixedMoneyCheat() override = default;                     // slot 9: 0x417000
    const char *GetDescription() override;                      // slot 10: 0x4171e0

private:
    int32_t mAmount;   // +0xc
    const char *mName; // +0x10: not owned
};
static_assert(sizeof(cFixedMoneyCheat) == 0x14);

// `familyFunds <family name> <value>` (0xc bytes, vtable 0xdc3200): `money` for any household of the neighbourhood.
class cFamilyFundsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417f00
    const char *GetName() override;                             // slot 5: 0x419ef0
    ~cFamilyFundsCheat() override = default;                    // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x4171d0
};
static_assert(sizeof(cFamilyFundsCheat) == 0xc);

// `setHour <0-23>` (0xc bytes, vtable 0xdc32d8).
class cSetHourCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x418950
    const char *GetName() override;                             // slot 5: 0x419f70
    ~cSetHourCheat() override = default;                        // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417260
};
static_assert(sizeof(cSetHourCheat) == 0xc);

// `modifyNeighborhoodTerrain <on|off>` (0xc bytes, vtable 0xdc3334): tells the neighbourhood view by a message.
class cModifyNeighborhoodTerrainCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x4184c0
    const char *GetName() override;                             // slot 5: 0x419f30
    ~cModifyNeighborhoodTerrainCheat() override = default;      // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417220
};
static_assert(sizeof(cModifyNeighborhoodTerrainCheat) == 0xc);

// `allMenus <on|off>` (0xc bytes, vtable 0xdc3420): interactions that aren't available show up in the menus too.
class cAllMenusCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417630
    const char *GetName() override;                             // slot 5: 0x419ea0
    ~cAllMenusCheat() override = default;                       // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417180
};
static_assert(sizeof(cAllMenusCheat) == 0xc);

// `debugSocial <on|off>` (0xc bytes, vtable 0xdc34b4): a bit of the simulator's debug flags.
class cDebugSocialCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417690
    const char *GetName() override;                             // slot 5: 0x419eb0
    ~cDebugSocialCheat() override = default;                    // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417190
};
static_assert(sizeof(cDebugSocialCheat) == 0xc);

// `dumpHappy <Sim's name>` (0xc bytes, vtable 0xdc3550): with the testing cheats, the Sim writes down how it scores what
// it could do.
class cDumpHappyCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417710
    const char *GetName() override;                             // slot 5: 0x419ec0
    ~cDumpHappyCheat() override = default;                      // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x4171a0
};
static_assert(sizeof(cDumpHappyCheat) == 0xc);

// `DumpLotState` (0xc bytes, vtable 0xdc3648): with the testing cheats, writes LotState_<neighbourhood>_t<tick>.txt.
class cDumpLotStateCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417a00
    const char *GetName() override;                             // slot 5: 0x419ed0
    ~cDumpLotStateCheat() override = default;                   // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x4171b0
};
static_assert(sizeof(cDumpLotStateCheat) == 0xc);

// `simCheckTreeFullLogging <on|off>` (0xc bytes, vtable 0xdc35fc): with the testing cheats, the interpreter's trace log.
class cSimCheckTreeLoggingFullCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x4189c0
    const char *GetName() override;                             // slot 5: 0x419f80
    ~cSimCheckTreeLoggingFullCheat() override = default;        // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417270
};
static_assert(sizeof(cSimCheckTreeLoggingFullCheat) == 0xc);

// `maxMotives` (0xc bytes, vtable 0xdc3750).
class cMaxMotivesCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x418440
    const char *GetName() override;                             // slot 5: 0x419f20
    ~cMaxMotivesCheat() override = default;                     // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417210
};
static_assert(sizeof(cMaxMotivesCheat) == 0xc);

// `motiveDecay <on|off>` (0xc bytes, vtable 0xdc37c8).
class cMotiveDecayCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x418800
    const char *GetName() override;                             // slot 5: 0x419f50
    ~cMotiveDecayCheat() override = default;                    // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417240
};
static_assert(sizeof(cMotiveDecayCheat) == 0xc);

// `lockAspiration <on|off>` (0xc bytes, vtable 0xdc3858).
class cLockAspirationCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x418340
    const char *GetName() override;                             // slot 5: 0x419f10
    ~cLockAspirationCheat() override = default;                 // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417200
};
static_assert(sizeof(cLockAspirationCheat) == 0xc);

// `PlumbBobToggle` (0xc bytes, vtable 0xdc3a60).
class cPlumbBobToggle : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x418910
    const char *GetName() override;                             // slot 5: 0x419f60
    ~cPlumbBobToggle() override = default;                      // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417250
};
static_assert(sizeof(cPlumbBobToggle) == 0xc);

// `forcetwins` (0xc bytes, vtable 0xdc39d8): the only one with a slot of its own. The original's description did not
// override cCheatCommand's, so the command has none and the console's help says nothing about it.
class cForceTwins : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x4182d0
    const char *GetName() override;                             // slot 5: 0x419f00
    ~cForceTwins() override = default;                          // slot 9: 0x3a0650 (folded)
    virtual const char *GetUnusedDescription();                 // slot 12: 0x4171f0
};
static_assert(sizeof(cForceTwins) == 0xc);

// `addNeighborToFamilyCheat <on|off>` (0xc bytes, vtable 0xdc395c): the setting that lets a neighbour be taken into the
// played household.
class cAddNeighborToFamily : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417560
    const char *GetName() override;                             // slot 5: 0x419e90
    ~cAddNeighborToFamily() override = default;                 // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x417170
};
static_assert(sizeof(cAddNeighborToFamily) == 0xc);

// `dumpObjectInstances` (0xc bytes, vtable 0xdc38ec): without effect.
class cDumpObjectInstancesCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x417ee0
    const char *GetName() override;                             // slot 5: 0x419ee0
    ~cDumpObjectInstancesCheat() override = default;            // slot 9: 0x3a0650 (folded)
    const char *GetDescription() override;                      // slot 10: 0x4171c0
};
static_assert(sizeof(cDumpObjectInstancesCheat) == 0xc);

namespace simcheats {

// 0x419ad0 (__cdecl): digits only, after a + or - or without one; at least one digit.
bool __cdecl IsWholeNumber(const char *text);

// 0x419b40 (__cdecl): whether a whole number has more digits than the funds can (seven): 1 above, -1 below, 0 when it
// fits. 0 for other texts too.
int16_t __cdecl FundsOverflow(const char *text);

// The interpreter's trace log, with the text of the nodes. Both __thiscall in the original.
void StartTraceLog(SimTraceLog *log); // 0x526b30: becomes active with the next interaction check
void StopTraceLog(SimTraceLog *log);  // 0x526b90

} // namespace simcheats
