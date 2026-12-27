// Differential tests for the base animation outlet. Slots run through a copy of its image vtable.
#include "anim_channels_fixture.h"
#include "anim_channels_outlet_faces.h"
#include "anim_channels_outlet_fixture.h"
#include "game/vtable.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cExtension.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <float.h>
#include <limits>

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIObjectGraphNode;
using nGZSceneGraph::cITransformNode;

struct World {
    outfx::OutletView outlet{};
    uint32_t faces[7]{};
};
static_assert(sizeof(World) == cChannelUberOutlet::kSize);

World world;
alignas(cChannelUber) uint8_t channelStorage[12][cChannelUber::kSize];
cChannelUber *const channels = reinterpret_cast<cChannelUber *>(channelStorage);
float firstWeights[9], secondWeights[9];
void *queryOut;
void **observedOut;
void *unknownTable[3];
void *extensionTable[3];
void *stringTable[34];
int32_t baseOffsets[] = {-4, 0xf4, 0xe0, 0xe8};
int32_t outletOffsets[] = {-4, -12};

void *At(size_t offset) { return reinterpret_cast<uint8_t *>(&world) + offset; }

// The slots test (AnimOutlet_Slots) runs the tests below with our side calling through our compiler's whole table of the
// face (as our constructor stores it) instead of the image's table with the one slot replaced.
bool gOwnTables;

void *const *OwnTable(uint32_t tableRva)
{
    if (tableRva == 0xe67cb4) return reinterpret_cast<void *const *>(&VTF_OutletVtFace);
    if (tableRva == 0xe67c84) return reinterpret_cast<void *const *>(&VTF_OutletVtPersist);
    if (tableRva == 0xe67d30) return reinterpret_cast<void *const *>(&VTF_OutletVtExtension);
    if (tableRva == 0xe67ca4) return reinterpret_cast<void *const *>(&VTF_OutletVtUnknown);
    return nullptr;
}

template <class Ret, class... Arg>
Ret Slot(size_t offset, uint32_t tableRva, size_t tableSize, int slot, const void *replacement, bool ours, Arg... arg)
{
    void *table[34];
    std::copy_n(ours && gOwnTables ? OwnTable(tableRva) : GameAddress<void *>(tableRva), tableSize, table);
    if (ours && !gOwnTables) table[slot] = const_cast<void *>(replacement);
    void *saved;
    std::memcpy(&saved, At(offset), sizeof(saved));
    PutP(At(offset), table);
    using Fn = Ret(__thiscall *)(void *, Arg...);
    auto *const entry = reinterpret_cast<Fn>(table[slot]);
    if constexpr (std::is_void_v<Ret>) {
        entry(At(offset), arg...);
        PutP(At(offset), saved);
    } else {
        const Ret result = entry(At(offset), arg...);
        PutP(At(offset), saved);
        return result;
    }
}

template <class Ret, class Member, class... Arg>
Ret OutletSlot(int slot, Member replacement, bool ours, Arg... arg)
{
    if constexpr (std::is_null_pointer_v<Member>) return Slot<Ret>(0xec, 0xe67cb4, 30, slot, nullptr, ours, arg...);
    else return Slot<Ret>(0xec, 0xe67cb4, 30, slot, Addr(replacement), ours, arg...);
}

void SetUp(uint32_t seed)
{
    StartSide();
    svcfx::AddRange(&world, sizeof(world), 0x06000000);
    svcfx::AddRange(channels, sizeof(channels), 0x07000000);
    svcfx::AddRange(firstWeights, sizeof(firstWeights), 0x08000000);
    svcfx::AddRange(secondWeights, sizeof(secondWeights), 0x09000000);
    auto &self = world.outlet;
    std::mt19937 rng(seed);
    self.primaryVtable = GameAddress<void>(0xe67c7c);
    self.vbtable = baseOffsets;
    self.persistVtable = GameAddress<void>(0xe67c84);
    self.referenceCount = 100;
    self.owner = nullptr;
    self.nextExtension = nullptr;
    self.tag = rng();
    self.nodeDepth = rng();
    self.binding = &F(5);
    self.target = reinterpret_cast<cITransformNode *>(&F(6));
    self.firstWeights = nullptr;
    self.secondWeights = nullptr;
    self.channels.clear();
    self.additiveChannels.clear();
    self.name.mVTable = GameAddress<void>(0xd9b470);
    std::string("seeded").swap(self.name.mString);
    self.name.mRefCount = rng();
    self.weight = SomeFloat(rng);
    self.firstWeight = SomeFloat(rng);
    for (int i = 0; i < 9; ++i) {
        self.layerWeights[i] = SomeFloat(rng);
        self.layerScales[i] = SomeFloat(rng);
        self.activeLayers[i] = rng();
        firstWeights[i] = SomeFloat(rng);
        secondWeights[i] = SomeFloat(rng);
    }
    self.reverseComposition = static_cast<uint8_t>(rng());
    self.firstChannelSpecial = seed & 1 ? static_cast<uint8_t>(rng() | 1) : 0;
    self.flag = static_cast<uint8_t>(rng());
    std::fill(std::begin(world.faces), std::end(world.faces), 0);
    PutP(At(0xe4), unknownTable);
    PutP(At(0xec), GameAddress<void>(0xe67cb4));
    PutP(At(0xf0), outletOffsets);
    PutP(At(0xf8), extensionTable);
    for (size_t i = 0; i < 12; ++i) {
        auto &channel = channels[i];
        channel.outlet_ = nullptr;
        channel.flagC_ = 0x80;
    }
    queryOut = reinterpret_cast<void *>(0x5e5e5e5e);
    observedOut = &queryOut;
}

