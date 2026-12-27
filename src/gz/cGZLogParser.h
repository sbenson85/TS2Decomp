#pragma once
// cGZLogParser: the parser of the log configuration (the "log" cheat file: filters, formatters, presets, reporter
// and service levels), one static at RVA 0x1107510 built by XC slot 773 (0x1409f0) and destroyed by its atexit thunk
// 0xd98bc0. appdebugger's PrepareCheatGlobal / LoadCheatFile use it. RVAs are 1.18.0.187.
#include "gz/cBaseParser.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>
#include <string>

namespace nGZLog {
class cIService;
}

// The service that shows a log in a window (iid 0xeb6b6192; the game's executable has no class of it). Its only known slot.
class cILogWindowService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeb6b6192;
    virtual bool CreateLogWindow(const char *reporter, void **output) = 0; // 3 (ret 8): a new window's cIOutputBackEnd
};

namespace nGZCommandParser {

// The state the log commands (gz/LogCheats.h) work on (0x24 bytes): a type id, two service pointers the cheat code fills
// in later (the constructor leaves them as they are), and the directory log files go to.
struct cGZLogParserState {
    static constexpr uint32_t kTypeId = 0x2d4a3f03;

    cGZLogParserState() : mTypeId(kTypeId) {}

    uint32_t mTypeId;                   // +0
    nGZLog::cIService *mLogService;     // +4 not written by the constructor
    cILogWindowService *mWindowService; // +8 not written by the constructor; null: the game has no such service
    std::string mName;                  // +0xc
};
static_assert(sizeof(cGZLogParserState) == 0x24 && offsetof(cGZLogParserState, mName) == 0xc, "state layout");

class cGZLogParser {
public:
    // 0xcac2b0 (__thiscall, returns this): a new state and a new cBaseParser (held with a reference), the
    // parser initialised (Initialise(0)), the state handed to it (SetContextState), then the
    // log commands (RegisterCommands).
    static constexpr uint32_t kWindowServiceId = 0x0b6b619a;

    cGZLogParser();
    // 0xcac4c0 (__thiscall): the parser shut down (it must exist), the parser
    // released, the state deleted.
    ~cGZLogParser();

    // 0xcaf620 (__thiscall, ret 4): on `parser`: SetContextState with this's state, each log command
    // made (a zeroed 16-byte cCommand with its vtable) and registered, then SetContextState with null.
    void RegisterCommands(cIBaseParser *parser);

    // The cheat loading's methods (src/app/AppDebugger.cpp, hook table AppDebugger).
    // 0xcb0640 / 0xcb0650 (ret 4): store the argument in the state's +4 / +8.
    void SetLogService(nGZLog::cIService *service);
    void SetWindowService(cILogWindowService *service);
    // 0xcb0660 (ret 4): assigns the C string to the state's name.
    void SetName(const char *name);
    // 0xcb0760: asks the framework (slot 5) for two services: the window one (ids 0x0b6b619a / 0xeb6b6192, stored at +8)
    // and the log service (ids 0x09b69c4e / 0x09b69c46, stored at +4), then releases the local references (the log
    // service with the /EHa catch of 0x1be5d1, the window one with RZAutoRef::ReleaseObject).
    void LoadServices();
    // 0xcaf560 (ret 4): the parser runs the file (cIBaseParser slot 12, flags 0).
    void RunFile(const char *name);

    cBaseParser *mParser;       // +0 a counted reference (AddRef / Release on its cIGZUnknown face)
    cGZLogParserState *mState;  // +4 owned

private:
    void SetParser(cBaseParser *parser);
};
static_assert(sizeof(cGZLogParser) == 8, "cGZLogParser layout");

// The hooks on the constructor and destructor (this in ecx: __fastcall with an unused edx).
struct cGZLogParserAdapters {
    static cGZLogParser *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cGZLogParser *self, void *);
};

} // namespace nGZCommandParser
