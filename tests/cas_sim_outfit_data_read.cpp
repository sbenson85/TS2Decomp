// Differential test for nTSCASCore::cTSSimOutfitData::ReadFromPropertySet (0xba0580; the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Both sides read a property set of ours that logs each question and answers like the game's: the numbered lists in each of
// their three forms, with the keys beside the set or in it, whole or with entries missing. In half the trials the outfit's
// setters are recorders; in the others they are the outfit's own but for UpdateAllowedParts (slot 53).
//
// Narrowings:
// - The original asks for "listcntStd" twice in a row (0xba0b05, 0xba0b40): a repeated question counts as one.
// - Every list has its size, and the first its number: the texts are used unchecked (0xba0bd8, 0xba105d, 0xba160b; 0xba0c52,
//   0xba10dc, 0xba1685), and a size left out is the text read before it, often millions. A key's index is one of the stored
//   list's: past its end the original throws (0xba0dee, 0xba181f).
#include "cas_sim_outfit_data_fixture.h"
#include "logging_property_set.h"

#include <cstdio>

namespace {

using namespace outfitfx;

constexpr uint32_t kStoredKeys = 9;

struct Properties : propfx::LoggingPropertySet {
    Rng &rng;
    std::string last; // the name asked for last
    explicit Properties(Rng &random) : rng(random) {}

    // The same question again is not logged.
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        const size_t logged = svcfx::gEv.size();
        const bool found = LoggingPropertySet::GetPropertyValue(key, out);
        const difftest::NotCounted bookkeeping;
        if (last == key->c_str()) svcfx::gEv.resize(logged);
        last = key->c_str();
        return found;
    }

    bool OneIn(uint32_t n) { return rng() % n == 0; }
    std::string Guid()
    {
        if (OneIn(8)) return RandomText(rng);
        char text[40];
        std::snprintf(text, sizeof(text), "%08x-%04x-%04x-%04x-%04x%08x", unsigned(rng()), unsigned(rng() & 0xffff),
                      unsigned(rng() & 0xffff), unsigned(rng() & 0xffff), unsigned(rng() & 0xffff), unsigned(rng()));
        return text;
    }
    std::string KeyText()
    {
        static const char *const kOdd[] = {"", "12", "1a:2B", "0x10:20:30", ":::", "ffffffff:fffffffe:1:2"};
        if (OneIn(8)) return kOdd[rng() % 6];
        char text[40];
        std::snprintf(text, sizeof(text), "%x:%X:%x", unsigned(rng()), unsigned(rng()), unsigned(rng() % 99));
        return text;
    }
    template <class... Index> static std::string Name(const char *format, Index... index)
    {
        char name[40];
        std::snprintf(name, sizeof(name), format, index...);
        return name;
    }

