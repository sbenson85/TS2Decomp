// Differential tests of nGZSceneGraph::cProcessDeformationsBuilder as a whole class (lane 261127u, scenegraph;
// src/sg/cProcessDeformationsBuilder.h), on our cGeometryBuilder base. The fixture is tests/sg_geometry_builder_fixture.h
// (the tape, the world, the containers, the builder's faces, and the settings fake of lane 261127u's section). Each
// side's builder comes from its own factory: the game's 0xa8f280 and ours Create.
//
//   sg_process_deformations_builder_slots  random calls through the builder's three faces: cIGeometryBuilder's
//                                          behaviour slots (through the face's vtordisp thunks), QueryInterface
//                                          through either face, the type info, Write and Read (tapes it or another
//                                          builder wrote, versions changed, short tapes), GetName, a Build of a
//                                          container without transforms or morph targets. Bodies: the factory
//                                          0xa8f280, the constructor 0xa8b600, the destructors 0xa8bce0 / 0xa8bea0,
//                                          QueryInterface 0xa8fbd0 (thunk 0xa8fbc5), GetTypeInfo 0xa90b00, Write
//                                          0xa90c00, GetName 0xa8f250 (thunk 0xa8f23b), the thunk 0xa8f431 to
//                                          GetEventCount.
//   sg_process_deformations_builder_morph  ProcessMorphDeltas 0xa8dd90 called directly on synthetic containers: morph
//                                          targets' position and normal deltas over linkages with and without alias
//                                          lists, the two settings planted (the most at 0-5, -1 and 100; the
//                                          threshold at the planted deltas' exact strengths, 0, NaN, negative) or
//                                          left at their defaults, NaN deltas, ties, more targets a vertex than the
//                                          most, delta-target elements already there (repetition below and at the
//                                          target count), elements of the wrong block or repetition, shared elements.
//   sg_process_deformations_builder_bones  BoneWeights 0xa8cbc0 called directly (lane 261127w) on synthetic containers:
//                                          0-4 transforms, 1-4 linkages of 0-10 vertices with alias lists in most,
//                                          weight elements of the repetitions in turn, past the transforms, past a
//                                          byte, of other set formats and block 1, unlinked, shared; weights at the
//                                          boundaries (the default threshold, ties, zero sums, NaN, the least sum the
//                                          original normalizes and the float above it); vertices with no weights; 33-40
//                                          influences a vertex (the sort past its insertion run); the two settings
//                                          planted (the most 0-5, -1, 100; the threshold at planted weights, 0, NaN,
//                                          negative, tiny) or left at their defaults; a second pass.
//   sg_process_deformations_builder_split  SplitByBones 0xa8fdb0 called directly (lane 261127z), with WriteBonePartition
//                                          0xa8bed0, the linkage record constructor 0xa8b6e0 and cBonePartitioner
//                                          under it, on synthetic clones: 0, 1-4 or 1-70 transforms; 0-5 linkages,
//                                          weighted or not; alias lists 0/1/2 absent or set; packed weights of width
//                                          1-3; bone bytes of 0xff (a vertex with more bones than weights takes the
//                                          next byte's bone, 0xff among them); weights at the thresholds (0.01, the
//                                          float below it, 0.125, 0.25, 0.5, 0.75, 1, 0, negative); groups covering
//                                          more than 60 bones (several pieces; a "wide" linkage whose vertices carry
//                                          one bone each, 58-63 or far more distinct bones over its group, so the
//                                          60-bone piece boundary is met; the test fails if no case splits); packed
//                                          weights first in a linkage's element list; a packed bones decoy of
//                                          another block format; several groups on one linkage, weighted
//                                          and not; a weighted linkage copied from an earlier one (its header's index
//                                          the earlier's, the aliases read through it); decoy elements; an output
//                                          container already holding linkages. Both containers dumped, with each
//                                          group's name and bones.
//   sg_process_deformations_builder_build  Build 0xa8f480 (thunk 0xa8f469) over containers with and without
//                                          transforms (bone weights in a third), BoneWeights and SplitByBones for real
//                                          (groups on the unweighted linkages, copied by the split; the weighted
//                                          groups' pieces are the split test's), then the morph pass and the raw
//                                          inputs removed; the container dumped after each build, and the container
//                                          calls the dump cannot show logged in order (adding and removing elements,
//                                          clearing the linkages and groups, CheckDataIntegrity).
//
// Narrowings of the split and Build tests, each a case the original reads out of bounds or through null in (the
// demand is beyond what the game's meshes reach; ORIGINAL-BUG in src): every weighted group has at least one triangle
// and an index count that is a multiple of three, of vertices below its linkage's size; its linkage's last vertex has an
// influence (the partitioner indexes its influence vector by vertex number unchecked), so the threshold is at most 1
// and not NaN when a weighted group is split; alias lists are at least as long as the linkage; each weighted
// linkage's packed elements are at least as long and are the kth of the clone's selection for the kth weighted
// linkage, as BoneWeights writes them (in Build, containers are made again until every linkage BoneWeights flags gets
// its packed elements: one flagged with no weight reaching a vertex is passed over without them); the element lists
// cover every linkage. The split's throwing paths (std::vector growth past its maximum, bad_alloc) cannot run in the
// harness.
//
// Left out, with the original's reasons: no settings service (both sides would call through null: ORIGINAL-BUG in src);
// a morph vertex number at or past the linkage's referenced size, or an element index or alias at or past the element's
// value count (both sides write past their vectors: ORIGINAL-BUG in src and SGUtilitiesGeometry.cpp). The containers
// keep each linkage's referenced size equal to its morph elements' value counts (an element is shared only between
// linkages of one size), alias lists no longer than that and their values below it, and element index lists of
// distinct values below it.
#include "difftest.h"
#include "sg_geometry_builder_fixture.h"
#include "sgfx.h"

#include "sg/cGeometryDataContainerClass.h"
#include "sg/cProcessDeformationsBuilder.h"
#include "sg/SGUtilities.h"
#include "word_ptr.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using namespace sgbfx;

using Deform = cProcessDeformationsBuilder;

cIGeometryBuilder *DeformBase(void *own)
{
    return static_cast<cIGeometryBuilder *>(static_cast<cIProcessDeformationsBuilder *>(own));
}
const Kind kDeform{"deform", 0xa8f280, &Deform::Create, 0x30, 0x28, cIProcessDeformationsBuilder::kIid, 0x5000,
                   &DeformBase};

