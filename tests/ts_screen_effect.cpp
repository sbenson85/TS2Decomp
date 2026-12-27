// cTSScreenEffect (src/ts/cTSScreenEffect.h), lane 261204ae: original vs ours, every slot but Attach (slot 0, its own file
// tests/ts_screen_effect_attach.cpp: it builds a real shape-reference node).
//
// Mode 0 builds the effect with the original Create 0xc09ee0, mode 1 with ours; every slot then runs through the object's own
// vtable. Attach's results (the owner, the node, the shape, the attribute indices) are written into both sides' fields as the
// same fakes, with the references they would hold. After each step: the result, the log of every fake's calls, both vtable
// words and every field. At the end the destructor through the +4 face's deleting slot (flags 0 leaves the block to compare,
// flags 1 frees it), with the frees by size.
//
// Fakes: the effects world (tests/ts_effects_collection.h). The node's slot 7 (SetAttribute) logs the attribute and the
// event's values; the strategy's slot 0 (QueryInterface) logs the iid and hands out a redraw fake or fails. The detail list
// (0xaead80, ours and the image's) is stood in for by an owner fake whose slot 42 is the strategy, or null.
//
// Covered RVAs: 0xc09ee0 (Create), 0xc09270 (constructor), 0xc09360 (destructor), 0xc09400 (deleting destructor), 0xc093ec
// (its +4 thunk), 0xc09e40 (slot 2), 0xc09e90 (slot 3), 0xc09420 (slot 5); the shared slots through each side's vtable.
#include "ts_effects_collection.h"

#include "free_recorder.h"
#include "sg/DetailObject.h"
#include "shape.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSScreenEffect.h"

#include <cstring>
#include <new>

