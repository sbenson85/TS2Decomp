#include "app/AppServices3.h"

#include "app/AppInit.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h"


namespace appservices3 {

namespace {
constexpr uint32_t kIniPathOption = 0x6c253729;
} // namespace

// 0xc2b078.
void __cdecl AppendIniCommandLine()
{
    cRZString path;
    path.Construct();
    appinit::GetAppOptionText(kIniPathOption, &path, 1, 0, 0xffffffffu);
    if (cRZFile::PathExists(*path.AsInterface())) {
        cRZString section("CommandLine");
        cTSIniFile ini(*path.AsInterface(), nullptr);
        cRZString value;
        bool found;
        {
            cRZString key("Append");
            found = ini.GetString(*section.AsInterface(), *key.AsInterface(), value.AsInterface());
        }
        if (found) {
            cIGZCmdLine *commandLine = RZFramework()->CommandLine();
            cRZCmdLine parsed(value.ToChar());
            for (int32_t i = 0; parsed.ArgC() > 0 && i < parsed.ArgC(); ++i) {
                cRZString argument(parsed.ArgV(i));
                commandLine->InsertArgument(*argument.AsInterface(), commandLine->ArgC());
            }
        }
    }
    path.Destruct();
}

} // namespace appservices3