// The object's words that are not vtables: the count, the extra listener, both vbtables' entries (the own interface has
// no slots, so its vbptr is its first word, at +0x2c), the vtordisp, then the bone flags (their bit count, their words'
// spans from the first, and the bits).
void NoteDeformWords(const Builder &b)
{
    drawfx::Call c;
    c.note = "words";
    c.words = {b.Word(8), drawfx::Norm(b.Word(0x10))};
    const auto *vbtable = reinterpret_cast<const int32_t *>(b.Word(4));
    c.words.insert(c.words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    const auto *own = reinterpret_cast<const int32_t *>(b.Word(0x2c));
    c.words.insert(c.words.end(), {uint32_t(own[0]), uint32_t(own[1])});
    c.words.push_back(b.Word(0x24));
    const uint32_t first = b.Word(0x14), bits = b.Word(0x20);
    c.words.insert(c.words.end(), {bits, b.Word(0x18) - first, b.Word(0x1c) - first});
    const auto *words = reinterpret_cast<const uint32_t *>(uintptr_t(first));
    for (uint32_t i = 0; i < (bits + 31) / 32; ++i) c.words.push_back(words[i]);
    drawfx::gLog.push_back(std::move(c));
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildBuilderWorld(seed, cells);
    InstallSettings(cells);
}

const uint32_t kValues[] = {0, 1, 2, 0x7fffffff, 0x80000000u, 0xffffffffu, 0x12345678};

// ================================ the slots ================================
const uint32_t kIids[] = {0,          1,          cGeometryBuilder::kIidSerializable,       cGeometryBuilder::kIidBehavior,
                          0xfb859324, 0xbbb79c90, cIProcessDeformationsBuilder::kIid,       cIProcessDeformationsBuilder::kIid + 1,
                          0xac689a41, 0x12345678};
constexpr unsigned kIidCount = sizeof(kIids) / sizeof(kIids[0]);

// A tape `from` writes, read back by `into`: the versions changed, a word changed, a short tape.
void WriteRead(const Builder &from, const Builder &into, std::mt19937 &rng)
{
    ClearTape();
    from.persist->Write(Writer());
    drawfx::Note("tape", uint32_t(gTape.size()));
    {
        difftest::NotCounted quiet;
        const uint32_t versions[] = {0, 1, 2, 3, 0xffffffffu};
        if (rng() % 3 == 0 && !gTape.empty()) gTape[0].words[1] = versions[rng() % 5];
        if (rng() % 4 == 0 && gTape.size() > 1 && gTape[1].words.size() > 1) gTape[1].words[1] = versions[rng() % 5];
        for (size_t i = 2; i < gTape.size(); ++i)
            if (rng() % 4 == 0 && !gTape[i].words.empty()) gTape[i].words[0] = kValues[rng() % 7];
        if (rng() % 6 == 0) gTape.resize(gTape.size() > 0 ? rng() % gTape.size() : 0); // a short tape
    }
    into.persist->Read(Reader());
    drawfx::Note("read to", uint32_t(gReader.next));
}

void Operate(const Builder &b, const Builder &other, unsigned op, std::mt19937 &rng)
{
    switch (op) {
    case 0: { // QueryInterface through either face, a null out in some
        const uint32_t iid = kIids[rng() % kIidCount];
        void *out = nullptr;
        void **const where = rng() % 8 ? &out : nullptr;
        const bool r = rng() % 2 ? b.base->QueryInterface(iid, where) : b.persist->QueryInterface(iid, where);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (!out || iid == 0xfb859324) break;
        if (iid == cIProcessDeformationsBuilder::kIid)
            drawfx::Note("query release", DeformBase(out)->Release());
        else
            drawfx::Note("query release", static_cast<cIGZUnknown *>(out)->Release());
        break;
    }
    case 1:
        drawfx::Note("addref", b.persist->AddRef());
        drawfx::Note("release", b.base->Release());
        break;
    case 2: {
        cPersistTypeInfo info = b.persist->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 3:
        ClearTape();
        b.persist->Write(Writer());
        break;
    case 4: WriteRead(rng() % 2 ? other : b, b, rng); break;
    case 5: sgfx::NoteText("name", rng() % 2 ? b.base->GetName() : b.OwnBase()->GetName()); break;
    case 6: {
        const unsigned k = rng() % 3;
        nGZEvent::cIAbstractBehaviorType *const listener =
            k < 2 ? reinterpret_cast<nGZEvent::cIAbstractBehaviorType *>(&w.extra[k]) : nullptr;
        drawfx::Note("set listener", drawfx::Norm(P(b.base->SetListener(listener))));
        break;
    }
    case 7: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            b.base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            b.base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 8:
        if (rng() % 2)
            b.base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(b.base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 9:
        b.base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {b.base->IsActive(), b.base->GetEventCount()});
        break;
    case 10: drawfx::Note("on query", uint8_t(b.base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 11: {
        const nGZEvent::cEventAttribute a = b.base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        break;
    }
    case 12: drawfx::Note("event count", rng() % 2 ? b.base->GetEventCount() : b.OwnBase()->GetEventCount()); break;
    default: { // 13-15: a Build with nothing to do but remove the raw inputs (no transforms, no morph targets)
        cIGeometryDataContainer *const f = NewBox();
        f->AddLinkage();
        f->SetLinkageReferencedSize(0, 3);
        const uint32_t ids[] = {Deform::kBoneWeights, Deform::kMorphPositions, Deform::kMorphNormals, kPosition};
        for (unsigned k = rng() % 4; k > 0; --k) AddElement(f, 0, ids[rng() % 4], rng() % 2, rng() % 3, 3, rng);
        (rng() % 2 ? b.base : b.OwnBase())->Build(f);
        Dump(f);
        break;
    }
    }
}

void RunSlots(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "deform slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        const Builder b = Make(kDeform);
        const Builder other = Make(kDeform);
        NoteDeformWords(b);
        for (int k = 0; k < 48; ++k) {
            const unsigned op = rng() % 16;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(b, other, op, rng);
            if (k % 8 == 7) NoteDeformWords(b);
        }
        NoteDeformWords(b);
        ClearTape();
        b.persist->Write(Writer());
        b.base->SetListener(nullptr);
        Drop(other);
        Drop(b);
        side.End(&NoteSettings);
    });
    w.manager.Drop();
}

// ================================ morph geometry ================================
// Each linkage has its own referenced size (the same as the one before it in some; an element is shared only between
// linkages of the same size, so it fits each), kept here with the elements made for it and its alias lists, for the
// split stand-in to rebuild the linkages Build cleared.
struct LinkPlan {
    uint32_t size, first, end; // the size; the elements made for it, [first, end)
    uint32_t len[3];
    uint16_t alias[3][16];
};
constexpr uint32_t kMostLinks = 4, kMostSize = 10;
LinkPlan gPlan[kMostLinks];
uint32_t gSize; // the referenced size of the linkage being made

const float kNaN = std::numeric_limits<float>::quiet_NaN();
// Deltas whose strengths are exact (0.5, 1, 3, 0.25, 0), ties among them, NaN.
const float kPlanted[][3] = {{0.5f, 0, 0}, {0, -0.5f, 0}, {0, 0, 0.5f}, {1, 2, 2},   {-2, 1, -2},  {0, 0, 0},
                             {1, 0, 0},    {0, 0, -1},   {0.25f, 0, 0}, {kNaN, 0, 0}, {0, 0, kNaN}, {3, 0, 0}};
constexpr unsigned kPlantedCount = sizeof(kPlanted) / sizeof(kPlanted[0]);

// How a morph element's vectors are made: 0 random, 1 planted, 2 planted or zero (normals that leave a position's
// strength exact).
void FillVectors(std::vector<float> &data, unsigned mode, std::mt19937 &rng)
{
    for (size_t i = 0; i + 2 < data.size(); i += 3) {
        const unsigned pick = mode == 0 ? kPlantedCount : rng() % (kPlantedCount + 2);
        if (mode == 2 && rng() % 4) {
            data[i] = data[i + 1] = data[i + 2] = 0;
        } else if (pick < kPlantedCount) {
            for (int x = 0; x < 3; ++x) data[i + x] = kPlanted[pick][x];
        } else {
            for (int x = 0; x < 3; ++x) data[i + x] = rng() % 3 ? SmallFloat(rng) : 0.0f;
        }
    }
}

// A morph input as the linkage's next element: gSize values (vectors for block 2), an index list of distinct vertex
// numbers below gSize (some of them, any order), set format 0-3 (the alias list it reads; 3 has none).
void AddMorph(cIGeometryDataContainer *f, uint32_t link, uint32_t identity, uint32_t repetition, uint32_t block,
              unsigned mode, std::mt19937 &rng)
{
    const uint32_t e = f->AddElement(identity, repetition, block, rng() % 4);
    static const uint32_t widths[] = {1, 2, 3, 4, 1};
    std::vector<float> data(gSize * widths[block]);
    if (block == 2)
        FillVectors(data, mode, rng);
    else
        for (float &x : data) x = SmallFloat(rng);
    std::vector<uint16_t> order(gSize);
    for (uint32_t i = 0; i < gSize; ++i) order[i] = uint16_t(i);
    std::shuffle(order.begin(), order.end(), rng);
    const uint32_t count = rng() % 4 == 0 ? gSize : (gSize ? rng() % (gSize + 1) : 0);
    f->SetElementData(e, gSize, data.data(), uint32_t(data.size() * 4), order.data(), count);
    f->AddLinkageElement(link, uint16_t(e));
}

// A container of morph targets: name pairs (the targets; none in some), 1-4 linkages of 0-10 vertices each with alias
// lists in some, morph elements per target (a later repetition or another block in some), elements already holding
// delta targets (first in the linkage's list in some), bone weights, an element shared with an earlier linkage.
void MakeMorphGeometry(cIGeometryDataContainer *f, std::mt19937 &rng, bool transforms)
{
    std::memset(gPlan, 0, sizeof gPlan);
    const uint32_t targets = rng() % 8 == 0 ? 0 : 1 + rng() % (rng() % 4 == 0 ? 12 : 6);
    static const char *const kNames[] = {"smile", "blink", "", "fat", "fit", "preg", "brow_up", "jaw"};
    for (uint32_t t = 0; t < targets; ++t) f->AddNamePair(kNames[rng() % 8], kNames[rng() % 8]);
    if (transforms) {
        for (unsigned k = 1 + rng() % 3; k > 0; --k) {
            cGeometryTransform x{};
            for (float &v : x.mTranslation) v = SmallFloat(rng);
            for (float &v : x.mRotation) v = SmallFloat(rng);
            f->AddTransform(&x);
        }
    }
    const uint32_t links = 1 + rng() % kMostLinks;
    const unsigned mode = rng() % 3 ? 1 : 0;
    for (uint32_t l = 0; l < links; ++l) {
        if (!l || rng() % 3) gSize = rng() % 10 == 0 ? 0 : 1 + rng() % kMostSize;
        gPlan[l].size = gSize;
        gPlan[l].first = f->CountElements();
        f->AddLinkage();
        f->SetLinkageReferencedSize(l, gSize);
        for (uint32_t which = 0; which < 3; ++which) {
            if (!gSize || rng() % 3) continue;
            LinkPlan &p = gPlan[l];
            p.len[which] = 1 + rng() % gSize;
            for (uint32_t i = 0; i < p.len[which]; ++i) p.alias[which][i] = uint16_t(rng() % gSize);
            f->SetLinkageAliases(l, which, p.alias[which], p.len[which]);
        }
        if (rng() % 6 == 0) // a delta target element first in the list (position 0), a repetition below the count or at it
            AddElement(f, l, Deform::kDeltaTargets, rng() % (targets + 1), rng() % 6 ? 4 : 2, gSize, rng);
        if (rng() % 4 == 0) AddElement(f, l, kPosition, 0, 2, gSize, rng);
        gPlan[l].end = f->CountElements();
        const unsigned kind = rng() % 8;
        if (kind == 0) continue; // no morphs
        const bool normals = rng() % 3 != 0, positions = kind != 1;
        for (uint32_t t = 0; t < targets; ++t) {
            // A later repetition (past the targets) or another block in some: not found.
            const uint32_t rep = rng() % 10 == 0 ? targets + rng() % 2 : t;
            const uint32_t block = rng() % 12 == 0 ? 3 : 2;
            if (positions && rng() % 5) AddMorph(f, l, Deform::kMorphPositions, rep, block, mode, rng);
            if (normals && rng() % 4) AddMorph(f, l, Deform::kMorphNormals, rep, block, mode ? 2 : 0, rng);
        }
        if (rng() % 8 == 0) // a delta target element already there: the repetition below the target count, or at it
            AddElement(f, l, Deform::kDeltaTargets, rng() % (targets + 1), rng() % 6 ? 4 : 2, gSize, rng);
        if (rng() % 3 == 0) AddElement(f, l, Deform::kBoneWeights, rng() % 3, rng() % 4 ? 0 : 1, gSize, rng);
        gPlan[l].end = f->CountElements();
        if (l && rng() % 4 == 0) { // an element made for an earlier linkage of the same size
            std::vector<uint16_t> same;
            for (uint32_t k = 0; k < l; ++k)
                if (gPlan[k].size == gSize)
                    for (uint32_t e = gPlan[k].first; e < gPlan[k].end; ++e) same.push_back(uint16_t(e));
            if (!same.empty()) f->AddLinkageElement(l, same[rng() % same.size()]);
        }
    }
}

// The two settings: each there or not, the most from 0-5, -1, 100; the threshold at the planted strengths, 0, NaN,
// negative, tiny.
void PlantSettings(std::mt19937 &rng)
{
    const int32_t mosts[] = {0, 1, 2, 3, 4, 5, -1, 100, 2, 3};
    const float thresholds[] = {0.0f, 0.5f, 1.0f, 3.0f, 0.25f, 0.001f, kNaN, -1.0f, 1e-30f, 0.5f, 3.0f, 2.0f};
    gSettings.value[0] = rng() % 4;
    gSettings.value[1] = uint32_t(mosts[rng() % 10]);
    gSettings.value[2] = Bits(thresholds[rng() % 12]);
    gSettings.value[3] = rng() % 2;
}

using MorphFn = void(__stdcall *)(cIGeometryDataContainer *);

void RunMorph(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "deform morph", 160, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const MorphFn morph = original ? ctx.Original<MorphFn>(0xa8dd90) : &Deform::ProcessMorphDeltas;
        SideScope side(ctx, original);
        for (int k = 0; k < 3; ++k) {
            cIGeometryDataContainer *const f = NewBox();
            MakeMorphGeometry(f, rng, false);
            PlantSettings(rng);
            drawfx::Note("settings", {gSettings.value[0], gSettings.value[1], gSettings.value[2]});
            Dump(f);
            char step[16];
            std::snprintf(step, sizeof(step), "morph %d", k);
            sgfx::MarkStep(ctx, step);
            morph(f);
            Dump(f);
            if (rng() % 4 == 0) { // again: the linkages that got delta targets are passed over
                sgfx::MarkStep(ctx, "morph again");
                morph(f);
                Dump(f);
            }
        }
        side.End(&NoteSettings);
    });
}

