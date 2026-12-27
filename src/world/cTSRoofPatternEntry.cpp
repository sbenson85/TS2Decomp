#include "world/cTSRoofPatternEntry.h"

#include "gz/cRZAutoRefCount.h"
#include "world/PatternPropertyIO.h"

#pragma comment(linker, "/alternatename:_AN_cTSRoofPatternEntry_Constructor=??0cTSRoofPatternEntry@@QAE@XZ")

// 0xc9fc40
cTSRoofPatternEntry::cTSRoofPatternEntry()
{
    SetKind(kPatternKindRoof);
}

// 0xca02a0
cTSRoofPatternEntry::~cTSRoofPatternEntry() {}

// 0xca30f0 (ret 8)
bool cTSRoofPatternEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSRoofPatternEntry::kIid) return cTSPatternBase::QueryInterface(riid, out);
    *out = static_cast<cITSRoofPatternEntry *>(this);
    AddRef();
    return true;
}

// 0xca23d0 (ret 4)
void cTSRoofPatternEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSPatternBase::SaveToPropertySet(set);

    WriteText(set, "texturetop", GetTopTexture());
    WriteText(set, "texturetopbump", GetTopBumpTexture());
    WriteText(set, "textureunder", GetUnderTexture());
    WriteText(set, "textureedges", GetEdgeTexture());
    WriteText(set, "texturetrim", GetTrimTexture());
    WriteNumber(set, "mayusebump", MayUseBump());
}

// 0xca4200 (ret 8): a missing property keeps the entry's value.
void cTSRoofPatternEntry::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    cTSPatternBase::LoadFromPropertySet(set, segment);

    gz::AnyString text;
    gz::AnyUint32 number(0);
    if (ReadProperty(set, "texturetop", text)) SetTopTexture(text.mString->ToChar());
    if (ReadProperty(set, "texturetopbump", text)) SetTopBumpTexture(text.mString->ToChar());
    if (ReadProperty(set, "textureunder", text)) SetUnderTexture(text.mString->ToChar());
    if (ReadProperty(set, "textureedges", text)) SetEdgeTexture(text.mString->ToChar());
    if (ReadProperty(set, "texturetrim", text)) SetTrimTexture(text.mString->ToChar());
    if (ReadProperty(set, "mayusebump", number)) SetMayUseBump(number.mValue);
}

// 0xca1110 (ret 4): the textures only from another roof pattern.
void cTSRoofPatternEntry::CopyFrom(cITSPatternEntryBase *other)
{
    cTSPatternBase::CopyFrom(other);

    cRZAutoRefCount<cITSRoofPatternEntry> roof;
    other->QueryInterface(cITSRoofPatternEntry::kIid, roof.AsPPVoid());
    if (!roof) return;
    SetTopTexture(roof->GetTopTexture());
    SetTopBumpTexture(roof->GetTopBumpTexture());
    SetUnderTexture(roof->GetUnderTexture());
    SetEdgeTexture(roof->GetEdgeTexture());
    SetTrimTexture(roof->GetTrimTexture());
    SetMayUseBump(roof->MayUseBump());
}
