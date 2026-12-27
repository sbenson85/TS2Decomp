#include "simantics/PrimS.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "ifaces/cTSObject.h"

#include "misc/UtilitiesC.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "simantics/ActionStringInteraction.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimSCommon.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSString.h"
#include "ui/cTSUIServiceManager.h"

#include <cstddef>
#include <cstdlib>
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSTutorialManager.h"
#include "ifaces/cITSUINotificationService.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"

using namespace primS;

// Handlers that load their text from the string tables: Cinematic (0x585590), UIEffect (0x5a7c60) and
// MakeActionString (0x59d740), and the small copy helper they share.

namespace {

constexpr uint32_t kTextKey = cTSString::kStringTableType; // the last argument of every loader
constexpr uint32_t kDefaultGroup = 0x7fd46cd0; // the group the loaders use when the locale does not give one
constexpr uint32_t kUiInterface = 0x5a69d3d5;

#pragma pack(push, 1)
struct Prim7BParams {
    uint8_t reservedA[4];
    uint16_t entry;        // +0x04
    uint8_t reservedB[3];
    uint8_t flags;         // +0x09
    uint8_t entryScope;    // +0x0a
    uint16_t entryData;    // +0x0b
    uint8_t targetScope;   // +0x0d
    uint16_t targetData;   // +0x0e
};

struct Prim22Params {
    uint8_t reservedA[4];
    uint8_t kind;          // +0x04
    uint16_t entryB;       // +0x05
    uint16_t entryA;       // +0x07
    uint8_t flags;         // +0x09
    uint8_t reservedB[2];
    uint16_t word;         // +0x0c
    uint8_t reservedC;
    uint16_t firstData;    // +0x0f
    uint8_t firstScope;    // +0x11
};

struct Prim32Params {
    uint8_t reservedA[6];
    int16_t flags;         // +0x06
    uint8_t reservedB;
    uint32_t id32;         // +0x09
    uint8_t mode;          // +0x0d
    uint8_t amount;        // +0x0e
    uint8_t targetScope;   // +0x0f
    uint16_t targetData;   // +0x10
    int16_t entry;         // +0x12
};
#pragma pack(pop)

static_assert(offsetof(Prim7BParams, entry) == 0x04 && offsetof(Prim7BParams, flags) == 0x09 &&
                  offsetof(Prim7BParams, entryScope) == 0x0a && offsetof(Prim7BParams, entryData) == 0x0b &&
                  offsetof(Prim7BParams, targetScope) == 0x0d && offsetof(Prim7BParams, targetData) == 0x0e,
              "Prim7BParams layout");
static_assert(offsetof(Prim22Params, kind) == 0x04 && offsetof(Prim22Params, entryB) == 0x05 &&
                  offsetof(Prim22Params, entryA) == 0x07 && offsetof(Prim22Params, flags) == 0x09 &&
                  offsetof(Prim22Params, word) == 0x0c && offsetof(Prim22Params, firstData) == 0x0f &&
                  offsetof(Prim22Params, firstScope) == 0x11,
              "Prim22Params layout");
static_assert(offsetof(Prim32Params, flags) == 0x06 && offsetof(Prim32Params, id32) == 0x09 &&
                  offsetof(Prim32Params, mode) == 0x0d && offsetof(Prim32Params, amount) == 0x0e &&
                  offsetof(Prim32Params, targetScope) == 0x0f && offsetof(Prim32Params, targetData) == 0x10 &&
                  offsetof(Prim32Params, entry) == 0x12,
              "Prim32Params layout");

// A string-table loader object (cTSString: vtable 0xda5128, 0x34 bytes): a cRZString that fills itself from the string
// tables when it is constructed. The destructor is the cRZString one (the
// original runs 0x141193 on the loader), run only for an object that was constructed.
class Loader {
public:
    Loader() = default;
    Loader(const Loader &) = delete;
    Loader &operator=(const Loader &) = delete;
    ~Loader() noexcept
    {
        if (mAlive) text().Destruct();
    }

