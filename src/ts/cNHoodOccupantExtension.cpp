// nTSSG::cNHoodOccupantExtension. Layout: src/ts/cNHoodOccupantExtension.h.
#include "ts/cNHoodOccupantExtension.h"

#include <cstddef>

namespace nTSSG {

static_assert(sizeof(cNHoodOccupantExtension) == cNHoodOccupantExtension::kSize, "cNHoodOccupantExtension size");
static_assert(offsetof(cNHoodOccupantExtension, mOccupant) == 0x1c, "cNHoodOccupantExtension::mOccupant");

cNHoodOccupantExtension::~cNHoodOccupantExtension()
{
    if (mOccupant) mOccupant->Release();
}

bool cNHoodOccupantExtension::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) {
        return false;
    }
    if (iid != cINHoodOccupantExtension::kIid) {
        return cExtension::QueryInterface(iid, out);
    }
    *out = static_cast<cINHoodOccupantExtension *>(this);
    AddRef();
    return true;
}

uint32_t cNHoodOccupantExtension::AddRef() { return cExtension::AddRef(); }

uint32_t cNHoodOccupantExtension::Release() { return cExtension::Release(); }

nGZSceneGraph::cIExtension *cNHoodOccupantExtension::AsExtension() { return this; }

cIGZUnknown *cNHoodOccupantExtension::GetOccupant() { return mOccupant; }

void cNHoodOccupantExtension::SetOccupant(cIGZUnknown *occupant)
{
    cIGZUnknown *old = mOccupant;
    if (occupant == old) return;
    if (occupant) occupant->AddRef();
    mOccupant = occupant;
    if (old) old->Release();
}

nGZSceneGraph::cIExtension *cNHoodOccupantExtension::Clone() { return nullptr; }

bool cNHoodOccupantExtension::IsKindOf(uint32_t iid)
{
    return iid == cINHoodOccupantExtension::kIid || cExtension::IsKindOf(iid);
}

bool cNHoodOccupantExtension::IsPersistent() { return false; }

const char *cNHoodOccupantExtension::GetTypeName() { return "nhoodOcc"; }

} // namespace nTSSG