// ================================ bone weights ================================
// Weights at the boundaries: the default threshold (0.01) itself, zero, ties (0.5, 0.25), sums of zero (0.5 with -0.5),
// NaN, the least sum the original normalizes (0x2f03126f: at it, cleared) and the next float above it, tiny, large.
const float kLeastSum = 1.19209295e-10f;
const float kWeights[] = {0.01f, 0.0f,  0.5f,     0.25f, -0.5f, kNaN,      1.0f,  1e-11f, 0.125f,
                          2.0f,  -0.25f, kLeastSum, 0.75f, 0.25f, 0.5f, 0.0099999998f, 0.0f, -0.0f};
constexpr unsigned kWeightCount = sizeof(kWeights) / sizeof(kWeights[0]);
float BoneWeight(std::mt19937 &rng)
{
    const unsigned pick = rng() % (kWeightCount + 3);
    if (pick < kWeightCount) return kWeights[pick];
    if (pick == kWeightCount) return std::nextafter(kLeastSum, 1.0f);
    return pick == kWeightCount + 1 ? SmallFloat(rng) : float(1 + rng() % 64) / 64.0f;
}

// A weight element of gSize floats (block 0; 1 in some, two floats a value), its index list some of the vertex numbers
// below gSize (distinct, any order), linked to `link` (none when it is past the linkages: the container's selection
// still finds it).
void AddWeights(cIGeometryDataContainer *f, uint32_t link, uint32_t repetition, uint32_t block, uint32_t set,
                bool all, std::mt19937 &rng)
{
    const uint32_t e = f->AddElement(Deform::kBoneWeights, repetition, block, set);
    std::vector<float> data(gSize * (block + 1));
    for (float &x : data) x = BoneWeight(rng);
    std::vector<uint16_t> order(gSize);
    for (uint32_t i = 0; i < gSize; ++i) order[i] = uint16_t(i);
    std::shuffle(order.begin(), order.end(), rng);
    const uint32_t count = all || rng() % 3 == 0 ? gSize : (gSize ? rng() % (gSize + 1) : 0);
    f->SetElementData(e, gSize, data.data(), uint32_t(data.size() * 4), order.data(), count);
    if (link < kMostLinks) f->AddLinkageElement(link, uint16_t(e));
}

