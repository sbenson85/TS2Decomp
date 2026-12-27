// cTSSaveGameInfo (src/ts/cTSSaveGameInfo.h): the save-game description record. Lane DV; standalone shape: lane 261214y.
#include "ts/cTSSaveGameInfo.h"

#include "app/AppInit.h"      // appinit::GetLanguageService
#include "app/ReportFinish.h" // cRZVersion
#include "game/owned.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZPropertySetResource.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZString.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/cIGZAny.h"
#include "ifaces/cIGZApp.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZString.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

// Owned static texts (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const char, d9d510)[]; // "%u"
TS2_OWNED_STATIC(const char, d9e644)[]; // "\n"
TS2_OWNED_STATIC(const char, dc3728)[]; // " = "
TS2_OWNED_STATIC(const char, eb9e3c)[]; // "===== Save Game Info =====\n"
TS2_OWNED_STATIC(const char, eb9e58)[]; // "Application Name"
TS2_OWNED_STATIC(const char, eb9e6c)[]; // "Application Version"
TS2_OWNED_STATIC(const char, eb9e80)[]; // "Language"
TS2_OWNED_STATIC(const char, eb9e8c)[]; // "<unsupported value>"

namespace {

inline const char *IndexFormat() { return ts2_rva_d9d510; }
inline const char *DescribeNewline() { return ts2_rva_d9e644; }
inline const char *DescribeSeparator() { return ts2_rva_dc3728; }
inline const char *DescribeHeader() { return ts2_rva_eb9e3c; }
inline const char *GameNameLabel() { return ts2_rva_eb9e58; }
inline const char *VersionLabel() { return ts2_rva_eb9e6c; }
inline const char *LanguageLabel() { return ts2_rva_eb9e80; }
inline const char *DescribeUnsupported() { return ts2_rva_eb9e8c; }

constexpr size_t kDescribeHeaderLength = 0x1b;
constexpr size_t kGameNameLabelLength = 0x10;
constexpr size_t kVersionLabelLength = 0x13;
constexpr size_t kLanguageLabelLength = 8;
constexpr size_t kDescribeSeparatorLength = 3;
constexpr size_t kDescribeUnsupportedLength = 0x13;

// The decimal key of an index, as every accessor builds it: a cRZString Sprintf'd with "%u", then the property set's
// key string made from its text.
const char *FormatIndex(cRZString &number, uint32_t index)
{
    number.Sprintf(IndexFormat(), index);
    return number.mString.c_str();
}

struct IndexKey {
    cRZString number;
    GZServiceString key;

    explicit IndexKey(uint32_t index) : key(FormatIndex(number, index)) {}
    IndexKey(const IndexKey &) = delete;
    IndexKey &operator=(const IndexKey &) = delete;
};

// The persist system from the app service, held as the original's RZAutoRef local (released with
// RZAutoRef::ReleaseObject).
struct PersistSystemRef {
    RZAutoRef ref{nullptr};

    PersistSystemRef()
    {
        if (cIGZFrameWork *service = RZFramework())
            service->GetSystemService(cTSSaveGameInfo::kPersistSystemService, cTSSaveGameInfo::kPersistSystemIid, &ref.mObject);
    }
    ~PersistSystemRef() { ref.ReleaseObject(); }
    ifaces::cITSPersistSystem *Get() const { return As<ifaces::cITSPersistSystem>(ref.mObject); }
    PersistSystemRef(const PersistSystemRef &) = delete;
    PersistSystemRef &operator=(const PersistSystemRef &) = delete;
};

// A counted local (cRZAutoRefCount): Release on scope exit.
struct CountedLocal {
    void *object = nullptr;
    ~CountedLocal()
    {
        if (object) As<ifaces::cIGZPersistResource>(object)->Release();
    }
};

} // namespace

// 0xcd7a10: no references, no property set.
cTSSaveGameInfo::cTSSaveGameInfo() = default;

// 0xcd7aa0: the framework factory's create function.
cTSSaveGameInfo *cTSSaveGameInfo::Create() { return new (std::nothrow) cTSSaveGameInfo; }

// 0xcd7a30: releases the property set (the field is not cleared).
cTSSaveGameInfo::~cTSSaveGameInfo()
{
    if (mProperties) As<ifaces::cIGZPropertySetString>(mProperties)->Release();
}

// 0xcd8720 (slot 0): cIGZUnknown (1) or cITSSaveGameInfo; AddRef through the vtable.
bool cTSSaveGameInfo::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSSaveGameInfo *>(this);
    AddRef();
    return true;
}

