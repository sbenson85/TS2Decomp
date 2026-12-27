#pragma once
// nGZEvent::cAttributeIDIterator: the iterator over a counted id vector that every behaviour type's GetEventIds (slot 13)
// and the sound manager's GetRegisteredIds hand out in pairs (begin, end) to the range constructor 0x1a98e0.
// 16 bytes: the vtable, its own count (+4, starts at 0), the id vector it holds a reference on (+8, a
// cRZRefCountedT<std::vector<unsigned long>>, any cIGZUnknown), the position (+0xc, a pointer into the vector's ids).
//
// A real class: our objects carry our compiler's table (OwnVTable(); a vtable pair with 0xd9bd10, tests/vt_pairs.cpp;
// tools/matchcheck.py ties the two by the RTTI name). The game's constructor, copy constructor, destructors and the slots
// that are not folded with unrelated classes are hooked through cAttributeIDIteratorAdapters (src/hook/tables/
// cAttributeIDIterator.cpp), which run these members qualified on iterators the image's own code built (its
// GetEventIds bodies inline `operator new(0x10)` and the constructor, so the game's table is stored there).
//
// Slots (cIGZUnknown, then cIGZForwardIterator<unsigned long>): 0 QueryInterface 0x1a849d, 1 AddRef 0x148fb0, 2 Release
// 0x1a84c0, 3 Clone 0x1a8475, 4 IsEqual 0x178550, 5 Get 0x1a8492, 6 Next 0x1a8498, 7 the deleting destructor 0x1468b0.
// 0x1a849d, 0x148fb0, 0x1a84c0 and 0x178550 are folded with unrelated classes (shared_vf_*): ours only in our table.
#include "game/owned.h"
#include "gz/cGZEventReflector.h" // cIAttributeIDIterator
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nGZEvent {

class cAttributeIDIterator : public cIAttributeIDIterator {
public:
    static constexpr uint32_t kVTable = 0xd9bd10; // the game's
    static const void *OwnVTable();               // ours: the word our constructor stores

    // 0x1a9942 (ret 8 in the game): count 0, the ids referenced (when there are any), the position `cursor`.
    cAttributeIDIterator(cIGZUnknown *ids, const uint32_t *cursor);
    // 0x1a8434 (ret 4 in the game): the same ids (referenced again) and position, a count of 0.
    cAttributeIDIterator(const cAttributeIDIterator &source);
    // Slot 7 is the deleting destructor (0x1468b0); the destructor (0x1a8462) releases the ids.
    ~cAttributeIDIterator() override;
    cAttributeIDIterator &operator=(const cAttributeIDIterator &) = delete;

    bool QueryInterface(uint32_t riid, void **ppvObj) override;            // slot 0, 0x1a849d (folded; not hooked)
    uint32_t AddRef() override;                                            // slot 1, 0x148fb0 (folded; not hooked)
    uint32_t Release() override;                                           // slot 2, 0x1a84c0 (folded; not hooked)
    cIAttributeIDIterator *Clone() override;                               // slot 3, 0x1a8475
    bool IsEqual(const cIAttributeIDIterator *other) override;             // slot 4, 0x178550 (folded; not hooked)
    uint32_t Get() override;                                               // slot 5, 0x1a8492
    void Next() override;                                                  // slot 6, 0x1a8498

private:
    uint32_t mRefCount;  // +0x04
    cIGZUnknown *mIds;   // +0x08 referenced while held
    const uint32_t *mAt; // +0x0c
};
static_assert(sizeof(cAttributeIDIterator) == 0x10, "cAttributeIDIterator size");

// The game's RVAs for the constructors, the destructors and the unfolded slots (src/hook/tables/cAttributeIDIterator.cpp):
// `this` in ecx, each running the member qualified, never through the object's vtable.
struct cAttributeIDIteratorAdapters {
    using Self = cAttributeIDIterator;
    static Self *__fastcall Construct(Self *self, void *, cIGZUnknown *ids, const uint32_t *const *cursor);   // 0x1a9942 (ret 8)
    static Self *__fastcall CopyConstruct(Self *self, void *, const Self *source);                             // 0x1a8434 (ret 4)
    static void __fastcall Destructor(Self *self);                                                             // 0x1a8462
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                            // 0x1468b0 (ret 4)
    static cIAttributeIDIterator *__fastcall Clone(Self *self, void *);                                        // 0x1a8475
    static uint32_t __fastcall Get(Self *self, void *);                                                        // 0x1a8492
    static void __fastcall Next(Self *self, void *);                                                           // 0x1a8498
};

// What the GetEventIds bodies inline: `new` and the constructor.
inline cIAttributeIDIterator *NewAttributeIDIterator(cIGZUnknown *ids, const uint32_t *cursor)
{
    return new cAttributeIDIterator(ids, cursor);
}

extern "C" const OwnedVTable ts2_cAttributeIDIterator_vftable;
inline const void *cAttributeIDIterator::OwnVTable() { return &ts2_cAttributeIDIterator_vftable; }

} // namespace nGZEvent