// A container of bone weights: 0-4 transforms, 1-4 linkages of 0-10 vertices with alias lists in most; per linkage some
// weight elements, mostly of the repetitions 0, 1, 2... in turn (set format 0 in most: the only ones the selection
// takes; block 1 in some: found by neither search), a repetition past the transforms or of more than a byte in some,
// unlinked weight elements, an element shared with an earlier linkage; in some, a linkage of 33-40 weight elements
// over every vertex (more influences a vertex than the sort's insertion run, 32).
void MakeBoneGeometry(cIGeometryDataContainer *f, std::mt19937 &rng)
{
    std::memset(gPlan, 0, sizeof gPlan);
    const uint32_t transforms = rng() % 6 == 0 ? 0 : 1 + rng() % 4;
    for (uint32_t t = 0; t < transforms; ++t) {
        cGeometryTransform x{};
        x.mRotation[3] = 1.0f;
        f->AddTransform(&x);
    }
    const uint32_t links = 1 + rng() % kMostLinks;
    for (uint32_t l = 0; l < links; ++l) {
        if (!l || rng() % 3) gSize = rng() % 10 == 0 ? 0 : 1 + rng() % kMostSize;
        LinkPlan &p = gPlan[l];
        p.size = gSize;
        p.first = f->CountElements();
        f->AddLinkage();
        f->SetLinkageReferencedSize(l, gSize);
        const bool many = gSize && rng() % 8 == 0;
        for (uint32_t which = 0; which < 3; ++which) {
            if (!gSize || (rng() % 4 == 0 && !(many && which == 0))) continue;
            p.len[which] = many && which == 0 ? gSize : 1 + rng() % gSize;
            for (uint32_t i = 0; i < p.len[which]; ++i) p.alias[which][i] = uint16_t(rng() % gSize);
            if (many && which == 0)
                for (uint32_t i = 0; i < p.len[which]; ++i) p.alias[which][i] = uint16_t(i);
            f->SetLinkageAliases(l, which, p.alias[which], p.len[which]);
        }
        if (rng() % 4 == 0) AddElement(f, l, kPosition, 0, 2, gSize, rng);
        if (many) {
            const uint32_t n = 33 + rng() % 8;
            for (uint32_t i = 0; i < n; ++i) AddWeights(f, l, rng() % 16 ? i : rng() % (n + 2), 0, 0, true, rng);
        } else {
            const uint32_t n = rng() % 7;
            for (uint32_t i = 0; i < n; ++i) {
                const unsigned r = rng() % 12;
                const uint32_t rep = r < 8 ? i : r < 10 ? rng() % (transforms + 2) : r == 10 ? 0x100 + i : 0xff;
                const uint32_t set = rng() % 3 ? 0 : rng() % 4;
                AddWeights(f, rng() % 10 ? l : kMostLinks, rep, rng() % 8 ? 0 : 1, set, false, rng);
            }
        }
        if (rng() % 6 == 0) AddElement(f, l, Deform::kPackedBones, 0, 4, gSize, rng); // a packed element already there
        p.end = f->CountElements();
        if (l && rng() % 4 == 0) { // an element made for an earlier linkage of the same size
            std::vector<uint16_t> same;
            for (uint32_t k = 0; k < l; ++k)
                if (gPlan[k].size == gSize)
                    for (uint32_t e = gPlan[k].first; e < gPlan[k].end; ++e) same.push_back(uint16_t(e));
            if (!same.empty()) f->AddLinkageElement(l, same[rng() % same.size()]);
        }
    }
}

