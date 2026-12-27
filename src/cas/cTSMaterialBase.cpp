#include "cas/cTSMaterialBase.h"

#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText

namespace {

constexpr uint32_t kPersistService = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;

} // namespace

bool cTSMaterialBase::ReadPropertyValue(cIGZPropertySetString *set, const char *name, cIGZAny &value)
{
    const GZServiceString key(name);
    return set->GetPropertyValue(&key, &value);
}

void cTSMaterialBase::WriteStringProperty(cIGZPropertySetString *set, const char *name, const char *text)
{
    const GZServiceString key(name);
    gz::AnyString value(text);
    set->SetProperty(&key, &value);
}

// 0xd04b50
cTSMaterialBase::cTSMaterialBase() = default;

// 0xd04db0
cTSMaterialBase::~cTSMaterialBase() = default;

// 0xd06f50 (ret 8)
bool cTSMaterialBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIGZUnknownIid && riid != cITSModelMaterialEntryBase::kIid && riid != kPersistResourceIid) return false;
    *out = this;
    AddRef();
    return true;
}

// 0x44b090 (folded; unhooked): last reference deletes via slot 18 without decrementing mRefCount and returns 0.
uint32_t cTSMaterialBase::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0xd07e40 (ret 4)
bool cTSMaterialBase::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

// 0x4a5dd0 (folded; unhooked)
bool cTSMaterialBase::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

// 0x4355d0 (folded)
bool cTSMaterialBase::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

// 0x435250 (folded)
bool cTSMaterialBase::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

// 0xb81cf0 (folded): null clears mName.
void cTSMaterialBase::SetName(const char *name)
{
    if (name) mName = name;
    else mName.clear();
}

// 0xd062f0 (ret 4)
void cTSMaterialBase::SaveToPropertySet(cIGZPropertySetString *set)
{
    // Original queries the persist system's resource manager and discards the result.
    As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, kPersistService, kPersistSystemIid>())
        ->GetResourceManager();

    GZServiceString creatorText;
    nTSCASCore::SkinKeyToText(GetCreator(), &creatorText);

    if (GetMaterialType() == kMaterialTypeNone) WriteStringProperty(set, "type", "none");

    {
        const GZServiceString key("flags");
        gz::AnyUint32 value(GetFlags());
        set->SetProperty(&key, &value);
    }
    {
        const GZServiceString key("name");
        gz::AnyString value(GetName());
        set->SetProperty(&key, &value);
    }
    WriteStringProperty(set, "creator", creatorText.c_str());
}

// 0xd076c0 (ret 4)
void cTSMaterialBase::LoadFromPropertySet(cIGZPropertySetString *set)
{
    gz::AnyUint32 flagsValue(0);
    gz::AnyString textValue;

    if (ReadPropertyValue(set, "flags", flagsValue)) SetFlags(flagsValue.mValue);
    if (ReadPropertyValue(set, "name", textValue)) SetName(textValue.mString->ToChar());
    if (ReadPropertyValue(set, "creator", textValue)) {
        cGZPersistResourceKey creator{};
        hexparse::ParseGuidText(&creator, textValue.mString->ToChar());
        SetCreator(creator);
    }
}

// 0xd05b40 (ret 4)
void cTSMaterialBase::CopyFrom(cITSModelMaterialEntryBase *other)
{
    SetFlags(other->GetFlags());
    SetName(other->GetName());
    SetMaterialType(other->GetMaterialType());
    SetCreator(*other->GetCreator());
    SetKey(other->GetKey());
}
