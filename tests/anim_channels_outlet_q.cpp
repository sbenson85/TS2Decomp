// Differential tests for the quaternion outlet. Layer evaluation and Uber sampling have independent fakes.
// Narrowing: the extension type name is compared as text, not as a pointer (ours is a literal of our own; the image's
// text is "outlet_uber_Q" at 0xe63e68).
#include "anim_channels_fixture.h"
#include "anim_channels_outlet_fixture.h"
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "sg/AnimChannels.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cExtension.h"

#include <algorithm>
#include <array>
#include <bit>
#include <float.h>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using namespace outfx;

using A = cChannelUberOutletQAdapters;

// The class's own members after the base's part, as the tests write them.
struct QFields : OutletView {
    uint8_t applyAdditiveWithoutSample; // +0xe0
    float rotation[4];                  // +0xe4
};
static_assert(offsetof(QFields, applyAdditiveWithoutSample) == offsetof(cChannelUberOutletQ, applyAdditiveWithoutSample) &&
              offsetof(QFields, rotation) == offsetof(cChannelUberOutletQ, rotation));
using QView = LifetimeView<QFields, cChannelUberOutletQ, A, &AN_cChannelUberOutletQ_Constructor>;

struct Layout {
    QView outlet{};
    uint32_t faces[10]{};
};
static_assert(sizeof(Layout) == cChannelUberOutletQ::kSize);

Layout world;
alignas(cChannelUber) uint8_t channelStorage[12][cChannelUber::kSize];
cChannelUber *const channels = reinterpret_cast<cChannelUber *>(channelStorage);
int32_t offsets[] = {-4, 0x114, 0xf4, 0xfc, 0x108};
int32_t faceOffsets[] = {-4, -12};
void *uber[9];
void *outletTable[30];
void *quaternionTable[2];
void *unknownTable[3];
void *extensionTable[27];
float output[4];
float layerTotal, firstWeight;
float additiveWeight[6];
float additiveRotation[6][4];
bool acceptRotation;
void *queryOut;
void **observedOut;
constexpr float threshold = 0.00075f;

void *At(size_t offset) { return reinterpret_cast<uint8_t *>(&world) + offset; }

// The slots test (AnimOutletQ_Slots) runs the tests below with our side calling through our compiler's whole table of
// the face (as our constructor stores it, outfaces) instead of the image's table with the one slot replaced.
bool gOwnTables;

void *const *OwnTable(uint32_t tableRva)
{
    if (tableRva == 0xe63db4) return reinterpret_cast<void *const *>(&VTF_OutQVtFace);
    if (tableRva == 0xe63dc0) return reinterpret_cast<void *const *>(&VTF_OutQVtExtension);
    if (tableRva == 0xe63d08) return reinterpret_cast<void *const *>(&VTF_OutQVtPersist);
    if (tableRva == 0xe63d38) return reinterpret_cast<void *const *>(&VTF_OutQVtOutlet);
    if (tableRva == 0xe63d28) return reinterpret_cast<void *const *>(&VTF_OutQVtUnknown);
    return GameAddress<void *>(tableRva);
}

// Fills a test's copy of a face's table: the image's, with our replacement in `slot` on our side; or, in the slots
// test, our compiler's whole table on our side. Stand-ins a test writes afterwards apply to either.
void LoadFace(void **table, uint32_t tableRva, size_t size, unsigned side, int slot = -1, void *ours = nullptr)
{
    std::copy_n(side && gOwnTables ? OwnTable(tableRva) : GameAddress<void *>(tableRva), size, table);
    if (side && !gOwnTables && slot >= 0) table[slot] = ours;
}