// slot 1 (shared 0x148fb0).
uint32_t cTSSaveGameInfo::AddRef() { return ++mRefCount; }

// 0xcd8750 (slot 2): the last reference deletes through slot 12.
uint32_t cTSSaveGameInfo::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// 0xcd7e30: makes the property set on first use: a new cGZPropertySetResourceString, held through its set face (+0x1c).
bool cTSSaveGameInfo::EnsureProperties()
{
    if (!mProperties) {
        // Our resource class (standalone shape, lane EL), held by its set face.
        auto *resource = new (std::nothrow) cGZPropertySetResourceString;
        cGZPropertySetString *created = resource ? resource->SetFace() : nullptr;
        cGZPropertySetString *old = mProperties;
        if (created != old) {
            if (created) As<ifaces::cIGZPropertySetString>(created)->AddRef();
            mProperties = created;
            if (old) As<ifaces::cIGZPropertySetString>(old)->Release();
        }
    }
    return mProperties != nullptr;
}

// 0xcd7fa0 (slot 3): records the game's name (index 0), the executable's file version (1) and the language (2), each
// through this object's own slots.
void cTSSaveGameInfo::Fill()
{
    if (!EnsureProperties()) return;
    if (!RZFramework()) return;
    if (!As<ifaces::cGZFramework>(RZFramework())->Application()) return;

    cRZString name;
    if (As<ifaces::cGZFramework>(RZFramework())->Application()->ModuleName()) {
        cRZString text(As<ifaces::cGZFramework>(RZFramework())->Application()->ModuleName());
        name.mString = text.mString;
    }
    SetString(kIndexGameName, &name);

    cRZString version;
    alignas(appbase::cRZVersion) uint8_t versionMemory[sizeof(appbase::cRZVersion)];
    appbase::cRZVersion &fileVersion = *reinterpret_cast<appbase::cRZVersion *>(versionMemory)->Construct();
    fileVersion.GetFileVersion(&version);
    SetString(kIndexVersion, &version);
    if (void *language = appinit::GetLanguageService())
        SetUint32(kIndexLanguage, As<cIGZLanguageManager>(language)->GetLanguage());
    fileVersion.Destruct();
}

// 0xcd8a50 (slot 4): an AnyUint32 under the index's key.
void cTSSaveGameInfo::SetUint32(uint32_t index, uint32_t value)
{
    if (!EnsureProperties()) return;
    IndexKey key(index);
    gz::AnyUint32 any(value);
    As<ifaces::cIGZPropertySetString>(mProperties)->SetProperty(&key.key, &any);
}

// 0xcd88c0 (slot 5): an AnyString holding a new copy of value's text under the index's key.
void cTSSaveGameInfo::SetString(uint32_t index, cIGZString *value)
{
    if (!EnsureProperties()) return;
    IndexKey key(index);
    gz::AnyString any(value->ToChar());
    As<ifaces::cIGZPropertySetString>(mProperties)->SetProperty(&key.key, &any);
}

// 0xcd7b10 (slot 6): the AnyUint32 under the index's key, when there is one (GetPropertyValue assigns only from the
// same type).
bool cTSSaveGameInfo::GetUint32(uint32_t index, uint32_t *out)
{
    if (!mProperties) return false;
    gz::AnyUint32 any(0);
    cRZString number;
    number.Sprintf(IndexFormat(), index);
    bool found;
    {
        GZServiceString key(number.mString.c_str());
        found = As<ifaces::cIGZPropertySetString>(mProperties)->GetPropertyValue(&key, &any);
    }
    if (found) *out = any.mValue;
    return found;
}

// 0xcd7c20 (slot 7): the AnyString's text under the index's key assigned to out (slot 16).
bool cTSSaveGameInfo::GetString(uint32_t index, cIGZString *out)
{
    if (!mProperties) return false;
    gz::AnyString any;
    cRZString number;
    number.Sprintf(IndexFormat(), index);
    bool found;
    {
        GZServiceString key(number.mString.c_str());
        found = As<ifaces::cIGZPropertySetString>(mProperties)->GetPropertyValue(&key, &any);
    }
    if (found) *out = *any.mString;
    return found;
}