void RecordSamples(Blob &blob, const std::vector<cChannelUberOutlet::Sample> &samples, bool inserted)
{
    blob.push_back(static_cast<uint32_t>(samples.size()));
    blob.push_back(static_cast<uint32_t>(samples.capacity()));
    for (const auto &sample : samples) {
        blob.push_back(Norm(P(sample.channel)));
        // 0xa27006/0xa2701b and 0xa27113/0xa27128 initialise only the first 40 bytes of new rows.
        const size_t bytes = inserted && sample.channel == &channels[11] ? 40 : sizeof(sample);
        Words(blob, &sample.layer, bytes - 4);
    }
}

void RecordWorld(Blob &blob, bool inserted = false)
{
    auto &self = world.outlet;
    Words(blob, At(0), 0x20);
    blob.push_back(self.name.mRefCount);
    blob.push_back(static_cast<uint32_t>(self.name.mString.capacity()));
    blob.push_back(static_cast<uint32_t>(self.name.mString.size()));
    for (unsigned char ch : self.name.mString) blob.push_back(ch);
    Words(blob, At(0x40), 0x10);
    Words(blob, At(0x5c), 0x74);
    Words(blob, At(0xdc), sizeof(world) - 0xdc);
    RecordSamples(blob, self.channels, inserted);
    RecordSamples(blob, self.additiveChannels, inserted);
    for (size_t i = 0; i < 12; ++i) {
        const auto &channel = channels[i];
        blob.push_back(P(channel.outlet_));
        blob.push_back(channel.flagC_);
    }
    blob.insert(blob.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

enum class Accessor {
    Extension, Channel, Weights, Name, Tag, Find, Count, FindAdditive, CountAdditive,
    SetTag, SetBinding, SetFlag, Depth, SetDepth, Query, IsKindOf, SetOwner,
    // the slots test only: the face's slots with no hook row (folded bodies, the SetName adjustor, Flag), and the
    // reference counts of the cIGZUnknown, persist and extension faces with the persist face's empty Read and Write
    Folded, Counts
};

constexpr uint32_t kIids[] = {cChannelUberOutlet::kIid, 1, 0x5b0aaa74, 0xbb11a53e, 0x3b253dc7, 0xfb859324,
                              nGZSceneGraph::cIExtension::kIid, 0x87654321};

uint32_t __fastcall LogAddRef(void *face, void *)
{
    Ev(0xa7000000);
    Ev(P(face));
    Ev(P(*observedOut));
    return ++F(face == At(0xe4) ? 0 : 1).refs;
}

uint32_t QueryTarget(svcfx::Obj *self, uint32_t *args)
{
    Ev(P(world.outlet.owner));
    if (self->value[0]) *reinterpret_cast<void **>(args[1]) = &F(6);
    return self->value[0];
}

const char *__fastcall ReadName(void *self, void *)
{
    Ev(0x15000000);
    Ev(P(self));
    return reinterpret_cast<const char *>(At(0x24));
}

static bool __fastcall RecordKind(void *face, void *, uint32_t iid)
{
    Ev(0x3c130);
    Ev(P(face));
    Ev(iid);
    return (iid & 2) != 0;
}

void TestAccess(difftest::Context &ctx, Accessor op)
{
    constexpr unsigned kCases = 720;
    for (uint32_t seed = 0; seed < kCases; ++seed) {
        const auto *const channel = &channels[seed % 6];
        const int32_t count = op == Accessor::Channel ? 1 + seed % 5 : seed % 5;
        const int32_t index = count ? int32_t(seed / 5) % count : 0;
        const uint32_t iid = kIids[seed % std::size(kIids)];
        Blob outcomes[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "replacement" : "image");
            SetUp(seed);
            auto &self = world.outlet;
            const bool ours = side != 0;
            for (int32_t i = 0; i < count; ++i) {
                self.channels.push_back({&channels[i], uint32_t(8 - i)});
                self.additiveChannels.push_back({&channels[i + 1], uint32_t(8 - i)});
            }
            Blob &result = outcomes[side];
            switch (op) {
            case Accessor::Extension:
                result.push_back(P(OutletSlot<void *>(seed & 1, &cChannelUberOutletAdapters::GetExtension, ours)));
                break;
            case Accessor::Channel:
                result.push_back(P(OutletSlot<cChannelUber *>(10, &cChannelUberOutletAdapters::GetChannel, ours, index)));
                break;
            case Accessor::Weights:
                result.push_back(P(OutletSlot<float *>(29, &cChannelUberOutletAdapters::GetLayerWeights, ours)));
                break;
            case Accessor::Name:
                std::copy_n(GameAddress<void *>(0xd9b470), 34, stringTable);
                stringTable[5] = reinterpret_cast<void *>(&ReadName);
                self.name.mVTable = stringTable;
                result.push_back(P(OutletSlot<const char *>(21, &cChannelUberOutletAdapters::GetName, ours)));
                break;
            case Accessor::Tag:
                result.push_back(OutletSlot<uint32_t>(18, &cChannelUberOutletAdapters::GetTag, ours));
                break;
            case Accessor::Find:
                result.push_back(OutletSlot<int32_t>(23, &cChannelUberOutletAdapters::FindChannel, ours, channel));
                break;
            case Accessor::Count:
                result.push_back(OutletSlot<int32_t>(24, &cChannelUberOutletAdapters::ChannelCount, ours));
                break;
            case Accessor::FindAdditive:
                result.push_back(OutletSlot<int32_t>(25, &cChannelUberOutletAdapters::FindAdditiveChannel, ours, channel));
                break;
            case Accessor::CountAdditive:
                result.push_back(OutletSlot<int32_t>(26, &cChannelUberOutletAdapters::AdditiveChannelCount, ours));
                break;
            case Accessor::SetTag:
                OutletSlot<void>(3, &cChannelUberOutletAdapters::SetTag, ours, uint32_t(0x80000000u + seed));
                break;
            case Accessor::SetBinding:
                OutletSlot<void>(7, &cChannelUberOutletAdapters::SetBinding, ours,
                                 seed & 1 ? static_cast<void *>(&F(7)) : nullptr);
                break;
            case Accessor::SetFlag:
                OutletSlot<void>(5, &cChannelUberOutletAdapters::SetFlag, ours, 0xface0000u + seed);
                break;
            case Accessor::Depth:
                result.push_back(OutletSlot<uint32_t>(19, &cChannelUberOutletAdapters::GetNodeDepth, ours));
                break;
            case Accessor::SetDepth: {
                const unsigned end = seed % 5;
                for (unsigned i = 0; i < 4; ++i)
                    F(10 + i).Set(33, "", i + 1 == end ? nullptr : &F(11 + i));
                auto *node = reinterpret_cast<cICompositionTreeNode *>(seed % 7 ? &F(10) : nullptr);
                auto *root = reinterpret_cast<cICompositionTreeNode *>(&F(10 + (seed / 7) % 5));
                F(14).Set(33, "", nullptr);
                OutletSlot<void>(4, &cChannelUberOutletAdapters::SetNodeDepth, ours, node, root);
                break;
            }
            case Accessor::Query:
                unknownTable[1] = reinterpret_cast<void *>(&LogAddRef);
                extensionTable[1] = reinterpret_cast<void *>(&LogAddRef);
                if (seed / 24 % 2) observedOut = &self.binding;
                result.push_back(Slot<bool>(0xc, 0xe67c84, 7, 0, Addr(&cChannelUberOutletAdapters::QueryInterface),
                                            ours, iid, seed / 8 % 3 ? observedOut : nullptr));
                result.push_back(P(*observedOut));
                result.push_back(F(0).refs);
                result.push_back(F(1).refs);
                break;
            case Accessor::IsKindOf: {
                shape::StandIn adapters(0xa3c130, const_cast<uint8_t *>(&OUTFACES_cExtension_IsKindOf), &RecordKind);
                result.push_back(Slot<bool>(0xf8, 0xe67d30, 27, 23, Addr(&cChannelUberOutletAdapters::IsKindOf),
                                            ours, iid));
                break;
            }
            case Accessor::SetOwner:
                F(7).Set(0, "dp", 0u, &QueryTarget);
                F(7).value[0] = seed % 3 == 1;
                Slot<void>(0xf8, 0xe67d30, 27, 21, Addr(&cChannelUberOutletAdapters::SetOwner), ours,
                           reinterpret_cast<cIObjectGraphNode *>(seed % 3 ? &F(7) : nullptr));
                result.push_back(F(6).refs);
                break;
            case Accessor::Folded: {
                static constexpr int kFolded[] = {6, 15, 16, 17, 20, 22, 27, 28};
                const int slot = kFolded[seed % std::size(kFolded)];
                const uint32_t value = 0xc0de0000u + seed * 0x101u;
                switch (slot) {
                case 6: {
                    // names that fit the string's own buffer (no block: the fixture keeps one string across seeds)
                    static const char *const kTexts[] = {"", "outlet", "fifteen bytes.."};
                    const char *const text = kTexts[seed / 8 % 3];
                    result.push_back(Norm(P(OutletSlot<void *>(6, nullptr, ours, text))));
                    break;
                }
                case 15: OutletSlot<void>(15, nullptr, ours, uint8_t(value)); break;
                case 16: OutletSlot<void>(16, nullptr, ours, seed & 8 ? firstWeights : nullptr); break;
                case 17: OutletSlot<void>(17, nullptr, ours, seed & 8 ? secondWeights : nullptr); break;
                case 20: result.push_back(OutletSlot<uint8_t>(20, nullptr, ours)); break;
                case 22: result.push_back(P(OutletSlot<void *>(22, nullptr, ours))); break;
                case 27: result.push_back(OutletSlot<uint8_t>(27, nullptr, ours)); break;
                default: result.push_back(std::bit_cast<uint32_t>(OutletSlot<float>(28, nullptr, ours))); break;
                }
                break;
            }
            case Accessor::Counts: {
                struct Pick { size_t face; uint32_t table; size_t size; int slot; };
                static constexpr Pick kPicks[] = {{0xe4, 0xe67ca4, 3, 1},  {0xe4, 0xe67ca4, 3, 2},  {0xc, 0xe67c84, 7, 1},
                                                  {0xc, 0xe67c84, 7, 2},   {0xc, 0xe67c84, 7, 3},   {0xc, 0xe67c84, 7, 5},
                                                  {0xf8, 0xe67d30, 27, 1}, {0xf8, 0xe67d30, 27, 2}, {0xe4, 0xe67ca4, 3, 0},
                                                  {0xf8, 0xe67d30, 27, 0}}; // (+0xf8 slot 0: an own slot, slotaudit)
                const Pick &k = kPicks[seed % std::size(kPicks)];
                self.referenceCount = 2 + seed % 5;
                if (k.slot == 0) {
                    result.push_back(Slot<bool>(k.face, k.table, k.size, 0, nullptr, ours, iid, &queryOut));
                    result.push_back(P(queryOut) == 0x5e5e5e5eu ? 0x5e5e5e5eu : Norm(P(queryOut))); // (SetUp's mark)
                } else if (k.slot == 3 || k.slot == 5) {
                    Slot<void>(k.face, k.table, k.size, k.slot, nullptr, ours, static_cast<void *>(&F(8)));
                } else {
                    result.push_back(Slot<uint32_t>(k.face, k.table, k.size, k.slot, nullptr, ours));
                }
                break;
            }
            }
            RecordWorld(result);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "outlet access", seed)) return;
    }
}