// The two settings: each there or not, the most from 0-5, -1, 100; the threshold at the planted weights (the default
// 0.01 itself, 0.25, 0.5), 0, NaN, negative, below the least sum.
void PlantBoneSettings(std::mt19937 &rng)
{
    const int32_t mosts[] = {0, 1, 2, 3, 4, 5, -1, 100, 2, 3, 4};
    const float thresholds[] = {0.01f, 0.25f, 0.5f, 0.0f, kNaN, -1.0f, 1e-11f, 1.0f, 0.125f, 1e-30f, 0.25f, -0.25f};
    gSettings.value[0] = rng() % 4;
    gSettings.value[1] = uint32_t(mosts[rng() % 11]);
    gSettings.value[2] = Bits(thresholds[rng() % 12]);
    gSettings.value[3] = rng() % 2;
}

using BonesFn = void(__fastcall *)(void *, void *, cIGeometryDataContainer *);
void __fastcall OurBoneWeights(void *self, void *, cIGeometryDataContainer *clone)
{
    static_cast<Deform *>(static_cast<cGeometryBuilder *>(self))->BoneWeights(clone);
}

void RunBones(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    sgfx::CheckSides(ctx, "deform bones", 200, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const BonesFn bones = original ? ctx.Original<BonesFn>(0xa8cbc0) : &OurBoneWeights;
        SideScope side(ctx, original);
        const Builder b = Make(kDeform);
        for (int k = 0; k < 3; ++k) {
            cIGeometryDataContainer *const f = NewBox();
            MakeBoneGeometry(f, rng);
            PlantBoneSettings(rng);
            drawfx::Note("settings", {gSettings.value[0], gSettings.value[1], gSettings.value[2]});
            Dump(f);
            char step[16];
            std::snprintf(step, sizeof(step), "bones %d", k);
            sgfx::MarkStep(ctx, step);
            bones(b.object, nullptr, f);
            Dump(f);
            NoteDeformWords(b);
            if (rng() % 4 == 0) { // again, over its own packed elements
                sgfx::MarkStep(ctx, "bones again");
                bones(b.object, nullptr, f);
                Dump(f);
                NoteDeformWords(b);
            }
        }
        Drop(b);
        side.End(&NoteSettings);
    });
    w.manager.Drop();
}

// ================================ split by bones ================================
// SplitByBones 0xa8fdb0 called directly (lane 261127z) on synthetic clones, with our builder object as `this` on both
// sides (the split only reads its bone flags, a std::vector<bool> at +0x14 laid out as the original's, set here per
// linkage). Each weighted linkage holds a packed bones element (block 4, set format 3, repetition 0) and a packed weights
// element (block 0-2, set format 3) of its own, in the linkages' order, as BoneWeights leaves them.
constexpr uint32_t kSplitMostLinks = 5;

struct SplitLink {
    bool weighted;
    uint32_t size, width;
    uint32_t wide; // 0, or the distinct bones a wide linkage's vertices carry (one each)
};

// A packed bones word: four bytes, each a bone (0-99, or 0-7 so bones repeat) or 0xff (none); `first` forces byte 0 to
// a bone.
uint32_t PackedBonesWord(std::mt19937 &rng, bool first)
{
    uint32_t word = 0;
    for (int b = 0; b < 4; ++b) {
        uint32_t bone = rng() % 4 == 0 ? 0xff : (rng() % 2 ? rng() % 100 : rng() % 8);
        if (b == 0 && first && bone == 0xff) bone = rng() % 100;
        word |= bone << (8 * b);
    }
    return word;
}

// Weights at the thresholds' boundaries (0.01 and the float below it, 0.125, 0.25, 0.5, 0.75, 1), zero, negative, other.
float SplitWeight(std::mt19937 &rng)
{
    static const float kSplitWeights[] = {0.0f, 0.125f, 0.25f, 0.5f, 1.0f, 0.01f, 0.0099999998f, 0.75f, -0.25f, 0.375f};
    const unsigned pick = rng() % 12;
    return pick < 10 ? kSplitWeights[pick] : float(rng() % 65) / 64.0f;
}

// Linkage `l`'s own packed elements: n words (or a few more) of bones and as many vertices' `width` weights. The last
// vertex has bone byte 0 and the weight 1.0 first, so it always gets an influence (see the narrowings below). In a wide
// linkage (`wide` distinct bones) each of the n vertices has one bone, (v + a random base) % wide, at weight 1.0 first.
// The linkage's element list holds the bones then the weights, or (in some) the weights first.
void AddPacked(cIGeometryDataContainer *f, uint32_t l, uint32_t n, uint32_t width, uint32_t wide, std::mt19937 &rng)
{
    const uint32_t count = n + (rng() % 4 == 0 ? rng() % 3 : 0);
    const uint32_t base = wide ? rng() % wide : 0;
    std::vector<uint32_t> bones(count);
    std::vector<float> weights(size_t(count) * width);
    for (uint32_t v = 0; v < count; ++v) {
        bones[v] = wide && v < n ? 0xffffff00u | ((v + base) % wide) : PackedBonesWord(rng, v == n - 1);
        for (uint32_t i = 0; i < width; ++i) weights[v * width + i] = SplitWeight(rng);
        if (v == n - 1 || (wide && v < n)) weights[v * width] = 1.0f;
    }
    const uint32_t e = f->CountElements();
    f->AddElement(Deform::kPackedBones, 0, 4, 3);
    f->SetElementData(e, count, bones.data(), uint32_t(bones.size() * 4), nullptr, 0);
    f->AddElement(Deform::kPackedWeights, 0, width - 1, 3);
    f->SetElementData(e + 1, count, weights.data(), uint32_t(weights.size() * 4), nullptr, 0);
    const bool weightsFirst = rng() % 3 == 0;
    f->AddLinkageElement(l, uint16_t(weightsFirst ? e + 1 : e));
    f->AddLinkageElement(l, uint16_t(weightsFirst ? e : e + 1));
}

