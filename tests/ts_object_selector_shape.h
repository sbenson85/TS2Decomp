#pragma once
// Shared by the cTSObjectSelector tests (tests/ts_object_selector.cpp): the class in the standalone shape
// (docs/standalone-shape.md). The original side's selector is built by the original factory 0x4d9870 (the game's vtables), ours
// by our Create (the factory hook's entry: our vtables); each slot is called through the object's own vtable of its face, so
// both tables are exercised. The adapter route (slot 65's RVA hook) runs the adapter on an object built by the original
// factory, with copies of the game's vtables whose slot 65 is a counting trap.
// Vtable words are the only bytes normalised: the game's vtable of face f, ours of face f and the trap copy of face f compare
// as one code.
#include "difftest.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cTSObjectSelector.h"

#include <cstdint>

namespace selshape {

constexpr unsigned kFaces = 2;
constexpr uint32_t kFaceOffset[kFaces] = {0, objectselector::kPersistFace};
constexpr uint32_t kGameVTable[kFaces] = {cTSObjectSelector::kOriginalVTable, cTSObjectSelector::kOriginalPersistVTable};
constexpr unsigned kSlotCount[kFaces] = {81, 12};
constexpr unsigned kMaxSlots = 81;

using shape::P;

// Our class's vtables (the words our constructor stores), read once.
inline const shape::OurTables<kFaces> &Ours() { return shape::Ours<cTSObjectSelector>(kFaceOffset); }

// The faces of our class sit where the original's do.
inline bool FacesWhereExpected(cTSObjectSelector *s)
{
    auto at = [&](const void *face) { return uint32_t(static_cast<const uint8_t *>(face) - reinterpret_cast<uint8_t *>(s)); };
    return at(static_cast<cITSObjectSelector *>(s)) == kFaceOffset[0] &&
           at(static_cast<cIGZPersistResource *>(s)) == kFaceOffset[1];
}

// ---- traps ----

inline int gTrapHits = 0;
inline void *gCopies[kFaces][kMaxSlots];

inline void *TrapFor(unsigned words) { return shape::TrapFor<shape::Count<gTrapHits>>(words); }

// Gives the object copies of the game's two vtables with a trap (popping `words` stack words) wherever the game's holds `rva`.
inline void InstallTrap(void *object, uint32_t rva, unsigned words)
{
    const void *target = GameAddress<void>(rva);
    for (unsigned f = 0; f < kFaces; ++f) {
        void *const *game = shape::GameVTable(kGameVTable[f]);
        for (unsigned s = 0; s < kSlotCount[f]; ++s) gCopies[f][s] = game[s] == target ? TrapFor(words) : game[s];
        shape::VTableAt(object, kFaceOffset[f]) = gCopies[f];
    }
}

// Puts the game's vtables back (an object built by the original factory, after InstallTrap).
inline void RestoreGameVTables(void *object)
{
    for (unsigned f = 0; f < kFaces; ++f) shape::VTableAt(object, kFaceOffset[f]) = shape::GameVTable(kGameVTable[f]);
}

// ---- vtable words ----

inline uint32_t VtCode(uint32_t word)
{
    uint32_t ours[kFaces];
    for (unsigned f = 0; f < kFaces; ++f) ours[f] = P(Ours().face[f]);
    return shape::VtCode(word, kFaces, shape::GameTables{kGameVTable}, ours, gCopies);
}

// ---- calls ----

// The slot of a face's game vtable that holds the RVA (~0u when none does).
inline unsigned SlotOf(unsigned face, uint32_t rva) { return shape::SlotOf(kGameVTable[face], kSlotCount[face], rva); }

// Slot `slot` of the object's own vtable of `face`, with `words` dword arguments (at most three; a void slot's eax is
// whatever it was).
inline uint32_t CallSlotWords(void *object, unsigned face, unsigned slot, unsigned words, const uint32_t *a)
{
    void *self = static_cast<uint8_t *>(object) + kFaceOffset[face];
    void *fn = (*static_cast<void ***>(self))[slot];
    switch (words) {
    case 0: return reinterpret_cast<uint32_t(__thiscall *)(void *)>(fn)(self);
    case 1: return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t)>(fn)(self, a[0]);
    case 2: return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(fn)(self, a[0], a[1]);
    default: return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(fn)(self, a[0], a[1], a[2]);
    }
}

// A side's selector: the original factory's (game vtables) or ours.
inline void *MakeSide(difftest::Context &ctx, int side)
{
    return side == 0 ? ctx.Original<void *(__cdecl *)()>(0x4d9870)() : static_cast<void *>(cTSObjectSelector::Create());
}

// Destroys a selector through its own slot 78 (the scalar deleting destructor, freeing).
inline void Destroy(void *object)
{
    const uint32_t flags = 1;
    CallSlotWords(object, 0, 78, 1, &flags);
}

} // namespace selshape
