#include "cas/cTSMeshOverlayEntry.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "misc/HexParse.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText
#include "world/PropertySetKeyIO.h"

#include <cstring>
#include <new>

namespace nTSCASCore {

// 0xb7ae80 (__cdecl): finds *key in *keys (linear 16-byte compare), appending it if absent, and returns its index.
uint32_t __cdecl FindOrAddResourceKey(const cGZPersistResourceKey *key, ResourceKeyVector *keys)
{
    if (keys == nullptr) {
        return 0;
    }
    const size_t count = keys->size();
    for (size_t i = 0; i < count; ++i) {
        const cGZPersistResourceKey &entry = (*keys)[i];
        if (entry.type == key->type && entry.group == key->group && entry.instance == key->instance &&
            entry.resource == key->resource) {
            return static_cast<uint32_t>(i);
        }
    }
    keys->push_back(*key);
    return static_cast<uint32_t>(count);
}

// 0xb71e40: constructor.
cTSMeshOverlayEntry::cTSMeshOverlayEntry()
    : cTSSkinBase(),
      mSkinTone{},
      mHairTone{},
      mBin(0),
      mCategory(0),
      mCoatColor(0),
      mSubtype(0),
      mResourceKey{},
      mShapeKey{},
      mMaskResourceKey{},
      mMaskShapeKey{},
      mOverrides()
{
    SetSkinType(kSkinTypeMeshOverlay);
}

// 0xb72980: destructor (mOverrides releases each override ref and frees vector storage, then ~cTSSkinBase runs).
cTSMeshOverlayEntry::~cTSMeshOverlayEntry() = default;

// ---- cIGZUnknown ----

// 0xb7b9f0: QueryInterface (+4 thunk 0xb7ba21, +8 thunk 0xb7ba29, +0x78 thunk 0xb7ba31).
bool cTSMeshOverlayEntry::QueryInterface(uint32_t iid, void **out)
{
    // ORIGINAL-BUG: 0xb7b9f0 does not null-check out for matching IIDs.
    if (iid == cITSMeshOverlayEntry::kInterfaceId) {
        *out = static_cast<cITSMeshOverlayEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSMeshOverlayEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSMeshOverlayEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSMeshOverlayEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb77240: WriteToPropertySet.
void cTSMeshOverlayEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    GZServiceString skinToneText;
    SkinKeyToText(GetSkinTone(), &skinToneText);

    GZServiceString hairToneText;
    SkinKeyToText(GetHairTone(), &hairToneText);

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

    if (GetSkinType() == kSkinTypeMeshOverlay) {
        setString("type", "meshoverlay");
    }

    setUint("subtype", GetSubtype());
    setString("skintone", skinToneText.c_str());
    setString("hairtone", hairToneText.c_str());
    setUint("category", GetCategory());
    setUint("bin", GetBin());

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSMeshOverlayEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    const cGZPersistResourceKey resourceKey = GetResourceKey();
    const uint32_t resourceKeyIdx = FindOrAddResourceKey(&resourceKey, keyList);
    const cGZPersistResourceKey shapeKey = GetShapeKey();
    const uint32_t shapeKeyIdx = FindOrAddResourceKey(&shapeKey, keyList);
    const cGZPersistResourceKey maskResourceKey = GetMaskResourceKey();
    const uint32_t maskResourceKeyIdx = FindOrAddResourceKey(&maskResourceKey, keyList);
    const cGZPersistResourceKey maskShapeKey = GetMaskShapeKey();
    const uint32_t maskShapeKeyIdx = FindOrAddResourceKey(&maskShapeKey, keyList);

    setUint("resourcekeyidx", resourceKeyIdx);
    setUint("shapekeyidx", shapeKeyIdx);
    setUint("maskresourcekeyidx", maskResourceKeyIdx);
    setUint("maskshapekeyidx", maskShapeKeyIdx);

    if (GetCoatColor() == 0) {
        GZServiceString key("coatcolor");
        props->RemoveProperty(&key);
    } else {
        setUint("coatcolor", GetCoatColor());
    }

    const uint32_t numOverrides = static_cast<uint32_t>(mOverrides.size());
    setUint("numoverrides", numOverrides);

    for (uint32_t i = 0; i < numOverrides; ++i) {
        cITSSkinMaterialOverride *ov = mOverrides[i].Get();
        cRZString propName;

        propName.Sprintf("override%dshape", i);
        setUint(propName.ToChar(), ov->GetShape());

        propName.Sprintf("override%dsubset", i);
        setString(propName.ToChar(), ov->GetSubset());

        const cGZPersistResourceKey ovKey = ov->GetResourceKey();
        const uint32_t ovKeyIdx = FindOrAddResourceKey(&ovKey, keyList);
        propName.Sprintf("override%dresourcekeyidx", i);
        setUint(propName.ToChar(), ovKeyIdx);
    }
}

// 0xb7e730: ReadFromPropertySet.
void cTSMeshOverlayEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                              cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    gz::AnyString anyString;
    gz::AnyUint32 anyUint(0);

    auto getProp = [props](const char *name, cIGZAny *out) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, out);
    };

    if (getProp("subtype", &anyUint)) {
        SetSubtype(anyUint.mValue);
    }

    if (getProp("bin", &anyUint)) {
        SetBin(anyUint.mValue);
    }

    if (getProp("category", &anyUint)) {
        SetCategory(static_cast<uint16_t>(anyUint.mValue));
        if (GetVersion() < kDefaultVersion && (GetCategory() & 0x0001u) != 0) {
            SetCategory(static_cast<uint16_t>(GetCategory() | 0x1000u));
        }
    }

    if (getProp("skintone", &anyString)) {
        cGZPersistResourceKey skinTone{};
        hexparse::ParseGuidText(&skinTone, anyString.mString->ToChar());
        SetSkinTone(skinTone);
    }

    if (getProp("hairtone", &anyString)) {
        cGZPersistResourceKey hairTone{};
        hexparse::ParseGuidText(&hairTone, anyString.mString->ToChar());
        SetHairTone(hairTone);
    }

    if (getProp("coatcolor", &anyUint)) {
        SetCoatColor(anyUint.mValue);
    }

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSMeshOverlayEntry it is an optional
    // ResourceKeyVector * lookup table.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    GZServiceString legacyCheckKey("resourcerestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "resource", props, segment);
        SetResourceKey(key);
        ReadResourceKeyFromPropertySet(&key, "shape", props, segment);
        SetShapeKey(key);
        ReadResourceKeyFromPropertySet(&key, "maskresource", props, segment);
        SetMaskResourceKey(key);
        ReadResourceKeyFromPropertySet(&key, "maskshape", props, segment);
        SetMaskShapeKey(key);
    } else if (keyList != nullptr) {
        auto readIndexedKey = [&](const char *propName, auto setter) {
            if (getProp(propName, &anyUint) && anyUint.mValue < keyList->size()) {
                setter((*keyList)[anyUint.mValue]);
            }
        };
        readIndexedKey("resourcekeyidx", [this](const cGZPersistResourceKey &k) { SetResourceKey(k); });
        readIndexedKey("shapekeyidx", [this](const cGZPersistResourceKey &k) { SetShapeKey(k); });
        readIndexedKey("maskresourcekeyidx", [this](const cGZPersistResourceKey &k) { SetMaskResourceKey(k); });
        readIndexedKey("maskshapekeyidx", [this](const cGZPersistResourceKey &k) { SetMaskShapeKey(k); });
    }

    if (getProp("numoverrides", &anyUint)) {
        const uint32_t count = anyUint.mValue;
        for (uint32_t i = 0; i < count; ++i) {
            cTSSkinMaterialOverride ov;
            cRZString propName;

            propName.Sprintf("override%dshape", i);
            if (getProp(propName.ToChar(), &anyUint)) {
                ov.SetShape(anyUint.mValue);
            }

            propName.Sprintf("override%dsubset", i);
            if (getProp(propName.ToChar(), &anyString)) {
                ov.SetSubset(anyString.mString->ToChar());
            }

            cGZPersistResourceKey ovKey{};
            propName.Sprintf("override%dresourcekeyidx", i);
            if (keyList != nullptr && getProp(propName.ToChar(), &anyUint) && anyUint.mValue < keyList->size()) {
                ovKey = (*keyList)[anyUint.mValue];
            } else {
                propName.Sprintf("override%dresource", i);
                ReadResourceKeyFromPropertySet(&ovKey, propName.ToChar(), props, segment);
            }
            ov.SetResourceKey(ovKey);
            AddMaterialOverride(&ov);
        }
    }

    if (GetVersion() == 1 && (GetAge() & 0x08u) != 0) {
        SetAge(GetAge() | 0x40u);
    }
}

