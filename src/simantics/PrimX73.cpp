#include "app/AppDebugger.h"
#include "game/game.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/nGZLog.h"
#include "simantics/PrimXCommon.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSString.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeStackElem.h"

#include <cstddef>
#include <cstring>

using namespace primX;
using appdebugger::LogServiceHolder;

// SimAntics opcode 0x73, Debug (0x586560).

namespace {

#pragma pack(push, 1)
struct Prim73Params {
    const void *mVptr;    // +0x00
    uint8_t mOp0Scope;    // +0x04
    uint16_t mOp0Id;      // +0x05
    uint8_t mOp1Scope;    // +0x07
    uint16_t mOp1Id;      // +0x08
    uint8_t mOp2Scope;    // +0x0a
    uint16_t mOp2Id;      // +0x0b
    uint8_t mOp3Scope;    // +0x0d
    uint16_t mOp3Id;      // +0x0e
    int8_t mEntry;        // +0x10
    uint8_t mCommand;     // +0x11
    uint8_t mFlags;       // +0x12
};
#pragma pack(pop)
static_assert(offsetof(Prim73Params, mOp2Scope) == 0xa);
static_assert(offsetof(Prim73Params, mOp3Scope) == 0xd);
static_assert(offsetof(Prim73Params, mEntry) == 0x10);
static_assert(offsetof(Prim73Params, mCommand) == 0x11);
static_assert(offsetof(Prim73Params, mFlags) == 0x12);

// cITSGlobals slot 31 (0xc2cba3): the testing cheats are on; the Debug primitive writes nothing otherwise.
struct GlobalsCheatView : padslots::PadAfter<cIGZUnknown, 28> {
    virtual uint32_t TestingCheatsEnabled() = 0; // slot 31
};

// cITSObjectFolder slot 18 (0x4d3360): the definition of the lot's own object. The generated GscObjectDefTable
// declares the same slot without its result.
struct ObjectFolderLotObjectView : padslots::PadAfter<cIGZUnknown, 15> {
    virtual ifaces::TokenObjectInfo *GetLotObject() = 0; // slot 18
};

constexpr uint32_t kTextKey = cTSString::kStringTableType; // the last argument of every string-table loader

// A string-table loader object (vtable 0xda5128, 0x34 bytes): cTSString is still hook-shaped (Construct/Destruct only) in
// ts/cTSString.h, so Loader wraps its raw storage in RAII.
class Loader {
public:
    Loader() = default;
    Loader(const Loader &) = delete;
    Loader &operator=(const Loader &) = delete;
    ~Loader() noexcept
    {
        if (mAlive) text().Destruct();
    }
    // cTSString::Construct (0x1d0df0): (table, entry, group, flag).
    void Construct(uint32_t table, uint32_t entry, uint32_t group, uint32_t flag)
    {
        loader().Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, static_cast<uint8_t>(flag), kTextKey);
        mAlive = true;
    }
    cTSString &loader() { return *reinterpret_cast<cTSString *>(mBytes); }
    cRZString &text() { return loader().mString; }

private:
    alignas(4) uint8_t mBytes[0x34] = {};
    bool mAlive = false;
};

// The debug console: the cached service getter 0xb38f10 (cache game global 0x10faf68, ids 0x2a4915ea / 0x4a490e00);
// its slot 7 runs one console command line.
inline void *DebugConsole()
{
    return CachedServiceGetter<ts2_rva_10faf68, 0x2a4915ea, 0x4a490e00>();
}

inline void RunCommand(void *console, const Text &command)
{
    As<cITSCheatSystem>(console)->ExecuteCommand(command.c_str());
}

// The log service local: 0x1bf8fb fills it; leaving the frame releases it (0x1be5d1), found or not.
struct LogService {
    LogServiceHolder mHolder;
    LogService() { mHolder.Acquire(); }
    LogService(const LogService &) = delete;
    LogService &operator=(const LogService &) = delete;
    ~LogService() noexcept(false) { mHolder.Release(); }
};

