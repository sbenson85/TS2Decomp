#include "cas/cTSHairToneEntry.h"

#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText

#include <new>

namespace nTSCASCore {

// 0xb71db0: constructor.
cTSHairToneEntry::cTSHairToneEntry()
    : cTSSkinBase(),
      mProxy{},
      mPreview()
{
    SetSkinType(kSkinTypeHairTone);
}

// 0xb72900: destructor (destroys mPreview, then ~cTSSkinBase runs).
cTSHairToneEntry::~cTSHairToneEntry() = default;

// ---- cIGZUnknown ----

// 0xb7b9a0: QueryInterface (+4 thunk 0xb7b9d1, +8 thunk 0xb7b9d9, +0x78 thunk 0xb7b9e1).
bool cTSHairToneEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out must be non-null for matching IIDs (matches 0xb7b9a0).
    if (iid == cITSHairToneEntry::kInterfaceId) {
        *out = static_cast<cITSHairToneEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSHairToneEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSHairToneEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSHairToneEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb77070: WriteToPropertySet.
void cTSHairToneEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    GZServiceString proxyText;
    SkinKeyToText(GetProxy(), &proxyText);

    auto setString = [props](const char *name, const char *value) {
        GZServiceString key(name);
        gz::AnyString any(value);
        props->SetProperty(&key, &any);
    };

    if (GetSkinType() == kSkinTypeHairTone) {
        setString("type", "hairtone");
    }

    setString("preview", GetPreview());
    setString("proxy", proxyText.c_str());
}

// 0xb7e600: ReadFromPropertySet.
void cTSHairToneEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                           cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    // Reuses one AnyString across both lookups (matches 0xb7e600; GetPropertyValue releases any prior mString).
    gz::AnyString anyString;
    auto getProp = [props](const char *name, cIGZAny *out) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, out);
    };

    if (getProp("preview", &anyString)) {
        SetPreview(anyString.mString->ToChar());
    }

    if (getProp("proxy", &anyString)) {
        cGZPersistResourceKey proxy{};
        hexparse::ParseGuidText(&proxy, anyString.mString->ToChar());
        SetProxy(proxy);
    } else {
        SetProxy(*GetFamily());
    }
}

// 0xb75df0: CopyFrom.
void cTSHairToneEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSHairToneEntry> hairTone;
    source->QueryInterface(cITSHairToneEntry::kInterfaceId, hairTone.AsPPVoid());
    if (hairTone) {
        SetPreview(hairTone->GetPreview());
        SetProxy(*hairTone->GetProxy());
    }
}

// ---- cITSHairToneEntry (+0x78 face) ----

cITSSkinEntryBase *cTSHairToneEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

// 0x18ea60 (4B folded, unhooked): GetProxy.
const cGZPersistResourceKey *cTSHairToneEntry::GetProxy() { return &mProxy; }

// 0x5623e0 (12B folded, unhooked): GetPreview.
const char *cTSHairToneEntry::GetPreview() { return mPreview.c_str(); }

// ---- Non-virtual helpers ----

// 0xb81b80: SetPreview.
void cTSHairToneEntry::SetPreview(const char *preview)
{
    if (preview == nullptr) {
        mPreview.clear();
        return;
    }
    mPreview.assign(preview);
}

// ---- Adapters (RVA hooks) ----

cTSHairToneEntry *__fastcall cTSHairToneEntryAdapters::Construct(cTSHairToneEntry *memory, void *)
{
    return ::new (memory) cTSHairToneEntry;
}

void __fastcall cTSHairToneEntryAdapters::Destruct(cTSHairToneEntry *self, void *)
{
    self->cTSHairToneEntry::~cTSHairToneEntry();
}

} // namespace nTSCASCore
