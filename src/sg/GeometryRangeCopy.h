#pragma once
// A counted geometry range appended to a vector of its elements (lane 261112m, row LT2c3d). The game has one instance per
// element size, both __cdecl (range, vector) with a plain ret:
//   0x2987e0 (172 B): cVector<3> (12-byte elements); called by cNHoodTerrain's mesh builder 0x29de40 (positions, normals).
//   0x298730 (168 B): cVector<2> (8-byte elements); called by 0x29de40 (texture coordinates) and the world lot's 0x3bbf30.
// The range is used in place: its cursor is first brought back to begin (SourcedRef::Sync's steps, inlined in the game:
// unless the cursor's slot 4 accepts begin, begin's slot 3 clone becomes the cursor, the clone counted and the old one
// released, nothing when the same), then each element up to the end (slot 4 against mEnd) is read by slot 5 into a local
// and pushed (std::vector's own growth: the reallocate helpers 0x2991a0 / 0x2990a0 are library), and the cursor stepped by
// slot 6. No reference is taken on the ends.
#include "sg/cGeometryIterators.h"
#include "sg/cLotImposterDisplay.h" // nTSSG::SourcedRef

#include <vector>

namespace nGZSceneGraph {

template <int N>
inline void AppendGeometryRange(cGeometryRange<cGeometryVector<N>> *range, std::vector<cGeometryVector<N>> *out)
{
    static_assert(sizeof(cGeometryRange<cGeometryVector<N>>) == sizeof(void *) * 3);
    reinterpret_cast<nTSSG::SourcedRef *>(range)->Sync();
    while (!range->mCurrent->IsEqual(range->mEnd)) {
        cGeometryVector<N> element = range->mCurrent->Get();
        out->push_back(element);
        range->mCurrent->Next();
    }
}

// The two hooked instances (src/ts/nTSSGNHoodOccupantManagerTerrain.cpp).
void __cdecl AppendVector3Range(cGeometryRange<cGeometryVector<3>> *range, std::vector<cGeometryVector<3>> *out);
void __cdecl AppendVector2Range(cGeometryRange<cGeometryVector<2>> *range, std::vector<cGeometryVector<2>> *out);

} // namespace nGZSceneGraph