void SetUp(uint32_t seed)
{
    StartSide();
    svcfx::AddRange(&world, sizeof(world), 0x06000000);
    svcfx::AddRange(channels, sizeof(channels), 0x07000000);
    svcfx::AddRange(output, sizeof(output), 0x08000000);
    auto &self = world.outlet;
    self.primaryVtable = GameAddress<void>(0xe63d00);
    self.vbtable = offsets;
    self.referenceCount = 60;
    self.persistVtable = GameAddress<void>(0xe63d08);
    self.owner = nullptr;
    self.nextExtension = nullptr;
    self.binding = nullptr;
    self.firstWeights = nullptr;
    self.secondWeights = nullptr;
    self.channels.clear();
    self.additiveChannels.clear();
    self.layerWeights.fill(0.0f);
    self.layerScales.fill(0.0f);
    self.activeLayers.fill(-1);
    self.firstChannelSpecial = seed % 3 ? 0xff : 0;
    self.reverseComposition = seed & 1 ? 0x80 : 0;
    self.applyAdditiveWithoutSample = seed & 2 ? 0x40 : 0;
    self.weight = -100.0f;
    self.firstWeight = 0.0f;
    self.target = nullptr;
    std::fill(std::begin(world.faces), std::end(world.faces), 0);
    PutP(At(0xf8), unknownTable);
    PutP(At(0x100), outletTable);
    // The outlet face's vbptr, as the game's objects carry it: the base QueryInterface (C++) reaches the counted
    // cIGZUnknown through it.
    PutP(At(0x104), faceOffsets);
    PutP(At(0x10c), quaternionTable);
    PutP(At(0x118), extensionTable);
    queryOut = reinterpret_cast<void *>(0x5e5e5e5e);
    observedOut = &queryOut;
}

void __fastcall WeightLayers(void *face, void *, uint32_t time)
{
    Ev(0x84000000);
    Ev(P(face));
    Ev(time);
    Ev(Bits(world.outlet.weight));
    world.outlet.weight = layerTotal;
    world.outlet.firstWeight = firstWeight;
}

void __fastcall WeightSpecialLayers(void *face, void *, uint32_t time)
{
    Ev(0x89000000);
    WeightLayers(face, nullptr, time);
}

float __fastcall SampleAdditive(cChannelUber *channel, void *, uint32_t time, cChannelUberOutlet::Sample *row)
{
    const unsigned index = unsigned(channel - channels) - 6;
    Ev(0xaa000000 + index);
    Ev(P(row->channel));
    Ev(row->layer);
    Ev(time);
    std::copy_n(additiveRotation[index], 4, row->rotation);
    return additiveWeight[index];
}

int32_t countBias;

uint32_t __fastcall Count(void *face, void *)
{
    Ev(0x24000000);
    Ev(P(face));
    return static_cast<uint32_t>(world.outlet.channels.size() + countBias);
}

bool __fastcall WriteRotation(void *face, void *, uint32_t time, float *out)
{
    Ev(0x10000000);
    Ev(P(face));
    Ev(P(out));
    Ev(time);
    for (unsigned i = 0; i < 4; ++i) {
        Ev(Bits(out[i]));
        out[i] = output[i];
    }
    return acceptRotation;
}

uint32_t SetRotation(svcfx::Obj *, uint32_t *arguments)
{
    const auto *const rotation = reinterpret_cast<const float *>(arguments[0]);
    for (unsigned i = 0; i < 4; ++i) Ev(Bits(rotation[i]));
    return 0;
}

uint32_t __fastcall LogRef(void *face, void *)
{
    Ev(0xb5000000);
    Ev(P(face));
    Ev(P(*observedOut));
    return ++F(face == At(0xf8) ? 0 : 1).refs;
}

constexpr float rotations[][4] = {
    {0, 0, 0, 1}, {0, 0, 0, 0}, {0, 0, 0, -1}, {0.0001220703125f, 0, 0, 1}, {0.6f, 0, 0, 0.8f},
    {0, 0.6f, 0, 0.8f}, {0, 0, 0.6f, -0.8f}, {0, 0, 0, 1.00001f}, {0, -0.6f, 0, 0.8f},
    {std::bit_cast<float>(0x7fc01001u), 0, 0, std::bit_cast<float>(0x7fc02002u)},
    {std::bit_cast<float>(1u), std::bit_cast<float>(0x80000001u), -0.0f, 1},
    {std::bit_cast<float>(0x7f800000u), 0, 0, std::bit_cast<float>(0xff800000u)}
};

unsigned nanCount;

// One value of the list, or (about one in six) a NaN of its own payload: two NaNs of different payloads meet in
// every product and sum of the sampler (layer scale * sample weight, firstWeight + accumulated, scale * component).
float Weight(std::mt19937 &rng, uint32_t mark)
{
    constexpr float weights[] = {0.0f, threshold, 0.03125f, 0.25f, 0.75f, 1.0f, 2.0f, -0.0f, -0.5f,
                                 std::bit_cast<float>(1u), std::bit_cast<float>(0x7f800000u),
                                 std::bit_cast<float>(0xff800000u)};
    if (rng() % 6 == 0) {
        ++nanCount;
        return Nan(rng, mark);
    }
    if (rng() % 4 == 0) return 0.001f + float(rng() % 100000) / 50000.0f;
    return weights[rng() % std::size(weights)];
}

