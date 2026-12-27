#pragma once
// The code of the roof types' constructors and virtual members, for stand-ins and direct calls: a constructor has no
// address in C++, and a pointer to a virtual member names the dispatch thunk instead of the body our direct calls reach.

#include <cstring>

#include "game/game.h"
#include "rz/cRZRefCount.h"
#include "vt_pairs.h"

#define ROOF_CODE(name, mangled)                                                                                       \
    __pragma(comment(linker, "/alternatename:_ts2code_" #name "=" mangled)) extern "C" void ts2code_##name()

ROOF_CODE(BaseRoofCtor, "??0cBaseRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0HE@Z");
ROOF_CODE(DiagonalGableCtor, "??0cDiagonalGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(DiagonalHalfGableCtor, "??0cDiagonalHalfGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(DiagonalHalfHippedCtor, "??0cDiagonalHalfHippedRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(DiagonalHippedCtor, "??0cDiagonalHippedRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(DiagonalTallGableCtor, "??0cDiagonalTallGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(DiagonalResizeHeights, "?ResizeHeights@cBaseDiagonalRoof@nTSWorld@@UAEXXZ");
ROOF_CODE(DiagonalGableHeights, "?BuildHeights@cDiagonalGableRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(DiagonalHalfGableHeights, "?BuildHeights@cDiagonalHalfGableRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(DiagonalHalfHippedHeights, "?BuildHeights@cDiagonalHalfHippedRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(DiagonalHippedHeights, "?BuildHeights@cDiagonalHippedRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(DiagonalTallGableHeights, "?BuildHeights@cDiagonalTallGableRoofType@nTSWorld@@UAEXXZ");

ROOF_CODE(DiagonalSetCorners, "?SetCorners@cBaseDiagonalRoof@nTSWorld@@UAEXABUtRoofCorner@2@0@Z");
ROOF_CODE(DiagonalHalfGableSetCorners, "?SetCorners@cDiagonalHalfGableRoofType@nTSWorld@@UAEXABUtRoofCorner@2@0@Z");
ROOF_CODE(ResizeHeights, "?ResizeHeights@cBaseRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(GableHeights, "?BuildHeights@cGableRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(HalfGableHeights, "?BuildHeights@cHalfGableRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(TallGableHeights, "?BuildHeights@cTallGableRoofType@nTSWorld@@UAEXXZ");

ROOF_CODE(GableCtor, "??0cGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(HalfGableCtor, "??0cHalfGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(TallGableCtor, "??0cTallGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(HippedCtor, "??0cHippedRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0H@Z");
ROOF_CODE(HalfHippedCtor, "??0cHalfHippedRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(MansardCtor, "??0cMansardRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(ConicalCtor, "??0cConicalRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(DomeCtor, "??0cDomeRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(OctogonalCtor, "??0cOctogonalRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0EH@Z");
ROOF_CODE(GlassGableCtor, "??0cGlassGableRoofType@nTSWorld@@QAE@IABUtRoofCorner@1@0@Z");
ROOF_CODE(HippedHeights, "?BuildHeights@cHippedRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(HalfHippedHeights, "?BuildHeights@cHalfHippedRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(MansardHeights, "?BuildHeights@cMansardRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(ConicalResizeHeights, "?ResizeHeights@cConicalRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(DomeResizeHeights, "?ResizeHeights@cDomeRoofType@nTSWorld@@UAEXXZ");
ROOF_CODE(OctogonalResizeHeights, "?ResizeHeights@cOctogonalRoofType@nTSWorld@@UAEXXZ");

#undef ROOF_CODE

namespace roofcode {
inline void *Of(void (*code)()) { return reinterpret_cast<void *>(code); }

// A destroyed roof type's +8 word. The original's destructor leaves the roof object's table there as it was; our
// compiler's stores a base roof object table. Nothing dispatches through a destroyed object, so tests that watch the
// word accept any roof object table (the game's, or ours through its pair) there.
inline bool IsRoofObjectTable(uint32_t word)
{
    const uint32_t game = vtpair::ToGame(word);
    for (uint32_t rva : {0xe03c8cu, 0xe03cf0u, 0xe03d5cu, 0xe03dc0u, 0xe03e90u, 0xe03f60u, 0xe04028u, 0xe04094u,
                         0xe04164u, 0xe041c8u, 0xe04234u, 0xe03ef4u, 0xe03fc4u, 0xe040f8u,
                         0xe04298u, 0xe042fcu, 0xe04360u, 0xe03e24u})
        if (game == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress(rva)))) return true;
    return false;
}
// The word at `offset` of an SG roof block as its tests record it: the inline type is at 0x14, its +8 at 0x1c. Only
// once the type is destroyed (its +0 holds the base roof type's table) is the +8 word taken as any roof object table.
inline uint32_t Destroyed(const uint8_t *block, uint32_t offset)
{
    uint32_t word, type;
    std::memcpy(&word, block + offset, sizeof word);
    std::memcpy(&type, block + 0x14, sizeof type);
    const uint32_t table = vtpair::ToGame(type);
    const bool gone = table == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress(0xe03c98u))) ||
                      table == static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress(cRZUnknown::kVTable)));
    return offset == 0x1c && gone && IsRoofObjectTable(word) ? 0x0f00f008u : word;
}
// The same for a bare roof type compared after its destructor: `before` is the seeded object, `original` and `ours`
// the two sides after. The original's word is the seed (a base's destructor) or the class's own roof object table (a
// derived type's); only then is ours' base table taken for it.
inline void AcceptDestroyedTable(const uint8_t *before, const uint8_t *original, uint8_t *ours)
{
    uint32_t was, theirs, mine;
    std::memcpy(&was, before + 8, sizeof was);
    std::memcpy(&theirs, original + 8, sizeof theirs);
    std::memcpy(&mine, ours + 8, sizeof mine);
    if ((theirs == was || IsRoofObjectTable(theirs)) && IsRoofObjectTable(mine))
        std::memcpy(ours + 8, &theirs, sizeof theirs);
}
} // namespace roofcode
