// Differential tests for the translation outlet. Layer evaluation and Uber sampling have independent fakes.
// Narrowing: the extension type name is compared as text, not as a pointer (ours is a literal of our own; the image's
// text is "outlet_uber_XYZ" at 0xe64090).
#include "anim_channels_fixture.h"
#include "anim_channels_outlet_fixture.h"
#include "game/vtable.h"
#include "sg/AnimChannels.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cChannelUberOutletXYZ.h"
#include "sg/cExtension.h"

#include <algorithm>
#include <array>
#include <bit>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using namespace outfx;

using A = cChannelUberOutletXYZAdapters;

// The class's own members after the base's part, as the tests write them.
struct XyzFields : OutletView {
    float position[3]; // +0xe0
};
static_assert(offsetof(XyzFields, position) == offsetof(cChannelUberOutletXYZ, position));
using XyzView = LifetimeView<XyzFields, cChannelUberOutletXYZ, A, &AN_cChannelUberOutletXYZ_Constructor>;

struct Layout {
    XyzView outlet{};
    uint32_t faces[10]{};
};
static_assert(sizeof(Layout) == cChannelUberOutletXYZ::kSize);

Layout world;
alignas(cChannelUber) uint8_t channelStorage[12][cChannelUber::kSize];
cChannelUber *const channels = reinterpret_cast<cChannelUber *>(channelStorage);
int32_t offsets[] = {-4, 0x10c, 0xec, 0xf4, 0x100};
int32_t faceOffsets[] = {-4, -12};
void *uber[9];
void *outletTable[30];
void *xyzTable[1];
void *unknownTable[3];
void *extensionTable[27];
float output[3];
float layerTotal;
std::array<float, 9> laterScales;
bool rescale;
unsigned layerCalls;
float additiveWeight[6];
float additiveTranslation[6][3];
bool acceptTranslation;
void *queryOut;
void **observedOut;
constexpr float threshold = 0.00075f;

void *At(size_t offset) { return reinterpret_cast<uint8_t *>(&world) + offset; }

// The slots test (AnimOutletXYZ_Slots) runs the tests below with our side calling through our compiler's whole table
// of the face (as our constructor stores it, outfaces) instead of the image's table with the one slot replaced.
bool gOwnTables;

void *const *OwnTable(uint32_t tableRva)
{
    if (tableRva == 0xe63fdc) return reinterpret_cast<void *const *>(&VTF_OutXyzVtFace);
    if (tableRva == 0xe63fe4) return reinterpret_cast<void *const *>(&VTF_OutXyzVtExtension);
    if (tableRva == 0xe63f30) return reinterpret_cast<void *const *>(&VTF_OutXyzVtPersist);
    if (tableRva == 0xe63f60) return reinterpret_cast<void *const *>(&VTF_OutXyzVtOutlet);
    if (tableRva == 0xe63f50) return reinterpret_cast<void *const *>(&VTF_OutXyzVtUnknown);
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
    self.primaryVtable = GameAddress<void>(0xe63f28);
    self.vbtable = offsets;
    self.referenceCount = 60;
    self.persistVtable = GameAddress<void>(0xe63f30);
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
    self.weight = -100.0f;
    self.firstWeight = 0.0f;
    self.target = nullptr;
    self.position[0] = 11.0f;
    self.position[1] = -12.0f;
    self.position[2] = 13.0f;
    std::fill(std::begin(world.faces), std::end(world.faces), 0);
    PutP(At(0xf0), unknownTable);
    PutP(At(0xf8), outletTable);
    // The outlet face's vbptr, as the game's objects carry it: the base QueryInterface (C++) reaches the counted
    // cIGZUnknown through it.
    PutP(At(0xfc), faceOffsets);
    PutP(At(0x104), xyzTable);
    PutP(At(0x110), extensionTable);
    queryOut = reinterpret_cast<void *>(0x5e5e5e5e);
    observedOut = &queryOut;
    layerCalls = 0;
}

// The layer evaluation: sets the total and, on some seeds, rewrites the layer scales the sampler reads afterwards.
void __fastcall WeightLayers(void *face, void *, uint32_t time)
{
    Ev(0x84000000 + layerCalls++);
    Ev(P(face));
    Ev(time);
    Ev(Bits(world.outlet.weight));
    world.outlet.weight = layerTotal;
    if (rescale) world.outlet.layerScales = laterScales;
}