// Loads the string-table text (group 0x132, flag 1) of `entry` for the language object `languageEntry` into `text`:
// the group comes from its slot 11; the loader object is a temporary.
void LoadInto(Text &text, void *languageEntry, uint32_t entry)
{
    const uint32_t group = As<cITSObjectFileRef>(languageEntry)->GetGroup();
    Loader loaded;
    loaded.Construct(0x132, entry, group, 1);
    text.mText.Copy(loaded.text());
}

// The four operands in param bytes +4/+5, +7/+8, +0xa/+0xb, +0xd/+0xe (scope byte, id word), each sign-extended.
struct FourOperands {
    int32_t v[4];
};

FourOperands ReadFour(PrimXObject &self, const Prim73Params *p)
{
    FourOperands r;
    r.v[0] = Read(&self, p->mOp0Scope, p->mOp0Id);
    r.v[1] = Read(&self, p->mOp1Scope, p->mOp1Id);
    r.v[2] = Read(&self, p->mOp2Scope, p->mOp2Id);
    r.v[3] = Read(&self, p->mOp3Scope, p->mOp3Id);
    return r;
}

void DumpHappy(PrimXObject &self, void *console, void *person)
{
    Text line;
    line.AppendLiteral("dumpHappy \"");
    auto *named = As<ifaces::cTSObject>(person ? person : static_cast<void *>(&self))->GetObjectInfo();
    const char *name = named->GetCatalogName();
    line.Append(name, std::strlen(name));
    line.AppendLiteral("\"\n");
    RunCommand(console, line);
}

} // namespace