// 0xb75e80: CopyFrom.
void cTSMeshOverlayEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
    source->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, overlay.AsPPVoid());
    if (overlay) {
        SetSubtype(overlay->GetSubtype());
        SetSkinTone(*overlay->GetSkinTone());
        SetHairTone(*overlay->GetHairTone());
        SetBin(overlay->GetBin());
        SetCategory(overlay->GetCategory());
        SetResourceKey(overlay->GetResourceKey());
        SetShapeKey(overlay->GetShapeKey());
        SetMaskResourceKey(overlay->GetMaskResourceKey());
        SetMaskShapeKey(overlay->GetMaskShapeKey());
        SetCoatColor(overlay->GetCoatColor());

        MaterialOverrideList sourceOverrides;
        overlay->GetMaterialOverrides(sourceOverrides);

        std::vector<cRZAutoRefCount<cITSSkinMaterialOverride>> cloned;
        for (cITSSkinMaterialOverride *ov : sourceOverrides) {
            auto *copy = new cTSSkinMaterialOverride();
            copy->CopyFrom(ov);
            cRZAutoRefCount<cITSSkinMaterialOverride> ref(copy);
            cloned.push_back(ref);
        }
        mOverrides.clear();
        mOverrides = cloned;
    }
}

// ---- cITSMeshOverlayEntry (+0x78 face) ----

