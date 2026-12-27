#pragma once
// nGZCommandParser::cICommand as a C++ interface: the slots every command a parser runs has (cIGZUnknown's three, then
// slots 3-8), and cIBlockCommand, the interface of the commands that open a block of their own commands (slots 9-11).
// The command bases in gz/CommandBase.h implement them. RVAs are 1.18.0.187.
//
// Neither interface has a virtual destructor: the deleting destructor is the implementing class's first slot after the
// interface (slot 9 of a plain command, slot 12 of a block command; gz/CommandBase.h), so the interfaces' destructors are
// protected and non-virtual (nothing deletes through them; the last Release does, through the class).
#include "gz/cIBaseParser.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

namespace nGZCommandParser {

class cIArguments;

class cICommand : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaada39c7;

    // 3 (ret 8): the parser the command runs in, and the parser's state (its cState: 4 bytes into a cBaseParser).
    virtual void SetContext(cIBaseParser *parser, void *state) = 0;
    virtual void Execute(cIArguments *args) = 0;            // 4 (ret 4)
    virtual const char *GetName() = 0;                      // 5: the command's name
    virtual const char *GetHelp(uint32_t index) = 0;        // 6 (ret 4)
    virtual bool ChecksSwitches() = 0;                      // 7: true: the parser then checks every switch was used (base commands: false, 0x147480)
    virtual uint32_t GetLevelOffset() = 0;                  // 8: added to the condition depth the command runs at (base commands: 0, 0x6c6b0)

protected:
    ~cICommand() = default;
};

// A command that opens a block (iid 0xcada39cd): the commands of the block are its own, found before the parser's.
class cIBlockCommand : public cICommand {
public:
    static constexpr uint32_t kIid = 0xcada39cd;

    virtual void EndBlock() = 0;                                             // 9: the block's end line
    virtual void AddCommand(cICommand *command) = 0;                         // 10 (ret 4): a command of the block
    virtual cICommand *FindCommand(const char *name, uint32_t length) = 0;   // 11 (ret 8): one by name, or null

protected:
    ~cIBlockCommand() = default;
};

// A command that takes over the lines after it (iid 0xcae872f1): a conditional or a definition being collected, or a
// block of raw text such as a shader's source. The parser asks the command a line's first word names for this
// interface and tells it the rest of the line (slot 9, 0xaf0a10's caller: gz/CommandParser.cpp); while the command is
// the parser's open meta block (cIBaseParser slot 17), every line goes to slot 10 instead of being run.
class cIMetaCommand : public cICommand {
public:
    static constexpr uint32_t kIid = 0xcae872f1;

    virtual void Open(const char *rest) = 0; // 9 (ret 4): the text after the command's name on its line
    // 10 (ret 8): one line while the command is the open meta block; `active` is 0 inside a branch that does not run
    // (the parser pushes the condition's byte as a whole dword, zero-extended; the commands read the low byte). True:
    // the line (rewritten) runs as a command line.
    virtual bool HandleLine(cIGZString *line, uint32_t active) = 0;

protected:
    ~cIMetaCommand() = default;
};

} // namespace nGZCommandParser
