#include <cstddef>

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/cTSObject.h"
#include "misc/HexParse.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "simantics/PrimS.h"
#include "simantics/PrimTCommon.h"
#include "ts/cTSGameTipService.h"
#include "ts/cTSString.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/GscObjectDefRecord.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cITSRunEntry.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSTutorialManager.h"
#include "ifaces/cITSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"

using namespace primT;

namespace {

constexpr uint32_t kTextKey = cTSString::kStringTableType; // the last argument of every string loader
constexpr uint32_t kTextTable = 0x12d;    // the string table the dialog texts come from

// The operand block as the dialog opcodes (0x24) read it, byte for byte from the param pointer (PrimParamView is the
// same block, whose first four bytes are not read here).
// UNKNOWN: mUnidentified05, 07, 08 and 0F: no reader in cTSObject's dialog primitive (opcode 0x24), whatever the node's
// dialog kind, so only the scripts could say what is kept there.
#pragma pack(push, 1)
struct DialogParam {
    uint8_t mHeader[4];
    uint8_t mThirdTextLow;  // +0x04 low byte of the third text's entry (opcodes 0x16 / 0x19)
    uint8_t mUnidentified05; // +0x05
    uint8_t mThirdTextHigh; // +0x06 high byte of the same entry
    uint8_t mUnidentified07[2]; // +0x07
    uint8_t mOpcode;        // +0x09 what the node does
    uint8_t mFirstTextEntry; // +0x0a first text's entry (opcodes 0x16 / 0x19)
    uint8_t mFlags;         // +0x0b bit 0 hands everything to the table; bits 1..3 the reference mode; bits 4..6 the argument it works on
    uint8_t mTextFlags;     // +0x0c bit 0 locale text, bit 1 entry from the stack object, bit 4 and 5 likewise, bit 6 table text
    uint8_t mButtonB;       // +0x0d
    uint8_t mButtonA;       // +0x0e
    uint8_t mUnidentified0F; // +0x0f
    uint8_t mDialogKind;    // +0x10
    uint8_t mEntryLow;      // +0x11 the text entry (a word, unaligned)
    uint8_t mEntryHigh;     // +0x12

    uint16_t Entry() const { return static_cast<uint16_t>(mEntryLow | (mEntryHigh << 8)); }
    uint16_t ThirdEntry() const { return static_cast<uint16_t>(mThirdTextLow | (mThirdTextHigh << 8)); }
    uint32_t Selector() const { return (mFlags >> 4) & 7u; }
    uint32_t Mode() const { return (mFlags >> 1) & 7u; }
    bool Direct() const { return (mFlags & 1) != 0; }
};
#pragma pack(pop)
static_assert(offsetof(DialogParam, mOpcode) == 0x09, "DialogParam layout");
static_assert(offsetof(DialogParam, mFlags) == 0x0b, "DialogParam layout");
static_assert(offsetof(DialogParam, mTextFlags) == 0x0c, "DialogParam layout");
static_assert(offsetof(DialogParam, mButtonB) == 0x0d, "DialogParam layout");
static_assert(offsetof(DialogParam, mButtonA) == 0x0e, "DialogParam layout");
static_assert(offsetof(DialogParam, mDialogKind) == 0x10, "DialogParam layout");
static_assert(offsetof(DialogParam, mEntryLow) == 0x11, "DialogParam layout");
static_assert(sizeof(DialogParam) == 0x13, "DialogParam layout");

// A string-table loader object (vtable 0xda5128, 0x34 bytes): a cRZString that fills itself from the string tables
// when it is constructed. The destructor is the cRZString one, run only for an
// object that was constructed.
class Loader {
public:
    Loader() = default;
    Loader(const Loader &) = delete;
    Loader &operator=(const Loader &) = delete;
    ~Loader() noexcept
    {
        if (mAlive) text().Destruct();
    }

    // cTSString::Construct without flags (0x1d0e90) for (kTextTable, entry, group).
    void Construct4(uint32_t entry, uint32_t group)
    {
        loader().Construct(static_cast<uint16_t>(kTextTable), static_cast<uint16_t>(entry), group, kTextKey);
        mAlive = true;
    }
    // cTSString::Construct with a flag byte (0x1d0df0) for (kTextTable, entry, group).
    void Construct5(uint32_t entry, uint32_t group, uint32_t flag)
    {
        loader().Construct(static_cast<uint16_t>(kTextTable), static_cast<uint16_t>(entry), group, static_cast<uint8_t>(flag), kTextKey);
        mAlive = true;
    }

