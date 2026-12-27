// The standalone object dialogs' COM factories; every other body of theirs runs only in the objects these make.
#include "hook/hooks.h"
#include "ui/cTSWinProcBugCollection.h"
#include "ui/cTSWinProcGiveGift.h"
#include "ui/cTSWinProcGoOnHoneymoonDialog.h"
#include "ui/cTSWinProcWitchSpellbook.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcGiveGift_Create", 0x6fe89a, 32, 0x92d90204, reinterpret_cast<void *>(&cTSWinProcGiveGift::Create)},
    {"cTSWinProcGoOnHoneymoonDialog_Create", 0x70edb4, 32, 0x79c01202,
     reinterpret_cast<void *>(&cTSWinProcGoOnHoneymoonDialog::Create)},
    {"cTSWinProcBugCollection_Create", 0x71544c, 32, 0x6042a4d2,
     reinterpret_cast<void *>(&cTSWinProcBugCollection::Create)},
    {"cTSWinProcWitchSpellbook_Create", 0x71be3e, 32, 0x0823feec,
     reinterpret_cast<void *>(&cTSWinProcWitchSpellbook::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