cITSSkinEntryBase *cTSMeshOverlayEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

uint32_t cTSMeshOverlayEntry::GetSubtype() { return mSubtype; }

uint32_t cTSMeshOverlayEntry::GetBin() { return mBin; }

const cGZPersistResourceKey *cTSMeshOverlayEntry::GetSkinTone() { return &mSkinTone; }

const cGZPersistResourceKey *cTSMeshOverlayEntry::GetHairTone() { return &mHairTone; }

uint32_t cTSMeshOverlayEntry::GetCoatColor() { return mCoatColor; }

// 0xb74900: GetCategory.
uint16_t cTSMeshOverlayEntry::GetCategory() { return mCategory; }

// 0x1547e0 (folded, unhooked): GetResourceKey.
cGZPersistResourceKey cTSMeshOverlayEntry::GetResourceKey() { return mResourceKey; }

// 0xb82180: GetShapeKey.
cGZPersistResourceKey cTSMeshOverlayEntry::GetShapeKey() { return mShapeKey; }

// 0xb7af00: GetMaskResourceKey.
cGZPersistResourceKey cTSMeshOverlayEntry::GetMaskResourceKey() { return mMaskResourceKey; }

// 0xb7af10: GetMaskShapeKey.
cGZPersistResourceKey cTSMeshOverlayEntry::GetMaskShapeKey() { return mMaskShapeKey; }

// 0xb7af20: GetMaterialOverrides.
void cTSMeshOverlayEntry::GetMaterialOverrides(MaterialOverrideList &out)
{
    out.clear();
    for (const auto &entry : mOverrides) {
        out.push_back(entry.Get());
    }
}

// ---- Non-virtual helpers ----

// 0xb73f30: AddMaterialOverride (clones overrideEntry into a new cTSSkinMaterialOverride and appends it).
void cTSMeshOverlayEntry::AddMaterialOverride(cITSSkinMaterialOverride *overrideEntry)
{
    auto *copy = new cTSSkinMaterialOverride();
    copy->CopyFrom(overrideEntry);
    cRZAutoRefCount<cITSSkinMaterialOverride> ref(copy);
    mOverrides.push_back(ref);
}

// ---- Adapters (RVA hooks) ----

cTSMeshOverlayEntry *__fastcall cTSMeshOverlayEntryAdapters::Construct(cTSMeshOverlayEntry *memory, void *)
{
    return ::new (memory) cTSMeshOverlayEntry;
}

void __fastcall cTSMeshOverlayEntryAdapters::Destruct(cTSMeshOverlayEntry *self, void *)
{
    self->cTSMeshOverlayEntry::~cTSMeshOverlayEntry();
}

} // namespace nTSCASCore