    cTSString &loader() { return *reinterpret_cast<cTSString *>(mBytes); }
    cRZString &text() { return loader().mString; }

private:
    alignas(4) uint8_t mBytes[0x34] = {};
    bool mAlive = false;
};

// A plain cRZString local, constructed empty and destroyed when the handler leaves.
struct Text {
    cRZString mText;
    Text() { mText.Construct(); }
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;
    ~Text() noexcept { mText.Destruct(); }

    // The loader's text goes into this string (0x26be10, SString::AssignText).
    void Take(Loader &loader)
    {
        reinterpret_cast<SString *>(&mText)->AssignText(reinterpret_cast<const SString *>(&loader.text()));
    }
};

// The cached services: the UI service manager (the dialogs are its slot 3) and the cinematic/state service (0x211da3). The
// game tip service is GetGameTipService (0xb39020).
inline ifaces::cITSUINotificationService *DialogService(cITSUIServiceManager *manager)
{
    return As<ifaces::cITSUINotificationService>(manager->GetService0());
}

inline ifaces::cITSTutorialManager *TutorialManager(cITSUIServiceManager *manager)
{
    return As<ifaces::cITSTutorialManager>(manager->GetService10());
}

inline ifaces::cITSSGSystem *StateService()
{
    return As<ifaces::cITSSGSystem>(nTSSG::GetCachedStateService());
}

// hexparse::ParseHex32 (0x1b0e2c): the number a text holds (hex, with or without a 0x prefix).
inline int32_t ParseNumber(const char *text)
{
    return static_cast<int32_t>(hexparse::ParseHex32(text));
}

// The text of table 0x12d entry `entry` in the group `file` names, loaded into a fresh string (empty without a file).
void LoadText(Text &out, cITSObjectFileRef *file, uint32_t entry)
{
    if (!file) return;
    const uint32_t group = file->GetGroup();
    Loader loader;
    loader.Construct4(entry & 0xffff, group);
    out.Take(loader);
}

} // namespace

