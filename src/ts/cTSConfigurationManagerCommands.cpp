// The graphics configuration script's commands and functions. See cTSConfigurationManagerCommands.h.
#include "ts/cTSConfigurationManagerCommands.h"

#include "gz/ExpressionEvaluator.h" // ExpectChar
#include "gz/GraphicServices.h"
#include "gz/ParserFunctions.h" // ReadName
#include "gz/cArguments.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSConfigurationManager.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace tsconfig {

namespace {

using nGZCommandParser::cError;
using nGZCommandParser::NameToken;
using nGZGraphic4::cIDeviceEnum;

constexpr int32_t kScalarType = 1; // gzexpr::Value::type of a number

gzexpr::Value Scalar(float x) { return gzexpr::Value{{x, 0.0f, 0.0f, 0.0f}, kScalarType}; }

// A function's "(name)" argument. The name is not terminated: it points into the expression's text.
NameToken ReadBracketedName(const char **cursor)
{
    nGZCommandParser::ExpectChar(cursor, '(');
    NameToken name;
    nGZCommandParser::ReadName(&name, cursor);
    nGZCommandParser::ExpectChar(cursor, ')');
    return name;
}

cIDeviceEnum *DeviceEnumOf(cIDeviceDX *device)
{
    if (!device) device = nGZGraphic4::GetCurrentDeviceCached();
    return static_cast<cIDeviceEnum *>(device->GetDeviceEnumConst());
}

// The setting list a property line of the option block appends to (the current value of the current option).
Value &CurrentValue(Device &device)
{
    if (device.mValueIndex < 0) throw cError("no setting command specified");
    return device.mOptions[device.mOptionIndex].mValues[device.mValueIndex];
}

// x86 conversion of a float to a 32-bit integer: out of range gives the "integer indefinite" value.
int32_t FloatToInt32(float f)
{
    if (f >= -2147483648.0f && f < 2147483648.0f) return static_cast<int32_t>(f);
    return INT32_MIN;
}

// x86 truncation of a float to the low dword of a 64-bit integer (the game's _ftol3), without undefined behaviour.
uint32_t FloatToUint32(float f)
{
    if (f >= -9223372036854775808.0f && f < 9223372036854775808.0f) {
        return static_cast<uint32_t>(static_cast<int64_t>(f));
    }
    return 0;
}

} // namespace

void cTSConfigCommand::SetContext(cIBaseParser *parser, void *state)
{
    cCommand::SetContext(parser, state);
    mDevice = static_cast<Device *>(state);
}

void cTSConfigBlockCommand::SetContext(cIBaseParser *parser, void *state)
{
    cBlockCommand::SetContext(parser, state);
    mDevice = static_cast<Device *>(state);
}

void cTSConfigFunction::SetContext(void *parser, void *state)
{
    cExpressionFunction::SetContext(parser, state);
    mDevice = static_cast<Device *>(state);
}

// ---- the option block ---------------------------------------------------------------------------------------------------

void cOptionSettingCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(1);
    const uint32_t index = mParser->EvalUint(argv[0]);
    mDevice->mValueIndex = static_cast<int32_t>(index);
    std::vector<Value> &values = mDevice->mOptions[mDevice->mOptionIndex].mValues;
    if (values.size() <= index) values.resize(index + 1);
}

void cOptionBoolPropertyCommand::Execute(cIArguments *args)
{
    Value &value = CurrentValue(*mDevice);
    const char *const *argv = args->PositionalExactly(2);
    const uint8_t flag = mParser->EvalBool(argv[1]);
    value.mBooleans.push_back(Setting{GZString(argv[0]), flag});
}

void cOptionUintPropertyCommand::Execute(cIArguments *args)
{
    Value &value = CurrentValue(*mDevice);
    const char *const *argv = args->PositionalExactly(2);
    const uint32_t fromFloat = FloatToUint32(mParser->EvalFloat(argv[1]));
    // Both evaluations run (the parser may report an error from either); the float one gives the stored value.
    (void)mParser->EvalUint(argv[1]);
    value.mUint32s.push_back(Setting{GZString(argv[0]), fromFloat});
}

void cOptionSintPropertyCommand::Execute(cIArguments *args)
{
    Value &value = CurrentValue(*mDevice);
    const char *const *argv = args->PositionalExactly(2);
    const int32_t fromFloat = FloatToInt32(mParser->EvalFloat(argv[1]));
    (void)mParser->EvalInt(argv[1]); // evaluated too; the float conversion is what is stored
    value.mSint32s.push_back(Setting{GZString(argv[0]), static_cast<uint32_t>(fromFloat)});
}

void cOptionFloatPropertyCommand::Execute(cIArguments *args)
{
    Value &value = CurrentValue(*mDevice);
    const char *const *argv = args->PositionalExactly(2);
    const float number = mParser->EvalFloat(argv[1]);
    uint32_t bits = 0;
    std::memcpy(&bits, &number, sizeof(bits));
    value.mFloats.push_back(Setting{GZString(argv[0]), bits});
}

// ---- the script's commands ----------------------------------------------------------------------------------------------

void cOptionBlockCommand::SetContext(cIBaseParser *parser, void *state)
{
    cTSConfigBlockCommand::SetContext(parser, state);
    AddCommand(new cOptionSettingCommand);
    AddCommand(new cOptionBoolPropertyCommand);
    AddCommand(new cOptionIntPropertyCommand);
    AddCommand(new cOptionSintPropertyCommand);
    AddCommand(new cOptionUintPropertyCommand);
    AddCommand(new cOptionFloatPropertyCommand);
}