namespace {

using namespace fxtest;

constexpr uint32_t kGameTables[2] = {0xe91618, 0xe91654};
constexpr uint32_t kGameBaseTables[2] = {0xe8bd68, 0xda2fa8};

using CreateFn = void *(__cdecl *)(const void *);
using ConstructFn = void *(__thiscall *)(void *, const void *);

enum : uint32_t { evAttribute = 0xc1000000, evQuery = 0xc2000000, evDetail = 0xc3000000 };

bool gQueryOk = false;
bool gNoDetail = false;
FakeNode *gRedraw = nullptr;
FakeOwner *gDetail = nullptr;

// Slot 7: the attribute, its index and the event's values (the colour's three floats, the alpha's one).
void __fastcall NodeSetAttribute(FakeNode *n, void *, uint32_t id, uint32_t index, const uint32_t *record)
{
    const unsigned count = id == cTSScreenEffect::kColorAttribute ? 3 : 1;
    Ev({evAttribute | n->id, id, index});
    for (unsigned i = 1; i <= count; ++i) Ev({record[i]});
}
uint32_t __fastcall NodeQuery(FakeNode *n, void *, uint32_t iid, void **out)
{
    Ev({evQuery | n->id, iid, uint32_t(gQueryOk)});
    if (!gQueryOk) return 0;
    ++gRedraw->refs;
    *out = gRedraw;
    return 1;
}
void *__cdecl StandDetail()
{
    Ev({evDetail, uint32_t(!gNoDetail)});
    return gNoDetail ? nullptr : gDetail;
}

struct Overrides {
    void *nodeSaved[kFakeNodeSlots];
    Overrides()
    {
        std::memcpy(nodeSaved, gFakeNodeVT, sizeof(nodeSaved));
        gFakeNodeVT[0] = reinterpret_cast<void *>(&NodeQuery);
        gFakeNodeVT[7] = reinterpret_cast<void *>(&NodeSetAttribute);
    }
    ~Overrides() { std::memcpy(gFakeNodeVT, nodeSaved, sizeof(nodeSaved)); }
};

struct OurScreenTables {
    EffectVt live, destroyed;
};
const OurScreenTables &OurTables()
{
    static OurScreenTables t = [] {
        OurScreenTables v{};
        static const cTSScreenDescription description;
        alignas(8) static uint8_t block[sizeof(cTSScreenEffect)];
        ::new (block) cTSScreenEffect(&description);
        v.live = EffectVt::Of(block);
        CallSlot<void *>(block + 4, 0, uint32_t(0));
        v.destroyed = EffectVt::Of(block);
        return v;
    }();
    return t;
}

uint32_t TableCode(uint32_t word)
{
    const OurScreenTables &ours = OurTables();
    const unsigned live = shape::FaceOf(word, 2, shape::GameTables{kGameTables}, ours.live);
    if (live != ~0u) return shape::kFaceCode | live;
    const unsigned destroyed = shape::FaceOf(word, 2, shape::GameTables{kGameBaseTables}, ours.destroyed);
    if (destroyed != ~0u) return shape::kFaceCode | 0x10 | destroyed;
    return word;
}

// Words 0..17: the tables as codes, the description as an offset, the owner, node and shape as fake ids, the flags' bytes
// alone (their padding is the heap's). Words 9 and 10 (never written) only when `unset`.
void PushScreen(Blob &b, const void *effect, const void *description, bool unset)
{
    const auto *w = static_cast<const uint32_t *>(effect);
    b.push_back(TableCode(w[0]));
    b.push_back(TableCode(w[1]));
    for (int i = 2; i < 18; ++i) {
        const void *p = reinterpret_cast<const void *>(uintptr_t(w[i]));
        if (i == 3) b.push_back(uint32_t(w[i] - uint32_t(reinterpret_cast<uintptr_t>(description))));
        else if (i == 4 || i == 16 || i == 17) b.push_back(IdOf(p));
        else if (i == 5 || i == 8 || i == 12 || i == 15) b.push_back(w[i] & 0xff);
        else if (i == 9 || i == 10) {
            if (unset) b.push_back(w[i]);
        } else b.push_back(w[i]);
    }
}

void Drain(Blob &b)
{
    b.insert(b.end(), gEv.begin(), gEv.end());
    gEv.clear();
}

// In [lo, hi]: an end or the middle one time in two, else uniform (testhelp::FewValues would leave the range).
float Within(std::mt19937 &r, float lo, float hi)
{
    if (r() % 2) return std::uniform_real_distribution<float>(lo, hi)(r);
    const uint32_t pick = r() % 3;
    return pick == 0 ? lo : pick == 1 ? hi : (lo + hi) * 0.5f;
}

float RandomFloat(std::mt19937 &r, float lo, float hi)
{
    switch (r() % 8) {
    case 0: return 0.0f;
    case 1: return lo;
    case 2: return hi;
    case 3: return std::bit_cast<float>(0x7fc00000u | (r() & 0x3fffffu));
    default: return testhelp::FewOrUniform(r, lo, hi);
    }
}

// A description; `colors` at least `minColors` (the empty list is the original's read before the vector, never compared).
void RandomDescription(cTSScreenDescription &d, std::mt19937 &r, unsigned minColors)
{
    d.mMode = r() % 6;
    d.mFlags = r() % 4;
    const unsigned colors = minColors + r() % (5 - minColors);
    d.mColors.clear();
    for (unsigned i = 0; i < colors; ++i)
        d.mColors.push_back(fxdesc::Color{RandomFloat(r, 0.0f, 1.0f), RandomFloat(r, 0.0f, 1.0f), RandomFloat(r, 0.0f, 1.0f)});
    d.mStrength.mValues.clear();
    if (r() % 4 == 0) {
        d.mStrength.mKind = cTSEffectCurve::kWave;
        for (int i = 0; i < 4; ++i) d.mStrength.mValues.push_back(testhelp::FewOrUniform(r, -2.0f, 6.3f));
    } else {
        d.mStrength.mKind = cTSEffectCurve::kList;
        const unsigned n = 1 + r() % 3;
        for (unsigned i = 0; i < n; ++i) d.mStrength.mValues.push_back(RandomFloat(r, 0.0f, 1.0f));
    }
    switch (r() % 5) {
    case 0: d.mLength = 0.0f; break;
    case 1: d.mLength = -1.0f; break;
    case 2: d.mLength = std::bit_cast<float>(0x7fc00000u); break;
    default: d.mLength = Within(r, 0.25f, 4.0f); break;
    }
    // A negative delay starts the phase past 0, at most 0.8 here (under 1, as the steps keep it).
    d.mDelay = r() % 3 ? 0.0f : Within(r, -0.2f, 2.0f);
}

// One random slot but Attach, through the effect's own vtable. `node` says the effect has a node (AddToScene needs one).
void ScreenStep(Blob &b, void *effect, std::mt19937 &r, bool node)
{
    uint8_t *const counted = static_cast<uint8_t *>(effect) + 4;
    const uint32_t op = r() % 16;
    uint32_t result = 0xfeed;
    switch (op) {
    case 0: CallSlot<void>(effect, 1); break;
    case 1:
    case 2: CallSlot<void>(effect, 2, uint32_t(r())); break;
    case 3: CallSlot<void>(effect, 3, uint32_t(r())); break;
    case 4: result = CallSlot<uint8_t>(effect, 4); break;
    case 5:
    case 6:
    case 7:
    case 8:
        if (node) {
            // A frame's step: under a length (the shortest here is 0.25), so a looping phase comes back under 1 (see the
            // ORIGINAL-BUG at AddToScene's colour), sometimes 0 or backwards. Never NaN (the same bug).
            const float dt = r() % 10 ? Within(r, 0.0f, 0.2f) : -Within(r, 0.0f, 1.0f);
            CallSlot<void>(effect, 5, reinterpret_cast<void *>(uintptr_t(Bits(dt))), reinterpret_cast<void *>(uintptr_t(r())));
        }
        break;
    case 9: {
        fx::EffectsTransform local, parent;
        RandomTransform(local, r);
        RandomTransform(parent, r);
        CallSlot<void>(effect, 6, &local, &parent);
        break;
    }
    case 10: {
        const uint32_t kind = r() % 7;
        b.push_back(kind);
        result = CallSlot<uint8_t>(effect, 7, kind, reinterpret_cast<void *>(uintptr_t(r())), reinterpret_cast<void *>(uintptr_t(r())));
        break;
    }
    case 11:
        result = CallSlot<uint8_t>(effect, 8, reinterpret_cast<void *>(uintptr_t(r())), reinterpret_cast<void *>(uintptr_t(r())));
        break;
    case 12:
        CallSlot<void>(effect, 9, bool(r() % 2));
        CallSlot<void>(effect, 10, uint32_t(r()));
        CallSlot<void>(effect, 11, uint32_t(r()));
        break;
    case 13: // the count through both faces; the caller's reference stays
        result = CallSlot<uint32_t>(effect, 12);
        b.push_back(CallSlot<uint32_t>(effect, 13));
        b.push_back(CallSlot<uint32_t>(counted, 2));
        b.push_back(CallSlot<uint32_t>(counted, 1));
        break;
    case 14:
        CallSlot<uint32_t>(counted, 2);
        b.push_back(CallSlot<uint32_t>(counted, 3));
        result = CallSlot<uint32_t>(counted, 4);
        break;
    default: // the scene drops the node behind the effect's back
        break;
    }
    b.push_back(op);
    b.push_back(result);
}

} // namespace

