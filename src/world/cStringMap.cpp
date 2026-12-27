#include "world/cStringMap.h"

#include "gz/cIGZCOM.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h"

#include <cstring>
#include <new>
#include "ifaces/cITSGlobals.h"

namespace nTSWorld {
namespace {
// A local cRZString of the original's, destroyed when the scope ends, also when a stream call throws (its EH frame).
struct RecordName {
    cRZString mString;
    RecordName() { mString.Construct(); }
    explicit RecordName(const char *text) { mString.Construct(text); }
    ~RecordName() { mString.Destruct(); }
    const char *Text() const { return mString.ToChar(); }
};

constexpr uint32_t kVersion = 1;

// The catalog entry a name is made into when the catalog lacks it (nTSMetaData's director, factory 0xc14f1b).
constexpr uint32_t kPatternEntryClass = 0x2ac90e94;
constexpr uint32_t kPatternEntryIid = 0xe9da450e;

// The entry's virtual base `index` through its vbtable pointer at +4: 1 is its IGZUnknown, 2 the base Read sets up.
void *VirtualBase(void *entry, int index)
{
    char *const vbptr = static_cast<char *>(entry) + 4;
    return vbptr + (*reinterpret_cast<const int32_t *const *>(vbptr))[index];
}

// A pattern product's own table, as far as Read calls it.
class cIPatternEntry {
public:
    // Slot 0: 1 a floor's pattern, 2 a wall's; Read gives a new entry 1 for a non-zero pattern type, else 2.
    virtual void SetPatternType(uint32_t type) = 0;
    virtual void SetName(const char *name) = 0; // slot 1
    // Slots 2..6 (the face is ts/cITSProductPattern.h's), which Read does not call.
    virtual void SetMaterialName() = 0;    // 2
    virtual void SetSurfaceType() = 0;     // 3
    virtual void SetRoutingCost() = 0;     // 4
    virtual void SetPatternFileName() = 0; // 5
    virtual void GetPatternType() = 0;     // 6
    virtual const char *GetName() = 0; // slot 7: the text the map keys on
};

// The product's second virtual base (its appearance face), as far as Read calls it.
class cIPatternEntryAppearance {
public:
    // The face is ts/cITSProduct.h's; slots 0 and 2..5 are not called here, and are given without their arguments.
    virtual void SetCatalogText() = 0; // 0
    // Slot 1: Read hides a new entry, after slot 6.
    virtual void SetVisibleInCatalog(uint32_t visible) = 0;
    virtual void SetSubsort() = 0;            // 2
    virtual void SetThumbnailResource() = 0;  // 3
    virtual void SetVariantCatalogText() = 0; // 4
    virtual void SetDeprecated() = 0;         // 5
    // Slot 6: Read marks a new entry as a stand-in for a pattern the catalog lacks.
    virtual void SetSubstitute(uint32_t substitute) = 0;
};

// The entry the framework makes, released (through its IGZUnknown) when the scope ends, also when a call throws.
struct NewEntry {
    void *mEntry = nullptr;
    NewEntry() = default;
    NewEntry(const NewEntry &) = delete;
    NewEntry &operator=(const NewEntry &) = delete;
    ~NewEntry()
    {
        if (mEntry) static_cast<cIGZUnknown *>(VirtualBase(mEntry, 1))->Release();
    }
};
} // namespace

bool PatternNameLess::operator()(const char *a, const char *b) const
{
    if (!a || !b) return !a && b;
    return _stricmp(a, b) < 0;
}

cStringMap::cStringMap() {}

cStringMap::~cStringMap() = default;

bool cStringMap::QueryInterface(uint32_t riid, void **out)
{
    if (!out || riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cStringMap::AddRef() { return ++mRefCount; }

uint32_t cStringMap::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

uint32_t cStringMap::GetGZCLSID() { return kClassId; }

uint16_t cStringMap::IdOf(const char *name)
{
    if (!name) return kNoId;
    const auto found = mUses.find(name);
    return found == mUses.end() ? kNoId : found->second.id;
}

const char *cStringMap::NameOf(const uint16_t *id)
{
    const auto found = mNames.find(*id);
    return found == mNames.end() ? nullptr : found->second;
}

uint16_t cStringMap::NextId()
{
    uint16_t next = mAllowZeroId == 0 ? 1 : 0;
    // ORIGINAL-BUG: every id up to the candidate moves it on, so ids below the start (0 when mAllowZeroId is clear) skip one.
    for (auto it = mNames.begin(); it != mNames.end() && it->first <= next; ++it) ++next;
    return next;
}

void cStringMap::AddUse(const char *name)
{
    if (!name) return;
    const auto found = mUses.find(name);
    if (found != mUses.end()) {
        ++found->second.count;
        return;
    }
    const uint16_t id = NextId();
    mUses[name] = {id, 1};
    mNames[id] = name;
}

void cStringMap::RemoveUse(const char *name)
{
    if (!name) return;
    const auto found = mUses.find(name);
    if (found == mUses.end() || --found->second.count != 0) return;
    mNames.erase(found->second.id);
    mUses.erase(found);
}

bool cStringMap::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    RecordName name("cStringMap"); // alive to the end, as the original's
    stream->SetGZStr(&name.mString);
    stream->SetSint32(static_cast<int32_t>(mUses.size()));
    for (const auto &[text, use] : mUses) {
        RecordName entry(text);
        stream->SetGZStr(&entry.mString);
        stream->SetUint16(use.id);
        stream->SetUint32(use.count);
    }
    return true;
}

bool cStringMap::Read(ifaces::cIGZIStream *stream)
{
    // The locals are the original's uninitialised ones (zero here): a failed read compares or stores what they held.
    uint32_t classId = 0;
    stream->GetUint32(&classId);
    if (classId != GetGZCLSID()) return false;
    int32_t version = 0;
    stream->GetSint32(&version);
    if (version != static_cast<int32_t>(kVersion)) return false;
    RecordName name; // alive to the end, as the original's
    stream->GetGZStr(&name.mString);
    mUses.clear();
    mNames.clear();
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    int32_t count = 0;
    stream->GetSint32(&count);
    // One id and one use count for the whole loop (the original's): a failed read keeps the previous entry's.
    uint16_t id = 0;
    uint32_t uses = 0;
    for (int32_t i = 0; i < count; ++i) {
        RecordName text;
        stream->GetGZStr(&text.mString);
        stream->GetUint16(&id);
        stream->GetUint32(&uses);
        const char *key = nullptr;
        if (void *const found = catalog->FindPattern(mTableKey, text.Text(), false)) {
            key = static_cast<cIPatternEntry *>(found)->GetName();
        } else {
            // The catalog lacks the name: a new entry for it, filed under the table key, and its string is the key.
            NewEntry made;
            GZCOM()->GetClassObject(kPatternEntryClass, kPatternEntryIid, &made.mEntry);
            const uint32_t table = mTableKey;
            static_cast<cIPatternEntryAppearance *>(VirtualBase(made.mEntry, 2))->SetSubstitute(1u);
            static_cast<cIPatternEntryAppearance *>(VirtualBase(made.mEntry, 2))->SetVisibleInCatalog(0u);
            auto *const entry = static_cast<cIPatternEntry *>(made.mEntry);
            entry->SetPatternType(table != 0 ? 1u : 2u);
            entry->SetName(text.Text());
            catalog->AddPattern(mTableKey, made.mEntry);
            key = entry->GetName();
        }
        mUses[key].id = id;
        mUses[key].count = uses;
        mNames[id] = key;
    }
    return true;
}

// ---- the adapters ----

cStringMap *__fastcall cStringMapAdapters::Construct(Self *self, void *) { return new (self) Self(); }
cStringMap *__fastcall cStringMapAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall cStringMapAdapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}
bool __fastcall cStringMapAdapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}
uint32_t __fastcall cStringMapAdapters::GetGZCLSID(Self *self, void *) { return self->Self::GetGZCLSID(); }
uint16_t __fastcall cStringMapAdapters::IdOf(Self *self, void *, const char *name) { return self->Self::IdOf(name); }
const char *__fastcall cStringMapAdapters::NameOf(Self *self, void *, const uint16_t *id) { return self->Self::NameOf(id); }
uint16_t __fastcall cStringMapAdapters::NextId(Self *self, void *) { return self->Self::NextId(); }
void __fastcall cStringMapAdapters::AddUse(Self *self, void *, const char *name) { self->AddUse(name); }
void __fastcall cStringMapAdapters::RemoveUse(Self *self, void *, const char *name) { self->RemoveUse(name); }

} // namespace nTSWorld
