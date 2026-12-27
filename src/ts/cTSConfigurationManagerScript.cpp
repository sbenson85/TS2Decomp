// cTSConfigurationManager's start-up files: the per-device configuration script it runs, the config log it writes and
// the upload target of that log. See cTSConfigurationManager.h.
#include "ts/cTSConfigurationManager.h"

#include "app/AppInit.h"
#include "app/AppServices2.h" // AcquireTestingService
#include "app/FileSystemService.h"
#include "app/ReportText.h" // cRZDate, cRZTime
#include "game/owned.h"
#include "game/vtable.h" // As<>
#include "gz/CommandParser.h"
#include "gz/PropCommands.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cIGZAny.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSConfigurationManagerCommands.h"

#include <list>

TS2_OWNED_STATIC(const char *, 10899ec); // "configParserErrorCode"

namespace {

using tsconfig::Device;
using tsconfig::NamedId;
using tsconfig::Option;

constexpr uint32_t kOptionScriptFiles = 0x4c9f74fe;  // the configuration script's candidate paths
constexpr uint32_t kOptionLogDirectory = 0x4d4896ba; // the config log's directory
constexpr uint32_t kParserClass = 0xeaaad987, kParserIid = 0x95035f4;
constexpr uint32_t kPropertyServiceClass = 0x0ac1887e;

// The script variables named after the device's flag bits, numbers and machine strings, by index.
constexpr NamedId kFlagNames[] = {{"MMX", 0}, {"FPU", 1}, {"fixedFunctionHWTnL", 2}, {"appControlledAA", 3}, {}};
constexpr NamedId kNumberNames[] = {
    {"cpuSpeed", 0},          {"driverBuild", 1},
    {"memory", 2},            {"freeMemory", 3},
    {"screenWidth", 4},       {"screenHeight", 5},
    {"screenBPP", 6},         {"screenRefresh", 7},
    {"deviceNumber", 8},      {"monitorAspect", 9},
    {"textureMemory", 10},    {"textureStages", 11},
    {"maxVertexProgramVersionHWMajor", 12}, {"maxVertexProgramVersionHWMinor", 13},
    {"maxPixelProgramVersionMajor", 14},    {"maxPixelProgramVersionMinor", 15},
    {}};
constexpr NamedId kStringNames[] = {
    {"userName", 0},        {"appName", 1},           {"version", 2},      {"osVersion", 3},
    {"computerName", 4},    {"CPU", 5},               {"appDriverName", 6}, {"appDriverVersion", 7},
    {"monitorName", 8},     {"monitorAspectString", 9}, {"driverName", 10}, {"driverVersion", 11},
    {"cardNameText", 12},   {"cardChipset", 13},      {"soundDriverName", 14}, {"soundCardName", 15},
    {"buildType", 16},      {}};
constexpr uint32_t kFlagCount = 4, kNumberCount = 16, kStringCount = 17;
constexpr uint32_t kComputerNameString = 4;

// Whether the testing cheats are on (the property manager's testingCheatsEnabled).
bool TestingCheatsOn()
{
    ScopedRef service{nullptr};
    if (RZFramework()) as2::AcquireTestingService(service);
    auto *manager = static_cast<cIGZPropertyManagerString *>(service.mObject);
    if (!manager) return false;
    gz::AnyBoolean enabled(0);
    const GZServiceString key("testingCheatsEnabled");
    if (manager->GetPropertySet()->HasProperty(&key)) manager->GetPropertySet()->GetPropertyValue(&key, &enabled);
    service.ReleaseObject();
    return enabled.mValue != 0;
}

// A parser of the script's own, released at scope end (also when the script throws).
struct ParserRef {
    nGZCommandParser::cIBaseParser *parser = nullptr;
    ParserRef() = default;
    ParserRef(const ParserRef &) = delete;
    ParserRef &operator=(const ParserRef &) = delete;
    ~ParserRef()
    {
        if (parser) parser->Release();
    }
};

} // namespace

