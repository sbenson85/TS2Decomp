// A fake of the director framework's object factory (the framework's slot 3, GetClassObject(class, iid, &out)) on the
// svcfx fakes (tests/ts_services_fixture.h), shared by the scene graph's builder tests (lane 261112q; first used by
// tests/sg_lot_skirt_stages.cpp).
//
// Register(class, fake[, unknown]) says which fake a create of `class` hands out. A plain product is the fake itself,
// counted on it. A builder of the image's shape (cIndexedMeshBuilder, cBoundingVolumeBuilder: the interface face at +0, a
// vbptr at +4 leading to the cIGZUnknown virtual base) is handed out as its face fake and counted on its `unknown` fake:
// VirtualBaseFace makes the face fake's id word that vbptr (a two-entry vbtable: -4, then the offset from the id word to
// the unknown fake), so code that converts the face to its cIGZUnknown reaches the unknown fake, where AddRef / Release /
// AddPart arguments land. (The face fake's id, logged by every call on it, is then the vbtable's address: the same on both
// sides.)
//
// Creates are numbered from 0 per Start; Refuse(n) makes create n write nothing (a refused create), for one or several n.
// A class nobody registered writes nothing either. Every create is logged by the fake's own Dispatch (class, iid, out).
#pragma once

#include "ts_services_fixture.h"

#include <cstdint>
#include <cstdlib>
#include <iterator>

namespace fwfx {

using namespace svcfx;

struct Product {
    uint32_t classId;
    unsigned fake;
    int unknown; // the virtual base's fake (counted), or -1: the fake itself is counted
};

inline Product gProducts[16];
inline unsigned gProductCount = 0;
inline unsigned gCreates = 0;    // creates so far (since Start)
inline uint64_t gRefused = 0;    // bit n: create n writes nothing
inline uint32_t gAnswer = 1;     // what the factory answers
inline int32_t gVbtables[kFakes][2];

// The factory's slot 3 (class, iid, &out).
inline uint32_t Create(Obj *, uint32_t *a)
{
    const unsigned n = gCreates++;
    if (n < 64 && (gRefused >> n & 1)) return gAnswer;
    for (unsigned i = 0; i < gProductCount; ++i) {
        const Product &p = gProducts[i];
        if (p.classId != a[0]) continue;
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(p.fake);
        ++F(p.unknown < 0 ? p.fake : unsigned(p.unknown)).refs;
        break;
    }
    return gAnswer;
}

// Makes fake `framework` the director framework (svcfx::Globals answers it) with the factory on its slot 3, and forgets
// the products, the refusals and the count. Call after svcfx::ResetAll (which resets the fakes), then Register.
inline void Start(unsigned framework)
{
    gFrameworkIndex = framework;
    F(framework).Set(3, "ddp", 0u, &Create);
    gProductCount = 0;
    gCreates = 0;
    gRefused = 0;
    gAnswer = 1;
}

inline void Register(uint32_t classId, unsigned fake, int unknown = -1)
{
    if (gProductCount == std::size(gProducts)) std::abort(); // a test bug
    gProducts[gProductCount++] = {classId, fake, unknown};
}

inline void Refuse(unsigned n)
{
    if (n < 64) gRefused |= uint64_t(1) << n;
}

// The face fake's id word as the vbptr of a builder whose cIGZUnknown virtual base is the fake `unknown`.
inline void VirtualBaseFace(unsigned face, unsigned unknown)
{
    gVbtables[face][0] = -4;
    gVbtables[face][1] = int32_t(P(&F(unknown)) - P(&F(face).id));
    F(face).id = P(gVbtables[face]);
}

} // namespace fwfx