// 0xcd7d50 (slot 8): every key's number, in the set's order.
void cTSSaveGameInfo::GetIndices(IndexList *out)
{
    if (!mProperties) return;
    GZServiceString key;
    void *value;
    bool more = As<ifaces::cIGZPropertySetString>(mProperties)->GetFirst(&key, &value);
    while (more) {
        // atoi: 0x830972 is the UCRT's atoi body (one of four byte-identical wrappers; the difftest shows narrow parsing,
        // "12" -> 12, "4294967295" -> 0x7fffffff).
        out->push_back(std::atoi(key.c_str()));
        more = As<ifaces::cIGZPropertySetString>(mProperties)->GetNext(&key, &value);
    }
}

// 0xcd8140 (slot 9): a text dump of the properties into out (FromChar): a header line, then one line per property in
// the set's order, "label = value\n". The label is the key's text, except keys reading (atoi) as 0 and 1, which get the
// names of the game-name and version entries; an AnyString's value is its whole text, an AnyUint32's its decimal text,
// any other type a fixed placeholder. A set without properties leaves out alone.
void cTSSaveGameInfo::Describe(cIGZString *out)
{
    if (!mProperties) return;
    GZServiceString key;
    void *value;
    if (!As<ifaces::cIGZPropertySetString>(mProperties)->GetFirst(&key, &value)) return;
    std::string text(DescribeHeader(), kDescribeHeaderLength);
    do {
        std::string label;
        switch (std::atoi(key.c_str())) {
        case kIndexGameName: label.assign(GameNameLabel(), kGameNameLabelLength); break;
        case kIndexVersion: label.assign(VersionLabel(), kVersionLabelLength); break;
        case kIndexLanguage:
            label.assign(LanguageLabel(), kLanguageLabelLength);
            // ORIGINAL-BUG: no break: the language entry's name is overwritten by the key's text ("2").
            [[fallthrough]];
        default: label.assign(key.c_str(), std::strlen(key.c_str())); break;
        }
        text.append(label.c_str());
        text.append(DescribeSeparator(), kDescribeSeparatorLength);

        const uint32_t type = As<ifaces::cIGZAny>(value)->GetType();
        if (type == gzany::kTypeString) {
            cIGZString *string = static_cast<const gz::AnyString *>(value)->mString;
            const uint32_t length = string->Strlen();
            const std::string copy(string->Data(), length);
            text.append(copy);
        } else if (type == gzany::kTypeUint32) {
            cRZString number;
            number.Sprintf(IndexFormat(), static_cast<const gz::AnyUint32 *>(value)->mValue);
            text.append(number.mString);
        } else {
            text.append(DescribeUnsupported(), kDescribeUnsupportedLength);
        }
        text.append(DescribeNewline(), 1);
    } while (As<ifaces::cIGZPropertySetString>(mProperties)->GetNext(&key, &value));
    out->FromChar(text.c_str());
}

// 0xcd8770 (slot 10): the property set's resource saved as record {0xebfee342, group, instance, 0} by the persist
// system; the resource's previous key is put back afterwards when its group was not 0.
bool cTSSaveGameInfo::Save(uint32_t group, uint32_t instance)
{
    if (!EnsureProperties()) return false;
    PersistSystemRef persistSystem;
    if (!persistSystem.ref.mObject) return false;
    CountedLocal resource;
    if (!As<ifaces::cIGZPropertySetString>(mProperties)->QueryInterface(kPersistResourceIid, &resource.object)) return false;
    uint32_t saved[4];
    uint32_t key[4] = {kResourceType, group, instance, 0};
    auto *persist = As<ifaces::cIGZPersistResource>(resource.object);
    persist->GetKey(saved);
    persist->SetKey(key);
    const bool written = persistSystem.Get()->SaveResource(persist, nullptr);
    if (saved[1] != 0) persist->SetKey(saved);
    return written;
}

// 0xcd7ed0 (slot 11): drops the property set, then asks the persist system's resource manager for record
// {0xebfee342, group, instance, 0} as a property set.
bool cTSSaveGameInfo::Load(uint32_t group, uint32_t instance)
{
    PersistSystemRef persistSystem;
    if (!persistSystem.ref.mObject) return false;
    uint32_t key[4] = {kResourceType, group, instance, 0};
    auto *resources = As<ifaces::cIGZPersistResourceManager>(persistSystem.Get()->GetResourceManager());
    if (cGZPropertySetString *old = mProperties) {
        mProperties = nullptr;
        As<ifaces::cIGZPropertySetString>(old)->Release();
    }
    void *loaded = mProperties;
    const bool ok = resources->GetResource(key, kPropertySetIid, &loaded, 0, 0) != 0;
    mProperties = static_cast<cGZPropertySetString *>(loaded);
    return ok;
}
