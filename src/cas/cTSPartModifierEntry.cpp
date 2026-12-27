#include "cas/cTSPartModifierEntry.h"

#include "cas/cTSMeshOverlayEntry.h" // nTSCASCore::ResourceKeyVector, FindOrAddResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "world/PropertySetKeyIO.h"

#include <new>

namespace nTSCASCore {

// 0xb72060: constructor.
cTSPartModifierEntry::cTSPartModifierEntry()
    : cTSSkinBase(),
      mShapeKey{},
      mSkelKey{},
      mImageIds(),
      mCompareAge(0),
      mCompareGender(0),
      mValidRange(kDefaultValidRange),
      mPositiveScale(1.0f),
      mNegativeScale(1.0f),
      mPositiveLimit(1.5f),
      mNegativeLimit(-1.5f),
      mGroupIndex(0)
{
    SetSkinType(kSkinTypeFaceModifier);
}

// 0xb72a00: destructor (frees mImageIds buffer, then runs ~cTSSkinBase).
cTSPartModifierEntry::~cTSPartModifierEntry() = default;

// ---- cIGZUnknown ----

// 0xb7baf0: QueryInterface (+4 thunk 0xb7bb21, +8 thunk 0xb7bb29, +0x78 thunk 0xb7bb31).
bool cTSPartModifierEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out is non-null for matching IIDs (matches 0xb7baf0).
    if (iid == cITSPartModifierEntry::kInterfaceId) {
        *out = static_cast<cITSPartModifierEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSPartModifierEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSPartModifierEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSPartModifierEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb78020: WriteToPropertySet.
void cTSPartModifierEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    auto setUint = [props](const char *name, uint32_t value) {
        GZServiceString key(name);
        gz::AnyUint32 any(value);
        props->SetProperty(&key, &any);
    };
    auto setFloat = [props](const char *name, float value) {
        GZServiceString key(name);
        gz::AnyFloat32 any(value);
        props->SetProperty(&key, &any);
    };
    auto setString = [props](const char *name, const char *value) {
        GZServiceString key(name);
        gz::AnyString any(value);
        props->SetProperty(&key, &any);
    };

    if (GetSkinType() == kSkinTypeFaceModifier) {
        setString("type", "facemodifier");
    }

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSPartModifierEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    setUint("shapekeyidx", FindOrAddResourceKey(GetShapeKey(), keyList));
    setUint("skelkeyidx", FindOrAddResourceKey(GetSkelKey(), keyList));

    const uint32_t numImages = GetImageIdCount();
    setUint("numimages", numImages);
    for (uint32_t i = 0; i < numImages; ++i) {
        cRZString propName;
        propName.Sprintf("image%did", i);
        setUint(propName.ToChar(), GetImageId(i));
    }

    setUint("groupindex", GetGroupIndex());
    setUint("compareage", GetCompareAge());
    setUint("comparegender", GetCompareGender());
    setUint("validrange", GetValidRange());
    setFloat("positivescale", GetPositiveScale());
    setFloat("negativescale", GetNegativeScale());
    setFloat("positivelimit", GetPositiveLimit());
    setFloat("negativelimit", GetNegativeLimit());
}

// 0xb7f610: ReadFromPropertySet.
void cTSPartModifierEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                               cIGZPersistDBSegment *segment)
{
    gz::AnyUint32 anyUint(0);
    gz::AnyFloat32 anyFloat(0.0f);

    auto getProp = [props](const char *name, cIGZAny *out) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, out);
    };

    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSPartModifierEntry it is an optional
    // ResourceKeyVector * lookup table.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    GZServiceString legacyCheckKey("shaperestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "shape", props, segment);
        SetShapeKey(key);
    } else if (keyList != nullptr) {
        if (getProp("shapekeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetShapeKey((*keyList)[anyUint.mValue]);
        }
        if (getProp("skelkeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetSkelKey((*keyList)[anyUint.mValue]);
        }
    }

    ClearImageIds();
    if (getProp("numimages", &anyUint)) {
        const uint32_t count = anyUint.mValue;
        for (uint32_t i = 0; i < count; ++i) {
            cRZString propName;
            propName.Sprintf("image%did", i);
            if (getProp(propName.ToChar(), &anyUint)) {
                SetImageId(i, anyUint.mValue);
            }
        }
    }

    if (getProp("groupindex", &anyUint)) {
        SetGroupIndex(anyUint.mValue);
    }
    if (getProp("compareage", &anyUint)) {
        SetCompareAge(static_cast<uint16_t>(anyUint.mValue));
    }
    if (getProp("comparegender", &anyUint)) {
        SetCompareGender(static_cast<uint16_t>(anyUint.mValue));
    }
    if (getProp("validrange", &anyUint)) {
        SetValidRange(static_cast<uint16_t>(anyUint.mValue));
    }
    if (getProp("positivescale", &anyFloat)) {
        SetPositiveScale(anyFloat.mValue);
    }
    if (getProp("negativescale", &anyFloat)) {
        SetNegativeScale(anyFloat.mValue);
    }
    if (getProp("positivelimit", &anyFloat)) {
        SetPositiveLimit(anyFloat.mValue);
    }
    if (getProp("negativelimit", &anyFloat)) {
        SetNegativeLimit(anyFloat.mValue);
    }

    if (GetVersion() == 1 && (GetAge() & 0x08u) != 0) {
        SetAge(GetAge() | 0x40u);
    }
}

// 0xb761f0: CopyFrom.
void cTSPartModifierEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSPartModifierEntry> modifier;
    source->QueryInterface(cITSPartModifierEntry::kInterfaceId, modifier.AsPPVoid());
    if (modifier) {
        SetShapeKey(*modifier->GetShapeKey());
        SetSkelKey(*modifier->GetSkelKey());
        SetCompareAge(modifier->GetCompareAge());
        SetCompareGender(modifier->GetCompareGender());
        SetValidRange(modifier->GetValidRange());
        SetPositiveScale(modifier->GetPositiveScale());
        SetNegativeScale(modifier->GetNegativeScale());
        SetPositiveLimit(modifier->GetPositiveLimit());
        SetNegativeLimit(modifier->GetNegativeLimit());
        SetGroupIndex(modifier->GetGroupIndex());

        ClearImageIds();
        for (uint32_t i = 0; i < modifier->GetImageIdCount(); ++i) {
            SetImageId(i, modifier->GetImageId(i));
        }
    }
}

