#pragma once
// The commands and expression functions of the graphics configuration script (cTSConfigurationManager's per-device
// script, 0xcd3550). Each works on the device record the parser was given as its state (cIBaseParser::SetContextState).
//
// Standalone shape (docs/standalone-shape.md): real C++ classes with compiler-emitted vtables. 0xcd40a0 and 0xcb9200 are
// the only places the game builds them; once hooked, no live object carries the game's vtables, so the single-family slot
// bodies are in effect through callers and trapped. Bodies folded with other classes (0x24c840, 0x369510, 0xb3b4b0,
// 0xb3bb40..0xb3bbc0, 0xad97b0/0xad97c0) stay mapped. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/ExpressionFunctionBase.h"
#include "ts/cCheatCommand.h"

#include <cstddef>
#include <cstdint>

namespace nGZGraphic4 {
class cIDeviceDX;
}

// The capability names the two query functions know (filled by static initializers 0x140a60 / 0x140a40).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 1107668); // queryIntegerGraphicsDeviceCap
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 1107674); // queryBooleanGraphicsDeviceCap

namespace tsconfig {

struct Device;

using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;
using nGZGraphic4::cIDeviceDX;

// ---- the bases --------------------------------------------------------------------------------------------------------

// A command working on the device record (0x10 bytes): +0xc the record.
class cTSConfigCommand : public gzcmd::cCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x369510 (folded)

    Device *mDevice = nullptr; // +0x0c
};
static_assert(sizeof(cTSConfigCommand) == 0x10, "cTSConfigCommand layout");

// A block command working on the device record (0x44 bytes): +0x40 the record. Its commands are built when the parser
// hands it the record.
class cTSConfigBlockCommand : public gzcmd::cBlockCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override;

    Device *mDevice = nullptr; // +0x40
};
static_assert(sizeof(cTSConfigBlockCommand) == 0x44, "cTSConfigBlockCommand layout");

// An expression function working on the device record (0x10 bytes): +0xc the record.
class cTSConfigFunction : public gzexpr::cExpressionFunction {
public:
    void SetContext(void *parser, void *state) override; // 0x24c840 (folded)

    Device *mDevice = nullptr; // +0x0c
};
static_assert(sizeof(cTSConfigFunction) == 0x10, "cTSConfigFunction layout");

// ---- the option block's commands --------------------------------------------------------------------------------------

// setting <index> (vtable 0xeb9a14): the value the following property lines belong to.
class cOptionSettingCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;           // 0xccfee0
    const char *GetName() override { return "setting"; } // 0xcd32f0
};

// boolProp <name> <value> (vtable 0xeb9a48), in a setting.
class cOptionBoolPropertyCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;            // 0xccfca0
    const char *GetName() override { return "boolProp"; } // 0xb3bb40 (folded)
};

// uintProp <name> <value> (vtable 0xeb9a94).
class cOptionUintPropertyCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;            // 0xcd00f0
    const char *GetName() override { return "uintProp"; } // 0xb3bbc0 (folded)
};

// ORIGINAL-BUG: intProp (vtable 0xeb9ac0) inherits uintProp's Execute, so it stores an unsigned value.
class cOptionIntPropertyCommand : public cOptionUintPropertyCommand {
public:
    const char *GetName() override { return "intProp"; } // 0xb3bb60 (folded)
};

// sintProp <name> <value> (vtable 0xeb9aec).
class cOptionSintPropertyCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;            // 0xccffb0
    const char *GetName() override { return "sintProp"; } // 0xb3bba0 (folded)
};

// floatProp <name> <value> (vtable 0xeb9b18).
class cOptionFloatPropertyCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;             // 0xccfdc0
    const char *GetName() override { return "floatProp"; } // 0xb3bb50 (folded)
};

// ---- the script's commands --------------------------------------------------------------------------------------------

// option <name> ... end (vtable 0xeb9b44): a new option appended to the device.
class cOptionBlockCommand : public cTSConfigBlockCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0xcd3330
    void Execute(cIArguments *args) override;                    // 4: 0xccfba0
    const char *GetName() override { return "option"; }          // 0xcd32e0
    void EndBlock() override;                                    // 9: 0xcd3320
};

