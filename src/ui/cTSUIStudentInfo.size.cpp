// A row of the dialog that sends Sims to college (src/ui/cTSUIStudentInfo.h). Built /O1 as the game's.
#include "ui/cTSUIStudentInfo.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSUIStudentInfo_vftable=??_7cTSUIStudentInfo@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIStudentInfo_face_vftable=??_7cTSUIStudentInfo@@6BcITSUIStudentInfo@@@")
#pragma comment(linker, "/alternatename:_cTSUIStudentInfo_Constructor=??0cTSUIStudentInfo@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIStudentInfo_Destructor=??1cTSUIStudentInfo@@UAE@XZ")

cTSUIStudentInfo::cTSUIStudentInfo() {}

cTSUIStudentInfo::~cTSUIStudentInfo() noexcept {}

bool cTSUIStudentInfo::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSUIStudentInfo::kIID) return cRZUnknown::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSUIStudentInfo *>(this);
    AddRef();
    return true;
}

int8_t cTSUIStudentInfo::Compare(cITSUIStudentInfo *other)
{
    if (other == nullptr) return 0;
    const auto byLastName = static_cast<int8_t>(_stricmp(mLastName.ToChar(), other->GetLastName()->ToChar()));
    if (byLastName != 0) return byLastName;
    return static_cast<int8_t>(_stricmp(mFirstName.ToChar(), other->GetFirstName()->ToChar()));
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSUIStudentInfoAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

cTSUIStudentInfo *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUIStudentInfo::~cTSUIStudentInfo();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}