uint32_t PrimXObject::Prim73(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim73Params *>(param);

    cITSGlobals *singleton = TSGlobals();
    if ((As<GlobalsCheatView>(singleton)->TestingCheatsEnabled() & 0xff) == 0) return 1;

    void *settings = As<ifaces::cITSGlobals>(mContext)->GetSimulator();

    Text scratch, objectText, personText;
    {
        // Mirrors the original's unused object description build (slot-61 GetCatalogName + ", ID %d", 0x586560).
        auto *named = As<ifaces::cTSObject>(this)->GetObjectInfo();
        const char *name = named->GetCatalogName();
        objectText.str().assign(name);
        scratch.mText.Sprintf(", ID %d", static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId())));
        objectText.AppendText(scratch);
    }
    void *people = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    void *lists = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectDefTable());
    const int32_t personId = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    void *person = As<ifaces::GscObjectTable>(people)->FindObject(personId);
    if (person) {
        auto *named = As<ifaces::cTSObject>(person)->GetObjectInfo();
        const char *name = named->GetCatalogName();
        personText.str().assign(name);
        scratch.mText.Sprintf(", ID %d", static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(person)->GetObjectId())));
        personText.AppendText(scratch);
    }

    void *console = DebugConsole();
    const bool driven = mDebugConsoleDriven != 0;
    if (driven && (static_cast<uint16_t>(As<ifaces::cTSSimulator>(settings)->GetGlobal(0x21)) & 8) != 0) {
        switch (p->mCommand) {
        case 0: {
            // Format a string-table text with the four operands; the result is built and dropped (not sent).
            Text format;
            auto *owner = As<ifaces::cTSTreeStackElem>(frame)->GetOwner();
            auto *entryOwner = static_cast<ifaces::TokenObjectInfo *>(
                As<ifaces::GscObjectDefTable>(lists)->FindRecord(As<ifaces::cTSBehavior>(owner)->GetOwner()));
            auto *group18 = As<ObjectFolderLotObjectView>(lists)->GetLotObject();
            const uint32_t entry = static_cast<uint16_t>(static_cast<int16_t>(p->mEntry));
            if (p->mFlags & 2) {
                if (group18 && group18->GetFileRef()) LoadInto(format, group18->GetFileRef(), entry);
            } else if (p->mFlags & 1) {
                if (entryOwner && entryOwner->GetSemiGlobalOwner()) LoadInto(format, entryOwner->GetSemiGlobalOwner(), entry);
            } else {
                if (entryOwner && entryOwner->GetStringOwner()) LoadInto(format, entryOwner->GetStringOwner(), entry);
            }
            const FourOperands ops = ReadFour(*this, p);
            Text out;
            out.mText.Sprintf(format.c_str(), ops.v[0], ops.v[1], ops.v[2], ops.v[3]);
            out.AppendLiteral("\n");
            break;
        }
        case 1: {
            LogService log;
            if (log.mHolder.mService != nullptr) {
                Text quoted;
                quoted.mText.Sprintf("\"%s\"", personText.c_str());
                Text command;
                HeldRef found;
                found.Reset();
                if (log.mHolder.mService->QueryOutput(personText.c_str(), &found.mObject) == 0) {
                    command.mText.Sprintf("logFilter %s", quoted.c_str());
                    RunCommand(console, command);
                    log.mHolder.mService->SetFilterGroupLevel(personText.c_str(), "NoGroup", 0);
                    log.mHolder.mService->SetFilterGroupLevel(personText.c_str(), personText.c_str(), 7);
                }
                command.mText.Sprintf("logWindow %s", quoted.c_str());
                RunCommand(console, command);
            }
            break;
        }
        case 2: {
            // ORIGINAL-BUG: the person is not checked (no person is a null dereference).
            Text line;
            if (As<ifaces::cTSObject>(person)->TestFlags(0x8000u) != 0) {
                As<ifaces::cTSObject>(person)->SetFlags(0x8000u, 0u);
                line.str().assign("displayAnimBillboard off  \"");
            } else {
                line.str().assign("displayAnimBillboard on  \"");
                As<ifaces::cTSObject>(person)->SetFlags(0x8000u, 1u);
            }
            line.AppendText(personText);
            line.AppendLiteral("\"\n");
            RunCommand(console, line);
            break;
        }
        case 4: {
            // ORIGINAL-BUG: the person is not checked.
            Text number;
            number.mText.Sprintf("%d", static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(person)->GetObjectId())));
            Text line("showbones ");
            line.AppendText(number);
            line.AppendLiteral("\n");
            RunCommand(console, line);
            break;
        }
        case 5:
            if (person) {
                if ((As<ifaces::cTSObject>(person)->GetStateFlags() & 0x4000) == 0) {
                    As<ifaces::cTSObject>(person)->SetStateFlags(As<ifaces::cTSObject>(person)->GetStateFlags() | 0x4000u);
                } else {
                    As<ifaces::cTSObject>(person)->SetStateFlags(As<ifaces::cTSObject>(person)->GetStateFlags() & 0xffffbfffu);
                }
            }
            break;
        case 6: {
            Text format;
            auto *owner = As<ifaces::cTSTreeStackElem>(frame)->GetOwner();
            auto *entryOwner = static_cast<ifaces::TokenObjectInfo *>(
                As<ifaces::GscObjectDefTable>(lists)->FindRecord(As<ifaces::cTSBehavior>(owner)->GetOwner()));
            auto *group18 = As<ObjectFolderLotObjectView>(lists)->GetLotObject();
            const uint32_t entry = static_cast<uint32_t>(static_cast<int32_t>(p->mEntry) + 1);
            if (p->mFlags & 2) {
                if (group18 && group18->GetFileRef()) LoadInto(format, group18->GetFileRef(), entry);
            } else if (p->mFlags & 1) {
                // ORIGINAL-BUG: entryOwner is not null-checked before GetCatalogKey() (0x586560).
                auto *found = As<ifaces::GscObjectDefTable>(lists)->FindCatalogEntry(entryOwner->GetCatalogKey());
                if (found && found->GetFileRef()) LoadInto(format, found->GetFileRef(), entry);
            } else {
                if (entryOwner && entryOwner->GetStringOwner()) LoadInto(format, entryOwner->GetStringOwner(), entry);
            }
            const FourOperands ops = ReadFour(*this, p);
            Text out;
            out.mText.Sprintf(format.c_str(), ops.v[0], ops.v[1], ops.v[2], ops.v[3]);
            out.AppendLiteral("\n");
            RunCommand(console, out);
            break;
        }
        case 7: DumpHappy(*this, console, person); break;
        default: break;
        }
    } else if (p->mCommand == 7) {
        DumpHappy(*this, console, person);
    }
    return 1;
}