void Rotation(std::mt19937 &rng, float *to, uint32_t mark)
{
    std::copy_n(rotations[rng() % std::size(rotations)], 4, to);
    if (rng() % 3 == 0) {
        float v[4];
        double norm = 0;
        for (auto &component : v) {
            component = float(int(rng() % 2001) - 1000) / 1000.0f;
            norm += double(component) * component;
        }
        if (norm > 0)
            for (unsigned i = 0; i < 4; ++i) to[i] = float(v[i] / std::sqrt(norm));
    }
    for (unsigned i = 0; i < 4; ++i)
        if (rng() % 8 == 0) {
            ++nanCount;
            to[i] = Nan(rng, mark + i);
        }
}

void MakeRecords(uint32_t seed)
{
    std::mt19937 rng(seed);
    auto &self = world.outlet;
    const unsigned normal = seed / 4 % 6;
    const unsigned additive = seed / 24 % 5;
    nanCount = 0;
    firstWeight = seed / 11 % 9 == 4 ? threshold : Weight(rng, 0x11);
    layerTotal = seed % 7 ? (seed % 13 == 5 ? Nan(rng, 0x12) : seed % 13 == 6 ? -0.25f : 0.25f) : (seed % 11 == 0 ? -0.0f : 0.0f);
    for (unsigned i = 0; i < 9; ++i) self.layerScales[i] = Weight(rng, 0x20 + i);
    for (unsigned i = 0; i < normal; ++i) {
        self.channels.push_back({&channels[i], 8 - i, Weight(rng, 0x30 + i)});
        Rotation(rng, self.channels.back().rotation, 0x100 + i * 8);
    }
    for (unsigned i = 0; i < additive; ++i) {
        self.additiveChannels.push_back({&channels[i + 6], 8 - i, Weight(rng, 0x50 + i)});
        const void *vt = uber;
        std::memcpy(&channels[i + 6], &vt, sizeof(vt));
        additiveWeight[i] = Weight(rng, 0x60 + i);
        Rotation(rng, additiveRotation[i], 0x200 + i * 8);
    }
}

void RecordWorld(Blob &out)
{
    const auto &self = world.outlet;
    Words(out, At(0), 0x20);
    Words(out, At(0x40), 0x10);
    Words(out, At(0x5c), 0x74);
    Words(out, At(0xdc), sizeof(world) - 0xdc);
    for (const auto &rows : {&self.channels, &self.additiveChannels}) {
        out.push_back(static_cast<uint32_t>(rows->size()));
        for (const auto &row : *rows) Words(out, &row, sizeof(row));
    }
    out.insert(out.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

} // namespace

DIFF_TEST(AnimOutletQ_SampleRotation, 0x9ec730)
{
    // The real quaternion helpers on both sides (ours on ours, the image's on the image's), each case under a drawn
    // x87 precision (24, 53 or 64 bits) and rounding mode; the control word is compared after the call.
    const char *const names[] = {"empty", "zero total", "ordinary", "special", "additive", "no additive",
                                 "base then modifier", "modifier then base", "x87 24", "x87 53", "x87 64",
                                 "round nearest", "round down", "round up", "round toward zero", "NaN pairs"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3840; ++seed) {
        Blob outcomes[2];
        std::mt19937 drawn(seed * 2654435761u + 7);
        const uint16_t cw = DrawCw(drawn);
        const float outputNan = Nan(drawn, 0x300);
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            MakeRecords(seed);
            auto &self = world.outlet;
            LoadFace(outletTable, 0xe63d38, 30, side);
            LoadFace(quaternionTable, 0xe63db4, 2, side, 1, Addr(&A::SampleRotation));
            outletTable[8] = reinterpret_cast<void *>(&WeightLayers);
            outletTable[9] = reinterpret_cast<void *>(&WeightSpecialLayers);
            uber[8] = reinterpret_cast<void *>(&SampleAdditive);
            std::copy_n(rotations[seed % std::size(rotations)], 4, output);
            if (seed % 4 == 1) output[seed / 4 % 4] = outputNan;
            auto *const destination = seed % 5 == 0 && !self.channels.empty() ? self.channels.front().rotation : output;
            bool ok;
            uint16_t after;
            const uint16_t saved = GetCw();
            ctx.Mark(side ? "replacement" : "image");
            SetCw(cw);
            ok = RawSlot<1, bool>(At(0x10c), uint32_t(seed * 0x1a91367u), destination);
            after = GetCw();
            SetCw(saved);
            if (side == 0) {
                paths.Hit(8 + (cw >> 8 & 3) / 2 + (cw >> 8 & 3) / 3);
                paths.Hit(11 + (cw >> 10 & 3));
                if (nanCount >= 2) paths.Hit(15);
                if (self.channels.empty()) paths.Hit(0);
                else if (!layerTotal) paths.Hit(1);
                else {
                    paths.Hit(self.firstChannelSpecial ? 3 : 2);
                    paths.Hit(self.additiveChannels.empty() ? 5 : 4);
                    paths.Hit(self.reverseComposition ? 6 : 7);
                }
            }
            outcomes[side].push_back(ok);
            outcomes[side].push_back(after);
            Words(outcomes[side], destination, sizeof(output));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "quaternion outlet", seed)) return;
    }
    paths.Check(ctx, "quaternion outlet");
}

