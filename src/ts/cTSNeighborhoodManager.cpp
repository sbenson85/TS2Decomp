#include "rz/RZMessageServer.h"
#include "ts/cTSNeighborhoodManager.h"
#include "app/SpecialFolders.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "app/AppServices2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZString.h"
#include "misc/ClassesRound4.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/TSNeighborhoodPaths.h"

#include <cstring>
#include <new>
#include <string.h>
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSSaveGameInfo.h"

namespace {
constexpr int kMainNeighborhood = 1; // cITSNeighborhoodInfo::GetKind of a main neighbourhood (not a sub-neighbourhood)
constexpr uint32_t kMessageAdded = 0xc3;      // message ids posted by Add / Remove
constexpr uint32_t kMessageMainRemoved = 0xc4;
constexpr uint32_t kMessageRemoved = 0xc6;
constexpr uint32_t kSaveListenerClass = 0xcdcbe0e3; // cTSSaveGameInfo (src/ts/cTSSaveGameInfo.h)
constexpr uint32_t kSaveListenerInterface = 0xcdcbe0dd; // cITSSaveGameInfo
constexpr uint32_t kHoodRecordType = 0xac8a7a2e; // resource type of a neighbourhood's record
constexpr char kNameFormat[] = "N%03d";          // the folder names of the player's neighbourhoods
constexpr char kTutorialPrefix[] = "Tutorial";   // the tutorial neighbourhood's folder and file prefix
constexpr uint32_t kOptionQuery = 0x4c4324c5;     // the common implementation query Open makes
constexpr uint32_t kPersistInterface = 0x656b8f0c; // what Open asks the persist system for (slot 21)

inline ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// vector assign (0x41d6e0, ServiceRefVector::AssignCounted since lane FU): out = [first, first + count).
void AssignList(ServiceRefVector *out, void **first, uint32_t count)
{
    out->AssignCounted(first, count);
}

// push_back of a counted pointer, as the filters write it: held while stored.
void AppendCounted(ServiceRefVector *out, void *item)
{
    if (item) As<cIGZUnknown>(item)->AddRef();
    out->PushBack(item);
    if (item) As<cIGZUnknown>(item)->Release();
}

// The record of `name`: the first entry not below it (case insensitive), when the name is not below that entry either.
HoodNameMap::iterator FindName(HoodNameMap &names, const NeighborhoodName &key)
{
    auto it = names.lower_bound(key);
    if (it == names.end() || _stricmp(key.mString.c_str(), it->first.mString.c_str()) < 0) return names.end();
    return it;
}

NeighborhoodNameEntry *FindNamed(HoodNameMap &names, const char *text)
{
    auto it = FindName(names, NeighborhoodName(text));
    return it == names.end() ? nullptr : &it->second;
}

// The name of a neighbourhood (its slot 8, a cIGZString) as a map key.
NeighborhoodName NameOf(void *hood)
{
    auto *name = As<cIGZString>(As<ifaces::cITSNeighborhoodInfo>(hood)->GetFilePrefix());
    const uint32_t length = name->Strlen();
    const char *data = name->Data();
    return NeighborhoodName(data, length);
}

// Allocates a framework message (custom operator new can return null) holding one reference, with the id set.
cRZMessage2Standard *NewMessage(uint32_t id)
{
    auto *message = new cRZMessage2Standard;
    if (message) {
        message->AddRef();
        message->SetType(id);
    }
    return message;
}

// Posts a message to the cached message server (0x9c5a89, an original callee) and lets go of it.
void PostAndRelease(cRZMessage2Standard *message)
{
    void *server = GetCachedMessageServer();
    As<ifaces::cIGZMessageServer2>(server)->MessageSend(message);
    if (message) message->Release();
}

// PathFromText/PathFromName live in TSNeighborhoodPaths.h (lane 261216l).

bool Matches(void *hood, int32_t a, int32_t b)
{
    return (a == 0 || static_cast<int32_t>(As<ifaces::cITSNeighborhoodInfo>(hood)->GetKind()) == a) && (b == -1 || As<ifaces::cITSNeighborhoodInfo>(hood)->GetCategory() == b);
}
} // namespace

