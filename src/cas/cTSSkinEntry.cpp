#include "cas/cTSSkinEntry.h"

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

namespace {

bool IsZeroResourceKey(const cGZPersistResourceKey &key)
{
    return std::memcmp(&key, GetZeroResourceKey(), sizeof(cGZPersistResourceKey)) == 0;
}

} // namespace

// 0xb72640: constructor.
cTSSkinEntry::cTSSkinEntry()
    : cTSSkinBase(),
      mSkinTone{},
      mHairTone{},
      mCategory(0),
      mShoe(0),
      mFitness(0),
      mResourceKey{},
      mShapeKey{},
      mOverrides()
{
    SetSkinType(kSkinTypeSkin);
}

// 0xb72d10: destructor (mOverrides releases each override ref and frees vector storage, then ~cTSSkinBase runs).
cTSSkinEntry::~cTSSkinEntry() = default;

// ---- cIGZUnknown ----

// 0xb7bcc0: QueryInterface (+4 thunk 0xb7bcf1, +8 thunk 0xb7bcf9, +0x78 thunk 0xb7bd01).
bool cTSSkinEntry::QueryInterface(uint32_t iid, void **out)
{
    // ORIGINAL-BUG: 0xb7bcc0 does not null-check out for matching IIDs.
    if (iid == cITSSkinEntry::kInterfaceId) {
        *out = static_cast<cITSSkinEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSSkinEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSSkinEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSSkinEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb78fd0: WriteToPropertySet.
void cTSSkinEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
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

    if (GetSkinType() == kSkinTypeSkin) {
        setString("type", "skin");
    }

    setString("skintone", skinToneText.c_str());
    setString("hairtone", hairToneText.c_str());
    setUint("category", GetCategory());
    setUint("shoe", GetShoe());
    setUint("fitness", GetFitness());

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSSkinEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    const cGZPersistResourceKey resourceKey = GetResourceKey();
    const uint32_t resourceKeyIdx = FindOrAddResourceKey(&resourceKey, keyList);
    const cGZPersistResourceKey shapeKey = GetShapeKey();
    const uint32_t shapeKeyIdx = FindOrAddResourceKey(&shapeKey, keyList);

    setUint("resourcekeyidx", resourceKeyIdx);
    setUint("shapekeyidx", shapeKeyIdx);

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

// 0xb80400: ReadFromPropertySet.
void cTSSkinEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context, cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    gz::AnyString anyString;
    gz::AnyUint32 anyUint(0);

    auto getProp = [props](const char *name, cIGZAny *out) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, out);
    };

    if ((getProp("outfit", &anyUint) || getProp("parts", &anyUint)) && GetVersion() == 1 && GetParts() == 1 &&
        (GetAge() & 0x08u) != 0 && !IsZeroResourceKey(*GetCreator())) {
        SetAge(GetAge() | 0x40u);
    }

    if (getProp("category", &anyUint)) {
        SetCategory(static_cast<uint16_t>(anyUint.mValue));
        if (GetVersion() < 5 && GetParts() == 1 && (GetCategory() & 0x0001u) != 0) {
            SetCategory(static_cast<uint16_t>(GetCategory() | 0x1000u));
        }
        if (GetVersion() < kDefaultVersion && (GetCategory() & 0x0001u) != 0 && GetParts() == 2) {
            const uint32_t gender = GetGender();
            if (gender != 0 && (gender & (gender - 1)) == 0) {
                SetCategory(static_cast<uint16_t>(GetCategory() | 0x1000u));
            }
        }
    }

    if (getProp("shoe", &anyUint)) {
        SetShoe(anyUint.mValue);
    }

    if (getProp("fitness", &anyUint)) {
        SetFitness(anyUint.mValue);
    }

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSSkinEntry it is an optional
    // ResourceKeyVector * lookup table.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    GZServiceString legacyCheckKey("resourcerestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "resource", props, segment);
        SetResourceKey(key);
        ReadResourceKeyFromPropertySet(&key, "shape", props, segment);
        SetShapeKey(key);
    } else if (keyList != nullptr) {
        if (getProp("resourcekeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetResourceKey((*keyList)[anyUint.mValue]);
        }
        if (getProp("shapekeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetShapeKey((*keyList)[anyUint.mValue]);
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
}

// 0xb76570: CopyFrom.
void cTSSkinEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSSkinEntry> skin;
    source->QueryInterface(cITSSkinEntry::kInterfaceId, skin.AsPPVoid());
    if (skin) {
        SetSkinTone(*skin->GetSkinTone());
        SetHairTone(*skin->GetHairTone());
        SetCategory(skin->GetCategory());
        SetShoe(skin->GetShoe());
        SetFitness(skin->GetFitness());
        SetResourceKey(skin->GetResourceKey());
        SetShapeKey(skin->GetShapeKey());

        MaterialOverrideList sourceOverrides;
        skin->GetMaterialOverrides(sourceOverrides);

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

// ---- cITSSkinEntry (+0x78 face) ----

cITSSkinEntryBase *cTSSkinEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const cGZPersistResourceKey *cTSSkinEntry::GetSkinTone() { return &mSkinTone; }

const cGZPersistResourceKey *cTSSkinEntry::GetHairTone() { return &mHairTone; }

// 0x450f80 (folded, unhooked): GetCategory.
uint16_t cTSSkinEntry::GetCategory() { return mCategory; }

uint32_t cTSSkinEntry::GetShoe() { return mShoe; }

uint32_t cTSSkinEntry::GetFitness() { return mFitness; }

// 0x4a4060 (folded, unhooked): GetResourceKey.
cGZPersistResourceKey cTSSkinEntry::GetResourceKey() { return mResourceKey; }

// 0x4bcd20 (folded, unhooked): GetShapeKey.
cGZPersistResourceKey cTSSkinEntry::GetShapeKey() { return mShapeKey; }

// 0xb7af80: GetMaterialOverrides.
void cTSSkinEntry::GetMaterialOverrides(MaterialOverrideList &out)
{
    out.clear();
    for (const auto &entry : mOverrides) {
        out.push_back(entry.Get());
    }
}

// 0xb7aae0: HasMaterialOverrides.
bool cTSSkinEntry::HasMaterialOverrides() { return !mOverrides.empty(); }

// ---- Non-virtual helpers ----

// 0xb81790: SetCategory (hooked for unreplaced caller 0xba3e40).
void cTSSkinEntry::SetCategory(uint16_t category) { mCategory = category; }

// 0xb81a90: SetResourceKey (hooked for unreplaced caller 0xba3e40; also shared at +0xa8 with cTSTextureOverlayEntry).
void cTSSkinEntry::SetResourceKey(const cGZPersistResourceKey &key) { mResourceKey = key; }

// 0xb73ff0: AddMaterialOverride (hooked for unreplaced callers 0x71383e, 0xb9ac90).
void cTSSkinEntry::AddMaterialOverride(cITSSkinMaterialOverride *overrideEntry)
{
    auto *copy = new cTSSkinMaterialOverride();
    copy->CopyFrom(overrideEntry);
    cRZAutoRefCount<cITSSkinMaterialOverride> ref(copy);
    mOverrides.push_back(ref);
}

// ---- Adapters (RVA hooks) ----

cTSSkinEntry *__fastcall cTSSkinEntryAdapters::Construct(cTSSkinEntry *memory, void *)
{
    return ::new (memory) cTSSkinEntry;
}

void __fastcall cTSSkinEntryAdapters::Destruct(cTSSkinEntry *self, void *) { self->cTSSkinEntry::~cTSSkinEntry(); }

} // namespace nTSCASCore