DIFF_TEST(AnimOutletQ_ApplyRotation, 0x9ec660)
{
    for (uint32_t seed = 0; seed < 360; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            auto &self = world.outlet;
            LoadFace(outletTable, 0xe63d38, 30, side, 2, Addr(&A::Apply));
            LoadFace(quaternionTable, 0xe63db4, 2, side);
            outletTable[24] = reinterpret_cast<void *>(&Count);
            quaternionTable[1] = reinterpret_cast<void *>(&WriteRotation);
            countBias = seed % 7 == 3 ? -5 : 0;
            if (seed % 3) self.channels.push_back({&channels[0], 8});
            if (seed / 3 % 3) self.target = reinterpret_cast<nGZSceneGraph::cITransformNode *>(&F(6));
            F(6).Set(65, "p", 0u, &SetRotation);
            acceptRotation = seed / 9 % 2 == 0;
            std::copy_n(rotations[seed % std::size(rotations)], 4, output);
            std::copy_n(rotations[(seed + 4) % std::size(rotations)], 4, self.rotation);
            ctx.Mark(side ? "replacement" : "image");
            RawSlot<2, void>(At(0x100), uint32_t(seed * 0x89abc3u));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "apply quaternion rotation", seed)) return;
    }
}

DIFF_TEST(AnimOutletQ_SetApplyAdditiveWithoutSample, 0x9ecd60)
{
    for (uint32_t seed = 0; seed < 320; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(quaternionTable, 0xe63db4, 2, side, 0, Addr(&A::SetApplyAdditiveWithoutSample));
            RawSlot<0, void>(At(0x10c), uint32_t(0xa0b70000u | seed));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "set additive flag", seed)) return;
    }
}

DIFF_TEST(AnimOutletQ_QueryInterface, 0x9eccb0)
{
    constexpr uint32_t iids[] = {cChannelUberOutletQ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    void *table[7];
    for (uint32_t seed = 0; seed < 640; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(table, 0xe63d08, 7, side, 0, Addr(&A::QueryInterface));
            unknownTable[1] = reinterpret_cast<void *>(&LogRef);
            extensionTable[1] = reinterpret_cast<void *>(&LogRef);
            if (seed / 20 % 2) observedOut = &world.outlet.binding;
            PutP(At(0xc), table);
            const bool found = RawSlot<0, bool>(At(0xc), iids[seed % std::size(iids)], seed / 5 % 4 ? observedOut : nullptr);
            outcomes[side].push_back(found);
            outcomes[side].push_back(P(*observedOut));
            outcomes[side].push_back(F(0).refs);
            outcomes[side].push_back(F(1).refs);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "quaternion query interface", seed)) return;
    }
}