// card <deviceId> <name> (vtable 0xeb9bb8), in a vendor block.
class cCardCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;          // 0xccfa20
    const char *GetName() override { return "card"; }  // 0xcd32a0
};

// vendor <name> <vendorId>... ... end (vtable 0xeb9bec): the name of the card's vendor when one of the ids is the card's.
class cVendorCommand : public cTSConfigBlockCommand {
public:
    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0xcd34d0
    void Execute(cIArguments *args) override;                    // 4: 0xcd0290
    const char *GetName() override { return "vendor"; }          // 0xcd3310
};

// logSystemInfo <text> (vtable 0xeb9b7c): a line of the config log.
class cLogSystemInfoCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;                  // 0xccfab0
    const char *GetName() override { return "logSystemInfo"; } // 0xcd32d0
};

// setOption <name> <value> (vtable 0xeb9898): the current value of an option.
class cSetOptionCommand : public cTSConfigCommand {
public:
    void Execute(cIArguments *args) override;              // 0xcd0230
    const char *GetName() override { return "setOption"; } // 0xcd3300
};

// ---- the script's expression functions --------------------------------------------------------------------------------

// getOption(name) (vtables 0xeb98e8 / 0xeb98f4): the current value of an option, 0 without one.
class cGetOptionCommand : public cTSConfigFunction {
public:
    gzexpr::Value Evaluate(const char **cursor, void *evaluator) override; // 0xcceda0
    const char *GetName() override { return "getOption"; }                 // 0xcd32c0
};

// compareDriverBuild(a.b.c.d) (vtables 0xeb9920 / 0xeb992c).
class cCompareDriverBuildCommand : public cTSConfigFunction {
public:
    gzexpr::Value Evaluate(const char **cursor, void *evaluator) override; // 0xccec30
    const char *GetName() override { return "compareDriverBuild"; }        // 0xcd32b0
    const char *GetHelp(uint32_t index) override;                          // 0xccf9e0
};

// The two capability queries (0x14 bytes): +0x10 the device asked (the current one when null).
class cQueryDeviceCapFunction : public cTSConfigFunction {
public:
    explicit cQueryDeviceCapFunction(cIDeviceDX *device) : mCapDevice(device) {}

    cIDeviceDX *mCapDevice; // +0x10
};
static_assert(sizeof(cQueryDeviceCapFunction) == 0x14, "cQueryDeviceCapFunction layout");

class cQueryIntegerDeviceCapFunction : public cQueryDeviceCapFunction {
public:
    using cQueryDeviceCapFunction::cQueryDeviceCapFunction;
    gzexpr::Value Evaluate(const char **cursor, void *evaluator) override; // 0xcb90f0
    const char *GetName() override { return "queryIntegerGraphicsDeviceCap"; } // 0xad97c0 (folded)
};

class cQueryBooleanDeviceCapFunction : public cQueryDeviceCapFunction {
public:
    using cQueryDeviceCapFunction::cQueryDeviceCapFunction;
    gzexpr::Value Evaluate(const char **cursor, void *evaluator) override; // 0xcb9040
    const char *GetName() override { return "queryBooleanGraphicsDeviceCap"; } // 0xad97b0 (folded)
};

// 0xcb9200 (__cdecl): the two capability queries registered with `parser`.
void __cdecl RegisterDeviceCapFunctions(cIBaseParser *parser, cIDeviceDX *device);
// 0xcd40a0 (__cdecl): the script's commands and functions registered with `parser`.
void __cdecl RegisterConfigurationCommands(cIBaseParser *parser);

// ---- the cheat console's graphics commands ------------------------------------------------------------------------------

// vsync on|off (0x0c bytes, the game's vtable 0xeb7954).
class cVSyncCheat : public cCheatCommand {
public:
    void Execute(cIArguments *args) override;             // 4: 0xcb91b0
    const char *GetName() override { return "vsync"; }    // 5: 0xcb91f0
    const char *GetDescription() override;                // 10: 0xcb91a0
};
static_assert(sizeof(cVSyncCheat) == 0xc, "cVSyncCheat layout");

// 0xcb92e0 (__cdecl): vsync and the capability queries (of no device) registered with `parser`.
void __cdecl RegisterGraphicsCheats(cIBaseParser *parser);

} // namespace tsconfig
