// The end-to-end acceptance test of animation decoding and evaluation (lane 261215x): real ANIM resources of the game's
// packages read by the original's cAnimResourceConst and by ours, every channel evaluated at five times, and the two
// compared by the canonical summary standalone/anim_eval prints (standalone/anim_eval_summary.h).
//
//   decode     the factory's object, its Read over one shared reader (ours) and memory stream: the bytes consumed, the
//              targets, channels, every key, IK chains and targets and event keys, as counts and hashes per section.
//   evaluate   at 0, 1/4, 1/2, 3/4 and the whole of the length: each component's Evaluate, Hermite and EvaluateRange and
//              each channel's composed value, through that side's own channel types, strategies and channel data.
//   release    the counts the last releases return, the pool's and the manager's counts, and the blocks left.
//
// Floats are compared as bit patterns: no tolerance. Nothing of ours calls an original here: each side's classes come
// from that side's factories (FakeCom), and the cells the two share are emptied before each side.
//
// AnimEval_DecodeAndEvaluate: the picks below, from all 39 packages that hold animations (versions 6 and 7), each
//   printed as `anim-expected <package> <instance> <group> <resource> <line>`, the line anim_eval prints for it.
// AnimEval_RealPackageSweep: every kSweepStride-th animation of every package under local/game; with the environment
//   variable TS2_ANIM_SWEEP=all every one, and each package's `anim-total` line is the total anim_eval --all prints for it.
//
// The packages are read by gmdcfx's own reader (tests/gmdc_package_fx.h), not by the game's code or ours. Read only.
#include "../standalone/anim_eval_summary.h"
#include "gmdc_package_fx.h"
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChannelData.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cIKStrategy.h"
#include "sg/cSGResource.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace nGZSceneDBAnim;
using nGZSceneGraph::cISGResource;

constexpr uint32_t kRead = 0xa16630, kCreate = 0xa111c0, kDataCreate = 0x9e0cb0;
using UnknownFactory = cIGZUnknown *(__cdecl *)();
using ResourceFactory = cISGResource *(__cdecl *)();