namespace tsconfig {

const char *__cdecl NameOfId(int32_t id, const NamedId *table)
{
    for (; table->name; ++table) {
        if (table->id == id) return table->name;
    }
    return "unknown";
}

cRZString *__cdecl SplitOffHead(cRZString *head, cRZString *text, const char *delimiters)
{
    ::new (head) cRZString(*text);
    text->mString.clear();
    if (!delimiters) return head;
    const size_t at = head->mString.find_first_of(delimiters);
    if (at == std::string::npos) return head;
    text->mString = head->mString.substr(at + 1);
    head->mString.resize(at);
    return head;
}

} // namespace tsconfig

uint8_t cTSConfigurationManager::GetUploadTarget(cIGZString *server, cIGZString *directory, cIGZString *path)
{
    cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    cRZString value;
    bool upload = false;
    if (commandLine->IsSwitchPresent(cRZString("uploadLog"), value, true)) {
        reinterpret_cast<cRZStringHelpers *>(&value)->LowerCase();
        upload = value.mString == "on";
    }
    if (!upload) upload = TestingCheatsOn();
    if (!upload || mLogPath.mString.Strlen() == 0) {
        path->Erase(0, 0xffffffff);
        server->Erase(0, 0xffffffff);
        directory->Erase(0, 0xffffffff);
        return 0;
    }
    cRZString host("studiotech.max.ad.ea.com");
    cRZString folder("pub/incoming/configs/");
    cRZString target;
    if (commandLine->IsSwitchPresent(cRZString("configLog"), target, true)) {
        cRZString word(target);
        reinterpret_cast<cRZStringHelpers *>(&word)->LowerCase();
        if (word.mString == "off") return 0;
        // Anything but "on" names the server before the first '/' and the directory after it.
        if (word.mString != "on" && !target.mString.empty()) {
            tsconfig::RawStringMember head;
            tsconfig::SplitOffHead(&head.mString, &target, "/");
            host.mString = head.mString.mString;
            if (!target.mString.empty()) folder.mString = target.mString;
        }
    }
    *path = mLogPath.mString;
    *server = host;
    *directory = folder;
    return 1;
}

void cTSConfigurationManager::RunConfigurationScript(Device *device)
{
    std::list<GZString, GZServiceAllocator<GZString>> candidates; // the game's strings and nodes: the service allocator
    appinit::GetAppOptionList(kOptionScriptFiles, &candidates, 1, 0, -1);
    cRZString script;
    bool found = false;
    for (const GZString &candidate : candidates) {
        script.mString.assign(candidate.data(), candidate.size());
        found = cRZFile::PathExists(script);
        if (found) break;
    }
    if (!found) throw nGZCommandParser::cError("configuration script could not be found");

    ParserRef ref;
    GZCOM()->GetClassObject(kParserClass, kParserIid, &ref.parser);
    nGZCommandParser::cIBaseParser *const parser = ref.parser;
    parser->Initialise(1);
    parser->SetContextState(device);
    tsconfig::RegisterConfigurationCommands(parser);
    nGZCommandParser::RegisterPropCommands(parser, &device->mVariables);
    tsconfig::RegisterDeviceCapFunctions(parser, static_cast<nGZGraphic4::cIDeviceDX *>(device->mDevice));

    cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    cRZString value;
    parser->RunExpandedText("cardConfig", "0");
    if (commandLine->IsSwitchPresent(cRZString("cardConfig"), value, true))
        parser->RunExpandedText("cardConfig", value.ToChar());
    if (commandLine->IsSwitchPresent(cRZString("softwareRendering"))) parser->RunExpandedText("cardConfig", "1");
    parser->RunExpandedText("isNewDevice", uint32_t(mActiveDevice) == device->mIndex ? "0" : "1");
    parser->RunExpandedText("isCardFound", device->mCardFound ? "1" : "0");
    parser->RunExpandedText("cardName", device->mCardName.c_str());
    parser->RunExpandedText("cardVendor", device->mCardVendor.c_str());
    cRZString number;
    number.Sprintf("%u", 1u);
    parser->RunExpandedText(ts2_rva_10899ec, number.ToChar());
    for (uint32_t i = 0; i < kFlagCount; ++i) {
        number.Sprintf("%d", (device->mFlags >> i) & 1);
        parser->RunExpandedText(tsconfig::NameOfId(int32_t(i), kFlagNames), number.ToChar());
    }
    for (uint32_t i = 0; i < kNumberCount; ++i) {
        char text[0x20];
        nGZCommandParser::FormatGeneral(device->mNumbers[i], text, sizeof(text), 6);
        parser->RunExpandedText(tsconfig::NameOfId(int32_t(i), kNumberNames), text);
    }
    for (uint32_t i = 0; i < kStringCount; ++i)
        parser->RunExpandedText(tsconfig::NameOfId(int32_t(i), kStringNames),
                                device->mMachine.mFirst[i].mString.c_str());
    parser->RunFile(script.ToChar(), 0);
    parser->Shutdown();
}

