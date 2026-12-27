#include "world/cTSCANHEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PatternPropertyIO.h"

#pragma comment(linker, "/alternatename:_AN_cTSCANHEntry_Constructor=??0cTSCANHEntry@@QAE@XZ")

// 0xc9f7b0
cTSCANHEntry::cTSCANHEntry()
{
    SetKind(kPatternKindCanh);
}

// 0xc9fda0
cTSCANHEntry::~cTSCANHEntry() {}

// 0xca2fb0 (ret 8)
bool cTSCANHEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSCANHEntry::kIid) return cTSPatternBase::QueryInterface(riid, out);
    *out = static_cast<cITSCANHEntry *>(this);
    AddRef();
    return true;
}

// 0xca1450 (ret 4)
void cTSCANHEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSPatternBase::SaveToPropertySet(set);

    WriteText(set, "modelname", GetModelName());
    WriteNumber(set, "placementsurface", GetPlacementSurface());
    WriteNumber(set, "allowedinlot", IsAllowedInLot());
    WriteNumber(set, "removeonlotplop", GetRemoveOnLotPlop());
    WriteNumber(set, "allowedonroad", IsAllowedOnRoad());
    WriteText(set, "sort", GetSort());
    WriteNumber(set, "thumbnailgroupid", GetThumbnailGroup());
    WriteNumber(set, "thumbnailinstanceid", GetThumbnailInstance());
}

// 0xca3380 (ret 8): a missing property keeps the entry's value, but one without "allowedonroad" is not allowed there.
void cTSCANHEntry::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    cTSPatternBase::LoadFromPropertySet(set, segment);

    gz::AnyString text;
    gz::AnyUint32 number(0);
    if (ReadProperty(set, "modelname", text)) SetModelName(text.mString->ToChar());
    if (ReadProperty(set, "sort", text)) SetSort(text.mString->ToChar());
    if (ReadProperty(set, "placementSurface", number)) SetPlacementSurface(number.mValue); // a set's names ignore case
    if (ReadProperty(set, "allowedinlot", number)) SetAllowedInLot(number.mValue);
    if (ReadProperty(set, "removeonlotplop", number)) SetRemoveOnLotPlop(number.mValue);
    if (ReadProperty(set, "thumbnailinstanceid", number)) SetThumbnailInstance(number.mValue);
    if (ReadProperty(set, "thumbnailgroupid", number)) SetThumbnailGroup(number.mValue);
    SetAllowedOnRoad(ReadNumberOr(set, "allowedonroad", 0));
}

// 0xca0d50 (ret 4): the object's own facts only from another neighborhood object.
void cTSCANHEntry::CopyFrom(cITSPatternEntryBase *other)
{
    cTSPatternBase::CopyFrom(other);

    cRZAutoRefCount<cITSCANHEntry> object;
    other->QueryInterface(cITSCANHEntry::kIid, object.AsPPVoid());
    if (!object) return;
    SetAllowedInLot(object->IsAllowedInLot());
    SetSort(object->GetSort());
    SetRemoveOnLotPlop(object->GetRemoveOnLotPlop());
    SetAllowedOnRoad(object->IsAllowedOnRoad());
    SetModelName(object->GetModelName());
    SetPlacementSurface(object->GetPlacementSurface());
    SetThumbnailGroup(object->GetThumbnailGroup());
    SetThumbnailInstance(object->GetThumbnailInstance());
}
