#pragma once
// What nTSSG::cAnimatable's playback slots share (src/sg/AnimatableStop.cpp, src/sg/AnimatablePlay.cpp; the look-at
// primitive, src/sg/AnimatableLookAt.cpp, uses the frame triple): the references and string locals as the original
// keeps them, and the inline definitions of cAnimatable's non-virtual playback helpers.
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cLocomotable.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/cRZString.h"
#include "sg/AnimPathsCommon.h"
#include "sg/cAnimatable.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoRequest.h"

#include <cstdint>
#include <cstring>

extern "C" uint32_t ts2_rva_10cca44;
extern "C" uint32_t ts2_rva_10cca48;

namespace nTSSG::playback {

inline uint32_t &PlayTrackIdCounter() { return ts2_rva_10cca44; }
inline uint32_t &ReachTrackIdCounter() { return ts2_rva_10cca48; }

using nGZSceneDBAnim::paths::AddRefThrough;
using nGZSceneDBAnim::paths::Bytes;
using nGZSceneDBAnim::paths::ReleaseThrough;
using nGZSceneDBAnim::paths::ThroughVbTable;

// Interface ids.
constexpr uint32_t kIidAnimated = 0x1aff3bd4;
constexpr uint32_t kIidSimObject = 0x5a69d3d5;

// The short fade (ticks), image constant 0xdb13fc.
constexpr float kShortFade = 233.33333f;

[[noreturn]] inline void Fail(int16_t code) { throw code; }

inline uint16_t Load16(const uint8_t *p)
{
    uint16_t v;
    std::memcpy(&v, p, 2);
    return v;
}

// A reference released through its own cIGZUnknown::Release (slot 2).
struct PlainRef {
    void *p = nullptr;
    PlainRef() = default;
    PlainRef(const PlainRef &) = delete;
    PlainRef &operator=(const PlainRef &) = delete;
    ~PlainRef()
    {
        if (p) static_cast<cIGZUnknown *>(p)->Release();
    }
    void **Out()
    {
        if (void *old = p) {
            p = nullptr;
            static_cast<cIGZUnknown *>(old)->Release();
        }
        return &p;
    }
};

// A counted interface reference released through its virtual base (word 1).
struct FaceRef {
    void *p = nullptr;
    FaceRef() = default;
    FaceRef(const FaceRef &) = delete;
    FaceRef &operator=(const FaceRef &) = delete;
    ~FaceRef()
    {
        if (p) ReleaseThrough(p);
    }
    // Holds `q` instead (counted first), releasing what was held.
    void Reset(void *q)
    {
        if (q == p) return;
        if (q) AddRefThrough(q);
        void *const old = p;
        p = q;
        if (old) ReleaseThrough(old);
    }
    // Releases what is held and hands out the empty holder (an out-argument).
    void **Out()
    {
        if (void *old = p) {
            p = nullptr;
            ReleaseThrough(old);
        }
        return &p;
    }
};

// A cRZString local, destroyed at scope end.
template <class T> union Unconstructed {
    T mValue;
    Unconstructed() {}
    ~Unconstructed() {}
    Unconstructed(const Unconstructed &) = delete;
    Unconstructed &operator=(const Unconstructed &) = delete;
};

// The running frame's triple (the `sim` argument of PlayAnimation and StartLookAt is the tree's stack frame,
// cTSTreeStackElem, vtable 0xdd771c): what a new track keeps in SetTreeFrame and the last three words of a track list
// event (cIAnimatable slot 1). The image asks the frame's GetWord1a, GetTreeId and GetNodeIndex in that order, none of
// them taking an argument, and pushes each result as it comes, so the call takes them reversed: (node index, tree id,
// word 1a), the first two signed words widened from their low 16 bits (cwde), the node index zero-extended.
struct FrameTriple {
    int32_t nodeIndex, treeId, callerFrame;
};
inline FrameTriple TripleOf(void *frame)
{
    ifaces::cTSTreeStackElem *const f = As<ifaces::cTSTreeStackElem>(frame);
    FrameTriple t;
    t.callerFrame = static_cast<int16_t>(f->GetWord1a());
    t.treeId = static_cast<int16_t>(f->GetTreeId());
    t.nodeIndex = f->GetNodeIndex();
    return t;
}

} // namespace nTSSG::playback

namespace nTSSG {

// The owner side (virtual-base word 2, the cIObject face), its sim object (GetOwner) and that object's stack words
// (GetArgument, a short).
inline cIObject *cAnimatable::OwnerObject()
{
    return As<cIObject>(nGZSceneDBAnim::paths::ThroughVbTable(nGZSceneDBAnim::paths::Bytes(this) + 4, 2));
}
inline ifaces::cTSObject *cAnimatable::OwnerSim() { return OwnerObject()->GetOwner(); }
inline int32_t cAnimatable::StackShort(int32_t which) { return OwnerSim()->GetArgument(which); }

// The track list (virtual-base word 3, the cIAnimatable face).
inline cIAnimatable *cAnimatable::Tracks()
{
    return As<cIAnimatable>(nGZSceneDBAnim::paths::ThroughVbTable(nGZSceneDBAnim::paths::Bytes(this) + 4, 3));
}

// The object's own primary table (cObject's slots, then cAnimatable's).
inline cAnimatableOwnVirtuals *cAnimatable::OwnFace() { return As<cAnimatableOwnVirtuals>(this); }

// Own slot 36 (EndRequest).
inline void cAnimatable::StopTrack(cIAnimRequest *track, uint32_t tick, float blend)
{
    OwnFace()->EndRequest(track, static_cast<int32_t>(tick), blend);
}

// AnimTableFor (own slot 40) and LookUpTableAnimation (own slot 42).
inline uint32_t cAnimatable::TableWordFor(void *person, uint32_t kind, cIGZString *prefix, uint32_t alternate,
                                          uint32_t alternateTarget)
{
    return As<ifaces::cLocomotable>(this)->AnimTableFor(person, kind, prefix, alternate, alternateTarget);
}
inline bool cAnimatable::LookUpByTableWord(uint32_t entry, cIGZString *name, cIGZString *prefix, uint32_t table,
                                           void *source)
{
    return OwnFace()->LookUpTableAnimation(entry, name, prefix, static_cast<uint16_t>(table),
                                           static_cast<ifaces::cITSObjectSelector *>(source));
}

// A track (cIAnimRequest), its controller (choreography request), and whether that controller is already done.
inline cIAnimRequest *cAnimatable::Track(void *track) { return As<cIAnimRequest>(track); }
inline nGZSceneDBAnim::cIChoreoRequest *cAnimatable::Controller(void *track)
{
    return Track(track)->GetChoreoRequest();
}
inline bool cAnimatable::Stopping(void *controller)
{
    return As<nGZSceneDBAnim::cIChoreoRequest>(controller)->IsDone();
}

} // namespace nTSSG
