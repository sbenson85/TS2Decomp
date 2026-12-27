#pragma once
// cITSCheatSystem (iid 0x4a490e00): the cheat console's command registry, the face cTSCheatSystem (service class
// 0x2a4915ea; ts/cTSCheatSystem.h) keeps at +0x1c8 (vtable 0xeb8188, 9 slots). Systems add their cheat commands at Init.
// RVAs are 1.18.0.187.
#include "gz/cArguments.h" // NameVector
#include "gz/cIBaseParser.h"
#include "gz/cICommand.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSCheatSystem : public cIGZUnknown {
public:
    static constexpr uint32_t kClsid = 0x2a4915ea; // the service class (framework GetSystemService)
    static constexpr uint32_t kIid = 0x4a490e00;

    virtual nGZCommandParser::cIBaseParser *GetParser() = 0;              // 3: the parser the cheats run in
    virtual void AddCommand(nGZCommandParser::cICommand *command) = 0;    // 4
    virtual bool RemoveCommandNamed(const char *name) = 0;                // 5
    virtual bool RemoveCommand(nGZCommandParser::cICommand *command) = 0; // 6
    // 7: runs a line of the console; what a cheat throws is reported to the log, and the answer is then false.
    virtual bool ExecuteCommand(const char *line) = 0;
    // 8: adds the names that start with `prefix` in any case, without the cheats whose help starts with '*'. The names
    // are the commands' own; the list grows on the allocator service. False without a list.
    virtual bool GetMatchingCommands(const char *prefix, nGZCommandParser::NameVector *matches) = 0;
};