void *uberTable[9];
float sampleWeights[12], blendWeights[12];

float __fastcall SampleBlended(cChannelUber *channel, void *, uint32_t time, cChannelUberOutlet::Sample *row,
                              float *blend)
{
    const auto index = channel - channels;
    Ev(0x70000000 + uint32_t(index));
    Ev(time);
    Ev(P(row->channel));
    Ev(row->layer);
    Ev(Bits(*blend));
    *blend = blendWeights[index];
    for (unsigned i = 0; i < 4; ++i) row->rotation[i] = Float(0x3f000000u + uint32_t(index) + i);
    return sampleWeights[index];
}

float __fastcall SampleUnblended(cChannelUber *channel, void *, uint32_t time, cChannelUberOutlet::Sample *row)
{
    const auto index = channel - channels;
    Ev(0x80000000u + uint32_t(index));
    Ev(time);
    Ev(P(row->channel));
    Ev(row->layer);
    for (unsigned i = 0; i < 4; ++i) row->rotation[i] = Float(0x3f100000u + uint32_t(index) + i);
    return sampleWeights[index];
}

struct Rounding {
    unsigned saved;
    explicit Rounding(unsigned mode)
    {
        __control87_2(0, 0, &saved, nullptr);
        unsigned current;
        __control87_2(mode, _MCW_RC, &current, nullptr);
    }
    ~Rounding()
    {
        unsigned current;
        __control87_2(saved, _MCW_RC, &current, nullptr);
    }
};

