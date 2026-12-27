// The last factories of three COM directors (cGZWinCOMDirector, cGZUIScriptCOMDirector, cGZExpatCOMDirector) and the windows
// they make: every object of these classes comes from its factory, so its constructor, destructor and slots are in effect
// through it. cGZWinDebugDisplay has one more maker, cTSWinProcSceneGraph's 0x5bd979 (not ours yet), which calls the
// constructor: hooked too.
#include "hook/hooks.h"
#include "gz/cGZExpatTester.h"
#include "gz/cGZWinDebugDisplay.h"
#include "ui/cGZWinCustom.h"
#include "ui/cGZWinTextTicker.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinDebugDisplay_Create", 0x92f627, 25, 0x5de81f20, reinterpret_cast<void *>(&cGZWinDebugDisplay::Create)},
    {"cGZWinDebugDisplay_Construct", 0x934027, 32, 0xe17e5b0a,
     reinterpret_cast<void *>(&cGZWinDebugDisplayAdapters::Construct)},
    {"cGZWinTextTicker_Create", 0x92f6c0, 25, 0x665c4234, reinterpret_cast<void *>(&cGZWinTextTicker::Create)},
    {"cGZWinCustom_Create", 0x85b28c, 32, 0x59a35fcd, reinterpret_cast<void *>(&cGZWinCustom::Create)},
    {"cGZExpatTester_Create", 0x1ab28e, 22, 0x144f91de, reinterpret_cast<void *>(&cGZExpatTester::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
