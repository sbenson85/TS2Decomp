// nTSCASCore::NameVector (src/cas/NameVector.h), the list of names Create-a-Sim's classes hand to each other: one list
// goes the way a pet's looks go when the editor saves it (cTSUISimEditorBase::SaveSim), through the real classes:
//   the body part system fills it   CollectNamesValue0B 0xcf1f70
//   its holder adds to it           push_back 0x3a05e0, until it has moved to a new block (0x38c670)
//   the outfit copies it            cTSSimOutfitData::SetPbdNames 0xba6cd0
//   the Sim's DNA stores the copy   cTSSimDNA::SetAdditionalStringGenes 0x4fcea0, into a real property set
//   and gives it back               cTSSimDNA::GetAdditionalStringGenes 0x4f9600, into a list that held others
// Each step runs the original's code or ours, in every one of the 32 combinations, on the same list: what one side
// allocates the other grows, copies and frees. Every combination must hand on the same names in blocks of the same sizes,
// and leave no block of the allocator service and no heap block behind.
#include "cas_body_part_system.h"
#include "cas_logged_allocator.h"
#include "logging_property_set.h"

#include "cas/NameVector.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZPropertySet.h"
#include "ts/cTSSimDNA.h"

#include <algorithm>
#include <climits>

namespace {

using nTSCASCore::NameVector;

enum Step : uint32_t { kCollect, kAdd, kCopy, kStore, kGiveBack, kSteps };

struct Lists {
    std::vector<std::string> names; // of each list in turn, after its size and capacity
    std::vector<int64_t> collectBlocks;
    bool operator==(const Lists &) const = default;
};

void Note(Lists &out, const NameVector &names)
{
    const difftest::NotCounted quiet;
    out.names.push_back(std::to_string(names.size()) + "/" + std::to_string(names.capacity()));
    for (const cRZString &name : names) out.names.emplace_back(name.ToChar());
}

class HandOver {
public:
    HandOver(difftest::Context &ctx, bpt::World &world, uint32_t originals) : mContext(ctx), mWorld(world), mOriginals(originals) {}

    Lists Run(uint32_t before)
    {
        Lists out;
        castest::LoggedAllocator service(mContext);
        const propfx::ImageHeap image;
        difftest::AllocationCounter heap;
        Pass(out, before);
        heap.Stop();
        if (heap.Blocks() != 0) mContext.Fail("originals %x: %lld heap blocks left", mOriginals, static_cast<long long>(heap.Blocks()));
        if (!service.live.empty()) mContext.Fail("originals %x: %zu service blocks left", mOriginals, service.live.size());
        if (std::count(service.log.begin(), service.log.end(), INT64_MIN) != 0)
            mContext.Fail("originals %x: the service was given a block it had not made", mOriginals);
        return out;
    }

private:
    bool Original(Step step) const { return mOriginals >> step & 1; }

    void Pass(Lists &out, uint32_t before)
    {
        NameVector names;
        for (uint32_t i = 0; i < before; ++i) names.push_back(cRZString("a name from an earlier Sim"));
        const size_t start = castest::LoggedAllocator::log.size();
        if (Original(kCollect)) mContext.Original<void(__thiscall *)(void *, NameVector *)>(0xcf1f70)(mWorld.S(), &names);
        else mWorld.S()->CollectNamesValue0B(&names);
        {
            const difftest::NotCounted quiet;
            out.collectBlocks.assign(castest::LoggedAllocator::log.begin() + start, castest::LoggedAllocator::log.end());
        }
        Note(out, names);

        const size_t full = names.capacity();
        do {
            const cRZString added("added by the one who asked for the names");
            if (Original(kAdd)) mContext.Original<void(__thiscall *)(NameVector *, const cRZString *)>(0x3a05e0)(&names, &added);
            else names.push_back(added);
        } while (names.capacity() == full);
        Note(out, names);

        nTSCASCore::cTSSimOutfitData outfit;
        outfit.mPbdNames.push_back(cRZString("the outfit's name before"));
        if (Original(kCopy)) {
            mContext.Original<void(__thiscall *)(void *, const NameVector *)>(0xba6cd0)(
                static_cast<nTSCASCore::cITSSimOutfitData *>(&outfit), &names);
        } else {
            outfit.SetPbdNames(names);
        }
        names.clear(); // the outfit has its own
        names.shrink_to_fit();
        Note(out, *outfit.GetPbdNames());

        nTSGenetics::cTSSimDNA *const dna = nTSGenetics::cTSSimDNA::Create();
        dna->AddRef();
        dna->SetPropertyStore(static_cast<cIGZPropertySetString *>(new cGZPropertySetString));
        if (Original(kStore)) {
            mContext.Original<uint8_t(__thiscall *)(void *, const NameVector *, uint8_t)>(0x4fcea0)(dna, outfit.GetPbdNames(), 1);
        } else {
            dna->SetAdditionalStringGenes(outfit.GetPbdNames(), 1);
        }
        names.push_back(cRZString("a gene of another Sim"));
        if (Original(kGiveBack)) mContext.Original<uint8_t(__thiscall *)(void *, NameVector *)>(0x4f9600)(dna, &names);
        else dna->GetAdditionalStringGenes(&names);
        dna->Release();
        Note(out, names);
    }

    difftest::Context &mContext;
    bpt::World &mWorld;
    uint32_t mOriginals;
};

} // namespace

DIFF_TEST(CasNameVector_HandOver, 0x3a05e0)
{
    std::mt19937 rng(0x3a05e0);
    const bpt::VTable vt = bpt::CopyVTable(ctx);
    bpt::Env env(ctx);
    static bpt::World world;
    static const char *const kNames[] = {"brow", "", "exactly15chars!", "sixteen_chars_16", "a_name_too_long_for_the_string_itself"};
    for (uint32_t round = 0; round < 24; ++round) {
        bpt::Scenario scenario = bpt::RandomScenario(rng);
        scenario.stack.clear();
        for (uint32_t i = 0; i < round % 12; ++i) {
            bpt::Spec spec;
            spec.kind = 3;
            spec.value = i % 2 ? 0xb : 0;
            spec.weight = 1.0f;
            spec.name = kNames[rng() % std::size(kNames)];
            scenario.stack.push_back(spec);
        }
        const uint32_t age = 1 + rng() % 8;
        std::memcpy(scenario.bytes + bpt::kIfaceOffset + offsetof(bpt::Iface, mAge), &age, sizeof(age));
        bpt::Setup(ctx, world, scenario, &vt);

        const Lists original = HandOver(ctx, world, (1u << kSteps) - 1).Run(round % 3);
        if (original.names.front().rfind(std::to_string(round % 12) + "/", 0) != 0) ctx.Fail("round %u: not every name collected", round);
        for (uint32_t originals = 0; originals < 1u << kSteps; ++originals) {
            ++ctx.cases;
            if (HandOver(ctx, world, originals).Run(round % 3) != original) ctx.Fail("round %u: originals %x differ", round, originals);
        }
    }
}
