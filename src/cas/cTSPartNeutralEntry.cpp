#include "cas/cTSPartNeutralEntry.h"

#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector, FindOrAddResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "world/PropertySetKeyIO.h"

#include <new>

namespace nTSCASCore {

// 0xb72150: constructor.
cTSPartNeutralEntry::cTSPartNeutralEntry()
    : cTSSkinBase(),
      mShapeKey{}
{
    SetSkinType(kSkinTypePartNeutral);
}

// 0xb72a90: destructor (restores vtables, then ~cTSSkinBase runs).
cTSPartNeutralEntry::~cTSPartNeutralEntry() = default;

// ---- cIGZUnknown ----

// 0xb7bb40: QueryInterface (+4 thunk 0xb7bb71, +8 thunk 0xb7bb79, +0x78 thunk 0xb7bb81).
bool cTSPartNeutralEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out must be non-null for matching IIDs (matches 0xb7bb40).
    if (iid == cITSPartNeutralEntry::kInterfaceId) {
        *out = static_cast<cITSPartNeutralEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSPartNeutralEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSPartNeutralEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

// 0xb78700: WriteToPropertySet.
void cTSPartNeutralEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    if (GetSkinType() == kSkinTypePartNeutral) {
        GZServiceString key("type");
        gz::AnyString any("faceneutral");
        props->SetProperty(&key, &any);
    }

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSPartNeutralEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    const uint32_t shapeKeyIdx = FindOrAddResourceKey(GetShapeKey(), keyList);

    GZServiceString key("shapekeyidx");
    gz::AnyUint32 any(shapeKeyIdx);
    props->SetProperty(&key, &any);
}

// 0xb7fd40 (shared with cTSPartRegionMaskEntry): ReadFromPropertySet.
void cTSPartNeutralEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                              cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    // Legacy (pre-indexed) property sets store the shape resource key inline (shaperestypeid/shapegroupid/shapeid)
    // instead of as a shapekeyidx index into the ResourceKeyVector table.
    GZServiceString legacyCheckKey("shaperestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey shapeKey{};
        ReadResourceKeyFromPropertySet(&shapeKey, "shape", props, segment);
        SetShapeKey(shapeKey);
        return;
    }

    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    if (keyList == nullptr) {
        return;
    }

    gz::AnyUint32 anyUint(0);
    GZServiceString idxKey("shapekeyidx");
    if (props->GetPropertyValue(&idxKey, &anyUint) && anyUint.mValue < keyList->size()) {
        SetShapeKey((*keyList)[anyUint.mValue]);
    }
}

// 0xb76360: CopyFrom.
void cTSPartNeutralEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSPartNeutralEntry> neutral;
    source->QueryInterface(cITSPartNeutralEntry::kInterfaceId, neutral.AsPPVoid());
    if (neutral) {
        SetShapeKey(*neutral->GetShapeKey());
    }
}

// ---- cITSPartNeutralEntry (+0x78 face) ----

cITSSkinEntryBase *cTSPartNeutralEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const cGZPersistResourceKey *cTSPartNeutralEntry::GetShapeKey() { return &mShapeKey; }

// ---- Adapters (RVA hooks) ----

cTSPartNeutralEntry *__fastcall cTSPartNeutralEntryAdapters::Construct(cTSPartNeutralEntry *memory, void *)
{
    return ::new (memory) cTSPartNeutralEntry;
}

void __fastcall cTSPartNeutralEntryAdapters::Destruct(cTSPartNeutralEntry *self, void *)
{
    self->cTSPartNeutralEntry::~cTSPartNeutralEntry();
}

} // namespace nTSCASCore
