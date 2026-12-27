// What the live mode panels for pets share (src/ui/PetPanelParts.h). Built /O1 as the game's.
#include "ui/PetPanelParts.h"

#include "gz/cIGZMessage2Standard.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ui/cTSUICommandManager.h"

cITSUIBridge *pet_panel::UIBridge()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
}

bool pet_panel::ForgetDeletedPerson(cIGZWin *panelWindow, void *message, cRZAutoRefCount<cITSPerson> &person)
{
    if (!IsWindowVisibleInHierarchy(panelWindow) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) ||
        standard->GetType() != kMsgObjectDeleted)
        return false;
    if (person && static_cast<int16_t>(person->GetSimObject()->GetObjectId()) ==
                      static_cast<int32_t>(standard->GetData1()))
        person = nullptr;
    return true;
}