void TestLayers(difftest::Context &ctx, bool special)
{
    constexpr unsigned modes[] = {_RC_NEAR, _RC_DOWN, _RC_UP};
    constexpr float values[] = {-0.0f, -0.125f, 0.0f, 0.015625f, 0.5f, 1.0f, 1.25f, 0.25f};
    unsigned visited[6]{};
    for (uint32_t seed = 0; seed < 960; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            auto &self = world.outlet;
            std::mt19937 rng(seed ^ 0x89fe);
            uberTable[7] = reinterpret_cast<void *>(&SampleBlended);
            uberTable[8] = reinterpret_cast<void *>(&SampleUnblended);
            const unsigned count = 1 + rng() % 9;
            for (unsigned i = 0; i < count; ++i) {
                const void *vt = uberTable;
                std::memcpy(&channels[i], &vt, sizeof(vt));
                sampleWeights[i] = seed % 10 < 7 ? values[rng() % std::size(values)] : SomeFloat(rng);
                blendWeights[i] = seed % 10 < 7 ? values[rng() % std::size(values)] : SomeFloat(rng);
                const uint32_t layer = 8 - (i * 8 / count);
                self.channels.push_back({&channels[i], layer, SomeFloat(rng)});
            }
            if (seed % 13 == 0) {
                sampleWeights[0] = Float(0x7fc11111);
                blendWeights[0] = Float(0x7fc22222);
            }
            if (seed % 17 == 0) {
                sampleWeights[0] = Float(1);
                blendWeights[0] = Float(0x80000001);
            }
            if (special) {
                for (unsigned i = 0; i < 9; ++i) {
                    firstWeights[i] = seed % 10 < 7 ? values[rng() % std::size(values)] : SomeFloat(rng);
                    secondWeights[i] = seed % 10 < 7 ? values[rng() % std::size(values)] : SomeFloat(rng);
                }
                self.firstWeights = seed % 3 != 0 ? firstWeights : nullptr;
                // (the second list also without the first: it is then not read)
                self.secondWeights = seed % 3 == 2 || seed % 7 == 3 ? secondWeights : nullptr;
                if (seed % 19 < 2) {
                    // equal values of different sign in both lists: which of the two the maximum keeps
                    for (unsigned i = 0; i < 9; ++i) {
                        firstWeights[i] = seed % 19 ? -0.0f : 0.0f;
                        secondWeights[i] = seed % 19 ? 0.0f : -0.0f;
                    }
                    self.firstWeights = firstWeights;
                    self.secondWeights = secondWeights;
                }
            }
            if (seed % 2 == 1) {
                // About one value in six becomes a NaN of its own payload (either sign, signalling or quiet), so two
                // NaNs of different payloads meet in every sum, product and minimum of the evaluation: the order of
                // their operands decides which payload comes out.
                std::mt19937 nans(seed * 2654435761u + 5);
                unsigned mark = 0;
                auto plant = [&](float &value) {
                    ++mark;
                    if (nans() % 6 == 0)
                        value = Float((nans() % 2 ? 0x80000000u : 0) | 0x7f800000u | (nans() % 2 ? 0x00400000u : 0) |
                                      mark << 4 | 1);
                };
                for (unsigned i = 0; i < count; ++i) {
                    plant(sampleWeights[i]);
                    plant(blendWeights[i]);
                    plant(self.channels[i].weight);
                }
                if (special)
                    for (unsigned i = 0; i < 9; ++i) {
                        plant(firstWeights[i]);
                        plant(secondWeights[i]);
                    }
            }
            const unsigned precision = seed / 3 % 2;
            const unsigned round = seed % 3;
            {
                difftest::X87Precision pc(precision ? difftest::X87Pc::Bits53 : difftest::X87Pc::Bits24);
                Rounding rounding(modes[round]);
                ctx.Mark(side ? "replacement" : "image");
                if (special) OutletSlot<void>(9, &cChannelUberOutletAdapters::EvaluateSpecialLayers, side != 0, uint32_t(rng()));
                else OutletSlot<void>(8, &cChannelUberOutletAdapters::EvaluateLayers, side != 0, uint32_t(rng()));
            }
            if (side == 0) ++visited[precision * 3 + round];
            RecordWorld(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "outlet layer evaluation", seed)) return;
    }
    for (unsigned cases : visited) if (cases < 40) ctx.Fail("x87 control mode was under-sampled");
}

