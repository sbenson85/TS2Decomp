// 0x7530e8, 0x752b21, 0x5ff7ab (1.18.0.187).
#include "ui/CoatEquality.h"

#include <new>

namespace nTSCASCore {

bool operator==(const CoatLayer &a, const CoatLayer &b)
{
    return a.mTexture.mString == b.mTexture.mString && a.mMask.mString == b.mMask.mString && a.mMaskAmount == b.mMaskAmount;
}

bool operator==(const CoatShapeMod &a, const CoatShapeMod &b)
{
    return a.mName.mString == b.mName.mString && a.mAmount == b.mAmount;
}

bool __fastcall CoatEqualityAdapters::SameLayer(const CoatLayer *self, void *, const CoatLayer *other)
{
    return *self == *other;
}

// 0x5ff7ab: the copy constructor the compiler writes, as code that copies a list of shape changes calls it.
CoatShapeMod *CopyCoatShapeMod(CoatShapeMod *place, const CoatShapeMod &source) { return ::new (place) CoatShapeMod(source); }

CoatShapeMod *__fastcall CoatEqualityAdapters::CopyShapeMod(CoatShapeMod *self, void *, const CoatShapeMod *source)
{
    return CopyCoatShapeMod(self, *source);
}

} // namespace nTSCASCore