// The Uber channel's weighted sample: answers per record, and writes the record's translation the sampler reads next.
float __fastcall SampleAdditive(cChannelUber *channel, void *, uint32_t time, cChannelUberOutlet::Sample *row)
{
    const unsigned index = unsigned(channel - channels) - 6;
    Ev(0xaa000000 + index);
    Ev(P(row->channel));
    Ev(row->layer);
    Ev(time);
    for (unsigned i = 0; i < 3; ++i) Ev(Bits(output[i]));
    std::copy_n(additiveTranslation[index], 3, row->translation);
    return additiveWeight[index];
}

int32_t countBias;

uint32_t __fastcall Count(void *face, void *)
{
    Ev(0x24000000);
    Ev(P(face));
    return static_cast<uint32_t>(world.outlet.channels.size() + countBias);
}

nGZSceneGraph::cITransformNode *retarget;

bool __fastcall WriteTranslation(void *face, void *, uint32_t time, float *out)
{
    if (retarget) world.outlet.target = retarget;
    Ev(0x10000000);
    Ev(P(face));
    Ev(P(out));
    Ev(time);
    for (unsigned i = 0; i < 3; ++i) {
        Ev(Bits(out[i]));
        out[i] = output[i];
    }
    return acceptTranslation;
}

uint32_t SetTranslationOther(svcfx::Obj *, uint32_t *arguments)
{
    Ev(0x65000000);
    Ev(P(reinterpret_cast<const float *>(arguments[0])));
    return 0;
}

uint32_t SetTranslation(svcfx::Obj *, uint32_t *arguments)
{
    const auto *const translation = reinterpret_cast<const float *>(arguments[0]);
    Ev(0x64000000);
    Ev(P(translation));
    for (unsigned i = 0; i < 3; ++i) Ev(Bits(translation[i]));
    return 0;
}

uint32_t __fastcall LogRef(void *face, void *)
{
    Ev(0xb5000000);
    Ev(P(face));
    Ev(P(*observedOut));
    return ++F(face == At(0xf0) ? 0 : 1).refs;
}

unsigned nanCount;

// One value of the list (zeros of both signs, a negative, a denormal, infinities), or about one in six a NaN of its own
// payload: two NaNs of different payloads meet in the scale * weight product and the weighted sums.
float Weight(std::mt19937 &rng, uint32_t mark)
{
    constexpr float weights[] = {0.0f, threshold, 0.03125f, 0.25f, 0.75f, 1.0f, 2.0f, -0.0f, -0.5f,
                                 std::bit_cast<float>(1u), std::bit_cast<float>(0x80000003u),
                                 std::bit_cast<float>(0x7f800000u), std::bit_cast<float>(0xff800000u)};
    if (rng() % 6 == 0) {
        ++nanCount;
        return Nan(rng, mark);
    }
    if (rng() % 4 == 0) return 0.001f + float(rng() % 100000) / 50000.0f;
    return weights[rng() % std::size(weights)];
}

void Translation(std::mt19937 &rng, float *to, uint32_t mark)
{
    constexpr float values[] = {0.0f, -0.0f, 1.0f, -3.5f, 1e30f, -1e30f, 0.1f, std::bit_cast<float>(5u),
                                std::bit_cast<float>(0x80000005u), std::bit_cast<float>(0x7f800000u),
                                std::bit_cast<float>(0xff800000u), 7.25e-3f};
    for (unsigned i = 0; i < 3; ++i) {
        to[i] = rng() % 3 ? float(int(rng() % 20001) - 10000) / 64.0f : values[rng() % std::size(values)];
        if (rng() % 8 == 0) {
            ++nanCount;
            to[i] = Nan(rng, mark + i);
        }
    }
}