DIFF_TEST(ScreenEffect_Construct, 0xc09270)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            Blob &b = blobs[mode];
            std::mt19937 r(seed + 1);
            cTSScreenDescription description;
            RandomDescription(description, r, seed % 5 ? 1 : 0);
            alignas(8) uint8_t block[sizeof(cTSScreenEffect)];
            for (uint8_t &x : block) x = uint8_t(r());
            void *e = mode ? static_cast<void *>(::new (block) cTSScreenEffect(&description))
                           : ctx.Original<ConstructFn>(0xc09270)(block, &description);
            b.push_back(uint32_t(e == block));
            PushScreen(b, block, &description, true);
            CallSlot<void *>(block + 4, 0, uint32_t(0));
        }
        Same(ctx, blobs[0], blobs[1], "ScreenEffect_Construct", seed);
    }
}

DIFF_TEST(ScreenEffect_Slots, 0xc09ee0)
{
    const CreateFn original = ctx.Original<CreateFn>(0xc09ee0);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            EffectsWorld w;
            Overrides overrides;
            shape::StandIn detail{0xaead80u, &nGZSceneGraph::GetDetailObject, &StandDetail};
            w.owners[0].tree = &w.trees[2]; // the detail list's render strategy
            gDetail = &w.owners[0];
            gRedraw = &w.nodes[20];
            gEv.clear();
            Blob &b = blobs[mode];
            std::mt19937 r(seed * 7919u + 3);
            cTSScreenDescription description;
            RandomDescription(description, r, 1);
            void *e = mode ? static_cast<void *>(cTSScreenEffect::Create(&description)) : original(&description);
            auto *object = static_cast<cTSScreenEffect *>(static_cast<cITSComponentEffect *>(e));
            PushScreen(b, e, &description, false);
            CallSlot<uint32_t>(static_cast<uint8_t *>(e) + 4, 2); // the caller's reference

            // What Attach leaves: the owner, the node and shape (each counted), the attributes' indices.
            auto *words = static_cast<uint32_t *>(e);
            const bool node = r() % 5 != 0;
            FakeOwner *owner = &w.owners[1 + r() % 2];
            ++owner->refs;
            words[4] = uint32_t(uintptr_t(owner));
            if (node) {
                ++w.nodes[0].refs;
                words[16] = uint32_t(uintptr_t(&w.nodes[0]));
                ++w.nodes[1].refs;
                words[17] = uint32_t(uintptr_t(&w.nodes[1]));
            }
            words[13] = r() % 4 ? r() % 4 : ~0u;
            words[14] = r() % 4 ? r() % 4 : ~0u;
            PushScreen(b, e, &description, false);

            for (uint32_t step = 0; step < 40; ++step) {
                b.push_back(0x0b000000u | step);
                gQueryOk = r() % 4 != 0;
                gNoDetail = r() % 6 == 0;
                if (r() % 8 == 0) w.nodes[0].parent = nullptr; // the scene let the node go
                ScreenStep(b, e, r, node);
                Drain(b);
                PushScreen(b, e, &description, false);
                b.push_back(IdOf(w.nodes[0].parent));
            }
            b.push_back(0x0b0000ffu);
            // The end: the deleting destructor through the count's face.
            const bool free = seed % 2 != 0;
            alignas(8) uint8_t after[sizeof(cTSScreenEffect)];
            difftest::FreeRecorder rec;
            if (free) {
                object->mRefCount = 1;
                b.push_back(CallSlot<uint32_t>(e, 13));
            } else {
                b.push_back(uint32_t(CallSlot<void *>(static_cast<uint8_t *>(e) + 4, 0, uint32_t(0)) == e));
                std::memcpy(after, e, sizeof(after));
            }
            rec.Stop();
            Drain(b);
            size_t sizes[4] = {};
            const size_t freed = rec.SortedSizes(sizes, 4);
            b.push_back(uint32_t(freed));
            b.push_back(uint32_t(rec.Freed(e)));
            for (size_t i = 0; i < freed && i < 4; ++i) b.push_back(uint32_t(sizes[i]));
            if (!free) {
                PushScreen(b, after, &description, false);
                ::operator delete(e);
            }
            Drain(b);
            // Every counted reference the effect took has gone back.
            for (const FakeOwner &o : w.owners) b.push_back(o.refs);
            for (const FakeNode &n : w.nodes) b.push_back(n.refs);
            for (const FakeNode &n : w.trees) b.push_back(n.refs);
        }
        Same(ctx, blobs[0], blobs[1], "ScreenEffect_Slots", seed);
    }
}
