// Differential tests for the ambience's partition primitives (src/audio/cTSAudioAmbiencePartitionPrimitives.h), each as a whole
// class made by its own factory: the original's through the game's tables, ours through ours.
//
// AudioAmbiencePartitionPrimitives_Life: the eight factories (0x234920..0x234b0a, with the base's constructor 0x243866), the
// slots all of them share (QueryInterface 0x24399d, the folded ones), the last Release (0x178b60) and the deleting destructors
// (0x2347f8..0x2348fb, with the base's destructor 0x24387c). AudioAmbiencePartitionPrimitiveBase_Destroy: the base's own
// deleting destructor 0x243883. AudioAmbiencePartitionPrimitives_Test: slot 7 of each (0x234b80..0x234ca0).
// AudioAmbiencePartitionPrimitives_Middle: 0x2438a2 by itself, for any type.
// Compared: every answer, the calls the partition and its nodes get, the points added and the deletes.
//
// Only the primitives that look for nodes are asked about a null partition: the others read it unchecked (0x234b98, 0x234c0e,
// 0x234c3c, 0x234be0, 0x234c6e).
#include "difftest.h"
#include "fuzz_helpers.h"
#include "ts_audio_ambience_primitives_fx.h"

#include "audio/cTSAudioAmbiencePartitionPrimitives.h"
#include "audio/cTSAudioAmbienceScenePartition.h"

#include <array>
#include <list>
#include <random>

using Base = cTSAudioAmbiencePartitionPrimitiveBase;

// Our compiler's table of the abstract base, which no object keeps.
extern "C" const void *const ts2_test_partitionPrimitiveBase_vftable[];
#pragma comment(linker, "/alternatename:_ts2_test_partitionPrimitiveBase_vftable=??_7cTSAudioAmbiencePartitionPrimitiveBase@@6B@")

namespace {

using namespace ambfx;
using nGZCompGeom::Vec3;
using svcfx::F;
using Primitive = cITSAudioAmbiencePartitionPrimitive;

const void *BaseTable() { return ts2_test_partitionPrimitiveBase_vftable; }
const vtpair::Entry kPairs[] = {
    {"cTSAudioAmbiencePartitionPrimitiveBase", Base::kVTable, &BaseTable},
PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsFlora),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsEmpty),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsWater),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsOutside),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsInside),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsImposter),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsTombstone),
    PRIMITIVE_PAIR(cTSAudioAmbiencePartitionPrimitiveIsBeach),
};
REGISTER_VT_PAIRS(kPairs);

// The factory, slot 7 and the deleting destructor of each.
const primfx::Kind kKinds[] = {
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsFlora>("IsFlora", 0x2349ac, 0x234bc4, 0x234842),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsEmpty>("IsEmpty", 0x234966, 0x234b95, 0x23481d),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsWater>("IsWater", 0x234b0a, 0x234ca0, 0x2348fb),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsOutside>("IsOutside", 0x234a7e, 0x234c32, 0x2348b1),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsInside>("IsInside", 0x234a38, 0x234c04, 0x23488c),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsImposter>("IsImposter", 0x2349f2, 0x234bd6, 0x234867),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsTombstone>("IsTombstone", 0x234ac4, 0x234c64, 0x2348d6),
    primfx::KindOf<cTSAudioAmbiencePartitionPrimitiveIsBeach>("IsBeach", 0x234920, 0x234b80, 0x2347f8),
};

// ---- the scene ----

enum : unsigned { kPartition = 0, kNode0 = 1, kNodes = 7 };
Vec3 gPositions[kNodes], gCentre;
std::list<void *> gNodes;

// A partition of up to kNodes nodes, of the types the primitives look for, alone or with another bit set. The yes/no answers
// come with junk above their byte.
void Scene(std::mt19937 rng)
{
    static constexpr uint32_t kTypes[] = {2, 0x80, 0x800, 2, 0x80, 0x800, 0x40, 0x100, 0x400, 0x882, 3, 0};
    static constexpr float kCoordinates[] = {0.0f, 1.0f, -1.0f, 0.1f, 3.3f, 100.25f, -57.7f, 1e6f, 16777216.0f};
    const auto position = [&] { return Vec3{kCoordinates[rng() % 9], kCoordinates[rng() % 9], kCoordinates[rng() % 9]}; };
    svcfx::ResetAll();
    gCentre = position();
    gNodes.clear();
    svcfx::AddRange(&gCentre, sizeof(gCentre), 0x71000000);
    svcfx::AddRange(gPositions, sizeof(gPositions), 0x72000000);
    const unsigned nodes = rng() % 3 ? rng() % (kNodes + 1) : 0;
    const uint32_t only = rng() % 4 ? 0 : kTypes[rng() % 3]; // sometimes all of one type
    for (unsigned i = 0; i < nodes; ++i) {
        gPositions[i] = position();
        F(kNode0 + i).Set(3, "", only ? only : kTypes[rng() % 12]);
        F(kNode0 + i).Set(6, "", &gPositions[i]);
        gNodes.push_back(&F(kNode0 + i));
    }
    svcfx::Obj &partition = F(kPartition);
    partition.value[0] = rng() % 2 ? 1u << (rng() % 12) : rng(); // the types it has
    partition.value[1] = rng() % 4;                              // the flags
    partition.Set(5, "d", 0, [](svcfx::Obj *self, uint32_t *a) { return 0x7700u | ((self->value[0] & a[0]) != 0); });
    partition.Set(6, "d", 0, [](svcfx::Obj *self, uint32_t *a) { return 0x6600u | ((self->value[1] & a[0]) != 0); });
    partition.Set(9, "", &gCentre);
    partition.Set(11, "", &gNodes);
}