void MakeRecords(uint32_t seed)
{
    std::mt19937 rng(seed);
    auto &self = world.outlet;
    const unsigned normal = seed / 4 % 6;
    const unsigned additive = seed / 24 % 5;
    nanCount = 0;
    layerTotal = seed % 7 ? (seed % 13 == 5 ? Nan(rng, 0x12) : seed % 13 == 6 ? -0.25f : 0.25f)
                          : (seed % 11 == 0 ? -0.0f : 0.0f);
    for (unsigned i = 0; i < 9; ++i) self.layerScales[i] = Weight(rng, 0x20 + i);
    rescale = seed % 5 == 2;
    for (unsigned i = 0; i < 9; ++i) laterScales[i] = Weight(rng, 0x40 + i);
    for (unsigned i = 0; i < normal; ++i) {
        self.channels.push_back({&channels[i], 8 - i, Weight(rng, 0x30 + i)});
        Translation(rng, self.channels.back().translation, 0x100 + i * 8);
    }
    for (unsigned i = 0; i < additive; ++i) {
        self.additiveChannels.push_back({&channels[i + 6], 8 - i, Weight(rng, 0x50 + i)});
        Translation(rng, self.additiveChannels.back().translation, 0x180 + i * 8);
        const void *vt = uber;
        std::memcpy(&channels[i + 6], &vt, sizeof(vt));
        additiveWeight[i] = Weight(rng, 0x60 + i);
        Translation(rng, additiveTranslation[i], 0x200 + i * 8);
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

DIFF_TEST(AnimOutletXYZ_SampleTranslation, 0x9ed2d0)
{
    // Each case under a drawn x87 precision and rounding mode (the Uber fake's float return passes the x87 stack); the
    // control word is compared after the call. Some cases write the result over the first record's translation.
    const char *const names[] = {"empty", "zero total", "nothing above threshold", "blended", "additive",
                                 "no additive", "x87 24", "x87 53", "x87 64", "round nearest", "round down",
                                 "round up", "round toward zero", "NaN pairs", "aliased out", "rescaled layers"};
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
            LoadFace(outletTable, 0xe63f60, 30, side);
            LoadFace(xyzTable, 0xe63fdc, 1, side, 0, Addr(&A::SampleTranslation));
            outletTable[8] = reinterpret_cast<void *>(&WeightLayers);
            uber[8] = reinterpret_cast<void *>(&SampleAdditive);
            output[0] = float(seed % 17) - 8.0f;
            output[1] = -0.0f;
            output[2] = std::bit_cast<float>(0x7f800000u);
            if (seed % 4 == 1) output[seed / 4 % 3] = outputNan;
            const bool aliased = seed % 5 == 0 && !self.channels.empty();
            auto *const destination =
                aliased ? self.channels.front().translation + (seed % 10 == 0 ? 1 : 0) : output;
            bool ok;
            uint16_t after;
            const uint16_t saved = GetCw();
            ctx.Mark(side ? "replacement" : "image");
            SetCw(cw);
            ok = RawSlot<0, bool>(At(0x104), uint32_t(seed * 0x1a91367u), destination);
            after = GetCw();
            SetCw(saved);
            if (side == 0) {
                paths.Hit(6 + (cw >> 8 & 3) / 2 + (cw >> 8 & 3) / 3);
                paths.Hit(9 + (cw >> 10 & 3));
                if (nanCount >= 2) paths.Hit(13);
                if (aliased) paths.Hit(14);
                if (self.channels.empty()) paths.Hit(0);
                else if (!layerTotal) paths.Hit(1);
                else {
                    if (rescale) paths.Hit(15);
                    if (!ok) paths.Hit(2);
                    else paths.Hit(3), paths.Hit(self.additiveChannels.empty() ? 5 : 4);
                }
            }
            outcomes[side].push_back(ok);
            outcomes[side].push_back(after);
            Words(outcomes[side], destination, sizeof(output));
            Words(outcomes[side], output, sizeof(output));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "translation outlet", seed)) return;
    }
    paths.Check(ctx, "translation outlet");
}

