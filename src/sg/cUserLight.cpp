// nTSSG::cUserLight (lane 261125d): see the header.
#include "sg/cUserLight.h"

#include "game/game.h"

#pragma comment(linker, "/alternatename:_cUserLight_Constructor=??0cUserLight@nTSSG@@QAE@XZ")

extern "C" const int cUserLight_Anchor = 1;

namespace nTSSG {

static_assert(sizeof(cUserLight) == cUserLight::kSize, "cUserLight size");
static_assert(offsetof(cUserLight, mKind) == 0x4c, "cUserLight kind");
static_assert(offsetof(cUserLight, mHasBlend) == 0x50, "cUserLight has blend");
static_assert(offsetof(cUserLight, mBlend) == 0x54, "cUserLight blend state");

// The blend state's default, field by field as the original's (the header's padding byte +0x59 is never written).
cUserLight::cUserLight() : mKind(kDefaultKind), mHasBlend(false)
{
    mBlend.mId = kAlphaBlendId;
    mBlend.mSize = sizeof(nGZGraphic4::cAlphaBlendState);
    mBlend.mEnabled = 0;
    mBlend.mSource = 1;
    mBlend.mDest = 0;
    mBlend.mOperation = 0;
}

// The blend state's destructor leaves the cStateHeader vtable behind, as every render state's does.
cUserLight::~cUserLight() = default;

void cUserLight::SetKind(uint32_t kind) { mKind = kind; }

void cUserLight::SetBlendState(const nGZGraphic4::cAlphaBlendState *state)
{
    mHasBlend = true;
    mBlend.mId = state->mId;
    mBlend.mSize = state->mSize;
    mBlend.mEnabled = state->mEnabled;
    mBlend.mSource = state->mSource;
    mBlend.mDest = state->mDest;
    mBlend.mOperation = state->mOperation;
}

// ORIGINAL-BUG: as cShadeLight::Clone, iid and out are ignored: the clone is never viewed as `iid` or handed out, so it
// leaks at count 0 and *out keeps whatever it held. Only the kind is copied; the blend state stays the new light's.
void cUserLight::Clone(uint32_t mode, uint32_t, void **, cINodeCloneContext *)
{
    cUserLight *const clone = new cUserLight();
    clone->mKind = mKind;
    // The mode and the context change nothing. cObjectGraphNodeImpl::CopyTo (0xa34f20) reads only its source and
    // target before `ret 0x10`. The original's light copy 0x3a57a0 does not even forward the mode: it pushes the
    // target's Impl in that slot.
    mImpl.CopyTo(this, clone, mode, nullptr);
}

} // namespace nTSSG
