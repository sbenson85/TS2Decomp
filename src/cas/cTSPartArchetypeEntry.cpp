#include "cas/cTSPartArchetypeEntry.h"

#include "cas/cTSMeshOverlayEntry.h" // nTSCASCore::ResourceKeyVector, FindOrAddResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cRZAutoRefCount.h"
#include "world/PropertySetKeyIO.h"

#include <new>

namespace nTSCASCore {

// 0xb71f60: constructor.
cTSPartArchetypeEntry::cTSPartArchetypeEntry()
    : cTSSkinBase(),
      mShapeKey{},
      mSkelKey{}
{
    SetSkinType(kSkinTypeFaceArchetype);
}

// 0xb729c0: destructor (runs ~cTSSkinBase).
cTSPartArchetypeEntry::~cTSPartArchetypeEntry() = default;

// ---- cIGZUnknown ----

// 0xb7ba40: QueryInterface (+4 thunk 0xb7ba71, +8 thunk 0xb7ba79, +0x78 thunk 0xb7ba81).
bool cTSPartArchetypeEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out is non-null for matching IIDs (matches 0xb7ba40).
    if (iid == cITSPartArchetypeEntry::kInterfaceId) {
        *out = static_cast<cITSPartArchetypeEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSPartArchetypeEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSPartArchetypeEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSPartArchetypeEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb77cd0: WriteToPropertySet.
void cTSPartArchetypeEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    auto setUint = [props](const char *name, uint32_t value) {
        GZServiceString key(name);
        gz::AnyUint32 any(value);
        props->SetProperty(&key, &any);
    };
    auto setString = [props](const char *name, const char *value) {
        GZServiceString key(name);
        gz::AnyString any(value);
        props->SetProperty(&key, &any);
    };

    if (GetSkinType() == kSkinTypeFaceArchetype) {
        setString("type", "facearchetype");
    }

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSPartArchetypeEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    setUint("shapekeyidx", FindOrAddResourceKey(GetShapeKey(), keyList));
    setUint("skelkeyidx", FindOrAddResourceKey(GetSkelKey(), keyList));
}

// 0xb7f2a0: ReadFromPropertySet.
void cTSPartArchetypeEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                                cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    GZServiceString legacyCheckKey("shaperestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "shape", props, segment);
        SetShapeKey(key);
        return;
    }

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSPartArchetypeEntry it is an optional
    // ResourceKeyVector * lookup table.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    if (keyList != nullptr) {
        gz::AnyUint32 anyUint(0);
        auto getUint = [props, &anyUint](const char *name) -> bool {
            GZServiceString key(name);
            return props->GetPropertyValue(&key, &anyUint);
        };

        if (getUint("shapekeyidx") && anyUint.mValue < keyList->size()) {
            SetShapeKey((*keyList)[anyUint.mValue]);
        }
        if (getUint("skelkeyidx") && anyUint.mValue < keyList->size()) {
            SetSkelKey((*keyList)[anyUint.mValue]);
        }
    }
}

// 0xb760d0: CopyFrom.
void cTSPartArchetypeEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSPartArchetypeEntry> archetype;
    source->QueryInterface(cITSPartArchetypeEntry::kInterfaceId, archetype.AsPPVoid());
    if (archetype) {
        SetShapeKey(*archetype->GetShapeKey());
        SetSkelKey(*archetype->GetSkelKey());
    }
}

// ---- cITSPartArchetypeEntry (+0x78 face) ----

cITSSkinEntryBase *cTSPartArchetypeEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const cGZPersistResourceKey *cTSPartArchetypeEntry::GetShapeKey() { return &mShapeKey; }

const cGZPersistResourceKey *cTSPartArchetypeEntry::GetSkelKey() { return &mSkelKey; }

// ---- Adapters (RVA hooks) ----

cTSPartArchetypeEntry *__fastcall cTSPartArchetypeEntryAdapters::Construct(cTSPartArchetypeEntry *memory, void *)
{
    return ::new (memory) cTSPartArchetypeEntry;
}

void __fastcall cTSPartArchetypeEntryAdapters::Destruct(cTSPartArchetypeEntry *self, void *)
{
    self->cTSPartArchetypeEntry::~cTSPartArchetypeEntry();
}

} // namespace nTSCASCore
