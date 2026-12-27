#include "cas/cTSPartBodyOptionEntry.h"

#include "cas/cTSMeshOverlayEntry.h" // nTSCASCore::ResourceKeyVector, FindOrAddResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cRZAutoRefCount.h"

#include <new>

namespace nTSCASCore {

// 0xb71ff0: constructor.
cTSPartBodyOptionEntry::cTSPartBodyOptionEntry()
    : cTSSkinBase(),
      mSkelKey{},
      mSubtype(0)
{
    SetSkinType(kSkinTypeBodyOption);
}

// 0xb729e0: destructor (runs ~cTSSkinBase).
cTSPartBodyOptionEntry::~cTSPartBodyOptionEntry() = default;

// ---- cIGZUnknown ----

// 0xb7ba90: QueryInterface (+4 thunk 0xb7bad8, +8 thunk 0xb7bae0, +0x78 thunk 0xb7bae8).
bool cTSPartBodyOptionEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out is non-null for matching IIDs (matches 0xb7ba90).
    if (iid == cITSPartBodyOptionEntry::kInterfaceId) {
        *out = static_cast<cITSPartBodyOptionEntry *>(this);
        AddRef();
        return true;
    }
    if (iid == kClassId) {
        *out = static_cast<cITSSkinEntryBase *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSPartBodyOptionEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSPartBodyOptionEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSPartBodyOptionEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb77e60: WriteToPropertySet.
void cTSPartBodyOptionEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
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

    if (GetSkinType() == kSkinTypeBodyOption) {
        setString("type", "bodyoption");
    }

    const cGZPersistResourceKey *skelKey = GetSkelKey();
    if (skelKey->type == 0 && skelKey->group == 0 && skelKey->instance == 0 && skelKey->resource == 0) {
        GZServiceString key("skelkeyidx");
        props->RemoveProperty(&key);
    } else {
        // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
        // for cTSPartBodyOptionEntry, context is an optional ResourceKeyVector * table.
        auto *keyList = static_cast<ResourceKeyVector *>(context);
        setUint("skelkeyidx", FindOrAddResourceKey(GetSkelKey(), keyList));
    }

    setUint("subtype", GetSubtype());
}

// 0xb7f4c0: ReadFromPropertySet.
void cTSPartBodyOptionEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                                 cIGZPersistDBSegment *segment)
{
    gz::AnyUint32 anyUint(0);
    auto getUint = [props, &anyUint](const char *name) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, &anyUint);
    };

    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSPartBodyOptionEntry it is an optional
    // ResourceKeyVector * lookup table.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    if (keyList != nullptr) {
        if (getUint("skelkeyidx") && anyUint.mValue < keyList->size()) {
            SetSkelKey((*keyList)[anyUint.mValue]);
        }
    }

    if (getUint("subtype")) {
        SetSubtype(anyUint.mValue);
    }
}

// 0xb76160: CopyFrom.
void cTSPartBodyOptionEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSPartBodyOptionEntry> bodyOption;
    source->QueryInterface(cITSPartBodyOptionEntry::kInterfaceId, bodyOption.AsPPVoid());
    if (bodyOption) {
        SetSkelKey(*bodyOption->GetSkelKey());
        SetSubtype(bodyOption->GetSubtype());
    }
}

// ---- cITSPartBodyOptionEntry (+0x78 face) ----

cITSSkinEntryBase *cTSPartBodyOptionEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

uint32_t cTSPartBodyOptionEntry::GetSubtype() { return mSubtype; }

const cGZPersistResourceKey *cTSPartBodyOptionEntry::GetSkelKey() { return &mSkelKey; }

// ---- Adapters (RVA hooks) ----

cTSPartBodyOptionEntry *__fastcall cTSPartBodyOptionEntryAdapters::Construct(cTSPartBodyOptionEntry *memory, void *)
{
    return ::new (memory) cTSPartBodyOptionEntry;
}

void __fastcall cTSPartBodyOptionEntryAdapters::Destruct(cTSPartBodyOptionEntry *self, void *)
{
    self->cTSPartBodyOptionEntry::~cTSPartBodyOptionEntry();
}

} // namespace nTSCASCore