struct PriorOutlet {
    void *vtable;
    int32_t *vbtable;
    void *unknownVtable;
};
int32_t priorVbtable[] = {-4, 4};
PriorOutlet priorOutlet;
void *countTable[30];

int32_t __fastcall CountForInsert(void *face, void *)
{
    Ev(0x18000000);
    Ev(P(face));
    return static_cast<int32_t>(world.outlet.channels.size());
}

int32_t __fastcall CountAdditiveForInsert(void *face, void *)
{
    Ev(0x1a000000);
    Ev(P(face));
    return static_cast<int32_t>(world.outlet.additiveChannels.size());
}

unsigned removingChannel;

uint32_t __fastcall RecordIncomingRef(void *self, void *)
{
    Ev(0x70000000);
    Ev(P(self));
    Ev(P(channels[11].outlet_));
    return ++F(0).refs;
}

uint32_t __fastcall RecordOutletRelease(void *self, void *)
{
    Ev(0x72000000);
    Ev(P(self));
    Ev(P(channels[removingChannel].outlet_));
    Ev(static_cast<uint32_t>(world.outlet.channels.size()));
    Ev(static_cast<uint32_t>(world.outlet.additiveChannels.size()));
    return --F(0).refs;
}

// The prior outlet's unknown face belongs to this smaller fake, so it cannot masquerade as the new one.
uint32_t __fastcall RecordPriorRelease(void *self, void *)
{
    Ev(0x71000000);
    Ev(P(self));
    Ev(P(channels[11].outlet_));
    return 52;
}

void *priorUnknown[3];

