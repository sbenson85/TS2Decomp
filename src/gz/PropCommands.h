#pragma once
// Property-set commands and expression functions registered by RegisterPropCommands (0xb3bc40, lane 261214k):
//   Commands (8 classes, 0x14 bytes each, deriving from gzcmd::cCommand via cPropertySetCommand / cCommandT<cNullState>):
//     boolProp, intProp, uintProp, sintProp, floatProp, stringProp, listProps, listPropNames
//   Functions (6 classes, 0x14 bytes each, deriving from gzexpr::cExpressionFunction via cPropertySetFunction):
//     boolProp, intProp, uintProp, sintProp, floatProp, and propExists (in gz/ParserFunctions.h)
//
// Standalone shape (docs/standalone-shape.md): real C++ classes with compiler-emitted vtables. RegisterPropCommands
// (0xb3bc40) is hooked; once hooked, no live object is built with any of the 14 game vtables, so the 23 single-family
// slot bodies are in effect through callers and trapped (verified), while the 7 bodies folded with unreplaced external
// classes (0x24c840, 0xb3b4b0, 0xb3bb40, 0xb3bb50, 0xb3bb60, 0xb3bba0, 0xb3bbc0) run in our vtables but remain mapped
// in db/status/ParserFunctions.jsonl. RVAs are 1.18.0.187.
#include "gz/CommandBase.h"
#include "gz/ParserFunctions.h"
#include "gz/cIGZPropertySet.h"

#include <cstddef>
#include <cstdint>

namespace nGZCommandParser {

// cCommandT<cNullState> with a property set (0x14 bytes): +0xc null state (stored as given, 0x369510), +0x10 the
// property set to mutate or enumerate.
class cPropertySetCommand : public gzcmd::cCommand {
public:
    explicit cPropertySetCommand(cIGZPropertySetString *propertySet = nullptr) : mPropertySet(propertySet) {}
    ~cPropertySetCommand() override = default; // slot 9: 0xb3b490 (folded across the 8 prop commands)

    // slot 3: 0x369510 (stores parser via base, and state as given without -4 adjustment).
    void SetContext(cIBaseParser *parser, void *state) override;

    void *mState = nullptr;                        // +0x0c
    cIGZPropertySetString *mPropertySet = nullptr; // +0x10
};
static_assert(sizeof(cPropertySetCommand) == 0x14 && offsetof(cPropertySetCommand, mState) == 0x0c &&
                  offsetof(cPropertySetCommand, mPropertySet) == 0x10,
              "cPropertySetCommand layout");

// boolProp <name> <value> (vtable 0xe83ce4): Execute 0xb3b560, GetName 0xb3bb40 (shared), GetHelp 0xb3b4d0.
class cBoolPropCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "boolProp"; }
    const char *GetHelp(uint32_t) override { return "*<name:string> <value:bool>"; } // 0xb3b4d0
};

// uintProp <name> <value> (vtable 0xe83d8c): Execute 0xb3ba70, GetName 0xb3bbc0 (shared), GetHelp 0xb3b550.
class cUintPropCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "uintProp"; }
    const char *GetHelp(uint32_t) override { return "*<name:string> <value:uint>"; }
};

// ORIGINAL-BUG: intProp <name> <value> (vtable 0xe83de0) derives from cUintPropCommand (inherits Execute/GetHelp),
// storing AnyUint32 rather than a signed int; GetName 0xb3bb60.
class cIntPropCommand : public cUintPropCommand {
public:
    using cUintPropCommand::cUintPropCommand;
    const char *GetName() override { return "intProp"; }
};

// sintProp <name> <value> (vtable 0xe83d38): Execute 0xb3b870, GetName 0xb3bba0 (shared), GetHelp 0xb3b530.
class cSintPropCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "sintProp"; }
    const char *GetHelp(uint32_t) override { return "*<name:string> <value:sint>"; }
};

// floatProp <name> <value> (vtable 0xe83e14): Execute 0xb3b600, GetName 0xb3bb50 (shared), GetHelp 0xb3b4f0.
class cFloatPropCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "floatProp"; }
    const char *GetHelp(uint32_t) override { return "*<name:string> <value:float>"; }
};

// stringProp <name> <value> (vtable 0xe83c8c): Execute 0xb3b930, GetName 0xb3bbb0, GetHelp 0xb3b540.
class cStringPropCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "stringProp"; }
    const char *GetHelp(uint32_t) override { return "*<name:string> <value:string>"; }
};

// listProps [pattern] [-ints][-floats][-bools][-strings] (vtable 0xe83bcc): Execute 0xb3b750, GetName 0xb3bb80, GetHelp 0xb3b510.
class cListPropsCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "listProps"; }
    const char *GetHelp(uint32_t) override
    {
        // DEVIATION(prose): 0xb3b510 our wording
        return "*[<wildcard pattern:string>] [-ints][-floats][-bools][-strings] Shows every property, or a chosen part.";
    }
};