// Elements the split's selections pass over: packed bones of set formats 0-2, of repetition 1 or of block format 0
// (set 3, repetition 0), positions.
void AddSplitDecoy(cIGeometryDataContainer *f, uint32_t l, uint32_t n, std::mt19937 &rng)
{
    const unsigned kind = rng() % 4;
    const uint32_t e = f->CountElements();
    if (kind == 3) {
        f->AddElement(Deform::kPackedBones, 0, 0, 3);
        std::vector<uint32_t> data(n);
        for (uint32_t &x : data) x = rng();
        f->SetElementData(e, n, data.data(), uint32_t(data.size() * 4), nullptr, 0);
    } else if (kind == 2) {
        f->AddElement(kPosition, 0, 2, rng() % 4);
        std::vector<float> data(n * 3);
        for (float &x : data) x = SmallFloat(rng);
        f->SetElementData(e, n, data.data(), uint32_t(data.size() * 4), nullptr, 0);
    } else {
        f->AddElement(Deform::kPackedBones, kind, 4, kind ? 3 : rng() % 3);
        std::vector<uint32_t> data(n);
        for (uint32_t &x : data) x = rng();
        f->SetElementData(e, n, data.data(), uint32_t(data.size() * 4), nullptr, 0);
    }
    f->AddLinkageElement(l, uint16_t(e));
}

void SetSplitAliases(cIGeometryDataContainer *f, uint32_t l, uint32_t n, std::mt19937 &rng)
{
    for (uint32_t which = 0; which < 3; ++which) {
        if (rng() % 3 == 0) continue; // absent: the alias is the vertex number
        std::vector<uint16_t> alias(n + rng() % 3);
        for (uint16_t &a : alias) a = uint16_t(rng() % 3 ? rng() % 64 : rng());
        f->SetLinkageAliases(l, which, alias.data(), uint32_t(alias.size()));
    }
}

// A clone as Build gives the split: 0 transforms in some (nothing is split), 1-70 otherwise; 0-5 linkages, each weighted
// or not; a weighted linkage of 1-12 vertices (30-49 in some, so a group can reach more than 60 bones), alias lists
// 0/1/2 absent or at least as long as the linkage, its packed elements of width 1-3; a weighted linkage made in some as a
// copy of an earlier one in the clone (CopyLinkageTo: the header's index stays the earlier linkage's, which the piece's
// aliases are read through), its own lists then set again or cleared and its own packed elements added; decoys. Groups
// on any linkage (several on one), of any primitive type, name and word; an unweighted group's indices and bones
// anything, a weighted group's 1-40 triangles of its linkage's vertices. Answers whether a weighted group was made.
bool MakeSplitGeometry(cIGeometryDataContainer *f, std::vector<bool> &flags, std::vector<std::vector<uint16_t>> &lists,
                       std::mt19937 &rng)
{
    static const uint32_t kWideBones[] = {58, 59, 60, 61, 62, 63, 90, 120, 121, 180, 200};
    const uint32_t wideBones = rng() % 3 == 0 ? kWideBones[rng() % (sizeof(kWideBones) / sizeof(kWideBones[0]))] : 0;
    const uint32_t transforms = rng() % 8 == 0 && !wideBones ? 0 : 1 + rng() % (rng() % 4 == 0 ? 70 : 4);
    for (uint32_t t = 0; t < transforms; ++t) {
        cGeometryTransform x{};
        x.mRotation[3] = 1.0f;
        f->AddTransform(&x);
    }
    const uint32_t links = rng() % 10 == 0 ? 0 : 1 + rng() % kSplitMostLinks;
    SplitLink plan[kSplitMostLinks] = {};
    flags.assign(links, false);
    int32_t wideLink = -1;
    for (uint32_t l = 0; l < links; ++l) {
        SplitLink &p = plan[l];
        p.weighted = rng() % 3 != 0;
        std::vector<uint32_t> earlier;
        for (uint32_t j = 0; j < l; ++j)
            if (plan[j].weighted) earlier.push_back(j);
        f->AddLinkage();
        if (p.weighted && !earlier.empty() && rng() % 4 == 0) { // a copy of an earlier weighted linkage
            const uint32_t j = earlier[rng() % earlier.size()];
            f->CopyLinkageTo(j, f, l);
            p.size = plan[j].size;
            p.width = plan[j].width;
            for (uint32_t which = 0; which < 3; ++which) {
                if (rng() % 2) {
                    const uint16_t none = 0;
                    f->SetLinkageAliases(l, which, &none, 0);
                } else {
                    std::vector<uint16_t> alias(p.size);
                    for (uint16_t &a : alias) a = uint16_t(0x100 + rng() % 64);
                    f->SetLinkageAliases(l, which, alias.data(), p.size);
                }
            }
        } else {
            if (p.weighted && wideBones && wideLink < 0) { // the wide linkage: each bone on at least one vertex
                wideLink = int32_t(l);
                p.wide = wideBones;
                p.size = wideBones + rng() % 10;
            } else {
                p.size = p.weighted ? (rng() % 5 == 0 ? 30 + rng() % 20 : 1 + rng() % 12) : rng() % 10;
            }
            p.width = 1 + rng() % 3;
            f->SetLinkageReferencedSize(l, p.size);
            SetSplitAliases(f, l, p.size, rng);
        }
        if (rng() % 3 == 0) AddSplitDecoy(f, l, p.size, rng);
        if (p.weighted) AddPacked(f, l, p.size, p.width, p.wide, rng);
        if (rng() % 4 == 0) AddSplitDecoy(f, l, p.size, rng);
        flags[l] = p.weighted;
    }

    bool weightedGroups = false;
    static const char *const kGroupNames[] = {"body", "hair", "", "arms", "top"};
    const int32_t words[] = {-1, 0, 5, 0x7fffffff};
    // The wide linkage gets one more group (first, last or among the others): triangles (v, v+1, v+2) from every vertex,
    // in a shuffled order, so the group carries all its bones.
    const uint32_t groups = links ? rng() % 6 : 0;
    const uint32_t wideAt = wideLink >= 0 ? rng() % (groups + 1) : ~0u;
    for (uint32_t k = 0; k < groups + (wideLink >= 0); ++k) {
        const bool wide = k == wideAt;
        const uint32_t l = wide ? uint32_t(wideLink) : rng() % links;
        const uint32_t g = f->CountGroups();
        f->AddGroup(rng() % 4 ? 2 : rng() % 6, kGroupNames[rng() % 5], l, words[rng() % 4]);
        std::vector<uint16_t> indices, bones(rng() % 5);
        for (uint16_t &b : bones) b = uint16_t(rng() % 100);
        if (wide) {
            weightedGroups = true;
            const uint32_t n = plan[l].size;
            std::vector<uint32_t> order(n);
            for (uint32_t v = 0; v < n; ++v) order[v] = v;
            for (uint32_t v = n; v > 1; --v) std::swap(order[v - 1], order[rng() % v]);
            for (const uint32_t v : order)
                for (uint32_t c = 0; c < 3; ++c) indices.push_back(uint16_t((v + c) % n));
        } else if (plan[l].weighted && transforms) {
            weightedGroups = true;
            const uint32_t triangles = 1 + rng() % (plan[l].size >= 30 ? 40 : 6);
            for (uint32_t i = 0; i < triangles * 3; ++i) indices.push_back(uint16_t(rng() % plan[l].size));
        } else {
            indices.resize(rng() % 10);
            for (uint16_t &x : indices) x = uint16_t(rng() % 64);
        }
        if (indices.empty() && bones.empty() && rng() % 2) continue; // no indices set
        f->SetGroupVertexIndicesAndBones(g, indices.data(), uint32_t(indices.size()), bones.data(),
                                         uint32_t(bones.size()));
    }

    lists.assign(links, {});
    for (std::vector<uint16_t> &list : lists) {
        list.resize(rng() % 5);
        for (uint16_t &e : list) e = uint16_t(rng() % 40);
    }
    return weightedGroups;
}