DIFF_TEST(AnimOutletXYZ_ApplyTranslation, 0x9ed200)
{
    for (uint32_t seed = 0; seed < 360; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            auto &self = world.outlet;
            LoadFace(outletTable, 0xe63f60, 30, side, 2, Addr(&A::Apply));
            LoadFace(xyzTable, 0xe63fdc, 1, side);
            outletTable[24] = reinterpret_cast<void *>(&Count);
            xyzTable[0] = reinterpret_cast<void *>(&WriteTranslation);
            countBias = seed % 7 == 3 ? -5 : seed % 7 == 4 ? -int32_t(seed % 3) : 0;
            if (seed % 3) self.channels.push_back({&channels[0], 8});
            if (seed / 3 % 3) self.target = reinterpret_cast<nGZSceneGraph::cITransformNode *>(&F(6));
            F(6).Set(64, "p", 0u, &SetTranslation);
            F(1).Set(64, "p", 0u, &SetTranslationOther);
            retarget = self.target && seed % 5 == 2 ? reinterpret_cast<nGZSceneGraph::cITransformNode *>(&F(1)) : nullptr;
            acceptTranslation = seed / 9 % 2 == 0;
            output[0] = float(seed) * 0.5f;
            output[1] = -0.0f;
            output[2] = std::bit_cast<float>(0x7fc12340u + seed);
            ctx.Mark(side ? "replacement" : "image");
            RawSlot<2, void>(At(0xf8), uint32_t(seed * 0x89abc3u));
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "apply translation", seed)) return;
    }
}

DIFF_TEST(AnimOutletXYZ_QueryInterface, 0x9ed630)
{
    constexpr uint32_t iids[] = {cChannelUberOutletXYZ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    void *table[7];
    for (uint32_t seed = 0; seed < 640; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(table, 0xe63f30, 7, side, 0, Addr(&A::QueryInterface));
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
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "translation query interface", seed)) return;
    }
}

DIFF_TEST(AnimOutletXYZ_IsKindOf, 0x9ed750)
{
    shape::StandIn adapters(0xa3c130, const_cast<uint8_t *>(&OUTFACES_cExtension_IsKindOf), &RecordKind);
    constexpr uint32_t iids[] = {cChannelUberOutletXYZ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
    for (uint32_t seed = 0; seed < 320; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(extensionTable, 0xe63fe4, 27, side, 23, Addr(&A::IsKindOf));
            const bool isKind = RawSlot<23, bool>(At(0x110), iids[seed % std::size(iids)]);
            outcomes[side].push_back(isKind);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "translation extension kind", seed)) return;
    }
}

namespace {

const PoolSpec kPool{0x9ed0e0, 0x9ed160, 0x9ed4e0, {0x1064604, 0x1064608, 0x106460c, 0x1064610},
                     cChannelUberOutletXYZ::kSize, "translation outlet pool"};
const LifetimeSpec kLifetime{0x9ecf10, 0x9ed050, 0xe63f28, 0xfc, 0xe64064, 0x108, 0xe6406c,
                             0x104, 0x110, 0xf8, cChannelUberOutletXYZ::kPoolHead, "translation outlet lifetime"};


// The class's own member a destructor meets (it releases none): written, so a destructor that wrote it shows.
void Position(XyzView *self, uint8_t *, uint32_t seed)
{
    self->position[0] = float(seed);
    self->position[1] = -0.0f;
    self->position[2] = std::bit_cast<float>(0x7fa00000u + seed);
}

void Lifetime(difftest::Context &ctx, unsigned operation)
{
    TestLifetime<XyzView, cChannelUberOutletXYZ::kSize>(ctx, operation, kLifetime, &SetUp, offsets, channels, &Position);
}

void TestExtensionTypeName(difftest::Context &ctx)
{
    SetUp(0);
    LoadFace(extensionTable, 0xe63fe4, 27, 0);
    const char *const original = RawSlot<25, const char *>(At(0x110));
    LoadFace(extensionTable, 0xe63fe4, 27, 1, 25, Addr(&A::GetTypeName));
    const char *const ours = RawSlot<25, const char *>(At(0x110));
    // the text itself (ours is a literal of our own, the original's is the image's)
    ++ctx.cases;
    if (!original || !ours || std::strcmp(original, ours) != 0)
        ctx.Fail("translation extension type name: %s / %s", original ? original : "(null)", ours ? ours : "(null)");
}

void TestTypeInfo(difftest::Context &ctx)
{
    outfx::TestTypeInfo(ctx, At(0xc), 0xe63f30, Addr(&A::GetTypeInfo), &SetUp, "translation type info",
                        gOwnTables ? OwnTable(0xe63f30) : nullptr);
}

// The slots test only: QueryInterface through slot 0 of the cIGZUnknown face (+0xf0) and the extension face (+0x110),
// the image's tables against ours (each slot 0 a thunk to 0x9ed630, own slots of the class with no hook row of their
// own; tools/slotaudit.py lists them). The face's AddRef (slot 1) is the logging stand-in on both sides.
void TestFaceQuery(difftest::Context &ctx)
{
    struct Face { size_t offset; uint32_t table; size_t size; };
    static constexpr Face kFaces[] = {{0xf0, 0xe63f50, 3}, {0x110, 0xe63fe4, 27}};
    constexpr uint32_t iids[] = {cChannelUberOutletXYZ::kIid, cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0x67644578};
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
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "translation face query interface", seed)) return;
    }
}

