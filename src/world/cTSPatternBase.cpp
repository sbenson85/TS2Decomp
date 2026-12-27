#include "world/cTSPatternBase.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "world/PropertySetKeyIO.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSPatternBase_vftable=??_7cTSPatternBase@@6B@")

namespace {

constexpr uint32_t kSavedVersion = 2; // the static value at 0x1085ef0

// The kinds' names in a property set.
struct PatternKindName {
    PatternKind kind;
    const char *name;
};
constexpr PatternKindName kKindNames[] = {
    {kPatternKindFloor, "floor"}, {kPatternKindWall, "wall"}, {kPatternKindRoof, "roof"},
    {kPatternKindFence, "fence"}, {kPatternKindCanh, "canh"}, {kPatternKindTerrainPaint, "terrainPaint"},
};

void WriteText(cIGZPropertySetString *set, const char *name, const char *text)
{
    gz::AnyString value(text);
    WriteProperty(set, name, value);
}

void WriteNumber(cIGZPropertySetString *set, const char *name, uint32_t number)
{
    gz::AnyUint32 value(number);
    WriteProperty(set, name, value);
}

void WriteFloat(cIGZPropertySetString *set, const char *name, float number)
{
    gz::AnyFloat32 value(number);
    WriteProperty(set, name, value);
}

} // namespace

// 0xc9f920
cTSPatternBase::cTSPatternBase() = default;

// 0xc9ff70
cTSPatternBase::~cTSPatternBase() = default;

// 0xca3030 (ret 8)
bool cTSPatternBase::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:          // cIGZUnknown
    case 0x456b8f1d: // cIGZPersistResource
    case cITSPatternEntryBase::kIid:
        *out = this;
        AddRef();
        return true;
    default:
        return false;
    }
}

// 0xca4610: the last reference destroys the entry, its count left at one.
uint32_t cTSPatternBase::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// 0xca47f0 (ret 4)
bool cTSPatternBase::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

// 0xca4960 (ret 4)
bool cTSPatternBase::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSPatternBase::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSPatternBase::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

bool cTSPatternBase::SetStringSetKey(const cGZPersistResourceKey &key)
{
    mStringSetKey = key;
    return true;
}

// 0xca4810 (ret 4)
void cTSPatternBase::SetName(const char *name)
{
    if (name) mName = name;
    else mName.clear();
}

// 0xca4710 (ret 4)
void cTSPatternBase::SetDescription(const char *description)
{
    if (description) mDescription = description;
    else mDescription.clear();
}

// 0xca1bc0 (ret 4): the version written is the format's, not the one the entry was loaded with.
void cTSPatternBase::SaveToPropertySet(cIGZPropertySetString *set)
{
    // Held while saving, as in the original; nothing here uses it.
    cRZAutoRefCount<cIGZPersistResourceManager> resources;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kPersistResourceManagerService, kPersistResourceManagerIid, resources.AsPPVoid());

    const PatternKind kind = GetPatternKind();
    for (const PatternKindName &entry : kKindNames)
        if (entry.kind == kind) WriteText(set, "type", entry.name);

    WriteText(set, "name", GetName());
    WriteText(set, "description", GetDescription());
    WriteNumber(set, "guid", GetGuid());
    WriteNumber(set, "cost", GetCost());
    WriteNumber(set, "deprecated", GetDeprecated());
    WriteNumber(set, "showincatalog", GetShowInCatalog());
    WriteNumber(set, "version", kSavedVersion);
    WriteFloat(set, "nicenessmultiplier", GetNicenessMultiplier());
    WriteFloat(set, "crapscore", GetCrapScore());

    const cGZPersistResourceKey key = GetKey();
    WriteResourceKeyToPropertySet(&key, "resource", set);
    const cGZPersistResourceKey stringSetKey = GetStringSetKey();
    WriteResourceKeyToPropertySet(&stringSetKey, "stringset", set);
}

