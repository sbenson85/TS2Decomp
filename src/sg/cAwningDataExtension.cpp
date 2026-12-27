// nTSSG::cAwningDataExtension (lane 261207c). Layout: src/sg/cAwningDataExtension.h.
#include "sg/cAwningDataExtension.h"

#include <cstddef>
#include <cstring>
#include <new>

namespace nTSSG {

static_assert(sizeof(cAwningDataExtension) == 0x34, "cAwningDataExtension size (the deleting destructor frees 0x34)");
static_assert(offsetof(cAwningDataExtension, mTile) == 0x1c, "cAwningDataExtension tile");
static_assert(offsetof(cAwningDataExtension, mNode) == 0x28, "cAwningDataExtension node");

// 0x3349f0: the extension's own interface, else cExtension's. A null out answers false.
bool cAwningDataExtension::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIAwningDataExtension::kIid) return cExtension::QueryInterface(iid, out);
    *out = static_cast<cIAwningDataExtension *>(this);
    AddRef();
    return true;
}

uint32_t cAwningDataExtension::AddRef() { return cExtension::AddRef(); }
uint32_t cAwningDataExtension::Release() { return cExtension::Release(); }

nGZSceneGraph::cIExtension *cAwningDataExtension::AsExtension() { return this; }

// 0x334380
nGZSceneGraph::cIObjectGraphNode *cAwningDataExtension::GetData(AwningCell *tile)
{
    *tile = mTile;
    return mNode;
}

// 0x334c10
void cAwningDataExtension::SetData(const AwningCell &tile, nGZSceneGraph::cIObjectGraphNode *node)
{
    mTile = tile;
    mNode = node;
}

nGZSceneGraph::cIExtension *cAwningDataExtension::Clone() { return nullptr; }

// 0x335077
bool cAwningDataExtension::IsKindOf(uint32_t iid)
{
    return iid == cIAwningDataExtension::kIid || cExtension::IsKindOf(iid);
}

bool cAwningDataExtension::IsPersistent() { return false; }

// 0x3342e2
const char *cAwningDataExtension::GetTypeName() { return "Awningdata"; }

namespace {

constexpr int kReferentOffset = nGZSceneGraph::cExtension::kReferentOffset;
constexpr int kBaseOffset = 0x30; // the virtual base cIExtension in a cAwningDataExtension

cAwningDataExtension *FromReferent(void *face)
{
    return reinterpret_cast<cAwningDataExtension *>(static_cast<uint8_t *>(face) - kReferentOffset);
}

// A vtordisp thunk's adjustment (the displacement word before the virtual base), then the base's place in the object.
cAwningDataExtension *FromBase(void *base)
{
    uint8_t *const p = static_cast<uint8_t *>(base);
    int32_t displacement;
    std::memcpy(&displacement, p - sizeof(displacement), sizeof(displacement));
    return reinterpret_cast<cAwningDataExtension *>(p - displacement - kBaseOffset);
}

cAwningDataExtension *FromFace(cIAwningDataExtension *face) { return static_cast<cAwningDataExtension *>(face); }

} // namespace

void *__fastcall cAwningDataExtensionAdapters::DeletingDestruct(cAwningDataExtension *self, void *, uint32_t flags)
{
    self->cAwningDataExtension::~cAwningDataExtension();
    if (flags & 1) ::operator delete(self, sizeof(cAwningDataExtension));
    return self;
}

bool __fastcall cAwningDataExtensionAdapters::QueryInterface(void *referent, void *, uint32_t iid, void **out)
{
    return FromReferent(referent)->cAwningDataExtension::QueryInterface(iid, out);
}

nGZSceneGraph::cIObjectGraphNode *__fastcall cAwningDataExtensionAdapters::GetData(cIAwningDataExtension *face, void *,
                                                                                   AwningCell *tile)
{
    return FromFace(face)->cAwningDataExtension::GetData(tile);
}

void __fastcall cAwningDataExtensionAdapters::SetData(cIAwningDataExtension *face, void *, const AwningCell *tile,
                                                      nGZSceneGraph::cIObjectGraphNode *node)
{
    FromFace(face)->cAwningDataExtension::SetData(*tile, node);
}

bool __fastcall cAwningDataExtensionAdapters::IsKindOf(void *base, void *, uint32_t iid)
{
    return FromBase(base)->cAwningDataExtension::IsKindOf(iid);
}

const char *__fastcall cAwningDataExtensionAdapters::GetTypeName(void *base, void *)
{
    return FromBase(base)->cAwningDataExtension::GetTypeName();
}

} // namespace nTSSG
