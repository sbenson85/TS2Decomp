#include "ts/cTSCatalogResource.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZLanguageManager.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSStringSet.h"

#include <cstring>
#include <new>

namespace {
constexpr uint32_t kCatalogRecordType = 0x43415453; // 'CATS': the old form, two texts in one record
constexpr uint32_t kPersistService = 0x056b906e, kPersistSystemIid = 0x9af5e924;
constexpr uint32_t kUSEnglish = 1;
constexpr int32_t kDefaultLanguage = 0, kCurrentLanguage = -1;

// The string set's indices.
enum : uint32_t { kNameString = 1, kDescriptionString = 2, kFamilyNameString = 3 };

using StringRef = cRZAutoRefCount<cIGZString>;

cGZPersistResourceKey StringSetKey(cITSObjectFileRef *file, uint32_t id)
{
    return {cTSStringSet::kTypeCTSS, file->GetGroup(), static_cast<uint16_t>(id), 0};
}

cRZAutoRefCount<ifaces::cITSPersistSystem> PersistSystem()
{
    cRZAutoRefCount<ifaces::cITSPersistSystem> persist;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kPersistService, kPersistSystemIid, persist.AsPPVoid());
    return persist;
}

uint32_t CurrentLanguage()
{
    cRZAutoRefCount<cIGZLanguageManager> languages;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cRZLanguageManager::kServiceId, cIGZLanguageManager::kIid, languages.AsPPVoid());
    return languages->GetLanguage();
}

// The persist system's GetResource slot is typed with the 16-byte key every caller shares (as cTSLotCatalog.cpp).
bool FindStringSet(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key,
                   cRZAutoRefCount<cITSStringSet> &strings)
{
    return persist->GetResource(reinterpret_cast<const Key16 *>(&key), cITSStringSet::kIid, strings.AsPPVoid(), 0, 0) != 0;
}

bool CopyText(const StringRef &text, cIGZString *out)
{
    if (!text) return false;
    out->Copy(*text.Get());
    return true;
}

bool GetText(const StringRef &text, cIGZString **out)
{
    if (!text || !out) return false;
    *out = text.Get();
    text->AddRef();
    return true;
}

bool SetText(const StringRef &text, const cIGZString *value)
{
    if (!text) return false;
    text->Copy(*value);
    return true;
}

void ClearText(const StringRef &text)
{
    if (text) text->FromChar("");
}

cRZString TextOf(const StringRef &text)
{
    if (!text) return cRZString();
    const uint32_t length = text->Strlen();
    return cRZString(text->Data(), length);
}
} // namespace

cTSCatalogResource::cTSCatalogResource()
    : mRefCount(0), mName(new (std::nothrow) cRZString), mFamilyName(new (std::nothrow) cRZString),
      mDescription(new (std::nothrow) cRZString)
{
}

cTSCatalogResource *cTSCatalogResource::Create()
{
    return new (std::nothrow) cTSCatalogResource;
}

bool cTSCatalogResource::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSCatalogResource *>(this);
    AddRef();
    return true;
}

uint32_t cTSCatalogResource::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

int32_t cTSCatalogResource::Init(cITSObjectFileRef *file, uint32_t id, bool)
{
    ClearText(mName);
    ClearText(mFamilyName);
    ClearText(mDescription);

    cRZString text;
    cRZAutoRefCount<cITSPersistDBRecord> record;
    if (file->OpenRecord(kCatalogRecordType, id, record.AsOut())) {
        // The description, NUL-terminated, then the name when the record goes on.
        // ORIGINAL-BUG: a record without data is measured all the same (strlen of null).
        const char *const data = reinterpret_cast<const char *>(record->GetData());
        if (data) text.mString = data;
        SetDescription(&text);
        const char *const name = data + std::strlen(data) + 1;
        if (name < data + record->GetDataSize()) {
            text.mString = name;
            SetName(&text);
        }
        return 0;
    }

    const cGZPersistResourceKey key = StringSetKey(file, id);
    const cRZAutoRefCount<ifaces::cITSPersistSystem> persist = PersistSystem();
    cRZAutoRefCount<cITSStringSet> strings;
    if (!FindStringSet(persist.Get(), key, strings)) return -1;
    strings->GetStringInto(&text, kNameString, kCurrentLanguage);
    SetName(&text);
    strings->GetStringInto(&text, kDescriptionString, kCurrentLanguage);
    SetDescription(&text);
    strings->GetStringInto(&text, kFamilyNameString, kCurrentLanguage);
    SetFamilyName(&text);
    return 0;
}

int32_t cTSCatalogResource::Save(cITSObjectFileRef *file, uint32_t id)
{
    const cGZPersistResourceKey key = StringSetKey(file, id);
    const cRZAutoRefCount<ifaces::cITSPersistSystem> persist = PersistSystem();
    cRZAutoRefCount<cITSStringSet> strings;
    if (!FindStringSet(persist.Get(), key, strings)) {
        GZCOM()->GetClassObject(cTSStringSet::kClassId, cITSStringSet::kIid, strings.AsPPVoid());
        strings->GetPersistResource()->SetKey(key);
    }

    const cRZString name = TextOf(mName);
    const cRZString familyName = TextOf(mFamilyName);
    const cRZString description = TextOf(mDescription);
    const auto setTexts = [&](int32_t language) {
        strings->SetString(&name, kNameString, language);
        strings->SetString(&description, kDescriptionString, language);
        strings->SetString(&familyName, kFamilyNameString, language);
    };
    setTexts(kCurrentLanguage);
    // Language 0 is what the other languages fall back to; under US English it is the one just written.
    if (CurrentLanguage() != kUSEnglish) setTexts(kDefaultLanguage);

    const int32_t result = static_cast<int32_t>(strings->Commit());
    if (result == 0) {
        cRZAutoRefCount<cITSPersistDBRecord> record;
        if (file->OpenRecord(kCatalogRecordType, id, record.AsOut())) file->DeleteRecord(record.Get());
    }
    return result;
}

bool cTSCatalogResource::CopyName(cIGZString *out) { return CopyText(mName, out); }
bool cTSCatalogResource::GetName(cIGZString **out) { return GetText(mName, out); }
bool cTSCatalogResource::CopyFamilyName(cIGZString *out) { return CopyText(mFamilyName, out); }
bool cTSCatalogResource::GetFamilyName(cIGZString **out) { return GetText(mFamilyName, out); }
bool cTSCatalogResource::CopyDescription(cIGZString *out) { return CopyText(mDescription, out); }
bool cTSCatalogResource::GetDescription(cIGZString **out) { return GetText(mDescription, out); }
bool cTSCatalogResource::SetName(const cIGZString *text) { return SetText(mName, text); }
bool cTSCatalogResource::SetFamilyName(const cIGZString *text) { return SetText(mFamilyName, text); }
bool cTSCatalogResource::SetDescription(const cIGZString *text) { return SetText(mDescription, text); }