void cTSConfigurationManager::WriteConfigLog()
{
    cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    cRZString value;
    if (commandLine->IsSwitchPresent(cRZString("cardConfig"), value, true)) return;
    if (commandLine->IsSwitchPresent(cRZString("writeLog"), value, true)) {
        reinterpret_cast<cRZStringHelpers *>(&value)->LowerCase();
        if (value.mString == "off") return;
    }
    if (mDevices.empty()) return;
    CachedFileSystem(); // asked for and not used
    appinit::GetAppOptionText(kOptionLogDirectory, &mLogPath.mString, 1, 0, -1);
    mLogPath.mString.mString += mDevices[0]->mMachine.mFirst[kComputerNameString].mString;
    mLogPath.mString += "-config-log.txt";
    mLog.SetPath(mLogPath.mString);
    mLog.Open(2, 1, 1);
    if (!mLog.IsOpen()) return;

    const appbase::cRZDate today;
    const appbase::cRZTime now;
    cRZString date;
    today.Format(&date, 0);
    LogLine("Log generated on %s, %02d:%02d", date.ToChar(), now.GetHour(), now.GetMinute());
    LogLine("");
    for (const Device *device : mDevices) {
        // ORIGINAL-BUG: the script's text is used as the format.
        for (const std::string &text : device->mText) LogLine(text.c_str());
    }
    LogLine("");
    LogLine("Global properties");
    LogLine("-----------------");
    LogProperties(mSettings.mObject);
    LogLine("");
    for (Device *device : mDevices) {
        LogLine("Device %d", device->mIndex);
        LogLine("--------");
        LogLine("");
        LogDevice(device);
    }
    mLog.Close();
}

void cTSConfigurationManager::LogDevice(Device *device)
{
    LogOptions(device);
    LogLine("Option properties");
    LogLine("-----------------");
    LogProperties(&device->mApplied);
    LogLine("Device properties");
    LogLine("-----------------");
    LogProperties(&device->mVariables);
}

void cTSConfigurationManager::LogOptions(const Device *device)
{
    LogLine("Options");
    LogLine("-------");
    for (const Option &option : device->mOptions)
        LogLine("uintProp %s %u #default: %u", option.mName.c_str(), option.mCurrent, option.mSaved);
    LogLine("");
}

void cTSConfigurationManager::LogProperties(cIGZPropertySetString *set)
{
    GZServiceString name;
    void *value = nullptr;
    for (bool more = set->GetFirst(&name, &value); more; more = set->GetNext(&name, &value)) {
        const uint32_t type = As<ifaces::cIGZAny>(value)->GetType();
        const char *const key = name.c_str();
        if (type == gzany::kTypeBoolean)
            LogLine("boolProp   %s %s", key, static_cast<gz::AnyBoolean *>(value)->mValue ? "true" : "false");
        else if (type == gzany::kTypeSint32)
            LogLine("sintProp   %s %d", key, static_cast<gz::AnySint32 *>(value)->mValue);
        else if (type == gzany::kTypeUint32)
            LogLine("uintProp   %s %u", key, static_cast<gz::AnyUint32 *>(value)->mValue);
        else if (type == gzany::kTypeFloat32)
            LogLine("floatProp  %s %g", key, double(static_cast<gz::AnyFloat32 *>(value)->mValue));
        else if (type == gzany::kTypeString)
            LogLine("stringProp %s %s", key, static_cast<gz::AnyString *>(value)->mString->ToChar());
    }
    LogLine("");
}
