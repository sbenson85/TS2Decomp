#include "ts/cAgeSimsCheat.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cGZFramework.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"

#include <new>

namespace {

constexpr uint32_t kSettingsService = 0x0ac1887e;
constexpr uint32_t kPropertySetIid = 0x4bb0d269;
constexpr char kAgeSimsCheatProperty[] = "bAgeSimsCheat";

} // namespace

cAgeSimsCheat *__cdecl cAgeSimsCheat::Create()
{
    return new (std::nothrow) cAgeSimsCheat;
}

void cAgeSimsCheat::Execute(nGZCommandParser::cIArguments *args)
{
    const char *const *const positional = args->PositionalExactly(1);
    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
    const bool enabled = parser->EvalBool(positional[0]);
    gz::AnyBoolean value(enabled);

    RZAutoRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) {
        As<ifaces::cGZFramework>(framework)->GetSystemService(kSettingsService, kPropertySetIid, &settings.mObject);
    }
    GZServiceString key(kAgeSimsCheatProperty);
    // Original does not null-check settings before SetProperty (always present in game).
    static_cast<cIGZPropertySetString *>(settings.mObject)->SetProperty(&key, &value);
    settings.ReleaseObject();
}

const char *cAgeSimsCheat::GetName()
{
    return "AgeSimsCheat";
}

const char *cAgeSimsCheat::GetDescription()
{
    return "Usage:  AgeSimsCheat <on|off>";
}