void TestList(difftest::Context &ctx, bool additive, bool insert)
{
    Scope allocations;
    for (uint32_t seed = 0; seed < 720; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            auto &self = world.outlet;
            auto &list = additive ? self.additiveChannels : self.channels;
            const unsigned count = insert ? seed % 6 : 1 + seed % 5;
            std::vector<cChannelUberOutlet::Sample>().swap(list);
            const unsigned spare = seed / 6 % 2;
            list.reserve(count + spare);
            for (unsigned i = 0; i < count; ++i) {
                list.push_back({&channels[i], 8 - i, 0.25f, {1.0f, -1.0f, 0.5f, -0.5f}});
                channels[i].outlet_ = At(0xec);
            }
            const int32_t index = count ? static_cast<int32_t>((seed / 12) % count) : 0;
            priorUnknown[2] = reinterpret_cast<void *>(&RecordPriorRelease);
            priorOutlet = {nullptr, priorVbtable, priorUnknown};
            channels[11].outlet_ = seed / 12 % 3 == 0 ? nullptr : seed / 12 % 3 == 1 ? &priorOutlet : At(0xec);
            unknownTable[1] = reinterpret_cast<void *>(&RecordIncomingRef);
            unknownTable[2] = reinterpret_cast<void *>(&RecordOutletRelease);
            removingChannel = static_cast<unsigned>(index);
            const bool ours = side != 0;
            std::copy_n(ours && gOwnTables ? OwnTable(0xe67cb4) : GameAddress<void *>(0xe67cb4), 30, countTable);
            countTable[24] = reinterpret_cast<void *>(&CountForInsert);
            countTable[26] = reinterpret_cast<void *>(&CountAdditiveForInsert);
            PutP(At(0xec), countTable);
            if (list.capacity()) svcfx::AddRange(list.data(), list.capacity() * sizeof(list[0]), 0x0c000000);
            gFailAt = insert && spare == 0 && seed / 12 % 2 ? 1 : 0;
            const uint32_t layer = seed / 24 % 3 == 0 ? 0xfffffffeu : (seed / 24) % 12;
            const int32_t mode = seed / 48 % 3 == 0 ? 2 : 3;
            const bool direct = ours && !gOwnTables; // our adapter called; else the slot of the table the face holds
            ctx.Mark(side ? "replacement" : "image");
            outcomes[side].push_back(Ended([&] {
                // Keep count overrides live during the call, even on the image side.
                if (insert && additive) {
                    if (direct) cChannelUberOutletAdapters::AddAdditiveChannel(At(0xec), nullptr, &channels[11], layer);
                    else RawSlot<13, void>(At(0xec), &channels[11], layer);
                } else if (insert) {
                    if (direct) cChannelUberOutletAdapters::AddChannel(At(0xec), nullptr, &channels[11], layer, mode);
                    else RawSlot<11, void>(At(0xec), &channels[11], layer, mode);
                } else if (additive) {
                    if (direct) cChannelUberOutletAdapters::RemoveAdditiveChannel(At(0xec), nullptr, index);
                    else RawSlot<14, void>(At(0xec), index);
                } else {
                    if (direct) cChannelUberOutletAdapters::RemoveChannel(At(0xec), nullptr, index);
                    else RawSlot<12, void>(At(0xec), index);
                }
            }));
            RecordWorld(outcomes[side], insert);
            outcomes[side].push_back(F(0).refs);
            // Successful insertion may replace the backing block. Leave the recorder's live block for EndSide.
            if (gBlockCount != 0 && list.data() == gBlocks[0]) {
                // EndSide owns this allocation, so give the reused fixture a fresh vector.
                ::new (&list) std::vector<cChannelUberOutlet::Sample>;
            }
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "weighted outlet records", seed)) return;
    }
}

void __fastcall DestructExtension(outfx::OutletView *self, void *)
{
    Ev(0x3b880);
    Ev(Norm(P(self)));
    Ev(self->referenceCount);
    Ev(P(self->nextExtension));
    if (self->nextExtension) reinterpret_cast<cIGZUnknown *>(self->nextExtension)->Release();
}

