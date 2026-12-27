#include "world/cTSFenceEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PatternPropertyIO.h"

#pragma comment(linker, "/alternatename:_AN_cTSFenceEntry_Constructor=??0cTSFenceEntry@@QAE@XZ")

// 0xc9f840
cTSFenceEntry::cTSFenceEntry()
{
    SetKind(kPatternKindFence);
}

// 0xc9fe60
cTSFenceEntry::~cTSFenceEntry() {}

// 0xca2ff0 (ret 8)
bool cTSFenceEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSFenceEntry::kIid) return cTSPatternBase::QueryInterface(riid, out);
    *out = static_cast<cITSFenceEntry *>(this);
    AddRef();
    return true;
}

// 0xca1790 (ret 4)
void cTSFenceEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSPatternBase::SaveToPropertySet(set);

    WriteText(set, "rail", GetRailModel());
    WriteText(set, "diagrail", GetDiagonalRailModel());
    WriteText(set, "post", GetPostModel());
    WriteFloat(set, "height", GetHeight());
    WriteNumber(set, "maywalkover", MayWalkOver());
    WriteNumber(set, "posttilespacing", GetPostSpacing());
    WriteNumber(set, "ishalfwall", IsHalfWall());
    WriteNumber(set, "bearsload", BearsLoad());
    WriteNumber(set, "noshadow", HasNoShadow());
    WriteNumber(set, "isgreenhouse", IsGreenhouse());
}

// 0xca3690 (ret 8): a missing model or height keeps the entry's value; the others go back to the default.
void cTSFenceEntry::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    cTSPatternBase::LoadFromPropertySet(set, segment);

    gz::AnyString text;
    gz::AnyFloat32 height(0.0f);
    if (ReadProperty(set, "rail", text)) SetRailModel(text.mString->ToChar());
    if (ReadProperty(set, "diagrail", text)) SetDiagonalRailModel(text.mString->ToChar());
    if (ReadProperty(set, "post", text)) SetPostModel(text.mString->ToChar());
    if (ReadProperty(set, "height", height)) SetHeight(height.mValue);
    SetMayWalkOver(ReadNumberOr(set, "maywalkover", 0));
    SetIsHalfWall(ReadNumberOr(set, "ishalfwall", 0));
    SetBearsLoad(ReadNumberOr(set, "bearsload", 0));
    SetHasNoShadow(ReadNumberOr(set, "noshadow", 0));
    SetIsGreenhouse(ReadNumberOr(set, "isgreenhouse", 0));
    SetPostSpacing(ReadNumberOr(set, "posttilespacing", 1));
}

// 0xca0e40 (ret 4): the fence's own facts only from another fence.
void cTSFenceEntry::CopyFrom(cITSPatternEntryBase *other)
{
    cTSPatternBase::CopyFrom(other);

    cRZAutoRefCount<cITSFenceEntry> fence;
    other->QueryInterface(cITSFenceEntry::kIid, fence.AsPPVoid());
    if (!fence) return;
    SetRailModel(fence->GetRailModel());
    SetDiagonalRailModel(fence->GetDiagonalRailModel());
    SetPostModel(fence->GetPostModel());
    SetHeight(fence->GetHeight());
    SetMayWalkOver(fence->MayWalkOver());
    SetPostSpacing(fence->GetPostSpacing());
    SetIsHalfWall(fence->IsHalfWall());
    SetBearsLoad(fence->BearsLoad());
    SetHasNoShadow(fence->HasNoShadow());
    SetIsGreenhouse(fence->IsGreenhouse());
}