// The threshold: there or not (the default 0.01), at the planted weights, 0, negative; NaN or past 1 only when no
// weighted group is split (see the narrowings below).
void PlantSplitSettings(bool weightedGroups, std::mt19937 &rng)
{
    const float thresholds[] = {0.01f, 0.0f, 0.25f, 0.5f, 0.125f, 1.0f, -1.0f, 0.0099999998f, 0.75f, 0.375f, kNaN, 2.0f};
    gSettings.value[0] = rng() % 4;
    gSettings.value[1] = rng() % 5;
    gSettings.value[2] = Bits(thresholds[rng() % (weightedGroups ? 10 : 12)]);
    gSettings.value[3] = rng() % 2;
}

// What the dump leaves out: each group's name and bones.
void NoteGroupExtras(cIGeometryDataContainer *f)
{
    for (uint32_t g = 0; g < f->CountGroups(); ++g) {
        cGeometryGroupInfo info{};
        f->GetGroupInfo(&info, g);
        sgfx::NoteText("group name", info.mName ? info.mName : "(null)");
        cGeometryRange<uint16_t> r;
        f->GetGroupBones(&r, g);
        NoteRangeOf("group bones", r, &PutHalf);
    }
}

using SplitFn = void(__fastcall *)(void *, void *, cIGeometryDataContainer *, std::vector<std::vector<uint16_t>> *,
                                   cIGeometryDataContainer *);
void __fastcall OurSplitByBones(void *self, void *, cIGeometryDataContainer *clone,
                                std::vector<std::vector<uint16_t>> *lists, cIGeometryDataContainer *out)
{
    static_cast<Deform *>(static_cast<cGeometryBuilder *>(self))->SplitByBones(clone, lists, out);
}

void RunSplit(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    unsigned splitCases = 0; // clones (ours) whose split cut some group into several pieces
    sgfx::CheckSides(ctx, "deform split", 200, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const SplitFn split = original ? ctx.Original<SplitFn>(0xa8fdb0) : &OurSplitByBones;
        SideScope side(ctx, original);
        Deform own; // ours on both sides: the split reads only its bone flags
        for (int k = 0; k < 3; ++k) {
            cIGeometryDataContainer *const clone = NewBox();
            std::vector<bool> flags;
            std::vector<std::vector<uint16_t>> lists;
            const bool weightedGroups = MakeSplitGeometry(clone, flags, lists, rng);
            PlantSplitSettings(weightedGroups, rng);
            drawfx::Note("settings", {gSettings.value[0], gSettings.value[2]});
            cIGeometryDataContainer *const out = NewBox();
            for (unsigned n = rng() % 3; n > 0; --n) { // linkages already there: the copies and pieces go after them
                const uint32_t l = out->CountLinkages();
                out->AddLinkage();
                out->SetLinkageReferencedSize(l, rng() % 5);
                if (rng() % 2) AddElement(out, l, kPosition, 0, 2, rng() % 5, rng);
            }
            Dump(clone);
            NoteGroupExtras(clone);
            char step[16];
            std::snprintf(step, sizeof(step), "split %d", k);
            sgfx::MarkStep(ctx, step);
            own.mHasBoneWeights = flags;
            split(static_cast<cGeometryBuilder *>(&own), nullptr, clone, &lists, out);
            // More groups out than in: some weighted group was cut into two or more pieces.
            if (!original && out->CountGroups() > clone->CountGroups()) ++splitCases;
            Dump(out);
            NoteGroupExtras(out);
        }
        side.End(&NoteSettings);
    });
    w.manager.Drop();
    std::fprintf(stderr, "deform split: %u of 600 clones cut a group into several pieces\n", splitCases);
    if (splitCases == 0) ctx.Fail("deform split: no clone cut a group into several pieces");
}


// ================================ Build ================================
// The container a Build is given answers through a copy of its vtable that logs the calls whose order and presence the
// dump cannot show (our container's CheckDataIntegrity is empty; clearing the linkages and the groups, and adding the
// delta targets before or after removing the bone weights, leave the same container) and passes each on.
constexpr uint32_t kContainerSlots = 59;
void *gLoggedVtable[kContainerSlots + 1]; // [0] the RTTI word before the vtable
void *gRealVtable[kContainerSlots];

uint32_t __fastcall LogAddElement(void *self, void *, uint32_t identity, uint32_t repetition, uint32_t block,
                                  uint32_t set)
{
    drawfx::Note("container add element", {identity, repetition, block, set});
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t);
    return reinterpret_cast<Fn>(gRealVtable[9])(self, nullptr, identity, repetition, block, set);
}

