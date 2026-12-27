// cTSWinProcPOVFamilyTree: the game's RVAs (src/ui/cTSWinProcPOVFamilyTree.h).
#include "ui/cTSWinProcPOVFamilyTree.h"

using Adapters = cTSWinProcPOVFamilyTreeAdapters;

void __fastcall Adapters::DestructPerson(Person *person) { person->~Person(); }
Adapters::Person *__fastcall Adapters::AssignPerson(Person *person, void *, const Person *other)
{
    return &(*person = *other);
}
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cTSWinProcPOVFamilyTree();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::ShowPerson(Self *self, void *, uint32_t personDataId)
{
    return self->Self::ShowPerson(personDataId);
}
void __fastcall Adapters::SetView(Face *face, void *, cIGZUnknown *window, uint32_t personDataId)
{
    static_cast<Self *>(face)->Self::SetView(window, personDataId);
}
void __fastcall Adapters::RegisterButton(Self *self, void *, uint32_t buttonId, Self::ButtonHandler handler)
{
    self->Self::RegisterButton(buttonId, handler);
}
void __fastcall Adapters::CollectPeople(Self *self)
{
    self->Self::CollectPeople();
}
bool __fastcall Adapters::AddPerson(Self *self, void *, uint32_t id, IdVector *ids)
{
    return self->Self::AddPerson(id, ids);
}
bool __fastcall Adapters::AddSpouse(Self *self, void *, uint32_t id, IdVector *ids)
{
    return self->Self::AddSpouse(id, ids);
}
bool __fastcall Adapters::AddSiblings(Self *self, void *, uint32_t id, IdVector *ids)
{
    return self->Self::AddSiblings(id, ids);
}
Adapters::Person *__fastcall Adapters::FindPerson(Self *self, void *, uint32_t id)
{
    return self->Self::FindPerson(id);
}
bool __fastcall Adapters::AreSpouses(Self *self, void *, uint32_t first, uint32_t second)
{
    return self->Self::AreSpouses(first, second);
}
bool __fastcall Adapters::GetParents(Self *self, void *, uint32_t id, uint32_t *mother, uint32_t *father)
{
    return self->Self::GetParents(id, mother, father);
}
bool __fastcall Adapters::CollectChildren(Self *self, void *, uint32_t first, uint32_t second, IdVector *children,
                                          bool notShared)
{
    return self->Self::CollectChildren(first, second, *children, notShared);
}
void __fastcall Adapters::Build(Self *self)
{
    self->Self::Build();
}
ifaces::cIGZWin *__fastcall Adapters::CreatePersonWindow(Self *self, void *, const Person *person, int32_t x, int32_t y)
{
    return self->Self::CreatePersonWindow(person, x, y);
}
void __fastcall Adapters::FillPersonWindow(Self *self, void *, const Person *person, ifaces::cIGZWin *window)
{
    self->Self::FillPersonWindow(person, window);
}
void __fastcall Adapters::Layout(Self *self, void *, int32_t x, int32_t y)
{
    self->Self::Layout(x, y);
}
cGZRect *__fastcall Adapters::PlaceCouple(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t first,
                                          uint32_t second, bool centerFirst, bool centerSecond)
{
    *out = self->Self::PlaceCouple(x, y, first, second, centerFirst, centerSecond);
    return out;
}
cGZRect *__fastcall Adapters::PlaceAncestors(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t id,
                                             uint32_t generations)
{
    *out = self->Self::PlaceAncestors(x, y, id, generations);
    return out;
}
cGZRect *__fastcall Adapters::PlaceDescendants(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t id,
                                               uint32_t spouse, uint32_t generations, bool toRight, bool notShared)
{
    *out = self->Self::PlaceDescendants(x, y, id, spouse, generations, toRight, notShared);
    return out;
}
cGZRect *__fastcall Adapters::ConnectPeople(Self *self, void *, cGZRect *out, const Person *a, const Person *b,
                                            bool above, bool centerA, bool centerB)
{
    *out = self->Self::ConnectPeople(a, b, above, centerA, centerB);
    return out;
}
cGZRect *__fastcall Adapters::ConnectHorizontally(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                                  bool above)
{
    *out = self->Self::ConnectHorizontally(*a, *b, above);
    return out;
}
cGZRect *__fastcall Adapters::ConnectVertically(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b)
{
    *out = self->Self::ConnectVertically(*a, *b);
    return out;
}
bool __fastcall Adapters::CreateCornerImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId)
{
    return self->Self::CreateCornerImage(iid, out, imageId);
}
bool __fastcall Adapters::CreateLineImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId)
{
    return self->Self::CreateLineImage(iid, out, imageId);
}
