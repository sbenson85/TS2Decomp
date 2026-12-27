// cTSUIPhoneBookEntryNeighbor (src/ui/cTSUIPhoneBookEntryNeighbor.h). Built /O1 as the game's.
#include "ui/cTSUIPhoneBookEntryNeighbor.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSUIPhoneBookEntryNeighbor_vftable=??_7cTSUIPhoneBookEntryNeighbor@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIPhoneBookEntryNeighbor_face_vftable=??_7cTSUIPhoneBookEntryNeighbor@@6BcITSUIPhoneBookEntryNeighbor@@@")

cTSUIPhoneBookEntryNeighbor::cTSUIPhoneBookEntryNeighbor() = default;

cTSUIPhoneBookEntryNeighbor::~cTSUIPhoneBookEntryNeighbor() = default;

bool cTSUIPhoneBookEntryNeighbor::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUIPhoneBookEntryNeighbor::kIid) {
        *out = static_cast<cITSUIPhoneBookEntryNeighbor *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

int8_t cTSUIPhoneBookEntryNeighbor::CompareByName(cITSUIPhoneBookEntryNeighbor *other)
{
    if (!other) return 0;
    const int lastCmp = _stricmp(mLastName.ToChar(), other->GetLastName()->ToChar());
    if (static_cast<int8_t>(lastCmp) != 0) {
        return static_cast<int8_t>(lastCmp);
    }
    return static_cast<int8_t>(_stricmp(mFirstName.ToChar(), other->GetFirstName()->ToChar()));
}

int8_t cTSUIPhoneBookEntryNeighbor::CompareByRelationship(cITSUIPhoneBookEntryNeighbor *other)
{
    if (!other) return 0;

    if (!mUnidentified8E && !mUnidentified8F) {
        if (other->GetUnidentified8E() || other->GetUnidentified8F()) {
            return 1;
        }
    } else {
        if (!other->GetUnidentified8E() && !other->GetUnidentified8F()) {
            return -1;
        }
    }

    if (mRelationshipScore < other->GetRelationshipScore()) {
        return 1;
    }
    if (mRelationshipScore > other->GetRelationshipScore()) {
        return -1;
    }
    return CompareByName(other);
}

int8_t cTSUIPhoneBookEntryNeighbor::CompareBySortValue(cITSUIPhoneBookEntryNeighbor *other)
{
    if (!other) return 0;

    if (mSortValue < other->GetSortValue()) {
        return 1;
    }
    if (mSortValue > other->GetSortValue()) {
        return -1;
    }
    return CompareByName(other);
}

cTSUIPhoneBookEntryNeighbor *__fastcall cTSUIPhoneBookEntryNeighborAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSUIPhoneBookEntryNeighbor();
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::Destruct(Self *self, void *)
{
    self->cTSUIPhoneBookEntryNeighbor::~cTSUIPhoneBookEntryNeighbor();
}

cTSUIPhoneBookEntryNeighbor *__fastcall cTSUIPhoneBookEntryNeighborAdapters::DeletingDestruct(Self *self, void *,
                                                                                              uint32_t flags)
{
    self->cTSUIPhoneBookEntryNeighbor::~cTSUIPhoneBookEntryNeighbor();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSUIPhoneBookEntryNeighborAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSUIPhoneBookEntryNeighbor::QueryInterface(riid, out);
}

bool __fastcall cTSUIPhoneBookEntryNeighborAdapters::GetFlag8D(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::GetUnidentified8D();
}

bool __fastcall cTSUIPhoneBookEntryNeighborAdapters::GetFlag8E(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::GetUnidentified8E();
}

bool __fastcall cTSUIPhoneBookEntryNeighborAdapters::GetFlag8F(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::GetUnidentified8F();
}

cIGZString &__fastcall cTSUIPhoneBookEntryNeighborAdapters::SetExtraText(Face *face, void *, const cIGZString &text)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetExtraText(text);
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::SetFlag8C(Face *face, void *, bool value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetUnidentified8C(value);
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::SetFlag8D(Face *face, void *, bool value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetUnidentified8D(value);
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::SetFlag8E(Face *face, void *, bool value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetUnidentified8E(value);
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::SetFlag8F(Face *face, void *, bool value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetUnidentified8F(value);
}

void __fastcall cTSUIPhoneBookEntryNeighborAdapters::SetSortValue(Face *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::SetSortValue(value);
}

int8_t __fastcall cTSUIPhoneBookEntryNeighborAdapters::CompareByRelationship(Face *face, void *, Face *other)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::CompareByRelationship(
        other);
}

int8_t __fastcall cTSUIPhoneBookEntryNeighborAdapters::CompareBySortValue(Face *face, void *, Face *other)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUIPhoneBookEntryNeighbor::CompareBySortValue(
        other);
}