    // An empty loader (cTSString::ConstructEmpty, 0x1d0fb0).
    void ConstructEmpty()
    {
        loader().ConstructEmpty();
        mAlive = true;
    }
    // A loader that loads (table, entry, group) with the given flag byte (cTSString::Construct, 0x1d0df0).
    void ConstructLoaded(uint32_t table, uint32_t entry, uint32_t group, uint32_t flag)
    {
        loader().Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, static_cast<uint8_t>(flag), kTextKey);
        mAlive = true;
    }
    // The same without the flag (0x1d0e90).
    void ConstructLoaded4(uint32_t table, uint32_t entry, uint32_t group)
    {
        loader().Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, kTextKey);
        mAlive = true;
    }
    // Copies the text and the key fields of another loader (cTSString::Assign, 0x1d1000).
    void Assign(const Loader &other) { loader().Assign(&other.loader()); }

    cTSString &loader() { return *reinterpret_cast<cTSString *>(mBytes); }
    const cTSString &loader() const { return *reinterpret_cast<const cTSString *>(mBytes); }
    cRZString &text() { return loader().mString; }
    const char *c_str() { return text().mString.c_str(); }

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
    bool empty() const { return mText.mString.empty(); }
};

inline ifaces::cITSObjectSelector *LocaleOf(void *list, void *frame)
{
    void *owner = reinterpret_cast<void *>(As<ifaces::cTSTreeStackElem>(frame)->GetOwner());
    uint32_t language = As<ifaces::cTSBehavior>(owner)->GetOwner();
    return As<ifaces::cITSObjectSelector>(As<ifaces::GscObjectDefTable>(list)->FindRecord(language));
}

} // namespace

SString *SString::AssignText(const SString *other)
{
    if (&mString != &other->mString) mString.assign(other->mString.c_str(), other->mString.size());
    return this;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x7b, Cinematic (0x585590)
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimSObject::Prim7B(void *frame, const PrimParamView *param)
{
    const auto &p = *reinterpret_cast<const Prim7BParams *>(param);
    void *list = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable());
    void *owner = reinterpret_cast<void *>(As<ifaces::cTSTreeStackElem>(frame)->GetOwner());
    uint32_t language = As<ifaces::cTSBehavior>(owner)->GetOwner();
    auto *locale = As<ifaces::cITSObjectSelector>(As<ifaces::GscObjectDefTable>(list)->FindRecord(language));
    void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());

    const int16_t id = Read(p.targetScope, p.targetData);
    auto *object = As<ifaces::cTSObject>(As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(id)));
    if (!object) Raise(0x17);
    if (static_cast<int16_t>(object->GetCinematicTargetCount()) < 1) Raise(0x6c);

    const uint8_t flags = p.flags;
    int32_t entry = p.entry;
    if ((flags >> 4) & 1) entry = Read(p.entryScope, p.entryData);

    Loader text;
    text.ConstructEmpty();
    if ((flags >> 5) & 1) {
        Loader loaded;
        loaded.ConstructLoaded(0x97, static_cast<uint32_t>(entry + 1), kDefaultGroup, 1);
        text.Assign(loaded);
    } else if ((flags >> 6) & 1) {
        if (locale->GetFileRef() != nullptr) {
            void *group = locale->GetFileRef();
            const uint32_t key = As<cITSObjectFileRef>(group)->GetGroup();
            Loader loaded;
            loaded.ConstructLoaded(0x97, static_cast<uint32_t>(entry + 1), key, 1);
            text.Assign(loaded);
        }
    } else {
        void *group = locale->GetBehavior();
        const uint32_t key = As<ifaces::cTSBehavior>(group)->GetPrivateGroup();
        Loader loaded;
        loaded.ConstructLoaded(0x97, static_cast<uint32_t>(entry + 1), key, 1);
        text.Assign(loaded);
    }

    bool flagD;
    if ((flags >> 1) & 1) flagD = As<ifaces::cTSObject>(this)->GetArgument(0) != 0;
    else flagD = (flags & 1) != 0;
    const uint8_t flag2 = static_cast<uint8_t>((flags >> 2) & 1);
    const uint8_t flag3 = static_cast<uint8_t>((flags >> 3) & 1);
    const uint8_t flag7 = static_cast<uint8_t>(flags >> 7);

    auto *service = As<ifaces::cITSSGSystem>(nTSSG::GetCachedStateService()); // 0x211da3, ours
    void *target = object->GetCinematicTarget(0);
    bool answer = false;
    if (target) {
        // The service reports an error code through the last argument; the original does not set it first, so a
        // service that leaves it alone gets whatever the frame held. -1 (no error) stands in for that.
        int32_t error = -1;
        answer = service->SetUpCinematic(const_cast<char *>(text.c_str()), target, flagD ? 1u : 0u, flag2, flag3, flag7, &error) != 0;
        if (error >= 0) Raise(static_cast<int16_t>(error));
    }
    return answer ? 1u : 0u;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x22, UIEffect (0x5a7c60)
