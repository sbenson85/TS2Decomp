#include "cas/cTSModelMaterialEntry.h"

#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText

#include <cstring>

// 0xd04cd0
cTSModelMaterialEntry::cTSModelMaterialEntry()
{
    mModelName.clear();
    SetMaterialType(kMaterialTypeModel);
}

// 0xd04eb0
cTSModelMaterialEntry::~cTSModelMaterialEntry() = default;

// 0xd06fd0 (ret 8); +4 thunk 0xd06ff7
bool cTSModelMaterialEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSModelMaterialEntry::kIid) {
        *out = static_cast<cITSModelMaterialEntry *>(this);
        AddRef();
        return true;
    }
    return cTSMaterialBase::QueryInterface(riid, out);
}

// 0x1dab20 -> 0x148fb0; +4 thunk 0x1dab28
uint32_t cTSModelMaterialEntry::AddRef() { return cTSMaterialBase::AddRef(); }

// 0xd07c40 -> 0x44b090; +4 thunk 0xd07c48
uint32_t cTSModelMaterialEntry::Release() { return cTSMaterialBase::Release(); }

// 0x1c04e0 (folded)
cITSModelMaterialEntryBase *cTSModelMaterialEntry::GetMaterialBase() { return static_cast<cTSMaterialBase *>(this); }

// 0xd06b80 (ret 4, hidden out-ptr)
GZString cTSModelMaterialEntry::GetModelName() { return GZString(mModelName.c_str()); }

// 0xd07ee0 (ret 4, hidden out-ptr)
GZString cTSModelMaterialEntry::GetSubsetName() { return GZString(mSubsetName.c_str()); }

// 0xd06ac0 (ret 4)
bool cTSModelMaterialEntry::MatchesMaterial(cITSModelMaterialEntry *other)
{
    if (!GetMaterialBase()->GetName() || !other || !other->GetMaterialBase()->GetName()) return false;

    cITSModelMaterialEntryBase *const otherBase = other->GetMaterialBase();
    cITSModelMaterialEntryBase *const myBase = GetMaterialBase();
    const char *const otherName = otherBase->GetName();
    const char *const myName = myBase->GetName();
    if (_stricmp(myName, otherName) == 0) return true;

    const cGZPersistResourceKey *const otherFamily = other->GetFamily();
    const cGZPersistResourceKey *const myFamily = GetFamily();
    return std::memcmp(myFamily, otherFamily, sizeof(cGZPersistResourceKey)) == 0;
}

// 0xd06510 (ret 4); +4 slot 16 thunk 0xd06922
void cTSModelMaterialEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSMaterialBase::SaveToPropertySet(set);

    GZServiceString familyText;
    nTSCASCore::SkinKeyToText(GetFamily(), &familyText);

    if (GetMaterialType() == kMaterialTypeModel) WriteStringProperty(set, "type", "modelMaterial");

    {
        const GZServiceString key("objectGUID");
        gz::AnyUint32 value(GetObjectGuid());
        set->SetProperty(&key, &value);
    }
    {
        const GZServiceString key("modelName");
        const GZString modelName = GetModelName();
        gz::AnyString value(modelName.c_str());
        set->SetProperty(&key, &value);
    }
    {
        const GZServiceString key("materialStateFlags");
        gz::AnyUint32 value(GetMaterialStateFlags());
        set->SetProperty(&key, &value);
    }
    {
        const GZServiceString key("objectStateIndex");
        gz::AnySint32 value(GetObjectStateIndex());
        set->SetProperty(&key, &value);
    }
    WriteStringProperty(set, "family", familyText.c_str());
    {
        const GZServiceString key("subsetName");
        const GZString subsetName = GetSubsetName();
        gz::AnyString value(subsetName.c_str());
        set->SetProperty(&key, &value);
    }
    {
        const GZServiceString key("defaultMaterial");
        gz::AnyBoolean value(IsDefaultMaterial() != 0 ? 1 : 0);
        set->SetProperty(&key, &value);
    }
}

// 0xd07830 (ret 4); +4 slot 17 thunk 0xd07c2f
void cTSModelMaterialEntry::LoadFromPropertySet(cIGZPropertySetString *set)
{
    cTSMaterialBase::LoadFromPropertySet(set);

    gz::AnyString textValue;
    gz::AnyUint32 uintValue(0);
    gz::AnySint32 intValue(0);
    gz::AnyBoolean boolValue(0);

    if (ReadPropertyValue(set, "objectGUID", uintValue)) SetObjectGuid(uintValue.mValue);
    if (ReadPropertyValue(set, "modelName", textValue)) SetModelName(std::string(textValue.mString->ToChar()));
    if (ReadPropertyValue(set, "materialStateFlags", uintValue)) SetMaterialStateFlags(uintValue.mValue);
    if (ReadPropertyValue(set, "objectStateIndex", intValue)) SetObjectStateIndex(intValue.mValue);
    if (ReadPropertyValue(set, "family", textValue)) {
        cGZPersistResourceKey family{};
        hexparse::ParseGuidText(&family, textValue.mString->ToChar());
        SetFamily(family);
    }
    if (ReadPropertyValue(set, "subsetName", textValue)) SetSubsetName(std::string(textValue.mString->ToChar()));
    SetDefaultMaterial(ReadPropertyValue(set, "defaultMaterial", boolValue) ? boolValue.mValue : 0u);
}

// 0xd05bb0 (ret 4)
void cTSModelMaterialEntry::CopyFrom(cITSModelMaterialEntryBase *other)
{
    cTSMaterialBase::CopyFrom(other);

    cRZAutoRefCount<cITSModelMaterialEntry> entry;
    other->QueryInterface(cITSModelMaterialEntry::kIid, entry.AsPPVoid());
    if (!entry) return;

    SetObjectGuid(entry->GetObjectGuid());
    {
        const GZString modelName = entry->GetModelName();
        SetModelName(std::string(modelName.c_str()));
    }
    {
        const GZString subsetName = entry->GetSubsetName();
        SetSubsetName(std::string(subsetName.c_str()));
    }
    SetDefaultMaterial(entry->IsDefaultMaterial());
    SetMaterialStateFlags(entry->GetMaterialStateFlags());
    SetObjectStateIndex(entry->GetObjectStateIndex());
    SetFamily(*entry->GetFamily());
}
