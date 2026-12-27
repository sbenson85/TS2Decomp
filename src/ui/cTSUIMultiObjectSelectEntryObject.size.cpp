// cTSUIMultiObjectSelectEntryObject (src/ui/cTSUIMultiObjectSelectEntryObject.h). Built /O1 as the game's.
#include "ui/cTSUIMultiObjectSelectEntryObject.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_cTSUIMultiObjectSelectEntryObject_Constructor=??0cTSUIMultiObjectSelectEntryObject@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIMultiObjectSelectEntryObject_Destructor=??1cTSUIMultiObjectSelectEntryObject@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIMultiObjectSelectEntryObject_vftable=??_7cTSUIMultiObjectSelectEntryObject@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIMultiObjectSelectEntryObject_face_vftable=??_7cTSUIMultiObjectSelectEntryObject@@6BcITSUIMultiObjectSelectEntryObject@@@")

cTSUIMultiObjectSelectEntryObject::cTSUIMultiObjectSelectEntryObject() {}

cTSUIMultiObjectSelectEntryObject::~cTSUIMultiObjectSelectEntryObject() {}

bool cTSUIMultiObjectSelectEntryObject::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSUIMultiObjectSelectEntryObject::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSUIMultiObjectSelectEntryObject *>(this);
    AddRef();
    return true;
}

int8_t cTSUIMultiObjectSelectEntryObject::Compare(cITSUIMultiObjectSelectEntryObject *other)
{
    if (!other) return 0;
    return static_cast<int8_t>(_stricmp(mName.ToChar(), other->GetName()->ToChar()));
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSUIMultiObjectSelectEntryObjectAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->Self::QueryInterface(riid, out);
}
cTSUIMultiObjectSelectEntryObject *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUIMultiObjectSelectEntryObject::~cTSUIMultiObjectSelectEntryObject(); // not through the table: its slot 3
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
int8_t __fastcall Adapters::Compare(Face *face, void *, Face *other)
{
    return static_cast<Self *>(face)->Self::Compare(other);
}