void Points(Blob &b, const AudioAmbiencePointList &points)
{
    b.push_back(uint32_t(points.size()));
    for (const Vec3 &p : points) b.insert(b.end(), {Bits(p.x), Bits(p.y), Bits(p.z)});
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// The base's helper, reachable.
class Finder : public Base {
public:
    Finder() : Base(0x1234) {}
    bool Test(cITSAudioAmbienceScenePartition *, AudioAmbiencePointList *) override { return false; }
    using Base::AddMiddleOfNodes;
};

} // namespace

DIFF_TEST(AudioAmbiencePartitionPrimitives_Life, 0x2349ac)
{
    Heap heap;
    for (const primfx::Kind &kind : kKinds) {
        Blob results[2];
        for (const bool ours : {false, true}) results[ours] = primfx::Life<Primitive>(ctx, kind, ours, Base::kVTable);
        if (!svcfx::Same(ctx, results[0], results[1], kind.name, 0)) return;
    }
}

DIFF_TEST(AudioAmbiencePartitionPrimitiveBase_Destroy, 0x243883)
{
    primfx::DestroyBase(ctx, Base::kVTable, BaseTable());
}

DIFF_TEST(AudioAmbiencePartitionPrimitives_Test, 0x234bc4)
{
    Heap heap;
    uint32_t found[8] = {}, notFound[8] = {};
    for (const primfx::Kind &kind : kKinds) {
        const size_t index = &kind - kKinds;
        const bool looksForNodes = kind.classId == cTSAudioAmbiencePartitionPrimitiveIsFlora::kClassId ||
                                   kind.classId == cTSAudioAmbiencePartitionPrimitiveIsWater::kClassId ||
                                   kind.classId == cTSAudioAmbiencePartitionPrimitiveIsBeach::kClassId;
        Primitive *primitives[] = {primfx::Make<Primitive>(ctx, kind, false), primfx::Make<Primitive>(ctx, kind, true)};
        for (Primitive *p : primitives) p->AddRef();
        for (const uint32_t seed : fuzz::Seeds(300)) {
            Blob results[2];
            for (const bool ours : {false, true}) {
                std::mt19937 rng(seed);
                Scene(rng);
                AudioAmbiencePointList points(seed % 2, Vec3{7.0f, 8.0f, 9.0f}); // the new point goes after what is there
                auto *const partition = reinterpret_cast<cITSAudioAmbienceScenePartition *>(&F(kPartition));
                const bool ok = primitives[ours]->Test(looksForNodes && seed % 16 == 0 ? nullptr : partition, &points);
                results[ours].push_back(ok);
                Points(results[ours], points);
                if (ours) ++(ok ? found : notFound)[index];
            }
            if (!svcfx::Same(ctx, results[0], results[1], kind.name, seed)) return;
        }
        for (Primitive *p : primitives) p->Release();
        if (!fuzz::RequireOccurred(ctx, kind.name, found[index], 20) || !fuzz::RequireOccurred(ctx, kind.name, notFound[index], 20))
            return;
    }
}

DIFF_TEST(AudioAmbiencePartitionPrimitives_Middle, 0x2438a2)
{
    Heap heap;
    Finder ours;
    const auto original =
        ctx.Original<bool(__thiscall *)(void *, void *partition, uint32_t typeId, AudioAmbiencePointList *points)>(0x2438a2);
    uint32_t averaged = 0;
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        Blob results[2];
        for (const bool side : {false, true}) {
            std::mt19937 rng(seed);
            Scene(rng);
            const uint32_t type = std::array{2u, 0x80u, 0x800u, 0x882u, 0u}[rng() % 5];
            AudioAmbiencePointList points;
            auto *const partition = reinterpret_cast<cITSAudioAmbienceScenePartition *>(&F(kPartition));
            const bool ok = side ? ours.AddMiddleOfNodes(partition, type, &points) : original(&ours, partition, type, &points);
            results[side].push_back(ok);
            Points(results[side], points);
            if (ok && gNodes.size() > 2) ++averaged;
        }
        if (!svcfx::Same(ctx, results[0], results[1], "middle", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "an average", averaged, 100);
}