// listPropNames (vtable 0xe83b6c): Execute 0xb3b6b0, GetName 0xb3bb70, GetHelp 0xb3b500.
class cListPropNamesCommand : public cPropertySetCommand {
public:
    using cPropertySetCommand::cPropertySetCommand;
    void Execute(cIArguments *args) override;
    const char *GetName() override { return "listPropNames"; }
    // DEVIATION(prose): 0xb3b500 our wording
    const char *GetHelp(uint32_t) override { return "*Shows the key of every property."; } // 0xb3b500
};

// ---- Property-set expression functions --------------------------------------------------------------------------------
// All five share GetHelp (0xb3b4e0) and deleting destructor (0xb3b4b0, folded with device-cap functions); cIntPropFunction
// and cUintPropFunction also share Evaluate (0xb3b030).

// boolProp(name) (vtables 0xe83e6c / 0xe83e78): Evaluate 0xb3acf0, GetName 0xb3bb40 (shared), GetHelp 0xb3b4e0.
class cBoolPropFunction : public cPropertySetFunction {
public:
    using cPropertySetFunction::cPropertySetFunction;
    Value Evaluate(const char **cursor, void *evaluator) override;
    const char *GetName() override { return "boolProp"; }
    // DEVIATION(prose): 0xb3b4e0 our wording
    const char *GetHelp(uint32_t) override { return "*<name:string>  gives what that property holds"; }
};

// ORIGINAL-BUG: intProp(name) (vtables 0xe83f0c / 0xe83f18) shares Evaluate (0xb3b030) with cUintPropFunction, reading
// AnyUint32 rather than a signed int; GetName 0xb3bb60, GetHelp 0xb3b4e0.
class cIntPropFunction : public cPropertySetFunction {
public:
    using cPropertySetFunction::cPropertySetFunction;
    Value Evaluate(const char **cursor, void *evaluator) override;
    const char *GetName() override { return "intProp"; }
    // DEVIATION(prose): 0xb3b4e0 our wording
    const char *GetHelp(uint32_t) override { return "*<name:string>  gives what that property holds"; }
};

// uintProp(name) (vtables 0xe83f54 / 0xe83f60): Evaluate 0xb3b030 (shared with intProp), GetName 0xb3bbc0, GetHelp 0xb3b4e0.
class cUintPropFunction : public cPropertySetFunction {
public:
    using cPropertySetFunction::cPropertySetFunction;
    Value Evaluate(const char **cursor, void *evaluator) override;
    const char *GetName() override { return "uintProp"; }
    // DEVIATION(prose): 0xb3b4e0 our wording
    const char *GetHelp(uint32_t) override { return "*<name:string>  gives what that property holds"; }
};

// sintProp(name) (vtables 0xe83f80 / 0xe83f8c): Evaluate 0xb3b2f0, GetName 0xb3bba0, GetHelp 0xb3b4e0.
class cSintPropFunction : public cPropertySetFunction {
public:
    using cPropertySetFunction::cPropertySetFunction;
    Value Evaluate(const char **cursor, void *evaluator) override;
    const char *GetName() override { return "sintProp"; }
    // DEVIATION(prose): 0xb3b4e0 our wording
    const char *GetHelp(uint32_t) override { return "*<name:string>  gives what that property holds"; }
};

// floatProp(name) (vtables 0xe83fac / 0xe83fb8): Evaluate 0xb3ae90, GetName 0xb3bb50, GetHelp 0xb3b4e0.
class cFloatPropFunction : public cPropertySetFunction {
public:
    using cPropertySetFunction::cPropertySetFunction;
    Value Evaluate(const char **cursor, void *evaluator) override;
    const char *GetName() override { return "floatProp"; }
    // DEVIATION(prose): 0xb3b4e0 our wording
    const char *GetHelp(uint32_t) override { return "*<name:string>  gives what that property holds"; }
};

static_assert(sizeof(cBoolPropCommand) == 0x14 && sizeof(cUintPropCommand) == 0x14 && sizeof(cIntPropCommand) == 0x14 &&
                  sizeof(cSintPropCommand) == 0x14 && sizeof(cFloatPropCommand) == 0x14 && sizeof(cStringPropCommand) == 0x14 &&
                  sizeof(cListPropsCommand) == 0x14 && sizeof(cListPropNamesCommand) == 0x14,
              "PropCommand sizes");
static_assert(sizeof(cBoolPropFunction) == 0x14 && sizeof(cIntPropFunction) == 0x14 && sizeof(cUintPropFunction) == 0x14 &&
                  sizeof(cSintPropFunction) == 0x14 && sizeof(cFloatPropFunction) == 0x14 && sizeof(cPropExistsFunction) == 0x14,
              "PropFunction sizes");

// 0xb3bc40 (__cdecl): constructs and registers all 8 property commands and 6 property expression functions on `parser`.
void __cdecl RegisterPropCommands(cIBaseParser *parser, cIGZPropertySetString *propertySet);

} // namespace nGZCommandParser