uint32_t PrimTObject::Prim24(void *frame, const PrimParamView *paramView)
{
    const DialogParam &param = *reinterpret_cast<const DialogParam *>(paramView);
    auto *globals = As<ifaces::cITSGlobals>(mContext);
    auto *table = As<ifaces::GscObjectTable>(globals->GetObjectTable());
    auto *list = As<ifaces::GscObjectDefTable>(globals->GetObjectDefTable());
    (void)globals->GetSimulator(); // the original asks, ignores the answer, and the trace compares the call
    auto *stackElem = As<ifaces::cTSTreeStackElem>(frame);
    bool frameBusy = true;
    auto *entry = As<ifaces::cITSRunEntry>(table->GetRunEntry(this));
    auto *neighbors = As<ifaces::cITSNeighborManager>(globals->GetNeighborManager());
    if (static_cast<uint32_t>(stackElem->GetResumeState()) == 0) {
        frameBusy = false;
        stackElem->SetResumeState(1u);
        if (entry) {
            const uint32_t kind = entry->GetKind();
            if (kind == 1) {
                entry->Discard();
                entry = nullptr;
            } else if (kind == 5) {
                entry = nullptr;
            }
        }
    }

    const uint8_t op = param.mOpcode;
    const uint8_t textFlags = param.mTextFlags;
    auto *person = As<ifaces::cTSObject>(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(stackElem->GetStackObjectId()))));
    auto *stackObject = As<ifaces::cTSObject>(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(stackElem->GetWord18()))));
    if (!stackObject) stackObject = person;
    const uint32_t selector = param.Selector();
    auto *self = As<ifaces::cTSObject>(this);

    if (op == 9) {
        const int16_t value = self->GetArgument(selector);
        uint32_t result = 0;
        auto *dialogs = DialogService(GetUIServiceManager());
        if (dialogs) result = dialogs->IsDialogOpen(static_cast<uint32_t>(static_cast<uint16_t>(value))) != 0 ? 1u : 0u;
        return result;
    }

    if (op == 8 || op == 0x0a || op == 0x1c) {
        if (!stackObject) Raise(0x17);
        auto *dialogs = DialogService(GetUIServiceManager());
        if (dialogs) {
            auto *owner = stackElem->GetOwner();
            const uint32_t language = As<ifaces::cTSBehavior>(owner)->GetOwner();
            auto *locale = As<ifaces::GscObjectDefRecord>(list->FindRecord(language));

            uint32_t index;
            if ((textFlags & 2) != 0) index = static_cast<uint32_t>(stackObject->GetArgument(0u) + 1);
            else index = param.Entry();

            Text text;
            auto *source = As<cITSObjectFileRef>(As<ifaces::cTSBehavior>(locale->GetBehavior())->GetPrivateSource());
            if ((textFlags & 1) != 0) source = As<cITSObjectFileRef>(locale->GetTextSource());
            else if ((textFlags & 0x40) != 0) source = As<cITSObjectFileRef>(list->GetConstantsSegment());
            LoadText(text, source, index);

            void *extra = nullptr;      // the answer the text object gives through ExpandStringTokens
            void *reference = nullptr;  // the object value passed on to the dialog
            uint16_t id = 0;
            stackObject->ExpandStringTokens(&text.mText, 0, frame, nullptr, &extra);

            const uint32_t mode = param.Mode();
            if (mode == 0) {
                reference = extra;
                if (reference == nullptr && person != nullptr) {
                    reference = person->GetObjectInfo()->GetLinkedInfo();
                    id = static_cast<uint16_t>(static_cast<int16_t>(person->GetObjectId()));
                }
            } else if (mode == 2) {
                const int16_t number = static_cast<int16_t>(stackElem->GetStackObjectId());
                auto *found = neighbors->GetNeighbor(static_cast<int32_t>(number), 1);
                if (found) reference = found->GetPersonData();
                else Raise(0x37);
            }

            if (op == 8) {
                // The original checks the selector against 0..7 here (error 2); its three bits can't leave that range.
                uint8_t kind = param.mDialogKind;
                if (kind == 4) {
                    kind = 0;
                    id = static_cast<uint16_t>(self->GetArgument(1u));
                }
                if (kind == 5) {
                    kind = 0;
                    id = static_cast<uint16_t>(self->GetArgument(1u));
                    const int16_t other = self->GetArgument(2u);
                    auto *found = neighbors->GetNeighbor(static_cast<int32_t>(other), 1);
                    if (found) reference = found->GetPersonData();
                }
                const uint16_t handle = dialogs->CreateDialog(static_cast<uint32_t>(kind), &text.mText, reference, static_cast<uint32_t>(id));
                if (handle == 0xffff) return 0;
                dialogs->SetDialogButtonA(static_cast<uint32_t>(handle), static_cast<uint32_t>(param.mButtonA));
                dialogs->SetDialogButtonB(static_cast<uint32_t>(handle), static_cast<uint32_t>(param.mButtonB));
                self->SetArgument(selector, static_cast<uint32_t>(handle));
            } else {
                const uint32_t flag = op == 0x1c ? 1u : 0u;
                const uint16_t made = static_cast<uint16_t>(self->GetArgument(selector));
                if (dialogs->UpdateDialog(static_cast<uint32_t>(made), &text.mText, reference, static_cast<uint32_t>(id), flag) == 0) return 0;
                const uint16_t second = static_cast<uint16_t>(self->GetArgument(selector));
                dialogs->SetDialogButtonA(static_cast<uint32_t>(second), static_cast<uint32_t>(param.mButtonA));
                const uint16_t third = static_cast<uint16_t>(self->GetArgument(selector));
                dialogs->SetDialogButtonB(static_cast<uint32_t>(third), static_cast<uint32_t>(param.mButtonB));
            }
        }
        return 1;
    }

    // The other opcodes first ask the state service whether anything is running.
    auto *state = StateService();
    if ((state != nullptr && state->IsCinematicActive() != 0) || state->IsCinematicQueued() != 0) return 2;

    if (op == 0x39) {
        if (frameBusy) return 2;
        cITSUIServiceManager *service = GetUIServiceManager();
        auto *ui = service ? TutorialManager(service) : nullptr;
        cITSGameTipService *tips = GetGameTipService();
        if (!ui || !tips) return 1;
        const uint32_t word = param.Entry();
        Held holder;
        // (a "yes" is expected to come with the tip; the original uses it without a check)
        if (!tips->GetTip(word, reinterpret_cast<cITSGameTip **>(&holder.mRef.mObject))) return 1;
        Text first, second;
        cITSGameTip *const tip = As<cITSGameTip>(holder.mRef.mObject);
        tip->GetString1(&first.mText);
        tip->GetString2(&second.mText);
        const uint32_t token = tip->GetValue();
        ui->ShowMessage(&first.mText, &second.mText, token, 1u, 1u, 1u);
        return 1;
    }

    if (op == 0x16 || op == 0x19) {
        // ORIGINAL-BUG: the stack object (the person when the frame has none) is used below without a null check;
        // a script that reaches here with neither object crashes.
        if (static_cast<int16_t>(static_cast<uint32_t>(self->GetArgument(1u))) == 0) {
            cITSUIServiceManager *service = GetUIServiceManager();
            if (service) {
                auto *ui = TutorialManager(service);
                if (ui) ui->HideMessage();
            }
            return 1;
        }
        if (frameBusy) return 2;
        auto *owner = stackElem->GetOwner();
        const uint32_t language = As<ifaces::cTSBehavior>(owner)->GetOwner();
        auto *locale = As<ifaces::GscObjectDefRecord>(list->FindRecord(language));
        auto *source = As<cITSObjectFileRef>(As<ifaces::cTSBehavior>(locale->GetBehavior())->GetPrivateSource());
        if ((textFlags & 1) != 0) source = As<cITSObjectFileRef>(locale->GetTextSource());
        else if ((textFlags & 0x40) != 0) source = As<cITSObjectFileRef>(list->GetConstantsSegment());

        uint32_t firstEntry;
        if ((textFlags & 0x10) != 0) firstEntry = static_cast<uint32_t>(stackObject->GetArgument(3u));
        else firstEntry = param.mFirstTextEntry;
        Text first;
        LoadText(first, source, firstEntry);

        uint32_t secondEntry;
        if ((textFlags & 2) != 0) secondEntry = static_cast<uint32_t>(stackObject->GetArgument(0u));
        else secondEntry = param.Entry();
        Text second;
        LoadText(second, source, secondEntry);

        uint32_t thirdEntry;
        if ((textFlags & 0x20) != 0) thirdEntry = static_cast<uint32_t>(stackObject->GetArgument(4u));
        else thirdEntry = param.ThirdEntry();
        Text third;
        if (source) {
            // The one text loaded through the five-argument loader (flag 1): the group call takes no arguments.
            const uint32_t group = source->GetGroup();
            Loader loader;
            loader.Construct5(thirdEntry & 0xffff, group, 1);
            third.Take(loader);
        }
        const int32_t number = ParseNumber(third.mText.ToChar());
        cITSUIServiceManager *service = GetUIServiceManager();
        if (service) {
            auto *ui = TutorialManager(service);
            if (ui) {
                const uint32_t flag = op == 0x19 ? 1u : 0u;
                const int32_t second2 = static_cast<int16_t>(static_cast<uint32_t>(self->GetArgument(2u)));
                const int32_t first2 = static_cast<int16_t>(static_cast<uint32_t>(self->GetArgument(1u)));
                ui->ShowMessage(&first.mText, &second.mText, number, first2, second2, flag);
            }
        }
        return 1;
    }

    // Everything else is handed to the table's runner with this, the frame, the param and the opcode.
    if (param.Direct()) {
        table->RunOperation(this, frame, const_cast<PrimParamView *>(paramView), 0xffffffffu);
        return 1;
    }
    if (entry == nullptr) {
        if (op == 0x12) return 1;
        const bool needsObject = op == 5 || op == 6 || op == 7 || op == 0xf || op == 0x21 || op == 0xb || op == 0xc || op == 0xd || op == 0x33 ||
                                 op == 0x34 || op == 0x46;
        if (needsObject && person != nullptr && static_cast<int16_t>(person->GetCinematicTargetCount()) < 1) Raise(0x6c);
        table->RunOperation(this, frame, const_cast<PrimParamView *>(paramView), static_cast<uint32_t>(op));
        return 2;
    }
    switch (entry->GetKind()) {
    case 0:
    case 1:
        return 2;
    case 2: {
        entry->Acknowledge();
        if (op == 3) {
            auto *name = As<cIGZString>(entry->GetText());
            cRZString copy;
            copy.Construct(*name);
            struct Destroy {
                cRZString *s;
                ~Destroy() { s->Destruct(); }
            } destroy{&copy};
            As<ifaces::PersonServices>(mOwner)->SetDialogName(&copy);
        }
        return 1;
    }
    case 3:
        entry->Acknowledge();
        // The original checks the selector against 0..7 here (error 2); its three bits can't leave that range.
        if (op == 2) self->SetArgument(selector, 0u);
        return 0;
    case 4:
        entry->Acknowledge();
        if (op == 2) self->SetArgument(selector, 1u);
        return 0;
    default:
        return 1;
    }
}
