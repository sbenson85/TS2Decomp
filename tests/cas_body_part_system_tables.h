#pragma once
// The containers of a cTSCASBodyPartSystem, filled at random and compared as a whole: the fixture for its functions that
// keep, drop or look up what the system knows of the parts (resets, snapshots, the age, ForgetParts, ...). Each side's World
// (cas_body_part_system.h) gets containers of its own, equal for equal seeds, over a pool of a few parts, names and levels
// so that lookups hit. What a container holds a counted reference to is a CountedFake, whose count is part of the state.
#include "cas_body_part_system.h"

#include <memory>

namespace bpt {

// An object with only AddRef and Release (slots 1, 2), for the references the containers hold. Never freed by Release.
struct CountedFake {
    const void *const *mVTable;
    int32_t mCount = 0;
    uint32_t mId = 0;
};

struct Fakes {
    std::vector<std::unique_ptr<CountedFake>> mObjects;
    CountedFake *New();
};

// Random contents for one container, which may already have some.
void Fill(nTSCASCore::OffsetLimitTable &limits, std::mt19937 &rng);
void Fill(nTSCASCore::ResourceMap &resources, std::mt19937 &rng, Fakes &fakes);
void Fill(nTSCASCore::cTSCASLockedObjectManager &objects, std::mt19937 &rng, Fakes &fakes);

// Random contents for a system's containers, which exist and are empty (but for the lists, which it appends to).
void FillContainers(Iface &system, std::mt19937 &rng, Fakes &fakes);

// While alive, a world's container members are the system's real containers with random contents. Construct it from the
// same `seed` on both sides, before the call under test; the destructor empties them and gives the members the scenario's
// bytes back, for the comparison of the rest of the object.
class Tables {
public:
    Tables(World &w, const Scenario &sc, uint32_t seed);
    Tables(const Tables &) = delete;
    Tables &operator=(const Tables &) = delete;
    ~Tables();

    // Everything in every container, the counts of the fakes, the name and the lists.
    uint64_t State() const;

private:
    Iface *mFace;
    std::vector<uint8_t> mSaved;
    Fakes mFakes;
};

// The image's operator new and sized delete stood in for by ours, whose blocks the containers' headers are.
struct ImageHeap {
    Redirect mNew, mDelete;
    explicit ImageHeap(difftest::Context &ctx);
};

} // namespace bpt