    // Lists named with the three formats, `count` of them.
    void PutLists(uint32_t count, const char *size, const char *number, const char *key, bool indices, bool humanNumbers)
    {
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t keys = rng() % 4;
            Put(Name(size, i), std::to_string(keys));
            const uint32_t category = 1u << rng() % 13;
            const uint32_t humanParts = 1u << rng() % 8; // the low byte, or an override's: the byte above it
            const uint32_t parts = humanNumbers ? (OneIn(3) ? humanParts << 8 : OneIn(8) ? 0 : humanParts) : 1u << rng() % 14;
            if (i == 0 || !OneIn(16)) Put(Name(number, i), std::to_string(category << 16 | parts));
            for (uint32_t k = 0; k < 4; ++k) {
                if (OneIn(16)) continue;
                if (indices) Put(Name(key, i, k), uint32_t(rng() % kStoredKeys));
                else Put(Name(key, i, k), KeyText());
            }
        }
    }
    void PutNames(const char *count, const char *name)
    {
        if (OneIn(4)) return;
        Put(count, OneIn(12) ? 0xffffffffu : uint32_t(rng() % 4));
        for (uint32_t i = 0; i < 4; ++i)
            if (!OneIn(6)) Put(Name(name, i), RandomText(rng));
    }

    void Fill(uint32_t species, bool indices)
    {
        for (const char *name : {"product", "age", "gender", "fitness", "skelgroup", "skelinst", "activecat", "coatflags"})
            if (!OneIn(3)) Put(name, uint32_t(rng()));
        if (!OneIn(8)) Put("species", species);
        if (!OneIn(3)) Put("stretch", float(rng() % 1000) / 7.0f);
        if (!OneIn(3)) Put("validparts", OneIn(3) ? 0xffu : uint32_t(rng()));
        if (!OneIn(3)) Put("skeletonkeyidx", uint32_t(OneIn(4) ? kStoredKeys + rng() % 2 : rng() % kStoredKeys));
        for (const char *name : {"skincolor", "haircolor", "eyecolor", "alteyecolor", "creatorid"})
            if (!OneIn(3)) Put(name, Guid());

        if (OneIn(2)) {
            const uint32_t count = rng() % 4;
            Put("listcntStd", count);
            PutLists(count, "lss%u", "lks%u", "les%u_%u", indices, false);
            const uint32_t overrides = rng() % 4;
            if (!OneIn(4)) Put("listcntOverride", overrides);
            PutLists(overrides, "lso%u", "lko%u", "leo%u_%u", indices, false);
        } else if (!OneIn(6)) {
            const uint32_t count = rng() % 5;
            Put("listcnt", count);
            PutLists(count, "ls%u", "lk%u", "le%u_%u", indices, true);
        }

        for (const char *name : {"petbodyoption0", "petbodyoption1"})
            if (OneIn(4)) Put(name, Guid());
        if (!OneIn(4)) Put("allowedparts", OneIn(4) ? uint32_t(rng()) : 1u << rng() % 14);
        if (!OneIn(4)) Put("coatlayers", OneIn(12) ? 0xffffffffu : uint32_t(rng() % 4));
        for (uint32_t i = 0; i < 4; ++i) {
            if (!OneIn(8)) Put(Name("coattex%d", i), RandomText(rng));
            if (!OneIn(8)) Put(Name("coatmask%d", i), RandomText(rng));
            if (!OneIn(3)) Put(Name("coatmaskamt%d", i), uint32_t(rng() % 256));
        }
        PutNames("numpsd", "psd%d");
        PutNames("numpbd", "pbd%d");
        PutNames("numpacc", "pacc%d");
        if (!OneIn(3)) Put("coatshapemod", RandomText(rng));
        if (!OneIn(3)) Put("coatshapemodamt", float(rng() % 1000) / 9.0f);
    }
};

// The setters the outfit is given its properties by.
void RecordSetters(Outfit &outfit)
{
    outfit.Record(49, "x", 0, [](Outfit &, const uint32_t *args) -> uint32_t { return Ev(args[0] & 0xffff), 0; });
    for (unsigned slot : {50, 51, 52, 54, 60, 67, 68, 69}) outfit.Record(slot, "d");
    for (unsigned slot : {48, 55, 56, 57, 58, 66}) outfit.Record(slot, "k");
    outfit.Record(59, "dk");
    outfit.Record(65, "x", 0, [](Outfit &, const uint32_t *args) -> uint32_t {
        const auto &mod = *Pointer<const nTSCASCore::CoatShapeMod>(args[0]);
        return LogText(mod.mName.ToChar()), Ev(Bits(mod.mAmount)), 0;
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ReadFromPropertySet, 0xba0580)
{
    using Fn = void(__thiscall *)(void *, void *, const ResourceKeyVector *, void *);
    Check<Fn>(ctx, "ReadFromPropertySet", 0xba0580, Body(&Obj::ReadFromPropertySet), 6000, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        if (rng() % 2) RecordSetters(outfit);
        outfit.Record(53, "");
        // What was there before.
        outfit->mPartKeys[OutfitPartMapKey(1, 1)] = RandomKeys(rng, 3);
        outfit->mOverridePartKeys[OutfitPartMapKey(1, 1)] = RandomKeys(rng, 3);
        if (rng() % 2) outfit->mCoatLayers.push_back({cRZString("texture"), cRZString("a mask that needs a block"), 7});
        for (auto *names : {&outfit->mPsdNames, &outfit->mPbdNames, &outfit->mPaccNames})
            if (rng() % 2) names->emplace_back("before");

        ResourceKeyVector stored;
        for (uint32_t i = 0; i < kStoredKeys; ++i) stored.push_back(Key{rng(), rng(), rng(), rng()});
        const bool indices = rng() % 2 != 0; // the keys are beside the set
        Properties props(rng);
        {
            const difftest::NotCounted bookkeeping;
            props.Fill(1u << rng() % 4, indices);
            if (rng() % (indices ? 16 : 3) == 0) {
                props.Put("skeltype", uint32_t(rng())); // and that says they are not
            }
        }
        call(outfit, static_cast<cIGZPropertySetString *>(&props), indices ? &stored : nullptr, nullptr);
        LogKeys(stored);
        outfit.Capture();
    });
}
