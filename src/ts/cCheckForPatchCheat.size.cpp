#include "ts/cCheckForPatchCheat.h"

#include "app/cTSWinCheatConsole.h" // AcquireCheatSystem
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "ts/cITSCheatSystem.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

void __cdecl cCheckForPatchCheat::Register()
{
    auto *const cheat = new cCheckForPatchCheat;
    ScopedRef system{nullptr};
    appdebugger::AcquireCheatSystem(&system);
    if (system.mObject != nullptr) static_cast<cITSCheatSystem *>(system.mObject)->AddCommand(cheat);
    system.ReleaseObject();
}

void cCheckForPatchCheat::Execute(nGZCommandParser::cIArguments *args)
{
    const bool on = args->TakeSwitch("on");
    if (!on && !args->TakeSwitch("off")) throw nGZCommandParser::cError("options: -on|-off\n");

    ScopedRef settings{nullptr};
    AcquireSettingsService(&settings);
    const GZServiceString key("checkForPatch");
    gz::AnyBoolean value(on);
    static_cast<cIGZPropertySetString *>(settings.mObject)->SetProperty(&key, &value);
    settings.ReleaseObject();
}

const char *cCheckForPatchCheat::GetName() { return "autoPatch"; }

// DEVIATION(prose): 0x1d0a5b the game's own sentence is another one.
const char *cCheckForPatchCheat::GetDescription()
{
    return "[-on|-off] whether the content browser looks for patches of the game\n";
}

void __fastcall cCheckForPatchCheatAdapters::Execute(cCheckForPatchCheat *self, void *, nGZCommandParser::cIArguments *args)
{
    self->cCheckForPatchCheat::Execute(args);
}
const char *__fastcall cCheckForPatchCheatAdapters::GetName(cCheckForPatchCheat *self)
{
    return self->cCheckForPatchCheat::GetName();
}
const char *__fastcall cCheckForPatchCheatAdapters::GetDescription(cCheckForPatchCheat *self)
{
    return self->cCheckForPatchCheat::GetDescription();
}
