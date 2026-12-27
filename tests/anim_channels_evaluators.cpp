// Differential tests for the Q and XYZ channels' weight evaluators, slots 7 and 8 (lane 261204ag): 0x9efc40 / 0x9efbe0
// (cChannelUberQ) and 0x9f0770 / 0x9f0710 (cChannelUberXYZ). Their two callees stand in on both sides (shape::StandIn):
// the weight, cChannelUber::Evaluate 0xa267b0 (tests/anim_channels.cpp tests it), answers a scripted float, and the
// class's sampler (0x9ef110 / 0x9effc0, tests/anim_channels_uber_sampler*.cpp) a scripted bool, each logging its
// arguments. Every mode is 2 or not, every weight sign (with -0.0 and NaN), and both sampler answers are covered; the
// result, the call log and the channel's bytes are compared.
#include "difftest.h"
#include "code_patch.h"
#include "rz/RZMemory.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"

#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

using namespace nGZSceneDBAnim;

namespace {

struct Script {
    float weight;     // Evaluate's answer
    uint32_t sampled; // the sampler's answer (al is the bool; garbage above it)
    std::vector<uint32_t> log;
};
Script gScript;

uint32_t Word(const void *p) { return uint32_t(uintptr_t(p)); }

float __fastcall StandEvaluate(void *self, void *, float *blend)
{
    gScript.log.insert(gScript.log.end(), {0xe0u, Word(self), Word(blend)});
    return gScript.weight;
}

uint32_t __fastcall StandSample(void *self, void *, uint32_t time, float *out)
{
    gScript.log.insert(gScript.log.end(), {0x5au, Word(self), time, Word(out)});
    return gScript.sampled;
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

const float kWeights[] = {1.0f, 0.5f, 1e-30f, 0.0f, -0.0f, -0.25f, -1.0f, std::numeric_limits<float>::quiet_NaN()};
const int32_t kModes[] = {0, 1, 2, 3, 4, 7, -1};
const uint32_t kSampled[] = {0u, 1u, 0xabcd00u, 0xabcd01u};

void *__cdecl HeapMallocForEvalTest(uint32_t bytes) { return ::operator new(bytes ? bytes : 1); }

template <class Iface, uint32_t N> class FakeChannelTypeEval : public virtual Iface {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Read(ifaces::cIGZPersistReader *) override {}
    cPersistTypeInfo GetTypeInfo() override { return {}; }
    void Write(ifaces::cIGZPersistWriter *) override {}
    uint32_t ComponentCount() override { return N; }
    uint32_t Count() override { return N; }
    uint32_t ByteSize() override { return N * 4; }
    int32_t KeyChannelCount() override { return 0; }
    cIChannelStrategy *GetHandler() override { return nullptr; }
};

FakeChannelTypeEval<cIChannelTypeF<1>, 1> gFakeEvalTypeF1;
FakeChannelTypeEval<cIChannelTypeXYZ, 3> gFakeEvalTypeXYZ;
FakeChannelTypeEval<cIChannelTypeQ, 4> gFakeEvalTypeQ;
void *__cdecl FakeEvalF1Instance() { return static_cast<cIChannelTypeF<1> *>(&gFakeEvalTypeF1); }
void *__cdecl FakeEvalXYZInstance() { return static_cast<cIChannelTypeXYZ *>(&gFakeEvalTypeXYZ); }
void *__cdecl FakeEvalQInstance() { return static_cast<cIChannelTypeQ *>(&gFakeEvalTypeQ); }

// Runs one class's slot 7 (blended) and slot 8 (unblended) on a channel of `Channel` against the originals.
template <class Channel>
void TestEvaluators(difftest::Context &ctx, uint32_t rva7, uint32_t rva8, uint32_t sampleRva, const char *name)
{
    shape::StandIn mallocStandIn{0x1be3b0, &RZMemory::Malloc, &HeapMallocForEvalTest};
    shape::StandIn f1StandIn{0x9dc160, &cChannelTypeF1::Instance, &FakeEvalF1Instance};
    shape::StandIn xyzStandIn{0x9dd510, &cChannelTypeXYZ::Instance, &FakeEvalXYZInstance};
    shape::StandIn qStandIn{0x9dd9a0, &cChannelTypeQ::Instance, &FakeEvalQInstance};
    auto &dataElem = *static_cast<uint32_t *>(ctx.image.At(0x10632a8));
    auto &dataBlock = *static_cast<uint32_t *>(ctx.image.At(0x10632ac));
    auto &dataBlocks = *static_cast<uint32_t *>(ctx.image.At(0x10632b0));
    auto &dataFree = *static_cast<uint32_t *>(ctx.image.At(0x10632b4));
    const uint32_t savedElem = dataElem, savedBlock = dataBlock, savedBlocks = dataBlocks, savedFree = dataFree;
    dataElem = 0x2c;
    dataBlock = 0x2c * 4;
    dataBlocks = 0;
    dataFree = 0;

    shape::StandIn evaluate(0xa267b0, &cChannelUber::Evaluate, &StandEvaluate);
    shape::StandIn sample(sampleRva, &Channel::Sample, &StandSample);
    using Fn7 = float(__thiscall *)(void *, uint32_t, uint8_t *, float *);
    using Fn8 = float(__thiscall *)(void *, uint32_t, uint8_t *);
    Channel chStorage;
    Channel *ch = &chStorage;
    cChannelUber *base = ch;
    alignas(16) uint8_t record[0x40];
    float blend = 0.75f;
    for (int32_t mode : kModes) {
        for (float weight : kWeights) {
            for (uint32_t sampled : kSampled) {
                for (int slot = 7; slot <= 8; ++slot) {
                    const uint32_t time = 0x1234u + uint32_t(mode);
                    float res[2];
                    std::vector<uint32_t> log[2];
                    std::vector<uint8_t> bytes[2];
                    for (int side = 0; side < 2; ++side) {
                        ch->mode_ = mode;
                        std::memset(record, 0x77, sizeof(record));
                        gScript = {weight, sampled, {}};
                        if (slot == 7)
                            res[side] = side == 0 ? ctx.Original<Fn7>(rva7)(ch, time, record, &blend)
                                                  : base->EvaluateBlended(time, record, &blend);
                        else
                            res[side] = side == 0 ? ctx.Original<Fn8>(rva8)(ch, time, record)
                                                  : base->EvaluateUnblended(time, record);
                        log[side] = gScript.log;
                        const auto *raw = reinterpret_cast<const uint8_t *>(ch);
                        bytes[side].assign(raw, raw + sizeof(Channel));
                        bytes[side].insert(bytes[side].end(), record, record + sizeof(record));
                    }
                    ++ctx.cases;
                    if (Bits(res[0]) != Bits(res[1]))
                        ctx.Fail("%s slot %d (mode %d, weight %08x, sampled %x): %08x vs %08x", name, slot, mode, Bits(weight), sampled, Bits(res[0]), Bits(res[1]));
                    if (log[0] != log[1])
                        ctx.Fail("%s slot %d (mode %d, weight %08x, sampled %x): calls differ (%zu vs %zu words)", name, slot, mode, Bits(weight), sampled, log[0].size(), log[1].size());
                    if (bytes[0] != bytes[1]) ctx.Fail("%s slot %d (mode %d): channel or record bytes differ", name, slot, mode);
                }
            }
        }
    }
    dataElem = savedElem;
    dataBlock = savedBlock;
    dataBlocks = savedBlocks;
    dataFree = savedFree;
}

} // namespace

DIFF_TEST(AnimChannels_UberQ_Evaluators, 0x9efc40) { TestEvaluators<cChannelUberQ>(ctx, 0x9efc40, 0x9efbe0, 0x9ef110, "UberQ"); }
DIFF_TEST(AnimChannels_UberXYZ_Evaluators, 0x9f0770) { TestEvaluators<cChannelUberXYZ>(ctx, 0x9f0770, 0x9f0710, 0x9effc0, "UberXYZ"); }