// ---------------------------------------------------------------------------------------------------------

uint32_t PrimSObject::Prim22(void *frame, const PrimParamView *param)
{
    const auto &p = *reinterpret_cast<const Prim22Params *>(param);
    void *list = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable());
    ifaces::cITSObjectSelector *locale = LocaleOf(list, frame);
    const uint32_t kind = p.kind;
    const uint32_t word = p.word;

    if (kind == 8) {
        const int16_t first = Read(p.firstScope, p.firstData);
        const int16_t second = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
        if (GetUIServiceManager() != nullptr) {
            cITSUIServiceManager *ui = GetUIServiceManager();
            if (ui->GetService0() != nullptr) {
                cITSUIServiceManager *ui2 = GetUIServiceManager();
                auto *target = As<ifaces::cITSUINotificationService>(ui2->GetService0());
                target->NotifyObjectEffect(static_cast<uint32_t>(static_cast<uint16_t>(first)), word,
                                           static_cast<uint32_t>(static_cast<uint16_t>(second)));
            }
        }
        return 1;
    }

    const uint32_t entryA = p.entryA + 1u;
    const uint32_t entryB = p.entryB + 1u;
    Text textA, textB;
    const uint8_t flags = p.flags;

    auto load = [&](Text &into, uint32_t entry, bool literal, bool localeGroup) {
        Loader loaded;
        if (literal) {
            loaded.ConstructLoaded(0x96, entry & 0xffff, kDefaultGroup, 1);
        } else if (localeGroup) {
            if (locale->GetFileRef() == nullptr) return;
            void *group = locale->GetFileRef();
            const uint32_t key = As<cITSObjectFileRef>(group)->GetGroup();
            loaded.ConstructLoaded(0x96, entry & 0xffff, key, 1);
        } else {
            void *group = locale->GetBehavior();
            const uint32_t key = As<ifaces::cTSBehavior>(group)->GetPrivateGroup();
            loaded.ConstructLoaded(0x96, entry & 0xffff, key, 1);
        }
        reinterpret_cast<SString *>(&into.mText)->AssignText(reinterpret_cast<const SString *>(&loaded.text()));
    };
    load(textA, entryA, (flags >> 2) & 1, (flags >> 3) & 1);
    if (textA.empty()) Raise(0x7d);
    load(textB, entryB, flags & 1, (flags >> 1) & 1);
    if (textB.empty()) Raise(0x7d);

    const uint32_t numberA = std::strtoul(textA.mText.mString.c_str(), nullptr, 0);
    const uint32_t numberB = std::strtoul(textB.mText.mString.c_str(), nullptr, 0);

    if (numberA == 0 && numberB == 0) {
        cITSUIServiceManager *ui = GetUIServiceManager();
        auto *target = As<ifaces::cITSTutorialManager>(ui->GetService10());
        switch (kind) {
        case 3:
            target->SetHighlightWindow(nullptr);
            return 1;
        case 4:
            target->RegisterWindowEventListener(nullptr, static_cast<uint32_t>(As<ifaces::cTSObject>(this)->GetObjectId()), word);
            return 1;
        case 7:
            target->ClearWindowEventListeners();
            return 1;
        default:
            break;
        }
    }
    if (numberA == 0 || numberB == 0) Raise(0x7d);

    void *director = GetCachedServiceObjectD();
    void *registry = As<ifaces::cIGZWinMgr>(director)->GetMainWindow();
    void *outer = As<ifaces::cIGZWin>(registry)->GetChildWindowFromIDRecursive(numberB);
    if (!outer) Raise(0x7a);
    void *inner = As<ifaces::cIGZWin>(outer)->GetChildWindowFromIDRecursive(numberA);
    if (!inner) Raise(0x7a);

    cITSUIServiceManager *ui = GetUIServiceManager();
    auto *target = As<ifaces::cITSTutorialManager>(ui->GetService10());
    switch (kind) {
    case 0: target->FocusWindow(inner); break;
    case 1:
        target->SaveWindowVisibleState(inner);
        target->SetWindowVisible(inner, 0);
        break;
    case 2:
        target->SaveWindowVisibleState(inner);
        target->SetWindowVisible(inner, 1);
        break;
    case 3: target->SetHighlightWindow(inner); break;
    case 4: target->RegisterWindowEventListener(inner, static_cast<uint32_t>(As<ifaces::cTSObject>(this)->GetObjectId()), word); break;
    case 5: target->RestoreWindowVisibleState(inner); break;
    case 7: target->ClearWindowEventListeners(); break;
    case 9: target->SetWindowEnabled(inner, 1); break;
    case 10: target->SetWindowEnabled(inner, 0); break;
    default: break; // 6 and 8 (and anything above 10) do nothing
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x32, MakeActionString (0x59d740)
// ---------------------------------------------------------------------------------------------------------

namespace {

// The interaction the interface-0x5a69d3d5 holder gives to the display calls: slot 133 when the flag asks for it and
// it has one, else slot 132.
inline cITSInteraction *DisplayTarget(void *holderObject, bool preferAlternate)
{
    if (preferAlternate && holderObject != nullptr && As<ifaces::cITSPerson>(holderObject)->GetSelectedInteraction() != nullptr)
        return As<cITSInteraction>(As<ifaces::cITSPerson>(holderObject)->GetSelectedInteraction());
    return As<cITSInteraction>(As<ifaces::cITSPerson>(holderObject)->GetCurrentInteraction());
}

} // namespace

uint32_t PrimSObject::Prim32(void *frame, const PrimParamView *param)
{
    const auto &p = *reinterpret_cast<const Prim32Params *>(param);
    void *list = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable());
    void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
    void *secondary = &mSecondary;
    const int32_t flagWord = p.flags; // tested bit by bit, sign-extended

    if (p.mode != 0) {
        uint32_t id32 = 0;
        void *object = nullptr;
        if ((flagWord >> 5) & 1) {
            if ((flagWord >> 6) & 1) {
                const int32_t high = As<ifaces::cTSObject>(this)->GetArgument(3);
                const uint32_t low = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(2));
                id32 = static_cast<uint32_t>(high << 16) | low;
            } else {
                id32 = p.id32;
            }
            if (id32 == 0) Raise(0x7a);
        } else {
            const uint16_t id = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSTreeSim>(secondary)->ReadOperand(
                static_cast<uint32_t>(p.targetScope), static_cast<uint32_t>(p.targetData), 0u, 0u, 0u, 0u, 0u)));
            object = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<uint32_t>(id));
            if (!object) Raise(0x17);
        }

        int32_t amount;
        if ((flagWord >> 7) & 1) amount = As<ifaces::cTSObject>(this)->GetArgument(1);
        else amount = p.amount;

        if (CheckRunning()) {
            SetCheckedInteractionParameters(id32, amount, object);
            return 1;
        }
        if (!As<ifaces::cTSTreeSim>(secondary)->GetRunFlag()) return 1;

        Held holder;
        if (As<ifaces::cTSObject>(this)->QueryInterface(kUiInterface, &holder.mRef.mObject)) {
            cITSInteraction *ui = DisplayTarget(holder.mRef.mObject, ((flagWord >> 13) & 1) != 0);
            if (ui->HasSerial()) {
                if (id32 != 0) {
                    ui->SetGroupObject(nullptr);
                    ui->SetParameters(id32, static_cast<uint32_t>(amount));
                } else {
                    ui->SetGroupObject(object);
                    ui->SetParameters(0, static_cast<uint32_t>(amount));
                }
            }
        }
        return 1;
    }

    Text text;
    As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId()))); // asked, the answer is not used
    ifaces::cITSObjectSelector *locale = LocaleOf(list, frame);
    int32_t entry = p.entry;
    if ((flagWord >> 4) & 1) entry = As<ifaces::cTSObject>(this)->GetArgument(0);

    auto assign = [&](Loader &loaded) {
        reinterpret_cast<SString *>(&text.mText)->AssignText(reinterpret_cast<const SString *>(&loaded.text()));
    };
    if ((flagWord >> 2) & 1) {
        Loader loaded;
        loaded.ConstructLoaded4(0x12e, static_cast<uint32_t>(entry), kDefaultGroup);
        assign(loaded);
    } else if ((flagWord >> 3) & 1) {
        if (locale->GetFileRef() != nullptr) {
            void *group = locale->GetFileRef();
            const uint32_t key = As<cITSObjectFileRef>(group)->GetGroup();
            Loader loaded;
            loaded.ConstructLoaded4(0x12e, static_cast<uint32_t>(entry), key);
            assign(loaded);
        }
    } else {
        void *group = locale->GetBehavior();
        const uint32_t entryWord = static_cast<uint16_t>(entry);
        const uint32_t key = As<ifaces::cTSBehavior>(group)->GetPrivateGroup();
        {
            Loader loaded;
            loaded.ConstructLoaded4(0x12e, entryWord, key);
            assign(loaded);
        }
        if (text.empty()) {
            if (locale->GetFileRef() != nullptr) {
                void *other = locale->GetFileRef();
                const uint32_t otherKey = As<cITSObjectFileRef>(other)->GetGroup();
                Loader loaded;
                loaded.ConstructLoaded4(0x12e, entryWord, otherKey);
                assign(loaded);
            }
            if (text.empty()) {
                Loader loaded;
                loaded.ConstructLoaded4(0x12e, entryWord, kDefaultGroup);
                assign(loaded);
            }
        }
    }
    if (text.empty()) Raise(0x5e);

    // The block this's ExpandStringTokens fills: four words, then a dword (contiguous in the frame).
    struct {
        uint16_t mWord[4];
        uint32_t mExtra;
    } block = {{0, 0, 0, 0}, 0};
    if (CheckRunning()) {
        block.mWord[1] = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(0));
        if ((flagWord >> 10) & 1) block.mWord[2] = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(4));
        if ((flagWord >> 11) & 1) block.mWord[3] = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(5));
    }
    As<ifaces::cTSObject>(this)->ExpandStringTokens(static_cast<void *>(&text.mText), 0, frame, static_cast<void *>(&block),
                                                    static_cast<void *>(&block.mExtra));

    if (CheckRunning()) {
        if (block.mWord[0] == 0) {
            block.mWord[0] = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId()));
            block.mWord[1] = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(0));
        }
        Held holder;
        if (As<ifaces::cTSObject>(this)->QueryInterface(kUiInterface, &holder.mRef.mObject)) {
            const bool pathDisabled = ((flagWord >> 8) & 1) != 0;
            const bool leafDisabled = ((flagWord >> 9) & 1) != 0;
            AddActionStringInteraction(text.mText.mString.c_str(), block.mWord, As<ifaces::cITSPerson>(holder.mRef.mObject),
                                       pathDisabled, leafDisabled);
            SetActionStringShown(1);
        }
    } else if (As<ifaces::cTSTreeSim>(secondary)->GetRunFlag()) {
        Held holder;
        if (As<ifaces::cTSObject>(this)->QueryInterface(kUiInterface, &holder.mRef.mObject)) {
            cITSInteraction *ui = DisplayTarget(holder.mRef.mObject, ((flagWord >> 12) & 1) != 0);
            ui->SetName(text.mText.AsInterface());
        }
    }
    return 1;
}
