// cTSUIGroupInfo and cTSUIGroupNeighborInfo (src/ui/cTSUIGroupInfo.h). Built /O1 as the game's.
#include "ui/cTSUIGroupInfo.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSUIGroupInfo_vftable=??_7cTSUIGroupInfo@@6B@")
#pragma comment(linker, "/alternatename:_cTSUIGroupInfo_Constructor=??0cTSUIGroupInfo@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIGroupInfo_Destructor=??1cTSUIGroupInfo@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIGroupNeighborInfo_vftable=??_7cTSUIGroupNeighborInfo@@6B@")
#pragma comment(linker, "/alternatename:_cTSUIGroupNeighborInfo_Constructor=??0cTSUIGroupNeighborInfo@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIGroupNeighborInfo_Destructor=??1cTSUIGroupNeighborInfo@@UAE@XZ")

namespace {

// The letters' case aside; the original keeps the low byte of the C library's answer.
int8_t CompareNames(const cIGZString &a, const cIGZString &b)
{
    return static_cast<int8_t>(_stricmp(a.ToChar(), b.ToChar()));
}

} // namespace

cTSUIGroupInfo::cTSUIGroupInfo() {}

cTSUIGroupInfo::~cTSUIGroupInfo() {}

bool cTSUIGroupInfo::HasMember(int32_t personDataId) { return mMembers.find(personDataId) != mMembers.end(); }

int8_t cTSUIGroupInfo::Compare(cTSUIGroupInfo *other)
{
    return other != nullptr ? CompareNames(mName, *other->GetName()) : 0;
}

void cTSUIGroupInfo::ClearMembers() { mMembers.clear(); }

void cTSUIGroupInfo::AddMember(int32_t personDataId) { mMembers.insert(personDataId); }

void cTSUIGroupInfo::RemoveMember(int32_t personDataId) { mMembers.erase(personDataId); }

cTSUIGroupNeighborInfo::cTSUIGroupNeighborInfo() {}

cTSUIGroupNeighborInfo::~cTSUIGroupNeighborInfo() {}

cIGZString &cTSUIGroupNeighborInfo::SetLastName(const cIGZString &name) { return mLastName = name; }

cIGZString &cTSUIGroupNeighborInfo::SetFullName(const cIGZString &name) { return mFullName = name; }

cIGZString &cTSUIGroupNeighborInfo::SetLotName(const cIGZString &name) { return mLotName = name; }

int8_t cTSUIGroupNeighborInfo::Compare(cTSUIGroupNeighborInfo *other)
{
    if (other == nullptr) return 0;
    const int8_t byLastName = CompareNames(mLastName, *other->GetLastName());
    return byLastName != 0 ? byLastName : CompareNames(mFirstName, *other->GetFirstName());
}

// ---- Hook adapters --------------------------------------------------------------------------------------------------

using Group = cTSUIGroupInfoAdapters;
using Neighbor = cTSUIGroupNeighborInfoAdapters;

Group::Self *__fastcall Group::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Group::HasMember(Self *self, void *, int32_t personDataId) { return self->Self::HasMember(personDataId); }
int8_t __fastcall Group::Compare(Self *self, void *, Self *other) { return self->Self::Compare(other); }
void __fastcall Group::ClearMembers(Self *self) { self->Self::ClearMembers(); }
void __fastcall Group::AddMember(Self *self, void *, int32_t personDataId) { self->Self::AddMember(personDataId); }
void __fastcall Group::RemoveMember(Self *self, void *, int32_t personDataId) { self->Self::RemoveMember(personDataId); }

Neighbor::Self *__fastcall Neighbor::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
cIGZString *__fastcall Neighbor::SetLastName(Self *self, void *, const cIGZString &name)
{
    return &self->Self::SetLastName(name);
}
cIGZString *__fastcall Neighbor::SetFullName(Self *self, void *, const cIGZString &name)
{
    return &self->Self::SetFullName(name);
}
cIGZString *__fastcall Neighbor::SetLotName(Self *self, void *, const cIGZString &name)
{
    return &self->Self::SetLotName(name);
}
int8_t __fastcall Neighbor::Compare(Self *self, void *, Self *other) { return self->Self::Compare(other); }
