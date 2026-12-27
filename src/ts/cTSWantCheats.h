#pragma once
#include "ts/cCheatCommand.h"

#include <cstdint>

class cRZString;

// The want simulator's four cheat commands (0xc bytes each, 12 slots). Created only by cTSWantSimulator::Init (0x4905e0),
// which registers the first and the last only while testing cheats are enabled. Each works on the selected sim.
// Slot 9 of all four is 0x3a0650 (shared_vf_3a0650, cross-family, never hooked): cCheatCommand's deleting destructor
// under a derived class's operator delete.

// `aspiration [meter <-100..100>] [score <n>] [reward <n>]` (one of them: two words at most): the aspiration score set as
// the meter shows it or as the value behind it, or the reward points set.
class cAspirationCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xdcb348;

    ~cAspirationCheat() override = default;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x48c070
    const char *GetName() override;                             // slot 5: 0x491a60
    const char *GetDescription() override;                      // slot 10: 0x487d90
};

// `aspirationLevel <level>`: the aspiration score set to the middle of a level's band, by number (0 to 5) or by name.
class cAspirationLevelCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xdcb448;

    ~cAspirationLevelCheat() override = default;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x48c290
    const char *GetName() override;                             // slot 5: 0x491a70
    const char *GetDescription() override;                      // slot 10: 0x487da0
};

// `aspirationPoints <n>`: n reward points more.
class cAspirationPointsCheat : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xdcb3bc;

    ~cAspirationPointsCheat() override = default;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x48c430
    const char *GetName() override;                             // slot 5: 0x491a80
    const char *GetDescription() override;                      // slot 10: 0x487db0
};

// `dumpWants [command] [sim] [-a] [-d] [-v]`: the scored wants of a sim (its neighbour id or first name; the selected sim
// when none is given) dumped, or one of the want simulator's debugging jobs done.
class cDumpWants : public cCheatCommand {
public:
    static constexpr uint32_t kVTable = 0xdcb278;

    ~cDumpWants() override = default;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x48c5b0
    const char *GetName() override;                             // slot 5: 0x491a90
    const char *GetDescription() override;                      // slot 10: 0x487dc0

    // 0x498ae0 (cdecl): the neighbour a number or a first name (any case) stands for; 0 when there is none.
    static uint16_t __cdecl FindNeighborId(const cRZString &idOrName);
};

static_assert(sizeof(cAspirationCheat) == 0xc && sizeof(cAspirationLevelCheat) == 0xc &&
                  sizeof(cAspirationPointsCheat) == 0xc && sizeof(cDumpWants) == 0xc,
              "want cheat layouts");
