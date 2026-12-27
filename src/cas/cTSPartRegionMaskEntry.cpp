#include "cas/cTSPartRegionMaskEntry.h"

#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector, FindOrAddResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "world/PropertySetKeyIO.h"

#include <new>

namespace nTSCASCore {

// 0xb721c0: constructor.
cTSPartRegionMaskEntry::cTSPartRegionMaskEntry()
    : cTSSkinBase(),
      mShapeKey{}
{
    SetSkinType(kSkinTypePartRegionMask);
}

// 0xb72ab0: destructor (restores vtables, then ~cTSSkinBase runs).
cTSPartRegionMaskEntry::~cTSPartRegionMaskEntry() = default;

// ---- cIGZUnknown ----

// 0xb7bb90: QueryInterface (+4 thunk 0xb7bbc1, +8 thunk 0xb7bbc9, +0x78 thunk 0xb7bbd1).
bool cTSPartRegionMaskEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out must be non-null for matching IIDs (matches 0xb7bb90).
    if (iid == cITSPartRegionMaskEntry::kInterfaceId) {
        *out = static_cast<cITSPartRegionMaskEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSPartRegionMaskEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSPartRegionMaskEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSPartRegionMaskEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb78820: WriteToPropertySet.
void cTSPartRegionMaskEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    if (GetSkinType() == kSkinTypePartRegionMask) {
        GZServiceString key("type");
        gz::AnyString any("faceregion");
        props->SetProperty(&key, &any);
    }

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSPartRegionMaskEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    const uint32_t shapeKeyIdx = FindOrAddResourceKey(GetShapeKey(), keyList);

    GZServiceString key("shapekeyidx");
    gz::AnyUint32 any(shapeKeyIdx);
    props->SetProperty(&key, &any);
}

// 0xb7fd40 (shared with cTSPartNeutralEntry): ReadFromPropertySet.
void cTSPartRegionMaskEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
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

// 0xb763e0: CopyFrom.
void cTSPartRegionMaskEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSPartRegionMaskEntry> regionMask;
    source->QueryInterface(cITSPartRegionMaskEntry::kInterfaceId, regionMask.AsPPVoid());
    if (regionMask) {
        SetShapeKey(*regionMask->GetShapeKey());
    }
}

// ---- cITSPartRegionMaskEntry (+0x78 face) ----

cITSSkinEntryBase *cTSPartRegionMaskEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const cGZPersistResourceKey *cTSPartRegionMaskEntry::GetShapeKey() { return &mShapeKey; }

// ---- Adapters (RVA hooks) ----

cTSPartRegionMaskEntry *__fastcall cTSPartRegionMaskEntryAdapters::Construct(cTSPartRegionMaskEntry *memory, void *)
{
    return ::new (memory) cTSPartRegionMaskEntry;
}

void __fastcall cTSPartRegionMaskEntryAdapters::Destruct(cTSPartRegionMaskEntry *self, void *)
{
    self->cTSPartRegionMaskEntry::~cTSPartRegionMaskEntry();
}

} // namespace nTSCASCore
