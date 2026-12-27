#include "app/AppCOMDirectors.h"

#include "app/AppInit.h"
#include "rz/COMDirectors.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/RZCOMDllDirectorShape.h"

namespace appcom {

namespace {

// The string of the switch test, destroyed when an exception leaves the call (the original's unwind
// action for the state in which the string exists).
struct SwitchName {
    cRZString text;
    SwitchName() { text.Construct("nosound"); }
    SwitchName(const SwitchName &) = delete;
    ~SwitchName() { text.Destruct(); }
};

void AddToRoot(rz::cRZCOMDllDirector *director)
{
    // The root director's AddDirector (the getter is called first, then GetCOMDirector, as in the original).
    GetCOMDirector()->AddDirector(director);
}

} // namespace

void AddAudioDirector()
{
    cIGZFrameWork *framework = RZFramework();
    cIGZCmdLine *commandLine = framework->CommandLine();
    bool present;
    {
        SwitchName name;
        present = commandLine->IsSwitchPresent(*name.text.AsInterface());
    }
    if (present) return;
    comdir::AudioDirector *audio = comdir::GetAudioDirector();
    AddToRoot(audio);
    comdir::GetAudioDirector()->OnStart(GZCOM());
}

} // namespace appcom
