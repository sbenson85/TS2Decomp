#include "cas/cTSSkinToneEntry.h"

#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"

#include <new>

namespace nTSCASCore {

// 0xb72790: constructor.
cTSSkinToneEntry::cTSSkinToneEntry()
    : cTSSkinBase(),
      mPreview()
{
    SetSkinType(kSkinTypeSkinTone);
}

// 0xb72db0: destructor (destroys mPreview, then ~cTSSkinBase runs).
cTSSkinToneEntry::~cTSSkinToneEntry() = default;

// ---- cIGZUnknown ----

// 0xb7bd70: QueryInterface (+4 thunk 0xb7bda1, +8 thunk 0xb7bda9, +0x78 thunk 0xb7bdb1).
bool cTSSkinToneEntry::QueryInterface(uint32_t iid, void **out)
{
    // Caller contract: out must be non-null for matching IIDs (matches 0xb7bd70).
    if (iid == cITSSkinToneEntry::kInterfaceId) {
        *out = static_cast<cITSSkinToneEntry *>(this);
        AddRef();
        return true;
    }
    return cTSSkinBase::QueryInterface(iid, out);
}

uint32_t cTSSkinToneEntry::AddRef() { return cTSSkinBase::AddRef(); }

uint32_t cTSSkinToneEntry::Release() { return cTSSkinBase::Release(); }

// ---- cITSSkinEntryBase overrides ----

const cGZPersistResourceKey *cTSSkinToneEntry::GetFamily() { return cTSSkinBase::GetFamily(); }

// 0xb798f0: WriteToPropertySet.
void cTSSkinToneEntry::WriteToPropertySet(cIGZPropertySetString *props, void *context)
{
    cTSSkinBase::WriteToPropertySet(props, context);

    auto setString = [props](const char *name, const char *value) {
        GZServiceString key(name);
        gz::AnyString any(value);
        props->SetProperty(&key, &any);
    };

    if (GetSkinType() == kSkinTypeSkinTone) {
        setString("type", "skintone");
    }

    setString("preview", GetPreview());
}

// 0xb80f60: ReadFromPropertySet.
void cTSSkinToneEntry::ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                           cIGZPersistDBSegment *segment)
{
    cTSSkinBase::ReadFromPropertySet(props, context, segment);

    gz::AnyString anyString;
    GZServiceString key("preview");
    if (props->GetPropertyValue(&key, &anyString)) {
        SetPreview(anyString.mString->ToChar());
    }
}

// 0xb767e0: CopyFrom.
void cTSSkinToneEntry::CopyFrom(cITSSkinEntryBase *source)
{
    cTSSkinBase::CopyFrom(source);

    cRZAutoRefCount<cITSSkinToneEntry> skinTone;
    source->QueryInterface(cITSSkinToneEntry::kInterfaceId, skinTone.AsPPVoid());
    if (skinTone) {
        SetPreview(skinTone->GetPreview());
    }
}

// ---- cITSSkinToneEntry (+0x78 face) ----

cITSSkinEntryBase *cTSSkinToneEntry::GetSkinEntryBase() { return static_cast<cITSSkinEntryBase *>(this); }

const char *cTSSkinToneEntry::GetPreview() { return mPreview.c_str(); }

// ---- Non-virtual helpers ----

// 0xb81bc0 (folded across unrelated pattern entry classes; unhooked): SetPreview.
void cTSSkinToneEntry::SetPreview(const char *preview)
{
    if (preview == nullptr) {
        mPreview.clear();
        return;
    }
    mPreview.assign(preview);
}

// ---- Adapters (RVA hooks) ----

cTSSkinToneEntry *__fastcall cTSSkinToneEntryAdapters::Construct(cTSSkinToneEntry *memory, void *)
{
    return ::new (memory) cTSSkinToneEntry;
}

void __fastcall cTSSkinToneEntryAdapters::Destruct(cTSSkinToneEntry *self, void *)
{
    self->cTSSkinToneEntry::~cTSSkinToneEntry();
}

} // namespace nTSCASCore