// 0xca3a60 (ret 8): a missing name, description, guid, cost, kind or catalogue flag keeps the entry's value; a missing
// version, deprecated flag or score resets it to the default.
void cTSPatternBase::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    gz::AnyUint32 number(0);
    gz::AnyString text;
    gz::AnyFloat32 score(0.0f);

    if (ReadProperty(set, "name", text)) SetName(text.mString->ToChar());
    if (ReadProperty(set, "description", text)) SetDescription(text.mString->ToChar());
    if (ReadProperty(set, "guid", number)) SetGuid(number.mValue);
    if (ReadProperty(set, "cost", number)) SetCost(number.mValue);
    if (ReadProperty(set, "type", text)) {
        for (const PatternKindName &entry : kKindNames) {
            if (text.mString->IsEqual(entry.name, 0xffffffff, true)) {
                SetKind(entry.kind);
                break;
            }
        }
    }
    SetVersion(ReadProperty(set, "version", number) ? number.mValue : 0);
    SetDeprecated(ReadProperty(set, "deprecated", number) ? number.mValue : 0);
    if (ReadProperty(set, "showincatalog", number)) SetShowInCatalog(number.mValue);
    SetNicenessMultiplier(ReadProperty(set, "nicenessmultiplier", score) ? score.mValue : 1.0f);
    SetCrapScore(ReadProperty(set, "crapscore", score) ? score.mValue : 0.0f);

    cGZPersistResourceKey key = {};
    ReadResourceKeyFromPropertySet(&key, "resource", set, segment);
    SetKey(key);
    cGZPersistResourceKey stringSetKey = {};
    ReadResourceKeyFromPropertySet(&stringSetKey, "stringset", set, segment);
    SetStringSetKey(stringSetKey);
}

// 0xca0f60 (ret 4)
void cTSPatternBase::CopyFrom(cITSPatternEntryBase *other)
{
    SetName(other->GetName());
    SetKind(other->GetPatternKind());
    SetDescription(other->GetDescription());
    SetGuid(other->GetGuid());
    SetVersion(other->GetVersion());
    SetCost(other->GetCost());
    SetNicenessMultiplier(other->GetNicenessMultiplier());
    SetCrapScore(other->GetCrapScore());
    SetDeprecated(other->GetDeprecated());
    SetShowInCatalog(other->GetShowInCatalog());
    SetKey(other->GetKey());
    SetStringSetKey(other->GetStringSetKey());
}

// ---- RVA hook entry points ----

using PatternAdapters = cTSPatternBaseAdapters;

cTSPatternBase *__fastcall PatternAdapters::Constructor(void *memory) { return ::new (memory) Self; }
void __fastcall PatternAdapters::Destructor(Self *self) { self->Self::~Self(); }
cTSPatternBase *__fastcall PatternAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall PatternAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}
uint32_t __fastcall PatternAdapters::Release(Self *self)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}
cGZPersistResourceKey *__fastcall PatternAdapters::GetKey(Self *self, void *, cGZPersistResourceKey *out)
{
    *out = self->Self::GetKey();
    return out;
}
bool __fastcall PatternAdapters::SetKey(Self *self, void *, const cGZPersistResourceKey &key)
{
    [[msvc::forceinline_calls]] return self->Self::SetKey(key);
}
bool __fastcall PatternAdapters::SetType(Self *self, void *, uint32_t type)
{
    [[msvc::forceinline_calls]] return self->Self::SetType(type);
}
void __fastcall PatternAdapters::SaveToPropertySet(Self *self, void *, cIGZPropertySetString *set)
{
    self->Self::SaveToPropertySet(set);
}
void __fastcall PatternAdapters::LoadFromPropertySet(Self *self, void *, cIGZPropertySetString *set, cIGZUnknown *segment)
{
    self->Self::LoadFromPropertySet(set, segment);
}
void __fastcall PatternAdapters::CopyFrom(Self *self, void *, cITSPatternEntryBase *other)
{
    self->Self::CopyFrom(other);
}
void __fastcall PatternAdapters::SetNicenessMultiplier(Self *self, void *, float multiplier)
{
    self->SetNicenessMultiplier(multiplier);
}