void TestLifetime(difftest::Context &ctx, unsigned operation)
{
    using Construct = outfx::OutletView *(__thiscall *)(void *, uint32_t);
    using Destruct = void(__thiscall *)(void *);
    using Delete = void *(__thiscall *)(void *, uint32_t);
    const auto construct = ctx.Original<Construct>(0xa26bf0);
    const auto destruct = ctx.Original<Destruct>(0xa26dd0);
    Scope allocations;
    shape::StandIn extension(0xa3b880, const_cast<uint8_t *>(&OUTFACES_cExtension_Destructor), &DestructExtension);
    for (uint32_t seed = 0; seed < 240; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            StartSide();
            auto *const storage = static_cast<uint8_t *>(std::malloc(sizeof(World)));
            std::mt19937 rng(seed);
            for (size_t i = 0; i < sizeof(World); ++i) storage[i] = static_cast<uint8_t>(rng());
            svcfx::AddRange(storage, sizeof(World), 0x05000000);
            PutP(storage + 4, baseOffsets);
            PutP(storage + 0xf0, outletOffsets);
            auto *const self = reinterpret_cast<outfx::OutletView *>(storage);
            uint32_t flags = uint32_t(rng());
            if ((seed & 3) == 0) flags = 0;
            ctx.Mark(side ? "replacement" : "image");
            if (operation == 0) {
                const auto ours = reinterpret_cast<Construct>(const_cast<uint8_t *>(&AN_cChannelUberOutlet_Constructor));
                auto *const result = side ? ours(storage, flags) : construct(storage, flags);
                outcomes[side].push_back(Norm(P(result)));
                outfaces::MappedWords(outcomes[side], storage, sizeof(World));
                destruct(storage);
                anfx::FreeBlock(storage);
            } else {
                construct(storage, 0);
                self->referenceCount = 100;
                if (seed % 3 == 0) self->name.mString.assign(25, 'x');
                if (seed % 3 == 1) self->name.mString.assign(7, 'y');
                for (unsigned i = 0; i < seed % 4; ++i) {
                    channels[i].outlet_ = storage + 0xec;
                    channels[6 + i].outlet_ = storage + 0xec;
                    self->channels.push_back({&channels[i], 8 - i});
                    self->additiveChannels.push_back({&channels[6 + i], 7 - i});
                }
                self->tag = rng();
                self->firstWeights = reinterpret_cast<float *>(storage + 0x40);
                self->secondWeights = reinterpret_cast<float *>(storage + 0x80);
                self->target = reinterpret_cast<cITransformNode *>(storage + 0xc0);
                self->firstChannelSpecial = seed & 1;
                self->nextExtension = seed % 3 ? &F(6) : nullptr;
                if (!self->channels.empty()) {
                    svcfx::AddRange(self->channels.data(), self->channels.capacity() * sizeof(self->channels[0]), 0x06000000);
                    svcfx::AddRange(self->additiveChannels.data(), self->additiveChannels.capacity() * sizeof(self->additiveChannels[0]), 0x07000000);
                }
                const bool heapName = self->name.mString.capacity() > 15;
                const uint32_t releasedName = heapName ? P(self->name.mString.data()) & 0xffffff00u : 0;
                if (heapName)
                    svcfx::AddRange(self->name.mString.data(), self->name.mString.capacity() + 1, 0x08000000);
                void *result = nullptr;
                outcomes[side].push_back(Ended([&] {
                    if (operation == 1) {
                        if (side) cChannelUberOutletAdapters::Destruct(reinterpret_cast<cChannelUberOutlet *>(storage), nullptr);
                        else destruct(storage);
                    } else {
                        void *table[1] = {side ? Addr(&cChannelUberOutletAdapters::DeletingDestructor) : *GameAddress<void *>(0xe67c7c)};
                        PutP(storage, table);
                        result = reinterpret_cast<Delete>(table[0])(storage, flags);
                    }
                }));
                outcomes[side].push_back(Norm(P(result)));
                // At 0xa26efa only the first SSO byte is cleared. The upper bytes of the dangling heap pointer
                // still encode the released allocation, whose address is independently compared in the delete log.
                if (heapName) {
                    uint32_t oldWord;
                    std::memcpy(&oldWord, storage + 0x24, 4);
                    if ((oldWord & 0xffffff00u) == releasedName) Put(storage + 0x24, oldWord & 255u);
                }
                outfaces::MappedWords(outcomes[side], storage, sizeof(World));
                outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
                const bool released = gDeletes->Deleted(storage);
                EndSide(outcomes[side]);
                if (!released) anfx::FreeBlock(storage);
            }
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "base outlet lifetime", seed)) return;
    }
}

} // namespace