DIFF_TEST(AnimOutletQ_IsKindOf, 0x9ecdf0)
{
    shape::StandIn adapters(0xa3c130, const_cast<uint8_t *>(&OUTFACES_cExtension_IsKindOf), &RecordKind);
    constexpr uint32_t iids[] = {cChannelUberOutletQ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    for (uint32_t seed = 0; seed < 320; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(extensionTable, 0xe63dc0, 27, side, 23, Addr(&A::IsKindOf));
            const bool isKind = RawSlot<23, bool>(At(0x118), iids[seed % std::size(iids)]);
            outcomes[side].push_back(isKind);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "quaternion extension kind", seed)) return;
    }
}

namespace {

const PoolSpec kPool{0x9ec540, 0x9ec5c0, 0x9ecb60, {0x1064314, 0x1064318, 0x106431c, 0x1064320},
                     cChannelUberOutletQ::kSize, "quaternion outlet pool"};
const LifetimeSpec kLifetime{0x9ec380, 0x9ec4b0, 0xe63d00, 0x104, 0xe63e40, 0x110, 0xe63e48,
                             0x10c, 0x118, 0x100, cChannelUberOutletQ::kPoolHead, "quaternion outlet lifetime"};

// The class's own members a destructor meets (it releases none of them): drawn, so a destructor that wrote them shows.
void Members(QView *self, uint8_t *, uint32_t seed)
{
    std::mt19937 rng(seed * 31 + 5);
    self->applyAdditiveWithoutSample = static_cast<uint8_t>(rng());
    for (auto &component : self->rotation) component = float(int(rng() % 2001) - 1000) / 8.0f;
}

void Lifetime(difftest::Context &ctx, unsigned operation)
{
    TestLifetime<QView, cChannelUberOutletQ::kSize>(ctx, operation, kLifetime, &SetUp, offsets, channels, &Members);
}

void TestExtensionTypeName(difftest::Context &ctx)
{
    SetUp(0);
    LoadFace(extensionTable, 0xe63dc0, 27, 0);
    PutP(At(0x118), extensionTable);
    const char *const original = RawSlot<25, const char *>(At(0x118));
    LoadFace(extensionTable, 0xe63dc0, 27, 1, 25, Addr(&A::GetTypeName));
    const char *const ours = RawSlot<25, const char *>(At(0x118));
    // the text itself (ours is a literal of our own, the original's is the image's)
    ++ctx.cases;
    if (!original || !ours || std::strcmp(original, ours) != 0)
        ctx.Fail("quaternion extension type name: %s / %s", original ? original : "(null)", ours ? ours : "(null)");
}

void TestTypeInfo(difftest::Context &ctx)
{
    outfx::TestTypeInfo(ctx, At(0xc), 0xe63d08, Addr(&A::GetTypeInfo), &SetUp, "quaternion type info",
                        gOwnTables ? OwnTable(0xe63d08) : nullptr);
}

// The slots test only: QueryInterface through slot 0 of the cIGZUnknown face (+0xf8) and the extension face (+0x118),
// the image's tables against ours (each slot 0 a thunk to 0x9eccb0, own slots of the class with no hook row of their
// own; tools/slotaudit.py lists them). The face's AddRef (slot 1) is the logging stand-in on both sides.
void TestFaceQuery(difftest::Context &ctx)
{
    struct Face { size_t offset; uint32_t table; size_t size; };
    static constexpr Face kFaces[] = {{0xf8, 0xe63d28, 3}, {0x118, 0xe63dc0, 27}};
    constexpr uint32_t iids[] = {cChannelUberOutletQ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    void *table[27];
    for (uint32_t seed = 0; seed < 320; ++seed) {
        const Face &face = kFaces[seed % std::size(kFaces)];
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(table, face.table, face.size, side);
            unknownTable[1] = reinterpret_cast<void *>(&LogRef);
            extensionTable[1] = reinterpret_cast<void *>(&LogRef);
            table[1] = reinterpret_cast<void *>(&LogRef);
            if (seed / 20 % 2) observedOut = &world.outlet.binding;
            PutP(At(face.offset), table);
            const bool found = RawSlot<0, bool>(At(face.offset), iids[seed / 2 % std::size(iids)],
                                                seed / 5 % 4 ? observedOut : nullptr);
            outcomes[side].push_back(found);
            outcomes[side].push_back(P(*observedOut));
            outcomes[side].push_back(F(0).refs);
            outcomes[side].push_back(F(1).refs);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "quaternion face query interface", seed)) return;
    }
}