void cOptionBlockCommand::Execute(cIArguments *args)
{
    mParser->PushOpenBlock(this);
    const char *const *argv = args->PositionalExactly(1);
    const size_t index = mDevice->mOptions.size();
    mDevice->mOptionIndex = static_cast<int32_t>(index);
    mDevice->mOptions.resize(index + 1);
    mDevice->mOptions.back().mName = argv[0];
    mDevice->mValueIndex = -1;
}

void cOptionBlockCommand::EndBlock() { mDevice->mOptionIndex = -1; }

void cCardCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    // Only inside a vendor block that matched, and only for the first card found.
    if (mDevice->mText40.empty() || mDevice->mCardFound) return;
    if (StringKeyParser::ParseNumber(argv[0]) == mDevice->mDeviceId) {
        mDevice->mCardFound = 1;
        mDevice->mCardName = argv[1];
        mParser->RunExpandedText("isCardFound", mDevice->mCardFound ? "1" : "0");
        mParser->RunExpandedText("cardName", argv[1]);
    }
}

void cVendorCommand::SetContext(cIBaseParser *parser, void *state)
{
    cTSConfigBlockCommand::SetContext(parser, state);
    AddCommand(new cCardCommand);
}

void cVendorCommand::Execute(cIArguments *args)
{
    mParser->PushOpenBlock(this);
    uint32_t count;
    const char *const *argv = args->Positional(&count, 2, 0x7fffffff);
    mDevice->mText40.clear();
    if (mDevice->mCardFound) return;
    const char *const name = argv[0];
    for (int32_t i = 1; i < static_cast<int32_t>(count); ++i) {
        if (StringKeyParser::ParseNumber(argv[i]) != mDevice->mVendorId) continue;
        mDevice->mText40 = name;
        mDevice->mCardVendor = name;
        mParser->RunExpandedText("cardVendor", name);
    }
}

void cLogSystemInfoCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(1);
    mDevice->mText.push_back(argv[0]);
}

void cSetOptionCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    const uint32_t value = mParser->EvalUint(argv[1]);
    if (!mDevice->SetOption(argv[0], value)) throw cError("Unknown option: '%s'", argv[0]);
}

// ---- the script's expression functions ----------------------------------------------------------------------------------

gzexpr::Value cGetOptionCommand::Evaluate(const char **cursor, void *)
{
    const NameToken name = ReadBracketedName(cursor);
    // ORIGINAL-BUG: the name is not terminated, so it is compared together with the rest of the line.
    return Scalar(static_cast<float>(mDevice->GetOption(name.text)));
}

gzexpr::Value cCompareDriverBuildCommand::Evaluate(const char **cursor, void *)
{
    static constexpr char kInvalid[] = "invalid driver format - must be of form 6.1.2.4520";
    // ORIGINAL-BUG: a name is only letters and digits, so a dotted build never reaches the closing bracket and every call
    // from a script throws before the code below.
    const NameToken name = ReadBracketedName(cursor);
    int asked[4];
    if (std::sscanf(name.text, "%d.%d.%d.%d", &asked[0], &asked[1], &asked[2], &asked[3]) != 4) throw cError(kInvalid);
    int own[4];
    if (std::sscanf(mDevice->mText88.c_str(), "%d.%d.%d.%d", &own[0], &own[1], &own[2], &own[3]) != 4)
        throw cError(kInvalid);
    // The original never compares the two builds: a well-formed pair reads as equal.
    return Scalar(0.0f);
}

// DEVIATION(prose): 0xccf9e0 our wording
const char *cCompareDriverBuildCommand::GetHelp(uint32_t)
{
    return "Ranks a build number such as 6.1.4.5420 against the installed driver's: -1 older, 0 the same, "
           "1 newer.";
}

gzexpr::Value cQueryBooleanDeviceCapFunction::Evaluate(const char **cursor, void *)
{
    const NameToken name = ReadBracketedName(cursor);
    const int32_t cap = ts2_rva_1107674.LookupToken(name.text, name.length);
    return Scalar(DeviceEnumOf(mCapDevice)->HasProcessingCap(cap) ? 1.0f : 0.0f);
}

gzexpr::Value cQueryIntegerDeviceCapFunction::Evaluate(const char **cursor, void *)
{
    const NameToken name = ReadBracketedName(cursor);
    const int32_t cap = ts2_rva_1107668.LookupToken(name.text, name.length);
    return Scalar(static_cast<float>(DeviceEnumOf(mCapDevice)->GetLimit(cap)));
}

// ---- registration -------------------------------------------------------------------------------------------------------

__declspec(noinline) void __cdecl RegisterDeviceCapFunctions(cIBaseParser *parser, cIDeviceDX *device)
{
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cQueryIntegerDeviceCapFunction(device)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cQueryBooleanDeviceCapFunction(device)));
}

void __cdecl RegisterConfigurationCommands(cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new cOptionBlockCommand));
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new cVendorCommand));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cCompareDriverBuildCommand));
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new cLogSystemInfoCommand));
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new cSetOptionCommand));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cGetOptionCommand));
}

// ---- the cheat console's graphics commands ------------------------------------------------------------------------------

void cVSyncCheat::Execute(cIArguments *args)
{
    constexpr uint32_t kWaitForRefresh = 1; // cDeviceSettings::mFlags

    args->CheckSwitchesUsed();
    const char *const value = args->PositionalExactly(1)[0];
    nGZGraphic4::SetCurrentDeviceFlag(kWaitForRefresh, static_cast<cIBaseParser *>(mParser)->EvalBool(value));
}

const char *cVSyncCheat::GetDescription()
{
    // DEVIATION(prose): 0xcb91a0 our wording
    return "[on|off] Shows each frame with the screen's refresh.";
}

__declspec(noinline) void __cdecl RegisterGraphicsCheats(cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new cVSyncCheat));
    RegisterDeviceCapFunctions(parser, nullptr);
}

} // namespace tsconfig
