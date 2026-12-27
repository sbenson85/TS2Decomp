#include "world/cTSTerrainPaintEntry.h"

#include "gz/cGZAny.h"
#include "gz/cRZAutoRefCount.h"
#include "world/PropertySetKeyIO.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSTerrainPaintEntry_vftable=??_7cTSTerrainPaintEntry@@6BcTSPatternBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSTerrainPaintEntry_paint_vftable=??_7cTSTerrainPaintEntry@@6BcITSTerrainPaintEntry@@@")

// 0xc9fd20
cTSTerrainPaintEntry::cTSTerrainPaintEntry()
{
    SetKind(kPatternKindTerrainPaint);
}

// 0xca0460
cTSTerrainPaintEntry::~cTSTerrainPaintEntry() = default;

// 0xca3130 (ret 8)
bool cTSTerrainPaintEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSTerrainPaintEntry::kIid) return cTSPatternBase::QueryInterface(riid, out);
    *out = static_cast<cITSTerrainPaintEntry *>(this);
    AddRef();
    return true;
}

// 0xca2680 (ret 4)
void cTSTerrainPaintEntry::SaveToPropertySet(cIGZPropertySetString *set)
{
    cTSPatternBase::SaveToPropertySet(set);

    gz::AnyString textureName(GetTextureName());
    WriteProperty(set, "texturetname", textureName); // the game's own spelling
    gz::AnyString soundSuffix(GetSoundSuffix());
    WriteProperty(set, "soundsuffix", soundSuffix);
    gz::AnyUint32 brushWidth(GetBrushWidth());
    WriteProperty(set, "brushwidth", brushWidth);
}

// 0xca4480 (ret 8): a missing property keeps the entry's value.
void cTSTerrainPaintEntry::LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment)
{
    cTSPatternBase::LoadFromPropertySet(set, segment);

    gz::AnyString text;
    gz::AnyUint32 number(0);
    if (ReadProperty(set, "texturetname", text)) SetTextureName(text.mString->ToChar());
    if (ReadProperty(set, "soundsuffix", text)) SetSoundSuffix(text.mString->ToChar());
    if (ReadProperty(set, "brushwidth", number)) SetBrushWidth(number.mValue);
}

// 0xca11e0 (ret 4): the paint's own facts only from another terrain paint.
void cTSTerrainPaintEntry::CopyFrom(cITSPatternEntryBase *other)
{
    cTSPatternBase::CopyFrom(other);

    cRZAutoRefCount<cITSTerrainPaintEntry> paint;
    other->QueryInterface(cITSTerrainPaintEntry::kIid, paint.AsPPVoid());
    if (!paint) return;
    SetTextureName(paint->GetTextureName());
    SetSoundSuffix(paint->GetSoundSuffix());
    SetBrushWidth(paint->GetBrushWidth());
}

// ---- RVA hook entry points ----

using PaintAdapters = cTSTerrainPaintEntryAdapters;

cTSTerrainPaintEntry *__fastcall PaintAdapters::Constructor(void *memory) { return ::new (memory) Self; }
void __fastcall PaintAdapters::Destructor(Self *self) { self->Self::~Self(); }
cTSTerrainPaintEntry *__fastcall PaintAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall PaintAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}
void __fastcall PaintAdapters::SaveToPropertySet(Self *self, void *, cIGZPropertySetString *set)
{
    self->Self::SaveToPropertySet(set);
}
void __fastcall PaintAdapters::LoadFromPropertySet(Self *self, void *, cIGZPropertySetString *set, cIGZUnknown *segment)
{
    self->Self::LoadFromPropertySet(set, segment);
}
void __fastcall PaintAdapters::CopyFrom(Self *self, void *, cITSPatternEntryBase *other)
{
    self->Self::CopyFrom(other);
}
void __fastcall PaintAdapters::SetTextureName(Self *self, void *, const char *name) { self->SetTextureName(name); }
const char *__fastcall PaintAdapters::GetSoundSuffix(cITSTerrainPaintEntry *face)
{
    return static_cast<Self *>(face)->Self::GetSoundSuffix();
}