// The slots test only: SetTag through slot 3 of the outlet face (+0xf8), the image's table (its vtordisp thunk 0x9ed6e0
// to 0xa27bc0) against ours, on a drawn tag.
void TestSetTag(difftest::Context &ctx)
{
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            LoadFace(outletTable, 0xe63f60, 30, side);
            RawSlot<3, void>(At(0xf8), reinterpret_cast<void *>(uintptr_t(seed * 0x9e3779b9u)));
            outcomes[side].push_back(world.outlet.tag);
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "translation outlet set tag", seed)) return;
    }
}

} // namespace

DIFF_TEST(AnimOutletXYZ_PoolAllocate, 0x9ed0e0) { TestPool<cChannelUberOutletXYZ>(ctx, 0, kPool, &SetUp); }
DIFF_TEST(AnimOutletXYZ_PoolFree, 0x9ed160) { TestPool<cChannelUberOutletXYZ>(ctx, 1, kPool, &SetUp); }
DIFF_TEST(AnimOutletXYZ_Create, 0x9ed4e0) { TestPool<cChannelUberOutletXYZ>(ctx, 2, kPool, &SetUp); }
DIFF_TEST(AnimOutletXYZ_Construct, 0x9ecf10) { Lifetime(ctx, 0); }
DIFF_TEST(AnimOutletXYZ_Destruct, 0x9ed050) { Lifetime(ctx, 1); }
DIFF_TEST(AnimOutletXYZ_DeletingDestructor, 0x9ed180) { Lifetime(ctx, 2); }

DIFF_TEST(AnimOutletXYZ_GetExtensionTypeName, 0x9ed4c0) { TestExtensionTypeName(ctx); }

DIFF_TEST(AnimOutletXYZ_ClassId, 0x9ed560)
{
    using Fn = uint32_t(__cdecl *)();
    svcfx::Same(ctx, {ctx.Original<Fn>(0x9ed560)()}, {cChannelUberOutletXYZ::ClassId()}, "translation outlet class id", 0);
}

DIFF_TEST(AnimOutletXYZ_GetTypeInfo, 0x9ed780) { TestTypeInfo(ctx); }

// The vtable route of the translation outlet (lane 261122s: real C++ inheritance, src/sg/cChannelUberOutletXYZ.h): the
// slot tests above again, with our side calling through our compiler's whole table of the face the slot belongs to
// (the translation face, the outlet face, the persist referent and the extension face: the tables our constructor
// stores, AnimOutletXYZ_Construct) instead of the image's with the one slot replaced. `this` is the face's place in the
// object, so a slot order mistake, a dropped override or a wrong thunk adjustment calls the wrong body or the right one
// on the wrong place; plus QueryInterface through the cIGZUnknown and extension faces (TestFaceQuery). Left out: the
// primary table (the deleting destructor: AnimOutletXYZ_DeletingDestructor) and the slots inherited unchanged from
// cChannelUberOutlet and cExtension (AnimOutlet_Slots and those classes' tests). Which slots are the class's own is
// `tools/slotaudit.py cChannelUberOutletXYZ` (the image's tables against the base's), not the hook rows: an own slot
// with no row (lane 261123b: the attribute outlet's SetOwner) is called here too.
DIFF_TEST(AnimOutletXYZ_Slots, 0x9ecf10)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_AnimOutletXYZ_SampleTranslation(ctx);
    DiffTest_AnimOutletXYZ_ApplyTranslation(ctx);
    DiffTest_AnimOutletXYZ_QueryInterface(ctx);
    DiffTest_AnimOutletXYZ_IsKindOf(ctx);
    TestExtensionTypeName(ctx);
    TestTypeInfo(ctx);
    TestFaceQuery(ctx);
    TestSetTag(ctx);
}