// ---- the resources ----
struct Pick {
    const char *package;
    uint32_t group, instance, resource;
};
// From a survey of all 32,394 shipped animations: of each package the one with the most of something, some packages'
// median and smallest too (the comment: its targets, channels, keys, IK chains and event keys).
constexpr uint32_t kGroup = 0x1c0532fa;
constexpr Pick kPicks[] = {
    {"Base\\TSData\\Res\\Catalog\\Bins\\H05.bundle.package", kGroup, 0xff296fb3, 0x23a96204}, // most IK chains: T5 C84 K9322 I4 E2
    {"Base\\TSData\\Res\\Catalog\\Bins\\H05.bundle.package", kGroup, 0xff6ed3a0, 0x33bfc2b1}, // median keys: T1 C50 K561 I4 E0
    {"Base\\TSData\\Res\\Catalog\\Bins\\H06.bundle.package", kGroup, 0xff220b84, 0x32e448d4}, // most events: T5 C81 K2179 I0 E8
    {"Base\\TSData\\Res\\Catalog\\Bins\\H06.bundle.package", kGroup, 0xffc0111d, 0xd1203a87}, // fewest keys: T5 C81 K1421 I4 E5
    {"Base\\TSData\\Res\\Sims3D\\LightRigs.package", kGroup, 0xff2e4382, 0x7ab7df5c}, // most targets: T4 C61 K899 I0 E0
    {"Base\\TSData\\Res\\Sims3D\\Objects00.package", kGroup, 0xff82ad17, 0xdb4813fc}, // most channels: T4 C106 K8379 I4 E0
    {"Base\\TSData\\Res\\Sims3D\\Objects00.package", kGroup, 0xff2bcd81, 0xf882044c}, // median keys: T1 C51 K406 I4 E3
    {"Base\\TSData\\Res\\Sims3D\\Sims00.package", kGroup, 0xffc12c8d, 0xd14038b4}, // most IK chains: T3 C99 K6510 I5 E3
    {"EP1\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff842f2d, 0xc7ada182}, // most events: T5 C81 K3181 I4 E22
    {"EP1\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff5f5006, 0x4fcee605}, // most targets: T5 C103 K6671 I4 E0
    {"EP1\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff84ae6f, 0xfefbb070}, // median keys: T5 C81 K1288 I4 E0
    {"EP2\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffd78e6c, 0x5174f084}, // most channels: T5 C105 K5604 I4 E12
    {"EP2\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff505237, 0x39d4f570}, // fewest keys: T1 C1 K3 I0 E0
    {"EP2\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffffb6a0, 0xf584861a}, // most IK chains: T5 C93 K15801 I4 E1
    {"EP2\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff1e2f17, 0xb4aae286}, // most events: T5 C81 K7276 I4 E19
    {"EP2\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff2bfa2f, 0x6fbe5567}, // median keys: T5 C79 K2134 I2 E1
    {"EP3\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff851a9d, 0x57d9090a}, // most targets: T5 C104 K7310 I4 E7
    {"EP3\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff04408c, 0x0684a6c1}, // most channels: T5 C107 K7500 I4 E12
    {"EP3\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffabdbeb, 0xa6d36e12}, // most IK chains: T5 C80 K14588 I4 E3
    {"EP3\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff3fe2a2, 0xb444f9a2}, // median keys: T4 C79 K2126 I2 E3
    {"EP4\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffd1d4e5, 0x9342d883}, // most events: T5 C81 K847 I4 E22
    {"EP4\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff4ded8a, 0xdb353903}, // fewest keys: T1 C2 K6 I0 E2
    {"EP4\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff1f4277, 0x2beecc1b}, // most targets: T5 C101 K4178 I4 E1
    {"EP4\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff5ed1bb, 0xecc573b9}, // most channels: T5 C104 K9976 I4 E4
    {"EP4\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff5be972, 0xb37eb685}, // median keys: T2 C76 K2572 I0 E1
    {"EP5\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff82b79b, 0xcdd5a591}, // most IK chains: T5 C101 K9444 I4 E8
    {"EP5\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffa04397, 0x9e1e9f54}, // most events: T5 C85 K8156 I4 E28
    {"EP5\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffd8f948, 0x232bed31}, // most targets: T5 C109 K7013 I4 E3
    {"EP5\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffd069e6, 0x52fe19e5}, // median keys: T5 C81 K1321 I4 E0
    {"EP6\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff35fd04, 0xff164d3c}, // most channels: T5 C104 K7469 I4 E10
    {"EP6\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff4dcee5, 0x242d1d05}, // fewest keys: T1 C2 K6 I0 E0
    {"EP6\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffcd7593, 0x7293106a}, // most IK chains: T5 C89 K1555 I5 E1
    {"EP6\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffc699fe, 0xefcaa90d}, // most events: T5 C81 K7742 I2 E23
    {"EP6\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffe0beaa, 0x6ab12a55}, // median keys: T5 C67 K2261 I2 E0
    {"EP7\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff61d530, 0x218ecbcf}, // most targets: T5 C101 K2065 I4 E2
    {"EP7\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffcc3e9a, 0x455fc2a7}, // most channels: T5 C105 K9220 I4 E3
    {"EP7\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff3e2a07, 0x92ec768f}, // most IK chains: T5 C101 K20200 I4 E0
    {"EP7\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffecc7bc, 0x8abf706c}, // median keys: T5 C81 K2096 I4 E7
    {"EP8\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff6b0bad, 0xe6d7435d}, // most events: T5 C85 K2892 I4 E17
    {"EP8\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff41632e, 0xab0f4fb3}, // fewest keys: T1 C2 K6 I0 E0
    {"EP8\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffaedca9, 0x84c3d4d9}, // most targets: T5 C105 K5169 I4 E2
    {"EP8\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xffb86cbd, 0x4910b6ed}, // most channels: T5 C103 K5482 I4 E3
    {"EP8\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff8e8780, 0x5238bb95}, // median keys: T5 C81 K2094 I4 E1
    {"EP9\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff44e534, 0x3ed8f68a}, // most IK chains: T5 C101 K9209 I4 E7
    {"EP9\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xffea9c8d, 0x5be82c4b}, // most events: T5 C93 K4536 I4 E11
    {"EP9\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff34f377, 0xaa67a9a6}, // most targets: T5 C93 K4652 I4 E3
    {"EP9\\TSData\\Res\\3D\\Sims00.package", kGroup, 0xff7f27ee, 0x1e4798d1}, // median keys: T5 C87 K2425 I2 E1
    {"SP1\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffeceba1, 0xc05ca575}, // most channels: T5 C101 K5993 I4 E4
    {"SP1\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff8cf1bb, 0x3478d0a2}, // fewest keys: T1 C1 K6 I0 E3
    {"SP2\\TSData\\Res\\3D\\carryforward.sgfiles.package", kGroup, 0xff1d0072, 0x4a46d1d0}, // most IK chains: T4 C103 K8554 I4 E2
    {"SP4\\TSData\\Res\\3D\\carryforward.sgfiles.package", kGroup, 0xff20fbd2, 0x8158c2f3}, // most events: T5 C91 K6864 I3 E10
    {"SP4\\TSData\\Res\\3D\\carryforward.sgfiles.package", kGroup, 0xffa6e86e, 0x4a3e6dce}, // median keys: T5 C81 K1054 I4 E3
    {"SP4\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff05cb50, 0x980ce685}, // most targets: T2 C4 K8 I0 E0
    {"SP5\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffa120f5, 0x04d2041e}, // most channels: T5 C105 K5439 I4 E2
    {"SP6\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffa400e6, 0xa2c055f0}, // most IK chains: T5 C101 K5463 I4 E7
    {"SP6\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xffd80e40, 0x34e6b6e4}, // median keys: T5 C81 K1501 I4 E3
    {"SP6\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff878f68, 0x3fe28335}, // most events: T1 C51 K1250 I4 E4
    {"SP6\\TSData\\Res\\3D\\Objects00.package", kGroup, 0xff20cf05, 0x369a949c}, // fewest keys: T1 C2 K6 I0 E0
    {"SP7\\TSData\\Res\\3D\\CarryForward.sgfiles.package", kGroup, 0xff0f8e65, 0xa54e8858}, // most targets: T5 C101 K4176 I4 E6
};
constexpr uint32_t kSweepStride = 40;
constexpr size_t kBatch = 128; // resources in memory at a time

struct Loaded {
    Pick key;
    std::vector<uint8_t> block; // after the RCOL header
    animsum::Summary expected;  // the original's
};
std::vector<Loaded> gLoaded; // one per seed
std::map<uint32_t, uint32_t> gChannelTypes, gChainCounts; // what the originals held: by type id, by chains per target

// The offset of an RCOL's one animation block, or 0: the optional 0xffff0000 | version word, the links (group, instance,
// resource from version 1, type), the block count and the block's class id.
size_t AnimBlock(const std::vector<uint8_t> &b)
{
    if (b.size() < 16) return 0;
    size_t at = 4;
    uint32_t version = 0, links = gmdcfx::Word(b, 0);
    if ((links & 0xffff0000u) == 0xffff0000u) {
        version = links & 0xffff;
        links = gmdcfx::Word(b, at);
        at += 4;
    }
    at += size_t(links) * (version >= 1 ? 16 : 12);
    if (at + 8 > b.size() || gmdcfx::Word(b, at) != 1 || gmdcfx::Word(b, at + 4) != cAnimResourceConst::kTypeId) return 0;
    return at + 8;
}

bool LoadOne(difftest::Context &ctx, const gmdcfx::Package &package, const Pick &key)
{
    std::vector<uint8_t> file;
    if (!package.Find(cAnimResourceConst::kTypeId, key.group, key.instance, key.resource, file)) {
        ctx.Fail("%s: no animation %08x %08x %08x (or a bad QFS stream)", key.package, key.group, key.instance, key.resource);
        return false;
    }
    const size_t at = AnimBlock(file);
    if (at == 0) {
        ctx.Fail("%s %08x: not an RCOL with one animation block", key.package, key.instance);
        return false;
    }
    gLoaded.push_back({key, {file.begin() + ptrdiff_t(at), file.end()}, {}});
    return true;
}

// ---- each side's world ----
difftest::Context *gCtx;
bool gOriginal; // the side running
uint32_t gSeed; // the resource it reads

// The class registry: the IK chains' and the channel types' strategies, from the running side's own factories.
struct FakeCom {
    struct Class {
        uint32_t id, rva; // the original's factory
        void *ours;
    };
    virtual uint32_t QueryInterface(uint32_t, void **) { return 0; }
    virtual uint32_t AddRef() { return 1; }
    virtual uint32_t Release() { return 1; }
    virtual uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out)
    {
        static const Class kClasses[] = {
            {cIKStrategy7DOF::kClassId, 0x9ea7f0, reinterpret_cast<void *>(&cIKStrategy7DOF::Create)},
            {cIKStrategyLookAt::kClassId, 0x9eb490, reinterpret_cast<void *>(&cIKStrategyLookAt::Create)},
            {cIKStrategyLookAtDog::kClassId, 0x9ec170, reinterpret_cast<void *>(&cIKStrategyLookAtDog::Create)},
            {cChannelStrategy::kClassId, 0x9de110, reinterpret_cast<void *>(&cChannelStrategy::InstanceUnknown)},
            {cChannelStrategyXYZ::kClassId, 0x9df120, reinterpret_cast<void *>(&cChannelStrategyXYZ::InstanceUnknown)},
            {cChannelStrategyQ::kClassId, 0x9e0580, reinterpret_cast<void *>(&cChannelStrategyQ::InstanceUnknown)},
        };
        drawfx::Note("class asked", {classId, iid});
        for (const Class &c : kClasses)
            if (c.id == classId) {
                auto *const make = gOriginal ? gCtx->Original<UnknownFactory>(c.rva) : reinterpret_cast<UnknownFactory>(c.ours);
                return make()->QueryInterface(iid, out);
            }
        return 0;
    }
};
FakeCom gCom;
void *__cdecl StandFramework() { return &gCom; }

// The channel data pool's blocks (RZMemory::Malloc, 0x1be3b0; the game never frees them): the last side's are freed when
// the next one starts.
std::vector<void *> gPoolBlocks;
void *__cdecl PoolMalloc(uint32_t bytes)
{
    difftest::NotCounted quiet;
    drawfx::Note("pool block", bytes);
    gPoolBlocks.push_back(std::malloc(bytes));
    return gPoolBlocks.back();
}

// Both sides' lazily built objects live in the same cells: empty for each side, so each builds its own.
//   0x10f5b60..: the channel types' singletons (F1 to F4, XYZ, Q); 0x10f5b98..: the strategies'; 0x10f5ea4: the v6
//   channels' table of types; 0x10632b0: the channel data pool's blocks and free list.
constexpr uint32_t kSharedCells[] = {0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c, 0x10f5b74, 0x10f5b88, 0x10f5b98,
                                     0x10f5b9c, 0x10f5ba0, 0x10f5ea4, 0x10f5ea8, 0x10f5eac, 0x10f5eb0, 0x10f5eb4,
                                     0x10f5eb8, 0x10f5ebc, 0x10f5ec0, 0x10632b0, 0x10632b4};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    gSeed = seed;
    sgfx::gPool.Reset(cells);
    sgfx::gResources.Reset(cells);
    for (uint32_t cell : kSharedCells) cells.Set(cell, 0u);
    for (void *block : gPoolBlocks) std::free(block);
    gPoolBlocks.clear();
}

void Census(cIAnimResourceConst &anim)
{
    for (uint32_t t = 0; t < anim.TargetCount(); ++t) {
        cIAnimTarget &target = *animsum::TargetAt(anim, t);
        ++gChainCounts[target.ChainsCount()];
        for (uint32_t c = 0; c < target.ChannelsCount(); ++c) ++gChannelTypes[target.ChannelsAtConst(c)->ChannelTypeId()];
    }
}

// One side's read, evaluation and release of the seed's resource.
void DecodeAndEvaluate(bool original)
{
    difftest::AllocationCounter counter;
    gOriginal = original;
    Loaded &loaded = gLoaded[gSeed];
    gmdcfx::Over(&loaded.block);
    ifaces::cIGZPersistReader *reader;
    {
        difftest::NotCounted quiet; // replacing the last reader frees its deque: the fixture's heap use
        reader = gmdcfx::Reader();
    }

    auto *const resource = original ? gCtx->Original<ResourceFactory>(kCreate)()
                                    : static_cast<cISGResource *>(cAnimResourceConst::Create());
    {
        difftest::NotCounted quiet; // pointers into the object log as tag | offset on both sides
        drawfx::AddRange(reinterpret_cast<uint8_t *>(resource) - cAnimResourceConst::kSecondaryOffset,
                         cAnimResourceConst::kSize, 0x6c000000u);
    }
    void *answer = nullptr;
    resource->QueryInterface(cAnimResourceConst::kIid, &answer);
    auto *const anim = static_cast<cIAnimResourceConst *>(answer);
    drawfx::Note("made", uint32_t(anim != nullptr));
    if (anim == nullptr) return;
    resource->Read(reader);
    drawfx::Note("read to", {uint32_t(gmdcfx::gAt), uint32_t(loaded.block.size())});

    answer = nullptr;
    (original ? gCtx->Original<UnknownFactory>(kDataCreate)() : cChannelData::Create())
        ->QueryInterface(cIChannelData::kIid, &answer);
    auto *const data = static_cast<cIChannelData *>(answer);
    const animsum::Summary summary = animsum::Summarize(*anim, *data);
    for (int i = 0; i < animsum::Summary::kSections; ++i)
        drawfx::Note("section", {uint32_t(i), summary.counts[i], uint32_t(summary.hashes[i]), uint32_t(summary.hashes[i] >> 32)});
    if (original) {
        difftest::NotCounted quiet;
        loaded.expected = summary;
        Census(*anim);
    }
    drawfx::Note("channel data released", data->Release());
    drawfx::Note("resource released", anim->Release());
    sgfx::gResources.NoteRefs();
    sgfx::gPool.NoteCounts();
    drawfx::Note("blocks left", uint32_t(counter.Blocks()));
}

// Both sides over everything loaded.
void Check(difftest::Context &ctx, const char *what)
{
    gCtx = &ctx;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &PoolMalloc};
    sgfx::CheckSides(ctx, what, unsigned(gLoaded.size()), Build,
                     [](bool original, std::mt19937 &) { DecodeAndEvaluate(original); });
}

void PrintCensus()
{
    std::printf("  channel types:");
    for (auto [id, n] : gChannelTypes) std::printf(" %08x=%u", unsigned(id), unsigned(n));
    std::printf("; targets by IK chains:");
    for (auto [chains, n] : gChainCounts) std::printf(" %u=%u", unsigned(chains), unsigned(n));
    std::printf("\n");
    gChannelTypes.clear();
    gChainCounts.clear();
}

std::wstring Wide(const char *text) { return std::wstring(text, text + std::strlen(text)); }

} // namespace

DIFF_TEST(AnimEval_DecodeAndEvaluate, kRead)
{
    const std::wstring game = gmdcfx::GameDir();
    if (game.empty()) {
        std::printf("  SKIP AnimEval_DecodeAndEvaluate: no game copy (local/game)\n");
        return;
    }
    gLoaded.clear();
    gmdcfx::Package package;
    const char *open = nullptr;
    for (const Pick &pick : kPicks) {
        if (open == nullptr || std::strcmp(open, pick.package) != 0) {
            if (!package.Load(game + L"\\" + Wide(pick.package))) {
                std::printf("  SKIP AnimEval_DecodeAndEvaluate: cannot read %s\n", pick.package);
                return;
            }
            open = pick.package;
        }
        if (!LoadOne(ctx, package, pick)) return;
    }
    Check(ctx, "anim");
    for (const Loaded &l : gLoaded)
        std::printf("  anim-expected %s %08x %08x %08x %s\n", l.key.package, l.key.instance, l.key.group, l.key.resource,
                    l.expected.Line().c_str());
    PrintCensus();
}

DIFF_TEST(AnimEval_RealPackageSweep, kRead)
{
    const std::wstring game = gmdcfx::GameDir();
    if (game.empty()) {
        std::printf("  SKIP AnimEval_RealPackageSweep: no game copy (local/game)\n");
        return;
    }
    wchar_t mode[8] = {};
    const bool all = GetEnvironmentVariableW(L"TS2_ANIM_SWEEP", mode, 8) == 3 && std::wcscmp(mode, L"all") == 0;

    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(game))
        if (entry.is_regular_file() && entry.path().extension() == L".package") files.push_back(entry.path());
    std::sort(files.begin(), files.end());

    uint32_t packages = 0, resources = 0, next = 0;
    for (const std::filesystem::path &file : files) {
        gmdcfx::Package package;
        if (!package.Load(file.wstring())) continue; // an empty package
        const std::string name = std::filesystem::relative(file, game).string();
        const size_t words = package.entrySize / 4;
        animsum::Totals totals; // of the original's answers
        gLoaded.clear();
        auto flush = [&] {
            Check(ctx, name.c_str());
            for (const Loaded &l : gLoaded) totals.Add(l.expected);
            gLoaded.clear();
        };
        for (size_t e = 0; e < package.index.size(); e += words) {
            const uint32_t *w = &package.index[e];
            if (w[0] != cAnimResourceConst::kTypeId) continue;
            if (!all && next++ % kSweepStride != 0) continue;
            if (!LoadOne(ctx, package, {name.c_str(), w[1], w[2], words == 6 ? w[3] : 0})) return;
            if (gLoaded.size() == kBatch) flush();
        }
        if (!gLoaded.empty()) flush();
        packages += totals.resources != 0;
        resources += totals.resources;
        if (all && totals.resources != 0) std::printf("  anim-total %s %s\n", name.c_str(), totals.Line().c_str());
    }
    std::printf("  anim-sweep: %u animations of %u packages compared\n", unsigned(resources), unsigned(packages));
    PrintCensus();
}
