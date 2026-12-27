#include "world/cTSProductPatternEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PatternPropertyIO.h"

#pragma comment(linker, "/alternatename:_AN_cTSProductPatternEntry_Constructor=??0cTSProductPatternEntry@@QAE@XZ")

// 0xc9fb80: neither a wall nor a floor covering yet; the property set's "type" says which.
cTSProductPatternEntry::cTSProductPatternEntry() {}

// 0xca0130
cTSProductPatternEntry::~cTSProductPatternEntry() {}

// 0xca30b0 (ret 8)
bool cTSProductPatternEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSProductPatternEntry::kIid) return cTSPatternBase::QueryInterface(riid, out);
    *out = static_cast<cITSProductPatternEntry *>(this);
    AddRef();
    return true;
}

// 0xca2120 (ret 4)
void cTSProductPatternEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSPatternBase::SaveToPropertySet(set);

    WriteText(set, "material", GetMaterial());
    WriteText(set, "subsort", GetSubsort());
    WriteText(set, "surfacetype", GetSurfaceType());
    WriteFloat(set, "routingcost", GetRoutingCost());
    WriteNumber(set, "brightness", GetBrightness());
    WriteText(set, "filename", GetFileName());
}

// 0xca3f70 (ret 8): a missing property keeps the entry's value, but a missing file name empties it.
void cTSProductPatternEntry::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    cTSPatternBase::LoadFromPropertySet(set, segment);

    gz::AnyString text;
    gz::AnyUint32 number(0);
    gz::AnyFloat32 cost(0.0f);
    if (ReadProperty(set, "subsort", text)) SetSubsort(text.mString->ToChar());
    if (ReadProperty(set, "surfacetype", text)) SetSurfaceType(text.mString->ToChar());
    if (ReadProperty(set, "brightness", number)) SetBrightness(number.mValue);
    if (ReadProperty(set, "routingcost", cost)) SetRoutingCost(cost.mValue);
    if (ReadProperty(set, "material", text)) SetMaterial(text.mString->ToChar());
    SetFileName(ReadProperty(set, "filename", text) ? text.mString->ToChar() : "");
}

// 0xca1040 (ret 4): the covering's own facts only from another covering.
void cTSProductPatternEntry::CopyFrom(cITSPatternEntryBase *other)
{
    cTSPatternBase::CopyFrom(other);

    cRZAutoRefCount<cITSProductPatternEntry> covering;
    other->QueryInterface(cITSProductPatternEntry::kIid, covering.AsPPVoid());
    if (!covering) return;
    SetSubsort(covering->GetSubsort());
    SetSurfaceType(covering->GetSurfaceType());
    SetBrightness(covering->GetBrightness());
    SetRoutingCost(covering->GetRoutingCost());
    SetMaterial(covering->GetMaterial());
    SetFileName(covering->GetFileName());
}
