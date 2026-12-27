#include "simantics/ActionStringInteraction.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "world/GlobalMenuSim.h"

namespace {

constexpr int kArgumentCount = 4;
// The attribute of the person's object whose value the interaction keeps as its word +0x32.
constexpr uint32_t kAttributeInteractionWord = 0x65;

// Puts the interaction in the lists `person` keeps during an autonomy search: interactions and, in step with them, the table
// entries they are scored with.
void AddToSearch(cITSInteraction *interaction, ifaces::cITSPerson *person)
{
    auto *const interactions = static_cast<ServiceRefVector *>(person->GetActionStringInteractions());
    auto *const entries = static_cast<ServiceRefVector *>(person->GetActionStringEntries());
    if (!interactions || !entries) return;

    interactions->PushBack(interaction);

    ifaces::InteractionTableEntry *const checked = As<ifaces::SimServiceC>(GetCachedSingletonC())->GetCheckRecorder();
    cRZAutoRefCount<cITSTreeTableEntry> entry;
    GZCOM()->GetClassObject(cTSTreeTableEntry::kClassId, cTSTreeTableEntry::kInterfaceId, entry.AsPPVoid());
    entry->CopyFrom(As<cITSTreeTableEntry>(checked));
    entries->PushBack(entry.Get());
}

} // namespace

void __cdecl SetCheckedInteractionParameters(uint32_t groupId, int32_t amount, void *groupObject)
{
    if (amount == 0) amount = 1;
    CheckedInteraction()->SetGroupObject(groupId != 0 ? nullptr : groupObject);
    CheckedInteraction()->SetParameters(groupId, static_cast<uint32_t>(amount));
}

void __cdecl AddActionStringInteraction(const char *name, const uint16_t *arguments, ifaces::cITSPerson *person,
                                        bool pathDisabled, bool leafDisabled)
{
    cRZAutoRefCount<cITSInteraction> interaction;
    GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, interaction.AsPPVoid());

    interaction->CopyFrom(CheckedInteraction());
    interaction->SetCheckPassed(true);
    interaction->SetFlag4(false);
    interaction->SetName(cRZString(name).AsInterface());
    for (int i = 0; i < kArgumentCount; ++i) interaction->GetArguments()[i] = static_cast<int16_t>(arguments[i]);
    interaction->SetCheckPending(true);
    interaction->SetFlag12(pathDisabled);
    interaction->SetFlag13(leafDisabled);
    interaction->SetWord32(static_cast<int16_t>(person->GetSimObject()->GetAttribute(kAttributeInteractionWord)));

    if (GlobalMenuSim() && GlobalMenuList() && CheckedInteraction()) {
        GlobalMenuList()->PushBack(interaction.Get());
    } else {
        AddToSearch(interaction.Get(), person);
    }
}