#define ACCESS_TEST(name, rva) \
    DIFF_TEST(AnimOutlet_##name, rva) { TestAccess(ctx, Accessor::name); }
ACCESS_TEST(Extension, 0xa27160)
ACCESS_TEST(Channel, 0xa271b0)
ACCESS_TEST(Weights, 0xa271e0)
ACCESS_TEST(Name, 0xa271f0)
ACCESS_TEST(Tag, 0xa27210)
ACCESS_TEST(Find, 0xa272b0)
ACCESS_TEST(Count, 0xa27370)
ACCESS_TEST(FindAdditive, 0xa27300)
ACCESS_TEST(CountAdditive, 0xa273a0)
ACCESS_TEST(SetTag, 0xa27bc0)
ACCESS_TEST(SetBinding, 0xa27b80)
ACCESS_TEST(SetFlag, 0xa27c40)
ACCESS_TEST(Depth, 0xa27dd0)
ACCESS_TEST(SetDepth, 0xa27c60)
ACCESS_TEST(Query, 0xa27910)
ACCESS_TEST(IsKindOf, 0xa27cb0)
ACCESS_TEST(SetOwner, 0xa27be0)
#undef ACCESS_TEST

DIFF_TEST(AnimOutlet_EvaluateLayers, 0xa273d0) { TestLayers(ctx, false); }
DIFF_TEST(AnimOutlet_EvaluateSpecialLayers, 0xa27640) { TestLayers(ctx, true); }
DIFF_TEST(AnimOutlet_AddChannel, 0xa26f40) { TestList(ctx, false, true); }
DIFF_TEST(AnimOutlet_AddAdditiveChannel, 0xa27050) { TestList(ctx, true, true); }
DIFF_TEST(AnimOutlet_RemoveChannel, 0xa27980) { TestList(ctx, false, false); }
DIFF_TEST(AnimOutlet_RemoveAdditiveChannel, 0xa27a90) { TestList(ctx, true, false); }
DIFF_TEST(AnimOutlet_Construct, 0xa26bf0) { TestLifetime(ctx, 0); }
DIFF_TEST(AnimOutlet_Destruct, 0xa26dd0) { TestLifetime(ctx, 1); }
DIFF_TEST(AnimOutlet_DeletingDestructor, 0xa26f10) { TestLifetime(ctx, 2); }

namespace {
void TestExtensionTypeName(difftest::Context &ctx)
{
    for (uint32_t seed = 0; seed < 120; ++seed) {
        SetUp(seed);
        const char *original = Slot<const char *>(0xf8, 0xe67d30, 27, 25, nullptr, false);
        const char *ours = Slot<const char *>(0xf8, 0xe67d30, 27, 25, Addr(&cChannelUberOutletAdapters::GetTypeName), true);
        // Ours returns its own copy of the text (0xe67db0 in the image), so the texts are compared, not the pointers.
        if (!original || !ours || std::strcmp(original, ours) != 0)
            ctx.Fail("extension type name (seed %u): %s / %s", seed, original ? original : "(null)",
                     ours ? ours : "(null)");
    }
}

cPersistTypeInfo typeInfo;

uint32_t __fastcall CountTypeName(cRZString *name, void *)
{
    Ev(0x18000000u);
    Ev(Norm(P(typeInfo.mName)));
    Ev(typeInfo.mTypeId);
    Ev(typeInfo.mVersion);
    return ++name->mRefCount;
}

void TestTypeInfo(difftest::Context &ctx)
{
    Scope allocations;
    shape::StandIn count(0x18e960, shape::OurVirtualBody<cRZString>(&cRZString::AddRef), &CountTypeName);
    for (uint32_t seed = 0; seed < 240; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            SetUp(seed);
            gFailAt = seed % 3;
            typeInfo = {nullptr, seed * 0x35fd09u, 0x87654321u};
            svcfx::AddRange(&typeInfo, sizeof(typeInfo), 0x0f000000);
            cPersistTypeInfo *result = nullptr;
            outcomes[side].push_back(Ended([&] {
                result = Slot<cPersistTypeInfo *>(0xc, 0xe67c84, 7, 4,
                    Addr(&cChannelUberOutletAdapters::GetTypeInfo), side != 0, &typeInfo);
            }));
            outcomes[side].push_back(Norm(P(result)));
            outcomes[side].push_back(Norm(P(typeInfo.mName)));
            outcomes[side].push_back(typeInfo.mTypeId);
            outcomes[side].push_back(typeInfo.mVersion);
            if (typeInfo.mName) {
                const auto *name = reinterpret_cast<const cRZString *>(typeInfo.mName);
                outcomes[side].push_back(P(name->mVTable));
                outcomes[side].push_back(name->mRefCount);
                outcomes[side].push_back(static_cast<uint32_t>(name->mString.size()));
                outcomes[side].push_back(static_cast<uint32_t>(name->mString.capacity()));
                for (unsigned char ch : name->mString) outcomes[side].push_back(ch);
            }
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], "outlet type info", seed)) return;
    }
}
} // namespace

DIFF_TEST(AnimOutlet_GetExtensionTypeName, 0xa27250) { TestExtensionTypeName(ctx); }
DIFF_TEST(AnimOutlet_GetTypeInfo, 0xa27cf0) { TestTypeInfo(ctx); }

// The vtable route of the base (lane 261122s: real C++ inheritance, src/sg/cChannelUberOutlet.h): every test above
// again, with our side calling through our compiler's whole table of the face the slot belongs to (outfaces: the
// tables our constructor stores, AnimOutlet_Construct) instead of the image's with the one slot replaced; plus the
// slots no hook row covers (the folded getters and setters, the SetName adjustor, Flag) and the reference counts and
// empty Read/Write of the cIGZUnknown, persist and extension faces, and QueryInterface through each face. Which slots
// are the class's own is `tools/slotaudit.py cChannelUberOutlet` (the image's tables against cExtension's), not the
// hook rows (lane 261123b). `this` is the face's place in the object. A slot
// order mistake, a dropped override or a wrong thunk adjustment calls the wrong body or the right one on the wrong
// place here. Left out: the primary table's slots (the scalar deleting destructor: AnimOutlet_DeletingDestructor) and
// the extension face's slots the class inherits unchanged from cExtension (that class's own tests); Apply (face slot
// 2) is pure here.
DIFF_TEST(AnimOutlet_Slots, 0xa27370)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    for (unsigned op = 0; op <= unsigned(Accessor::Counts); ++op) TestAccess(ctx, Accessor(op));
    TestLayers(ctx, false);
    TestLayers(ctx, true);
    for (unsigned list = 0; list < 4; ++list) TestList(ctx, list & 1, list & 2);
    TestExtensionTypeName(ctx);
    TestTypeInfo(ctx);
}