void __fastcall LogRemoveElements(void *self, void *, uint32_t identity, uint32_t block, uint32_t set)
{
    drawfx::Note("container remove elements", {identity, block, set});
    using Fn = void(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    reinterpret_cast<Fn>(gRealVtable[10])(self, nullptr, identity, block, set);
}

template <uint32_t Slot> void __fastcall LogNoArgs(void *self, void *)
{
    drawfx::Note("container call", Slot);
    using Fn = void(__fastcall *)(void *, void *);
    reinterpret_cast<Fn>(gRealVtable[Slot])(self, nullptr);
}

void LogContainerCalls(cIGeometryDataContainer *f)
{
    void **&vptr = *reinterpret_cast<void ***>(f);
    if (vptr == gLoggedVtable + 1) return;
    std::memcpy(gLoggedVtable, vptr - 1, sizeof gLoggedVtable);
    std::memcpy(gRealVtable, vptr, sizeof gRealVtable);
    gLoggedVtable[1 + 9] = reinterpret_cast<void *>(&LogAddElement);
    gLoggedVtable[1 + 10] = reinterpret_cast<void *>(&LogRemoveElements);
    gLoggedVtable[1 + 28] = reinterpret_cast<void *>(&LogNoArgs<28>); // ClearLinkages
    gLoggedVtable[1 + 30] = reinterpret_cast<void *>(&LogNoArgs<30>); // ClearGroups
    gLoggedVtable[1 + 55] = reinterpret_cast<void *>(&LogNoArgs<55>); // CheckDataIntegrity
    vptr = gLoggedVtable + 1;
}

// Whether every linkage BoneWeights flags (a linked weight element, block 0, of some transform's repetition) also gets
// its packed elements (some weight element it links, of a repetition below the container's count of block-0, set-0
// weight elements, reaching a vertex). One that does not would leave the split's kth packed element a later linkage's,
// or none: the original reads past its selection (see the narrowings above). `flagged` gets the flags.
bool EveryFlagPacks(cIGeometryDataContainer *f, std::vector<bool> &flagged)
{
    const uint32_t transforms = f->CountTransforms(), links = f->CountLinkages();
    uint32_t weights = 0;
    for (uint32_t e = 0; e < f->CountElements(); ++e) {
        cGeometryElementHeader h{};
        f->GetElementHeader(&h, e);
        if (h.mIdentity == Deform::kBoneWeights && h.mBlockFormat == 0 && h.mSetFormat == 0) ++weights;
    }
    flagged.assign(links, false);
    bool every = true;
    for (uint32_t l = 0; l < links; ++l) {
        for (uint32_t t = 0; t < transforms && !flagged[l]; ++t)
            flagged[l] = int32_t(FindLinkedElementPosition(f, l, Deform::kBoneWeights, t, 0)) >= 0;
        if (!flagged[l]) continue;
        bool packs = false;
        for (uint32_t i = 0; i < weights && !packs; ++i) {
            const int32_t position = int32_t(FindLinkedElementPosition(f, l, Deform::kBoneWeights, i, 0));
            if (position < 0) continue;
            std::vector<uint16_t> vertices;
            std::vector<float> values;
            ReadLinkedFloats(f, l, uint32_t(position), &vertices, &values);
            packs = !vertices.empty();
        }
        every = every && packs;
    }
    return every;
}

void RunBuild(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    sgfx::CheckSides(ctx, "deform build", 160, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        cIGeometryDataContainer *f = nullptr;
        std::vector<bool> flagged;
        do { // made again until every linkage BoneWeights flags gets its packed elements (see the narrowings above)
            f = NewBox();
            if (rng() % 3 == 0)
                MakeBoneGeometry(f, rng); // bone weights the packing reads (no morph targets)
            else
                MakeMorphGeometry(f, rng, rng() % 3 != 0);
        } while (!EveryFlagPacks(f, flagged));
        if (rng() % 2 == 0) { // groups on the unweighted linkages, which the split copies (several on one in some)
            static const char *const kGroupNames[] = {"body", "hair", ""};
            for (uint32_t l = 0; l < f->CountLinkages(); ++l) {
                if (flagged[l] || rng() % 3 == 0) continue;
                for (unsigned g = 1 + rng() % 2; g > 0; --g) {
                    const uint32_t group = f->CountGroups();
                    f->AddGroup(rng() % 4 ? 2 : rng() % 6, kGroupNames[rng() % 3], l, rng() % 2 ? -1 : 3);
                    std::vector<uint16_t> indices(rng() % 7), bones(rng() % 3);
                    for (uint16_t &x : indices) x = uint16_t(rng() % 16);
                    for (uint16_t &x : bones) x = uint16_t(rng() % 50);
                    f->SetGroupVertexIndicesAndBones(group, indices.data(), uint32_t(indices.size()), bones.data(),
                                                     uint32_t(bones.size()));
                }
            }
        }
        PlantSettings(rng);
        drawfx::Note("settings", {gSettings.value[0], gSettings.value[1], gSettings.value[2]});
        Dump(f);
        NoteGroupExtras(f);
        LogContainerCalls(f);
        const Builder b = Make(kDeform);
        NoteDeformWords(b);
        const unsigned builds = 1 + (rng() % 4 == 0);
        for (unsigned k = 0; k < builds; ++k) {
            if (k && !EveryFlagPacks(f, flagged)) break; // the first build's removals renumbered the elements
            sgfx::MarkStep(ctx, k ? "second build" : "build");
            (rng() % 4 ? b.base : b.OwnBase())->Build(f);
            Dump(f);
            NoteGroupExtras(f);
            NoteDeformWords(b);
        }
        if (rng() % 6 == 0) { // a container with transforms and nothing else
            cIGeometryDataContainer *const bare = NewBox();
            cGeometryTransform x{};
            x.mRotation[3] = 1.0f;
            bare->AddTransform(&x);
            LogContainerCalls(bare);
            sgfx::MarkStep(ctx, "bare build");
            b.base->Build(bare);
            Dump(bare);
            NoteDeformWords(b);
        }
        Drop(b);
        side.End(&NoteSettings);
    });
    w.manager.Drop();
}

} // namespace

DIFF_TEST(sg_process_deformations_builder_slots, 0xa8f280) { RunSlots(ctx); }

DIFF_TEST(sg_process_deformations_builder_morph, 0xa8dd90) { RunMorph(ctx); }

DIFF_TEST(sg_process_deformations_builder_bones, 0xa8cbc0) { RunBones(ctx); }

DIFF_TEST(sg_process_deformations_builder_split, 0xa8fdb0) { RunSplit(ctx); }

DIFF_TEST(sg_process_deformations_builder_build, 0xa8f480) { RunBuild(ctx); }
