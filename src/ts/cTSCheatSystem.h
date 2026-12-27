#pragma once
// cTSCheatSystem (lane 261224g): the cheat system, a system service (class 0x2a4915ea, priority 4,000,000) that is itself
// the command parser every cheat is registered with and every line of the cheat console runs in. The common director makes
// it through the framework (Create); systems reach it as a cITSCheatSystem. RVAs are 1.18.0.187.
//
// A cBaseParser (src/gz/cBaseParser.h) with two more bases; the compiler puts the parser's virtual bases after them, each
// after its vtordisp word, and the layout and tables are the original's:
//   +0x000 the cBaseParser part (0..0x1ac; its vbptr at +8, the vbtable 0xeb828c {-8, 0x1c8, 0x1d0}), its table 0xeb811c
//   +0x1ac rz::cRZSystemService: cIGZSystemService's table 0xeb8134 (13 slots), cRZUnknownMT's at +0x1b0, 0xeb816c (6)
//   +0x1c8 cITSCheatSystem, its table 0xeb8188 (9 slots)
//   +0x1cc the cIGZUnknown face's vtordisp, +0x1d0 its table (0xeb81b0, 3 slots)
//   +0x1d4 the cIBaseParser face's vtordisp, +0x1d8 its table (0xeb81c0, 51 slots), +0x1dc its vbptr (0xeb8298 {-4, -0xc})
// There is one reference count, the service's (+0x1b4): the parser's own (+0xc) is not used.
#include "gz/cBaseParser.h"
#include "rz/RZSystemServiceBase.h"
#include "ts/cITSCheatSystem.h"

#include <cstddef>
#include <cstdint>

// The compiler's constructor under a C name (the hook of 0xcbdfd0; it takes the most-derived flag, ret 4).
extern "C" const uint8_t AN_cTSCheatSystem_Constructor;

class cTSCheatSystem : public nGZCommandParser::cBaseParser, public rz::cRZSystemService, public cITSCheatSystem {
public:
    static constexpr int32_t kPriority = 4000000;

    cTSCheatSystem();           // 0xcbdfd0
    ~cTSCheatSystem() override; // 0xcbe0d0; deleting 0xcbe160 (0x1e0 bytes)

    // 0xcbe1c0 (__cdecl): the class factory: a new system, by its service face.
    static cIGZSystemService *__cdecl Create();

    // cIGZUnknown, every face: 0xcbe630: kIid -> the cITSCheatSystem face, else the service's answers (so the system does
    // not say it is a cIBaseParser: GetParser does). AddRef and Release are the service's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZSystemService
    bool Init() override;     // 0xcbe240: the parser initialised, command names in any case
    bool Shutdown() override; // the parser's (0xb06760), for the service's slot and the parser's

    // cIBaseParser 15, 0xcbe520: runs a line with the underscores of its first word dropped ("move_objects on" is
    // moveObjects).
    void RunLine(const char *text) override;

    // cITSCheatSystem
    nGZCommandParser::cIBaseParser *GetParser() override;                                       // 3, 0xcbe190
    void AddCommand(nGZCommandParser::cICommand *command) override;                             // 4, 0xcbe690
    bool RemoveCommandNamed(const char *name) override;                                         // 5, 0xcbe6f0
    bool RemoveCommand(nGZCommandParser::cICommand *command) override;                          // 6, 0xcbe6d0
    bool ExecuteCommand(const char *line) override;                                             // 7, 0xcbe460
    bool GetMatchingCommands(const char *prefix, nGZCommandParser::NameVector *matches) override; // 8, 0xcbe250
};
static_assert(sizeof(cTSCheatSystem) == 0x1e0, "cTSCheatSystem size");
static_assert(offsetof(cTSCheatSystem, mServiceId) == 0x1ac + 0xc && offsetof(cTSCheatSystem, mRunning) == 0x1ac + 0x18,
              "cTSCheatSystem layout: the service at +0x1ac");
