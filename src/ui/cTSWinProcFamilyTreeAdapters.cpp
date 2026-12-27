// cTSWinProcFamilyTree: the hooks' adapters (src/ui/cTSWinProcFamilyTree.h).
#include "ui/cTSWinProcFamilyTree.h"

#include "ifaces/cIGZWin.h"

#include <new>

using Adapters = cTSWinProcFamilyTreeAdapters;
using Person = cTSWinProcFamilyTree::Person;

Person *__fastcall Adapters::ConstructPerson(void *memory) { return ::new (memory) Person; }
void __fastcall Adapters::DestructPerson(Person *person) { person->~Person(); }
Person *__fastcall Adapters::AssignPerson(Person *person, void *, const Person *other) { return &(*person = *other); }

cTSWinProcFamilyTree *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcFamilyTree::~cTSWinProcFamilyTree(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

// ---- the slots of the first face ------------------------------------------------------------------------------------
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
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
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

// ---- the slots of the +8 face ---------------------------------------------------------------------------------------
void __fastcall Adapters::Init(Face *face, void *, ifaces::cIGZWin *owner, ifaces::cIGZWin *treeWindow,
                               const IdList *ids, bool center, bool draggable)
{
    static_cast<Self *>(face)->Self::Init(owner, treeWindow, *ids, center, draggable);
}
void __fastcall Adapters::Rebuild(Face *face) { static_cast<Self *>(face)->Self::Rebuild(); }
void __fastcall Adapters::Clear(Face *face) { static_cast<Self *>(face)->Self::Clear(); }
void __fastcall Adapters::SetEditing(Face *face, void *, bool editing, ifaces::cIGZWin *source)
{
    static_cast<Self *>(face)->Self::SetEditing(editing, source);
}
void __fastcall Adapters::EditRelationship(Face *face, void *, uint32_t first, uint32_t second)
{
    static_cast<Self *>(face)->Self::EditRelationship(first, second);
}
bool __fastcall Adapters::CanRelate(Face *face, void *, uint32_t first, uint32_t second)
{
    return static_cast<Self *>(face)->Self::CanRelate(first, second);
}

// ---- helpers --------------------------------------------------------------------------------------------------------
bool __fastcall Adapters::Select(Self *self, void *, uint32_t id)
{
    return self->Self::Select(id);
}
void __fastcall Adapters::RegisterButton(Self *self, void *, uint32_t buttonId, Self::ButtonHandler handler)
{
    self->Self::RegisterButton(buttonId, handler);
}
void __fastcall Adapters::OnAccept(Self *self, void *, ifaces::cIGZWin *window, uint32_t buttonId)
{
    self->Self::OnAccept(window, buttonId);
}
Person *__fastcall Adapters::FindPerson(Self *self, void *, uint32_t id)
{
    return self->Self::FindPerson(id);
}
Person *__fastcall Adapters::FindTied(Self *self, void *, uint32_t id, FamilyTieType type)
{
    return self->Self::FindTied(id, type);
}
uint32_t __fastcall Adapters::GetSpouseId(Self *self, void *, uint32_t id)
{
    return self->Self::GetSpouseId(id);
}
int32_t __fastcall Adapters::CountChildren(Self *self, void *, uint32_t id)
{
    return self->Self::CountChildren(id);
}
void __fastcall Adapters::RemoveAllTies(Self *self, void *, uint32_t id)
{
    self->Self::RemoveAllTies(id);
}
bool __fastcall Adapters::GetTieBetween(Self *self, void *, uint32_t first, uint32_t second, uint16_t *type)
{
    return self->Self::GetTieBetween(first, second, type);
}
ifaces::cIGZWin *__fastcall Adapters::CreatePersonWindow(Self *self, void *, const Person *person, int32_t x, int32_t y)
{
    return self->Self::CreatePersonWindow(*person, x, y);
}
uint32_t __fastcall Adapters::PickNext(Self *self, void *, const IdList *ids, bool rootsFirst)
{
    return self->Self::PickNext(*ids, rootsFirst);
}
bool __fastcall Adapters::HasPlacedRelative(Self *self, void *, uint32_t id)
{
    return self->Self::HasPlacedRelative(id);
}
cGZRect *__fastcall Adapters::PlacePerson(Self *self, void *, cGZRect *out, uint32_t id, int32_t x, int32_t y)
{
    *out = self->Self::PlacePerson(id, x, y);
    return out;
}
cGZRect *__fastcall Adapters::PlaceSpouse(Self *self, void *, cGZRect *out, uint32_t id, int32_t x, int32_t y)
{
    *out = self->Self::PlaceSpouse(id, x, y);
    return out;
}
cGZRect *__fastcall Adapters::PlaceRow(Self *self, void *, cGZRect *out, int32_t x, int32_t y, const SimIdVector *ids)
{
    *out = self->Self::PlaceRow(x, y, *ids);
    return out;
}
void __fastcall Adapters::CollectDescendants(Self *self, void *, uint32_t id, IdList *out, bool withSpouse)
{
    self->Self::CollectDescendants(id, *out, withSpouse);
}
cGZRect *__fastcall Adapters::GetSubtreeArea(Self *self, void *, cGZRect *out, uint32_t id, bool withSpouse)
{
    *out = self->Self::GetSubtreeArea(id, withSpouse);
    return out;
}
bool __fastcall Adapters::CompactLeft(Self *self, void *, int32_t minX, uint32_t id, bool withDescendants)
{
    return self->Self::CompactLeft(minX, id, withDescendants);
}
bool __fastcall Adapters::CompactFamilyLeft(Self *self, void *, uint32_t id)
{
    return self->Self::CompactFamilyLeft(id);
}
cGZRect *__fastcall Adapters::ConnectSiblings(Self *self, void *, cGZRect *out)
{
    *out = self->Self::ConnectSiblings();
    return out;
}
cGZRect *__fastcall Adapters::ConnectCouples(Self *self, void *, cGZRect *out)
{
    *out = self->Self::ConnectCouples();
    return out;
}
cGZRect *__fastcall Adapters::ConnectParents(Self *self, void *, cGZRect *out)
{
    *out = self->Self::ConnectParents();
    return out;
}
cGZRect *__fastcall Adapters::ConnectAreas(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                           bool above, bool centerA, bool centerB)
{
    *out = self->Self::ConnectAreas(*a, *b, above, centerA, centerB);
    return out;
}
cGZRect *__fastcall Adapters::ConnectHorizontally(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                                  bool above, bool measureOnly)
{
    *out = self->Self::ConnectHorizontally(*a, *b, above, measureOnly);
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