// The slots test only: GetNodeDepth through slot 19 of the outlet face (+0x100), the image's table (its vtordisp thunk
// 0x9ecef3 to 0xa27dd0) against ours, on a drawn depth.
void TestNodeDepth(difftest::Context &ctx)
{
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            world.outlet.nodeDepth = seed * 0x9e3779b9u;
            LoadFace(outletTable, 0xe63d38, 30, side);
            outcomes[side].push_back(RawSlot<19, uint32_t>(At(0x100)));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "outlet node depth", seed)) return;
    }
}

// The slots test only: SetTag through slot 3 of the outlet face (+0x100), the image's table (its vtordisp thunk
// 0x9ecd80 to 0xa27bc0) against ours, on a drawn tag.
void TestSetTag(difftest::Context &ctx)
{
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(outletTable, 0xe63d38, 30, side);
            RawSlot<3, void>(At(0x100), reinterpret_cast<void *>(uintptr_t(seed * 0x9e3779b9u)));
            outcomes[side].push_back(world.outlet.tag);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "outlet set tag", seed)) return;
    }
}

} // namespace

DIFF_TEST(AnimOutletQ_PoolAllocate, 0x9ec540) { TestPool<cChannelUberOutletQ>(ctx, 0, kPool, &SetUp); }
DIFF_TEST(AnimOutletQ_PoolFree, 0x9ec5c0) { TestPool<cChannelUberOutletQ>(ctx, 1, kPool, &SetUp); }
DIFF_TEST(AnimOutletQ_Create, 0x9ecb60) { TestPool<cChannelUberOutletQ>(ctx, 2, kPool, &SetUp); }
DIFF_TEST(AnimOutletQ_Construct, 0x9ec380) { Lifetime(ctx, 0); }
DIFF_TEST(AnimOutletQ_Destruct, 0x9ec4b0) { Lifetime(ctx, 1); }
DIFF_TEST(AnimOutletQ_DeletingDestructor, 0x9ec5e0) { Lifetime(ctx, 2); }

DIFF_TEST(AnimOutletQ_GetExtensionTypeName, 0x9ecb30) { TestExtensionTypeName(ctx); }

DIFF_TEST(AnimOutletQ_ClassId, 0x9ecbe0)
{
    using Fn = uint32_t(__cdecl *)();
    svcfx::Same(ctx, {ctx.Original<Fn>(0x9ecbe0)()}, {cChannelUberOutletQ::ClassId()}, "quaternion outlet class id", 0);
}

DIFF_TEST(AnimOutletQ_GetTypeInfo, 0x9ece20) { TestTypeInfo(ctx); }

// The vtable route of the quaternion outlet (lane 261122s: real C++ inheritance, src/sg/cChannelUberOutletQ.h): the slot
// tests above again, with our side calling through our compiler's whole table of the face the slot belongs to (the
// quaternion face, the outlet face, the persist referent and the extension face: the tables our constructor stores,
// AnimOutletQ_Construct) instead of the image's with the one slot replaced. `this` is the face's place in the object, so
// a slot order mistake, a dropped override or a wrong thunk adjustment calls the wrong body or the right one on the
// wrong place; plus QueryInterface through the cIGZUnknown and extension faces (TestFaceQuery). Left out: the primary
// table (the deleting destructor: AnimOutletQ_DeletingDestructor) and the slots inherited unchanged from
// cChannelUberOutlet and cExtension (AnimOutlet_Slots and those classes' tests). Which slots are the class's own is
// `tools/slotaudit.py cChannelUberOutletQ` (the image's tables against the base's), not the hook rows: an own slot with
// no row (lane 261123b: the attribute outlet's SetOwner) is called here too.
DIFF_TEST(AnimOutletQ_Slots, 0x9ec380)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_AnimOutletQ_SampleRotation(ctx);
    DiffTest_AnimOutletQ_ApplyRotation(ctx);
    DiffTest_AnimOutletQ_SetApplyAdditiveWithoutSample(ctx);
    DiffTest_AnimOutletQ_QueryInterface(ctx);
    DiffTest_AnimOutletQ_IsKindOf(ctx);
    TestExtensionTypeName(ctx);
    TestTypeInfo(ctx);
    TestFaceQuery(ctx);
    TestNodeDepth(ctx);
    TestSetTag(ctx);
}