// ---- the name map ----

bool NeighborhoodNameLess::operator()(const NeighborhoodName &a, const NeighborhoodName &b) const
{
    return _stricmp(a.mString.c_str(), b.mString.c_str()) < 0;
}

NeighborhoodNameEntry::~NeighborhoodNameEntry()
{
    mHoods.ReleaseAndFree();
    if (mObject) As<cIGZUnknown>(mObject)->Release();
}

// ---- construction ----

cTSNeighborhoodManager *cTSNeighborhoodManager::Create() { return new (std::nothrow) cTSNeighborhoodManager; }

// The members after the body: the name map, then the id map (the list is a plain struct, released here).
cTSNeighborhoodManager::~cTSNeighborhoodManager() { mHoods.ReleaseAndFree(); }

// ---- cIGZUnknown / cIGZSerializable ----

bool cTSNeighborhoodManager::QueryInterface(uint32_t id, void **out)
{
    switch (id) {
    case 0xcc8a6a62:
        *out = static_cast<cITSNeighborhoodManager *>(this);
        AddRef();
        return true;
    case 1:
    case 0xe4fda3d4:
        *out = static_cast<cIGZSerializable *>(this);
        AddRef();
        return true;
    case 0x456b8f1d:
        *out = static_cast<cIGZPersistResource *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSNeighborhoodManager::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

uint32_t cTSNeighborhoodManager::GetGZCLSID() { return kClassId; }

bool cTSNeighborhoodManager::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(uint32_t(2));
    stream->SetUint32(kStreamVersion);
    return stream->GetError() == 0;
}

bool cTSNeighborhoodManager::Read(ifaces::cIGZIStream *stream)
{
    // ORIGINAL-BUG: the locals are never initialised; on a failed read they keep what their stack slots held on entry,
    // the stream pointer and the saved ecx (the serial face). Reproduced.
    int32_t version = int32_t(uintptr_t(stream));
    uint32_t second = uint32_t(uintptr_t(static_cast<cIGZSerializable *>(this)));
    stream->GetSint32(&version);
    if (version >= 2) {
        stream->GetUint32(&second);
        if (second > kStreamVersion) return false;
    }
    return stream->GetError() == 0;
}

// ---- walking and lookups ----

void *cTSNeighborhoodManager::First()
{
    mCursor = mHoodsById.begin();
    return Next();
}

void *cTSNeighborhoodManager::Next()
{
    while (mCursor != mHoodsById.end()) {
        void *hood = mCursor->second.Get();
        const bool hidden = As<ifaces::cITSNeighborhoodInfo>(hood)->HasFlags(1u);
        ++mCursor;
        if (!hidden) return hood;
    }
    return nullptr;
}

void *cTSNeighborhoodManager::GetById(uint32_t id)
{
    auto it = mHoodsById.find(id);
    return it == mHoodsById.end() ? nullptr : it->second.Get();
}

void *cTSNeighborhoodManager::GetByName(const char *name)
{
    NeighborhoodNameEntry *entry = FindNamed(mHoodsByName, name);
    return entry ? entry->mObject : nullptr;
}

void *cTSNeighborhoodManager::FindAccepting(const char *value)
{
    for (auto &pair : mHoodsById) {
        void *hood = pair.second.Get();
        auto *name = As<cIGZString>(As<ifaces::cITSNeighborhoodInfo>(hood)->GetName());
        if (name->IsEqual(value, false)) return hood;
    }
    return nullptr;
}

bool cTSNeighborhoodManager::GetNamedList(const char *name, ServiceRefVector *out)
{
    NeighborhoodNameEntry *entry = FindNamed(mHoodsByName, name);
    if (!entry) return false;
    if (out != &entry->mHoods) AssignList(out, entry->mHoods.mFirst, entry->mHoods.Size());
    return out->mFirst != out->mLast;
}

int32_t cTSNeighborhoodManager::CountNamed(const char *name, int32_t a, int32_t b)
{
    int32_t count = 0;
    NeighborhoodNameEntry *entry = FindNamed(mHoodsByName, name);
    if (!entry) return 0;
    for (void **p = entry->mHoods.mFirst; p != entry->mHoods.mLast; ++p)
        if (Matches(*p, a, b)) ++count;
    return count;
}

bool cTSNeighborhoodManager::Filter(ServiceRefVector *out, int32_t a, int32_t b)
{
    if (a == 0 && b == -1) {
        if (out != &mHoods) AssignList(out, mHoods.mFirst, mHoods.Size());
    } else {
        for (void **p = mHoods.mFirst; p != mHoods.mLast; ++p)
            if (Matches(*p, a, b)) AppendCounted(out, *p);
    }
    return out->mFirst != out->mLast;
}

int32_t cTSNeighborhoodManager::FilterWith(ServiceRefVector *out, cITSNeighborhoodInfoFilter *predicate)
{
    const int32_t before = int32_t(out->Size());
    if (!predicate) {
        if (out != &mHoods) AssignList(out, mHoods.mFirst, mHoods.Size());
    } else {
        for (void **p = mHoods.mFirst; p != mHoods.mLast; ++p) {
            void *hood = *p;
            if (predicate->Accept(hood)) AppendCounted(out, hood);
        }
    }
    return int32_t(out->Size()) - before;
}

void cTSNeighborhoodManager::Open(const cGZPersistResourceKey &key, const char *fileName)
{
    // An empty string the option query fills.
    cRZString option("");
    appinit::GetAppOptionText(kOptionQuery, &option, 1, 0, 0xffffffffu);
    auto *persist = PersistSystem();
    void *holder = nullptr;
    persist->OpenSegmentFromValues(kPersistInterface, &holder, 1, option.mString.c_str(), fileName, 1, 1);
    SetKey(key);
    Load();
    if (holder) As<cIGZUnknown>(holder)->Release();
}

void cTSNeighborhoodManager::Clear()
{
    for (auto &pair : mHoodsById)
        As<ifaces::cITSNeighborhoodInfo>(pair.second.Get())->Unload();
    mHoodsById.clear();
    mHoodsByName.clear();
    mNextId = 1;
    mCursor = mHoodsById.end();
    for (void **p = mHoods.mFirst; p != mHoods.mLast; ++p) As<ifaces::cITSNeighborhoodInfo>(*p)->Unload();
    void **end = mHoods.mLast;
    if (mHoods.mFirst != end) {
        for (void **p = mHoods.mFirst; p != end; ++p)
            if (*p) As<cIGZUnknown>(*p)->Release();
        mHoods.mLast = mHoods.mFirst;
    }
}

// ---- saving, naming, adding and removing ----

uint8_t cTSNeighborhoodManager::Save()
{
    auto *persist = PersistSystem();
    ServiceRefVector records{};
    persist->GetSegmentsForGroup(GetGroup(), &records);
    for (auto &pair : mHoodsById) {
        void *hood = pair.second.Get();
        if (hood && !As<ifaces::cITSNeighborhoodInfo>(hood)->HasFlags(1u))
            persist->GetSegmentsForGroup(As<cIGZPersistResource>(As<ifaces::cITSNeighborhoodInfo>(hood)->AsPersistResource())->GetGroup(), &records);
    }
    void *recordsPtr = &records;
    persist->FlushRollbackSegments(static_cast<void *const *>(recordsPtr));
    uint8_t ok = persist->SaveResource(As<ifaces::cIGZPersistResource>(static_cast<cIGZPersistResource *>(this)), nullptr);

    void *holder = nullptr;
    GZCOM()->GetClassObject(kSaveListenerClass, kSaveListenerInterface, &holder);
    if (holder) {
        As<ifaces::cITSSaveGameInfo>(holder)->Fill();
        const uint32_t group = GetGroup();
        As<ifaces::cITSSaveGameInfo>(holder)->Save(group, 1u);
    }
    uint8_t result = ok;
    if (ok) {
        for (auto &pair : mHoodsById) {
            void *hood = pair.second.Get();
            if (!hood || As<ifaces::cITSNeighborhoodInfo>(hood)->HasFlags(1u)) continue;
            // Original calls AsPersistResource() twice per hood (observed by NeighborhoodManager_Save).
            auto *hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
            const uint32_t group = As<cIGZPersistResource>(hoodInfo->AsPersistResource())->GetGroup();
            const cGZPersistResourceKey key = {kHoodRecordType, group, 1, 0};
            As<cIGZPersistResource>(hoodInfo->AsPersistResource())->SetKey(key);
            ok &= hoodInfo->StoreTexts();
            if (holder) As<ifaces::cITSSaveGameInfo>(holder)->Save(group, 1u);
        }
        result = ok & persist->CommitSegmentsWithBackup(&records, 1u);
    }
    if (holder) As<cIGZUnknown>(holder)->Release();
    records.ReleaseAndFree();
    return result;
}

void cTSNeighborhoodManager::NextFreeName(cIGZString *name)
{
    const char *format = kNameFormat;
    int32_t number = 1;
    do {
        name->Sprintf(format, number);
        ++number;
    } while (FindNamed(mHoodsByName, name->ToChar()));

    cRZString path("");
    BuildNeighborhoodPathFromChars(name->ToChar(), path.AsInterface(), true, -1);
    if (as2::DirectoryExists(&path)) {
        do {
            name->Sprintf(format, number);
            ++number;
            BuildNeighborhoodPathFromChars(name->ToChar(), path.AsInterface(), true, -1);
        } while (as2::DirectoryExists(&path));
    }
}

bool cTSNeighborhoodManager::Add(void *hood)
{
    auto *hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
    const auto named = FindName(mHoodsByName, NameOf(hood));
    if (named != mHoodsByName.end()) {
        const NeighborhoodNameEntry &entry = named->second;
        if (hood == entry.mObject) return false;
        for (void **p = entry.mHoods.mFirst; p != entry.mHoods.mLast; ++p)
            if (*p == hood) return false;
    }

    // A fresh id when it has none (the tutorial keeps 0) or when its id is taken.
    bool fresh = hoodInfo->GetNumber() == -1;
    if (!fresh && hoodInfo->GetNumber() == 0) {
        auto *text = As<cIGZString>(hoodInfo->GetFilePrefix());
        fresh = !text->IsEqual(kTutorialPrefix, 0xffffffffu, true);
    }
    if (fresh) hoodInfo->SetNumber(mNextId++);
    while (mHoodsById.find(uint32_t(hoodInfo->GetNumber())) != mHoodsById.end()) hoodInfo->SetNumber(mNextId++);

    {
        const uint32_t id = uint32_t(hoodInfo->GetNumber());
        As<cIGZUnknown>(hood)->AddRef(); // the original holds it while it inserts
        // The loop above leaves the id unmapped, so this always inserts; the original still checks.
        auto inserted = mHoodsById.try_emplace(id);
        if (inserted.second) inserted.first->second.Assign(hood);
        As<cIGZUnknown>(hood)->Release();
    }

    if (named == mHoodsByName.end()) {
        // The original builds the record on the stack (one reference), copies it into a pair (another) and the pair into the
        // map (the one that stays), then lets go of the two copies.
        As<cIGZUnknown>(hood)->AddRef();
        NeighborhoodName key = NameOf(hood);
        As<cIGZUnknown>(hood)->AddRef();
        NeighborhoodNameEntry &entry = mHoodsByName.try_emplace(key).first->second;
        As<cIGZUnknown>(hood)->AddRef();
        entry.mObject = hood;
        As<cIGZUnknown>(hood)->Release();
        As<cIGZUnknown>(hood)->Release();
    } else {
        NeighborhoodNameEntry &entry = named->second;
        if (static_cast<int32_t>(hoodInfo->GetKind()) == kMainNeighborhood) {
            // A main neighbourhood takes the record's place; the one it replaces joins the list.
            entry.mHoods.PushBack(entry.mObject);
            void *old = entry.mObject;
            if (hood != old) {
                As<cIGZUnknown>(hood)->AddRef();
                entry.mObject = hood;
                if (old) As<cIGZUnknown>(old)->Release();
            }
        } else {
            As<cIGZUnknown>(hood)->AddRef();
            entry.mHoods.PushBack(hood);
            As<cIGZUnknown>(hood)->Release();
        }
    }

    PersistSystem(); // fetched and never used
    cRZString savePath("");
    BuildNeighborhoodLotsPath(As<cIGZString>(hoodInfo->GetFilePrefix()), savePath.AsInterface(), true, -1);
    // 0x1c5031, ours (lane LY).
    folders::EnsureDirectory(&savePath);
    cRZString storePath("");
    BuildNeighborhoodCharactersPath(As<cIGZString>(hoodInfo->GetFilePrefix()), storePath.AsInterface(), true, -1);
    folders::EnsureDirectory(&storePath);

    cRZMessage2Standard *message = NewMessage(kMessageAdded);
    auto *text = new (std::nothrow) cRZString(NameOf(hood));
    message->SetString(text);
    PostAndRelease(message);
    return 1;
}

bool cTSNeighborhoodManager::Remove(void *hood)
{
    if (!hood) return 0;
    auto *hoodInfo = As<ifaces::cITSNeighborhoodInfo>(hood);
    const uint32_t id = uint32_t(hoodInfo->GetNumber());
    const int32_t kind = static_cast<int32_t>(hoodInfo->GetKind());
    cRZMessage2Standard *message;
    if (kind == kMainNeighborhood) {
        message = NewMessage(kMessageMainRemoved);
        auto *text = new (std::nothrow) cRZString(*As<cIGZString>(hoodInfo->GetFilePrefix()));
        message->SetString(text);
    } else {
        message = NewMessage(kMessageRemoved);
        message->SetData1(uint32_t(hoodInfo->GetNumber()));
    }
    PostAndRelease(message);

    DeleteFiles(hood);
    mHoodsById.erase(id);
    const auto named = FindName(mHoodsByName, NameOf(hood));
    if (named == mHoodsByName.end()) return 1;
    ServiceRefVector &list = named->second.mHoods;
    if (kind == kMainNeighborhood) {
        void **end = list.mLast;
        // ORIGINAL-BUG: a null entry in the list is asked for its id (slot 12 through a null pointer) and crashes.
        for (void **p = list.mFirst; p != end; ++p) mHoodsById.erase(uint32_t(As<ifaces::cITSNeighborhoodInfo>(*p)->GetNumber()));
        mHoodsByName.erase(named);
        return 1;
    }
    void **end = list.mLast;
    void **at = list.mFirst;
    while (at != end && *at != hood) ++at;
    if (at == end) return 1;
    // vector::erase: each later entry moves down one (counted assignment), the last is released.
    for (void **next = at + 1; next != end; ++next) {
        void *moved = *next;
        void *old = next[-1];
        if (moved == old) continue;
        if (moved) As<cIGZUnknown>(moved)->AddRef();
        next[-1] = moved;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    if (void *last = list.mLast[-1]) As<cIGZUnknown>(last)->Release();
    --list.mLast;
    return 1;
}

// Slot 3 (Load, 0x4a4160) and HasPackage (0x4a6000) are in cTSNeighborhoodManagerLoad.cpp.

// ---- the RVA hooks' adapters (docs/standalone-shape.md, step 6) ----

using Adapters = cTSNeighborhoodManagerAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

bool __fastcall Adapters::HasPackage(Self *self, void *, void *hood)
{
    [[msvc::forceinline_calls]] return self->Self::HasPackage(hood);
}

void __fastcall Adapters::AddTutorial(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::AddTutorial();
}

void __fastcall Adapters::DeleteFiles(Self *self, void *, void *hood)
{
    [[msvc::forceinline_calls]] return self->Self::DeleteFiles(hood);
}

void *__fastcall Adapters::First(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::First();
}

uint32_t __fastcall Adapters::GetGZCLSID(cIGZSerializable *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetGZCLSID();
}