// ---- cITSPartModifierEntry (+0x78 face) ----

cITSSkinEntryBase *cTSPartModifierEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const cGZPersistResourceKey *cTSPartModifierEntry::GetShapeKey() { return &mShapeKey; }

const cGZPersistResourceKey *cTSPartModifierEntry::GetSkelKey() { return &mSkelKey; }

uint32_t cTSPartModifierEntry::GetGroupIndex() { return mGroupIndex; }

uint16_t cTSPartModifierEntry::GetCompareAge() { return mCompareAge; }

uint16_t cTSPartModifierEntry::GetCompareGender() { return mCompareGender; }

uint16_t cTSPartModifierEntry::GetValidRange() { return mValidRange; }

uint32_t cTSPartModifierEntry::GetImageIdCount() { return static_cast<uint32_t>(mImageIds.size()); }

// 0xb7a6d0: GetImageId.
uint32_t cTSPartModifierEntry::GetImageId(uint32_t index)
{
    if (index >= mImageIds.size()) {
        return 0;
    }
    return mImageIds[index];
}

float cTSPartModifierEntry::GetPositiveScale() { return mPositiveScale; }

float cTSPartModifierEntry::GetNegativeScale() { return mNegativeScale; }

float cTSPartModifierEntry::GetPositiveLimit() { return mPositiveLimit; }

float cTSPartModifierEntry::GetNegativeLimit() { return mNegativeLimit; }

// ---- Non-virtual helpers ----

// 0xb75dd0: ClearImageIds.
void cTSPartModifierEntry::ClearImageIds() { mImageIds.clear(); }

// 0xb81990: SetImageId (resizes mImageIds with 0-fill if index >= size, then stores imageId).
void cTSPartModifierEntry::SetImageId(uint32_t index, uint32_t imageId)
{
    if (mImageIds.size() <= index) {
        mImageIds.resize(index + 1, 0);
    }
    mImageIds[index] = imageId;
}

// ---- Adapters (RVA hooks) ----

cTSPartModifierEntry *__fastcall cTSPartModifierEntryAdapters::Construct(cTSPartModifierEntry *memory, void *)
{
    return ::new (memory) cTSPartModifierEntry;
}

void __fastcall cTSPartModifierEntryAdapters::Destruct(cTSPartModifierEntry *self, void *)
{
    self->cTSPartModifierEntry::~cTSPartModifierEntry();
}

} // namespace nTSCASCore
