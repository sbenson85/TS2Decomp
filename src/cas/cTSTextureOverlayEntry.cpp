#include "cas/cTSTextureOverlayEntry.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText
#include "world/PropertySetKeyIO.h"

#include <new>

namespace nTSCASCore {

// 0xb727f0: constructor.
cTSTextureOverlayEntry::cTSTextureOverlayEntry()
    : cTSSkinBase(),
      mSkinTone{},
      mHairTone{},
      mLayer(0),
      mBin(0),
      mCategory(0),
      mMaterialKey{},
      mMaskMaterialKey{},
      mSubtype(0),
      mCoatColor(0)
{
    SetSkinType(kSkinTypeTextureOverlay);
}

// 0xb72e30: destructor (~cTSSkinBase runs).
cTSTextureOverlayEntry::~cTSTextureOverlayEntry() = default;

// ---- cIGZUnknown ----

// 0xb7bdc0: QueryInterface (+4 thunk 0xb7bdf1, +8 thunk 0xb7bdf9, +0x78 thunk 0xb7be01).
bool cTSTextureOverlayEntry::QueryInterface(uint32_t iid, void **out)
{
    // ORIGINAL-BUG: 0xb7bdc0 does not null-check out for matching IIDs.
    if (iid == cITSTextureOverlayEntry::kInterfaceId) {
        *out = static_cast<cITSTextureOverlayEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSTextureOverlayEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSTextureOverlayEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSTextureOverlayEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb79a10: WriteToPropertySet.
void cTSTextureOverlayEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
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

    if (GetSkinType() == kSkinTypeTextureOverlay) {
        setString("type", "textureoverlay");
    }

    setUint("subtype", GetSubtype());
    setString("skintone", skinToneText.c_str());
    setString("hairtone", hairToneText.c_str());
    setUint("category", GetCategory());
    setUint("layer", GetLayer());
    setUint("bin", GetBin());

    // cITSSkinEntryBase::WriteToPropertySet takes void *context (shared across all 10 CAS skin subclasses);
    // for cTSTextureOverlayEntry, context is an optional ResourceKeyVector * table.
    auto *keyList = static_cast<ResourceKeyVector *>(context);
    const cGZPersistResourceKey materialKey = GetMaterialKey();
    const uint32_t materialKeyIdx = FindOrAddResourceKey(&materialKey, keyList);
    setUint("materialkeyidx", materialKeyIdx);

    const cGZPersistResourceKey maskCheck = GetMaskMaterialKey();
    if (maskCheck.type == 0 && maskCheck.group == 0 && maskCheck.instance == 0 && maskCheck.resource == 0) {
        GZServiceString key("maskMaterialkeyidx");
        props->RemoveProperty(&key);
    } else {
        const cGZPersistResourceKey maskKey = GetMaskMaterialKey();
        const uint32_t maskKeyIdx = FindOrAddResourceKey(&maskKey, keyList);
        setUint("maskMaterialkeyidx", maskKeyIdx);
    }

    if (GetCoatColor() == 0) {
        GZServiceString key("coatcolor");
        props->RemoveProperty(&key);
    } else {
        setUint("coatcolor", GetCoatColor());
    }
}

// 0xb81020: ReadFromPropertySet.
void cTSTextureOverlayEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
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

    if (getProp("layer", &anyUint)) {
        SetLayer(anyUint.mValue);
    }

    if (getProp("category", &anyUint)) {
        SetCategory(static_cast<uint16_t>(anyUint.mValue));
        if (GetVersion() < kDefaultVersion && (GetCategory() & 0x0001u) != 0) {
            SetCategory(static_cast<uint16_t>(GetCategory() | 0x1000u));
        }
    }

    if (getProp("coatcolor", &anyUint)) {
        SetCoatColor(anyUint.mValue);
    }

    if (GetVersion() == 1 && (GetAge() & 0x08u) != 0) {
        SetAge(GetAge() | 0x40u);
    }

    // cITSSkinEntryBase::ReadFromPropertySet takes void *context; for cTSTextureOverlayEntry it is an optional
    // ResourceKeyVector * lookup table. Unlike cTSMeshOverlayEntry/cTSSkinEntry, the legacy material check and the
    // indexed context lookup are independent (not else-if) in 0xb81020.
    const auto *keyList = static_cast<const ResourceKeyVector *>(context);
    GZServiceString legacyCheckKey("materialrestypeid");
    if (props->HasProperty(&legacyCheckKey)) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "material", props, segment);
        SetMaterialKey(key);
    }

    if (keyList != nullptr) {
        if (getProp("materialkeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetMaterialKey((*keyList)[anyUint.mValue]);
        }
        if (getProp("maskMaterialkeyidx", &anyUint) && anyUint.mValue < keyList->size()) {
            SetMaskMaterialKey((*keyList)[anyUint.mValue]);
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
}

// 0xb76860: CopyFrom.
void cTSTextureOverlayEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
    source->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, overlay.AsPPVoid());
    if (overlay) {
        SetSubtype(overlay->GetSubtype());
        SetSkinTone(*overlay->GetSkinTone());
        SetHairTone(*overlay->GetHairTone());
        SetLayer(overlay->GetLayer());
        SetBin(overlay->GetBin());
        SetCategory(overlay->GetCategory());
        SetMaterialKey(overlay->GetMaterialKey());
        SetMaskMaterialKey(overlay->GetMaskMaterialKey());
        SetCoatColor(overlay->GetCoatColor());
    }
}

// ---- cITSTextureOverlayEntry (+0x78 face) ----

cITSSkinEntryBase *cTSTextureOverlayEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

uint32_t cTSTextureOverlayEntry::GetSubtype() { return mSubtype; }

uint32_t cTSTextureOverlayEntry::GetLayer() { return mLayer; }

uint32_t cTSTextureOverlayEntry::GetBin() { return mBin; }

const cGZPersistResourceKey *cTSTextureOverlayEntry::GetSkinTone() { return &mSkinTone; }

const cGZPersistResourceKey *cTSTextureOverlayEntry::GetHairTone() { return &mHairTone; }

uint32_t cTSTextureOverlayEntry::GetCoatColor() { return mCoatColor; }

// 0x4a4060 (folded, unhooked): GetMaterialKey.
cGZPersistResourceKey cTSTextureOverlayEntry::GetMaterialKey() { return mMaterialKey; }

// 0x4bcd20 (folded, unhooked): GetMaskMaterialKey.
cGZPersistResourceKey cTSTextureOverlayEntry::GetMaskMaterialKey() { return mMaskMaterialKey; }

// 0x229e40 (folded, unhooked): GetCategory.
uint16_t cTSTextureOverlayEntry::GetCategory() { return mCategory; }

// ---- Adapters (RVA hooks) ----

cTSTextureOverlayEntry *__fastcall cTSTextureOverlayEntryAdapters::Construct(cTSTextureOverlayEntry *memory, void *)
{
    return ::new (memory) cTSTextureOverlayEntry;
}

void __fastcall cTSTextureOverlayEntryAdapters::Destruct(cTSTextureOverlayEntry *self, void *)
{
    self->cTSTextureOverlayEntry::~cTSTextureOverlayEntry();
}

} // namespace nTSCASCore
