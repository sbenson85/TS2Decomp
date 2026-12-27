// cTSMainToolbar::OpenPieMenu (src/ui/cTSMainToolbar.h): what the selected Sim can do with an object, for the player to pick.
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h"     // GetCachedServiceObjectD
#include "rz/StaticGetters.h"    // GZCOM
#include "simantics/cTSInteraction.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/UINameText.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinPieMenu.h"

using namespace toolbar;

void cTSMainToolbar::OpenPieMenu(uint32_t objectId, uint32_t otherObjectId)
{
    constexpr int32_t kFirstItemId = 1000;
    constexpr uint32_t kDefaultItemImages = 0x98000000;
    constexpr int32_t kItemPicked = 0x16cce0e6; // DoModal's answer
    constexpr uint32_t kWindowIid = 0x22ba0121;

    ifaces::GscObjectTable *const objects = ObjectTable();
    if (!objects) return;
    const auto find = [objects](uint32_t id) {
        return static_cast<ifaces::cTSObject *>(objects->FindObject(static_cast<int32_t>(id)));
    };
    ifaces::cTSObject *const object = find(objectId);
    const cRZAutoRefCount<ifaces::cITSPerson> person(objects->GetSelectedPerson());
    if (!object || !object->IsAvailable() || !person) return;
    if ((person->IsAutonomyForced() || person->GetPersonFlags9EBit3() || person->IsPet()) && !ControlsPets()) return;
    auto *const bridge = static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge());
    if (!bridge) return;

    int32_t cursorX = 0;
    int32_t cursorY = 0;
    if (auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())) windows->GetCursorPos(&cursorX, &cursorY);

    auto *const actor = As<cITSPerson>(person.Get());
    cRZAutoRefCount<cITSInteractionContainer> interactions;
    if (!bridge->CreateInteractions(actor, As<cITSObject>(object), cITSInteractionContainer::kIid, interactions.AsPPVoid()))
        return;
    if (otherObjectId != 0) {
        if (ifaces::cTSObject *const other = objects->GetObjectById(static_cast<int32_t>(otherObjectId)))
            bridge->ListInteractions(actor, As<cITSObject>(other), interactions.Get());
    }
    const uint32_t count = interactions->GetCount();
    if (count == 0) return;
    interactions->Sort(cITSInteractionContainer::kMenuOrder);

    cRZAutoRefCount<cITSWinPieMenu> menu;
    GZCOM()->GetClassObject(cTSWinPieMenu::kClassId, cITSWinPieMenu::kIID, menu.AsPPVoid());
    cRZAutoRefCount<cIGZWin> window;
    menu->QueryInterface(kWindowIid, window.AsPPVoid());
    menu->SetPerson(As<cIGZUnknown>(person.Get()));
    cRZString firstName("???");
    cRZString lastName;
    As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo())->CopyCatalogName(&firstName);
    As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo())->CopyCatalogDescription(&lastName);
    window->SetCaption(ui_text::JoinFullName(&firstName, &lastName));

    for (uint32_t i = 0; i < count; ++i) {
        if (cITSInteraction *const interaction = interactions->Get(i)) {
            const cRZString label(interaction->GetName()->ToChar());
            menu->AddItem(kFirstItemId + static_cast<int32_t>(i), &label, kDefaultItemImages, interaction);
        }
    }

    int32_t picked = -1;
    if (menu->DoModal(static_cast<int32_t>(objectId), cursorX, cursorY, &picked) != kItemPicked) return;
    ifaces::cTSObject *const objectNow = find(objectId); // it may have gone while the menu was open
    if (!objectNow || !objectNow->IsAvailable()) return;
    if (cITSInteraction *const interaction = interactions->Get(picked - kFirstItemId)) {
        bridge->DoInteraction(interaction);
        mInteractionChosen = true;
    }
}
