// Differential tests for the Sim an editor works on (src/ui/SimEditorData.h), the small conversions the editors share
// (src/ui/SimEditorCodes.h, NeighborOutfit.h, CoatEquality.h) and two shared out-of-line copies they call: 0x5e2b9d (the zero
// key test) and 0x2cbb50 (the destructor of a gene's two texts). Lane 261223p. The world is tests/ui_sim_editor_fixture.h.
//
// Each case makes the data with its side's constructor on a filled block, runs that side's functions on it, and compares the
// answers, every call that changes something, the whole data afterwards, the counts of every counted object, and the heap.
// NeighborById (0x549fb0), PersonOfNeighbor (0x54ac40), the class factory and the scene helpers are stood in on both sides.
//
// Narrowings:
//  - 0x752e8a leaves mAllCategories (+0x294) as the block had it: 0x752fa4 sets the word before it and nothing sets the flag.
//    Ours is false. It is compared once something has set it, as SetAllCategories (0x75480a) does before a dialog asks.
//  - 0x754ba9 and 0x754cec run with the game's globals there: 0x754c50 and 0x754d67 read them unchecked, and an editor exists
//    only in a running game.
//  - 0x753f40 runs with a class factory that makes outfits: 0x753fa1 reads the new one unchecked, and its class is registered
//    at start.
//  - 0x754196 runs with a stored outfit that loads: 0x754277 reads it unchecked, right after the CAS system stored it.

#include "ui_sim_editor_fixture.h"

#include "cas/CASFragmentFilters.h"
#include "ui/CoatEquality.h"
#include "ui/NeighborOutfit.h"
#include "ui/SimEditorCodes.h"
#include "ui/cTSUISimEditorBase.h"

namespace simedit {
namespace {

using A = SimEditorDataAdapters;

struct DataScene : Scene {
    SimEditorData *d;
    bool allSet = false; // mAllCategories has a value on both sides

    DataScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        void *const memory = ::operator new(sizeof(SimEditorData));
        std::memset(memory, 0xa7, sizeof(SimEditorData));
        d = Call<SimEditorData *>(0x752e8a, Code(&A::Construct), memory);
        Log(d == memory ? "constructed" : "the constructor answers something else");
    }
    void Dump(const char *when) { DumpSim(*d, when, allSet); }
    void Finish()
    {
        Dump("end");
        Call<void>(0x5de0f1, Code(&A::Destroy), d);
        ::operator delete(d);
    }
    void Take()
    {
        d->mNeighbor = neighbor.As<cITSNeighbor>();
        d->mOutfit = outfit.As<Outfit>();
    }
    void TakePerson()
    {
        d->mPerson = person.As<ifaces::cITSPerson>();
        HoldModel(*d, model);
        d->mDNA = dna.As<nTSGenetics::cITSSimDNA>();
    }

    bool SetAge(uint32_t age) { return Call<bool>(0x75454d, Code(&A::SetAge), d, age); }
    bool SetGender(uint32_t gender) { return Call<bool>(0x754cec, Code(&A::SetGender), d, gender); }
    void SetHairKey(uint32_t category, const Key &key, uint32_t genders)
    {
        Call<void>(0x754db9, Code(&A::SetHairKey), d, category, &key, genders);
    }
    void SetOverlayKey(uint32_t category, uint32_t layer, const Key &key)
    {
        Call<void>(0x754e88, Code(&A::SetOverlayKey), d, category, layer, key);
    }
};

void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(DataScene &)> &body)
{
    Both<DataScene>(ctx, what, body, true);
}

} // namespace

DIFF_TEST(SimEditorData_Life, 0x752e8a) // with 0x5de0f1 and 0x753142
{
    Stands stands;
    EachSide(ctx, "made and destroyed", [](DataScene &) {});
    for (const bool clear : {false, true}) {
        EachSide(ctx, clear ? "filled, cleared, destroyed" : "filled, destroyed", [clear](DataScene &s) {
            s.Take();
            s.TakePerson();
            s.Counted([&] {
                s.d->mDescription.FromChar("one text, longer than sixteen");
                s.d->mFirstName.FromChar("another, longer than sixteen");
                s.d->mLastName.FromChar("a third, longer than sixteen");
            });
            for (uint16_t &field : s.d->mPersonData) field = uint16_t(U(&field) - U(s.d));
            s.d->mPersonDataId = 5;
            s.d->mChanges = 6;
            s.d->mSimId = 7;
            s.d->mCategory = 8;
            s.d->mAllCategories = true;
            s.allSet = true;
            for (const uint32_t gender : {0u, 1u}) {
                s.d->mGender = gender;
                for (const uint32_t category : {0u, 4u, 12u}) {
                    s.SetHairKey(category, K(category + 1, gender, 3, 4), 3);
                    s.SetOverlayKey(category, 1, K(category + 11, gender, 3, 4));
                    s.SetOverlayKey(category, 2, K(category + 21, gender, 3, 4));
                }
            }
            s.d->mAge = 7;
            for (auto &byGender : s.d->mOutfits)
                for (auto &each : byGender) each = s.stored.As<Outfit>();
            s.Dump("filled");
            if (clear) s.Call<void>(0x753142, Code(&A::Clear), s.d);
        });
    }
}

DIFF_TEST(SimEditorData_SetNeighbor, 0x754ba9)
{
    Stands stands;
    const auto set = [](DataScene &s, cITSNeighbor *neighbor) {
        s.Call<void>(0x754ba9, Code(&A::SetNeighbor), s.d, neighbor);
    };
    EachSide(ctx, "none", [&](DataScene &s) { set(s, nullptr); });
    EachSide(ctx, "without person data", [&](DataScene &s) {
        s.neighbor.hasPersonData = false;
        set(s, s.neighbor.As<cITSNeighbor>());
    });
    for (const uint32_t missing : {0u, 1u, 2u, 3u, 4u, 5u}) {
        EachSide(ctx, "missing " + N(int32_t(missing)), [&](DataScene &s) {
            s.hasPerson = missing != 1;
            s.hasModel = missing != 2;
            s.hasGenetics = missing != 3;
            s.storedLoads = missing != 4;
            s.neighbor.hasFile = missing != 5;
            s.neighbor.gender0 = missing == 1;
            s.stored.Wear(nTSCASCore::kPartHair, 1, 2);
            s.stored.Wear(nTSCASCore::kPartHair, 8, 1);
            s.stored.Wear(nTSCASCore::kPartHair, 0x10, 0);
            s.stored.Wear(nTSCASCore::kPartHair, 1u << 12, 1);
            s.stored.Wear(nTSCASCore::kPartHair, 1u << 13, 1);
            s.stored.Wear(nTSCASCore::kPartTop, 2, 1);
            s.d->mGender = 1;
            set(s, s.neighbor.As<cITSNeighbor>());
            s.Dump("set");
            if (missing == 0) set(s, s.created.As<cITSNeighbor>()); // over what is there
        });
    }
    for (int stage = -1; stage <= 16; ++stage) {
        EachSide(ctx, "life stage " + N(stage), [&](DataScene &s) {
            s.neighbor.lifeStage = uint32_t(stage) & 0xffff;
            set(s, s.neighbor.As<cITSNeighbor>());
        });
    }
}

DIFF_TEST(SimEditorData_SetNeighborById, 0x754b50)
{
    Stands stands;
    for (const int32_t id : {0x11, 0x22, 0x33, -1}) {
        EachSide(ctx, "id " + N(id), [id](DataScene &s) {
            s.Call<void>(0x754b50, Code(&A::SetNeighborById), s.d, id);
        });
    }
}

DIFF_TEST(SimEditorData_AgeGenderSpecies, 0x75454d) // with 0x754cec and 0x75556d
{
    Stands stands;
    for (const int held : {0, 1, 2, 3}) { // bit 0 an outfit, bit 1 a neighbour
        const auto take = [held](DataScene &s) {
            if (held & 1) s.d->mOutfit = s.outfit.As<Outfit>();
            if (held & 2) s.d->mNeighbor = s.neighbor.As<cITSNeighbor>();
        };
        for (const uint32_t age : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}) {
            EachSide(ctx, "age " + Hex(age) + " held " + N(held), [&](DataScene &s) {
                take(s);
                const bool first = s.SetAge(age);
                const bool again = s.SetAge(age);
                s.outfit.ages = 0x99;
                const bool outfitDiffers = s.SetAge(age);
                Log("changed " + N(first) + N(again) + N(outfitDiffers));
            });
        }
        for (const uint32_t gender : {0u, 1u, 2u}) {
            EachSide(ctx, "gender " + Hex(gender) + " held " + N(held), [&](DataScene &s) {
                take(s);
                s.d->mGender = gender ^ 1;
                const bool first = s.SetGender(gender);
                const bool again = s.SetGender(gender);
                s.outfit.genders = 0x99;
                const bool outfitDiffers = s.SetGender(gender);
                s.neighbor.attributes[cTSNeighbor::kGenderAttribute] = 0x99;
                const bool neighborDiffers = s.SetGender(gender);
                s.hasGenetics = false;
                s.SetGender(gender ^ 1);
                Log("changed " + N(first) + N(again) + N(outfitDiffers) + N(neighborDiffers));
            });
        }
        for (const uint32_t species : {0u, 1u, 2u, 3u, 4u}) {
            EachSide(ctx, "species " + Hex(species) + " held " + N(held), [&](DataScene &s) {
                take(s);
                for (int i = 0; i < 2; ++i)
                    Log("changed " + N(s.Call<bool>(0x75556d, Code(&A::SetSpecies), s.d, species)));
            });
        }
    }
}

DIFF_TEST(SimEditorData_CategoryKeys, 0x754db9) // with 0x754e88, 0x753e84, 0x753e96, 0x753ee7 and 0x753ef9
{
    Stands stands;
    const uint32_t kCategories[] = {0, 1, 5, 12, 13, 14};
    const auto keyLine = [](DataScene &s, const Key *key) {
        return " " + KeyText(key) + (key == &s.d->mNoKey ? " none" : "");
    };
    const auto keysLine = [](DataScene &s, const SimOverlayKeys *keys) {
        return " " + KeysText(*keys) + (keys == &s.d->mNoOverlays ? " none" : "");
    };
    for (const uint32_t gender : {0u, 1u, 2u}) {
        for (const uint32_t genders : {0u, 1u, 2u, 3u, 4u}) {
            for (const uint32_t category : kCategories) {
                EachSide(ctx, "gender " + Hex(gender) + " for " + Hex(genders) + " category " + Hex(category), [&](DataScene &s) {
                    s.d->mGender = gender;
                    s.SetHairKey(5, K(0x55, 1, 2, 3), genders);
                    s.SetHairKey(category, K(0x77, 1, 2, 3), genders);
                    s.SetOverlayKey(5, 9, K(0x65, 1, 2, 3));
                    s.SetOverlayKey(category, genders, K(0x67, 1, 2, 3));
                    s.SetOverlayKey(category, 9, K(0x68, 1, 2, 3));
                    for (const uint32_t asked : kCategories) {
                        std::string hair = "hair " + Hex(asked);
                        std::string overlays = "overlays " + Hex(asked);
                        hair += keyLine(s, s.Call<const Key *>(0x753e84, Code(&A::HairKey), s.d, asked));
                        overlays += keysLine(s, s.Call<const SimOverlayKeys *>(0x753ee7, Code(&A::OverlayKeys), s.d, asked));
                        for (const uint32_t g : {0u, 1u, 2u}) {
                            hair += keyLine(s, s.Call<const Key *>(0x753e96, Code(&A::HairKeyOf), s.d, asked, g));
                            overlays += keysLine(
                                s, s.Call<const SimOverlayKeys *>(0x753ef9, Code(&A::OverlayKeysOf), s.d, asked, g));
                        }
                        Log(hair);
                        Log(overlays);
                    }
                });
            }
        }
    }
}

DIFF_TEST(SimEditorData_OutfitFor, 0x753f40)
{
    Stands stands;
    for (const bool hasOutfit : {false, true}) {
        for (const uint32_t age : {0u, 3u, 7u, 8u, ~0u}) {
            for (const uint32_t gender : {0u, 1u, 2u, ~0u}) {
                EachSide(ctx, "age " + Hex(age) + " gender " + Hex(gender) + N(hasOutfit), [&](DataScene &s) {
                    if (hasOutfit) s.d->mOutfit = s.outfit.As<Outfit>();
                    s.outfit.species = 4;
                    for (const uint32_t create : {0xffffff00u, 0x100u, 1u, 0u, 0xff01u})
                        Log("outfit " + Tag(s.Call<Outfit *>(0x753f40, Code(&A::OutfitFor), s.d, age, gender, create)));
                });
            }
        }
    }
}

DIFF_TEST(SimEditorData_StoreOutfit, 0x754196)
{
    Stands stands;
    for (const uint32_t species : {1u, 2u, 8u}) {
        for (const uint32_t dress : {0u, 1u, 0xff00u, 0x8001u}) {
            for (const int held : {0, 1, 2, 4, 7}) { // neighbour, person, model
                EachSide(ctx, "species " + Hex(species) + " dress " + Hex(dress) + " held " + N(held), [&](DataScene &s) {
                    s.d->mOutfit = s.outfit.As<Outfit>();
                    if (held & 1) s.d->mNeighbor = s.neighbor.As<cITSNeighbor>();
                    if (held & 2) s.d->mPerson = s.person.As<ifaces::cITSPerson>();
                    if (held & 4) HoldModel(*s.d, s.model);
                    s.d->mSimId = 0x5151;
                    s.stored.species = species;
                    s.stored.allowedParts = 0x456;
                    Log("stored " + N(s.Call<bool>(0x754196, Code(&A::StoreOutfit), s.d, dress, 0x31u)));
                });
            }
        }
    }
    EachSide(ctx, "no outfit", [](DataScene &s) {
        Log("stored " + N(s.Call<bool>(0x754196, Code(&A::StoreOutfit), s.d, 1u, 1u)));
    });
    EachSide(ctx, "the CAS system could not", [](DataScene &s) {
        s.Take();
        s.storesOutfit = false;
        Log("stored " + N(s.Call<bool>(0x754196, Code(&A::StoreOutfit), s.d, 1u, 1u)));
    });
}

// ---- the conversions ----

// ---- a Sim's data copied (lane 261223zz) ----

namespace {

// Two Sims' data: the scene's own, and a second to copy from.
struct TwoSims : DataScene {
    SimEditorData *other;
    OutfitThing otherOutfit{"otherOutfit"}, young{"young"}, elder{"elder"}, held{"held"};

    TwoSims(difftest::Context &context, int whichSide, bool directRoute) : DataScene(context, whichSide, directRoute)
    {
        for (OutfitThing *each : {&otherOutfit, &young, &elder, &held}) Know(*each);
        other = Make();
        Take();
        TakePerson();
        d->mAllCategories = false;
        allSet = true;
        Counted([&] { Fill(*other, 40); });
        young.species = 1;
        young.ages = 2;
        young.genders = 1;
        young.validParts = 0x31;
        elder.species = 2;
    }
    SimEditorData *Make()
    {
        void *const memory = ::operator new(sizeof(SimEditorData));
        std::memset(memory, 0xa7, sizeof(SimEditorData));
        return Call<SimEditorData *>(0x752e8a, Code(&A::Construct), memory);
    }
    void Unmake(SimEditorData *sim)
    {
        Call<void>(0x5de0f1, Code(&A::Destroy), sim);
        ::operator delete(sim);
    }
    // Everything a Sim's data holds, different for each `seed`.
    void Fill(SimEditorData &sim, uint32_t seed)
    {
        sim.mPerson = person.As<ifaces::cITSPerson>();
        HoldModel(sim, model);
        sim.mNeighbor = created.As<cITSNeighbor>();
        sim.mDNA = dna.As<nTSGenetics::cITSSimDNA>();
        sim.mOutfit = otherOutfit.As<Outfit>();
        for (uint32_t i = 0; i < std::size(sim.mPersonData); ++i) sim.mPersonData[i] = uint16_t(i * 7 + seed);
        sim.mPersonDataId = seed + 1;
        sim.mChanges = int32_t(seed + 2);
        sim.mSimId = seed + 3;
        sim.mAge = 4;
        sim.mGender = 1;
        sim.mCategory = 6;
        sim.mAllCategories = true;
        sim.mDescription.FromChar(("a description, number " + N(int32_t(seed))).c_str());
        sim.mFirstName.FromChar(("a first name, number " + N(int32_t(seed))).c_str());
        sim.mLastName.FromChar(("a last name, number " + N(int32_t(seed))).c_str());
        for (const uint32_t gender : {0u, 1u}) {
            for (const uint32_t category : {0u, 4u, 12u}) sim.mHairKeys[gender][category] = K(seed + category, gender, 3, 4);
            sim.mOverlayKeys[gender][5][1] = K(seed, gender, 5, 1);
            sim.mOverlayKeys[gender][5][14] = K(seed, gender, 5, 14);
            sim.mOverlayKeys[gender][5][15] = K(seed, gender, 5, 15);
            sim.mOverlayKeys[gender][9][0] = K(seed, gender, 9, 0);
        }
    }
    void Finish()
    {
        DumpSim(*other, "other");
        Unmake(other);
        DataScene::Finish();
    }
};

void EachCopy(difftest::Context &ctx, const std::string &what, const std::function<void(TwoSims &)> &body)
{
    Both<TwoSims>(ctx, what, body, true);
}

} // namespace

DIFF_TEST(SimEditorData_Copies, 0x5ddad8) // with 0x5de4db
{
    Stands stands;
    EachCopy(ctx, "a copy", [](TwoSims &s) {
        s.other->mOutfits[2][1] = s.young.As<Outfit>();
        s.other->mOutfits[7][0] = s.elder.As<Outfit>();
        s.other->mNoKey = K(1, 2, 3, 4);
        void *const memory = ::operator new(sizeof(SimEditorData));
        std::memset(memory, 0xa7, sizeof(SimEditorData));
        auto *const copy = s.Call<SimEditorData *>(0x5ddad8, Code(&A::CopyConstruct), memory, s.other);
        Log(copy == memory ? "copied" : "the constructor answers something else");
        s.Counted([&] { s.other->Clear(); });
        DumpSim(*copy, "copy");
        s.Unmake(copy);
    });
    EachCopy(ctx, "moved", [](TwoSims &s) {
        s.other->mOutfits[2][1] = s.young.As<Outfit>();
        s.d->mOutfits[2][1] = s.elder.As<Outfit>();
        s.d->mOutfits[3][0] = s.elder.As<Outfit>();
        s.other->mNoKey = K(1, 2, 3, 4);
        s.Counted([&] {
            // What the assigned one has not, so that each comes from the other.
            s.d->mPerson = nullptr;
            s.d->mModel = nullptr;
            s.d->mDNA = nullptr;
            s.other->mNoOverlays[1] = K(5, 6, 7, 8);
            s.d->mHairKeys[0][1] = K(9, 9, 9, 9);
            s.d->mOverlayKeys[1][1][1] = K(9, 9, 9, 9);
        });
        for (int pass = 0; pass < 2; ++pass) {
            auto *const answer = s.Call<SimEditorData *>(0x5de4db, Code(&A::MoveAssign), s.d, s.other);
            Log(answer == s.d ? "assigned" : "the assignment answers something else");
            s.Dump("after");
        }
        s.Call<SimEditorData *>(0x5de4db, Code(&A::MoveAssign), s.d, s.d);
    });
}

DIFF_TEST(SimEditorData_CopyStateFrom, 0x7534a5)
{
    Stands stands;
    const auto copy = [](TwoSims &s, uint32_t store) {
        s.Call<void>(0x7534a5, Code(&A::CopyStateFrom), s.d, s.other, store);
    };
    for (const uint32_t store : {0u, 1u, 0x100u}) {
        EachCopy(ctx, "over a Sim, store " + Hex(store), [&](TwoSims &s) { copy(s, store); });
        EachCopy(ctx, "over nothing, store " + Hex(store), [&](TwoSims &s) {
            s.Counted([&] { s.d->Clear(); });
            copy(s, store);
        });
    }
    EachCopy(ctx, "no neighbour to store in", [&](TwoSims &s) {
        s.other->mNeighbor = nullptr;
        copy(s, 1);
    });
    EachCopy(ctx, "without genes", [&](TwoSims &s) {
        s.other->mDNA = nullptr;
        copy(s, 0);
    });
    EachCopy(ctx, "without genetics", [&](TwoSims &s) {
        s.hasGenetics = false;
        s.d->mDNA = nullptr;
        copy(s, 0);
    });
    EachCopy(ctx, "each field by itself", [&](TwoSims &s) {
        for (uint32_t i = 0; i < std::size(s.other->mPersonData); ++i) s.other->mPersonData[i] = uint16_t(0x100 + i);
        std::memset(s.d->mPersonData, 0, sizeof s.d->mPersonData);
        copy(s, 0);
        for (uint32_t i = 0; i < std::size(s.d->mPersonData); ++i)
            if (s.d->mPersonData[i]) Log(Hex(i) + " = " + Hex(s.d->mPersonData[i]));
    });
    for (const bool made : {false, true}) {
        EachCopy(ctx, made ? "outfits over outfits" : "outfits, none made", [&](TwoSims &s) {
            s.other->mOutfits[0][1] = s.young.As<Outfit>();
            s.other->mOutfits[7][0] = s.elder.As<Outfit>();
            if (made) s.d->mOutfits[0][1] = s.d->mOutfits[7][0] = s.held.As<Outfit>();
            copy(s, 0);
        });
    }
}

DIFF_TEST(SimEditorData_Names, 0x754a7c) // with 0x754f7d
{
    Stands stands;
    for (const char *name : {"", "Ann", "  Ann Lee\t", "a name that is longer than sixteen", "  a name that is longer than sixteen  "}) {
        for (const int missing : {0, 1, 2, 3}) {
            EachSide(ctx, std::string(name) + " missing " + N(missing), [&](DataScene &s) {
                s.neighbor.hasPersonData = missing != 1;
                s.neighbor.hasCatalog = missing != 2;
                if (missing != 3) s.Take();
                s.Call<void>(0x754a7c, Code(&A::SetFirstName), s.d, name);
                s.Call<void>(0x754f7d, Code(&A::SetLastName), s.d, name);
            });
        }
    }
}

DIFF_TEST(SimEditorData_MadeOutfitAndSpecies, 0x753fbb) // with 0x7540fe
{
    Stands stands;
    EachSide(ctx, "made outfits", [](DataScene &s) {
        s.d->mOutfits[0][0] = s.d->mOutfits[7][1] = s.outfit.As<Outfit>();
        s.d->mOutfits[3][1] = s.stored.As<Outfit>();
        for (const uint32_t age : {0u, 1u, 3u, 7u, 8u, ~0u})
            for (const uint32_t gender : {0u, 1u, 2u, ~0u})
                Log("outfit " + Hex(age) + "," + Hex(gender) + " " +
                    Tag(s.Call<Outfit *>(0x753fbb, Code(&A::MadeOutfit), s.d, age, gender)));
    });
    for (const uint32_t species : {0u, 1u, 2u, 4u, 8u, 16u}) {
        EachSide(ctx, "species " + Hex(species), [species](DataScene &s) {
            uint32_t answer = 0x77;
            Log("without an outfit " + N(s.Call<bool>(0x7540fe, Code(&A::GetSpecies), s.d, &answer)) + Hex(answer));
            s.outfit.species = species;
            s.d->mOutfit = s.outfit.As<Outfit>();
            Log("with one " + N(s.Call<bool>(0x7540fe, Code(&A::GetSpecies), s.d, &answer)) + Hex(answer));
        });
    }
}

DIFF_TEST(SimEditorCodes_Tables, 0x753446) // with 0x74f71d, 0x74f749, 0xb5cca0 and 0xc0c55c
{
    const auto same = [&](const char *what, int32_t value, uint32_t original, uint32_t ours) {
        ++ctx.cases;
        if (original != ours) ctx.Fail("%s of %d: original %x, ours %x", what, value, original, ours);
    };
    for (int32_t value = -3; value <= 40; ++value) {
        // A 16-bit argument's upper half holds what its caller left there.
        const uint32_t word = 0x51d50000u | (uint32_t(value) & 0xffff);
        same("age", value, ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x753446)(word), EditorAgeOfLifeStage(int16_t(value)));
        same("species", value, ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x74f749)(word), EditorSpeciesOf(int16_t(value)));
        same("species attribute", value, uint16_t(ctx.Original<int16_t(__cdecl *)(uint32_t)>(0x74f71d)(uint32_t(value))),
             uint16_t(SpeciesAttributeOf(uint32_t(value))));
        same("allowed parts", value, ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5cca0)(uint32_t(value)),
             DefaultAllowedParts(uint32_t(value)));
        same("star sign", value, ctx.Original<bool(__cdecl *)(int32_t)>(0xc0c55c)(value), IsStarSign(value));
    }
}

DIFF_TEST(SimEditorCodes_StarSignOfPetTraits, 0xc0c30c) // with 0xc0c1a5
{
    const auto nearest = ctx.Original<int16_t(__cdecl *)(uint32_t)>(0xc0c30c);
    const auto nearestPreferring = ctx.Original<int16_t(__cdecl *)(uint32_t, uint32_t)>(0xc0c1a5);
    for (uint32_t low = 0; low < 0x10000; ++low) {
        // Every pattern of the 16 bits an attribute has, as the attribute's sign extends it.
        const uint32_t traits = uint32_t(int32_t(int16_t(low)));
        ++ctx.cases;
        if (nearest(traits) != StarSignOfPetTraits(traits)) return ctx.Fail("traits %x", traits);
        for (const int32_t preferred : {-1, 0, 1, int32_t(low % 12) + 1, 12, 13}) {
            const uint32_t word = 0x51d50000u | (uint32_t(preferred) & 0xffff);
            if (nearestPreferring(traits, word) != StarSignOfPetTraits(traits, int16_t(preferred)))
                return ctx.Fail("traits %x, preferred %d", traits, preferred);
        }
    }
}

DIFF_TEST(NeighborOutfit_Lookups, 0x54a990) // with 0x54af30
{
    Stands stands;
    for (int missing = 0; missing <= 6; ++missing) {
        EachSide(ctx, "missing " + N(missing), [missing](DataScene &s) {
            s.neighbor.hasPersonData = missing != 1;
            s.neighbor.hasFile = missing != 2;
            s.storedLoads = missing != 3;
            s.hasModel = missing != 6;
            void *held = nullptr;
            cITSNeighbor *const neighbor = missing == 4 ? nullptr : s.neighbor.As<cITSNeighbor>();
            const auto outfitOf =
                s.side == 0 ? s.ctx.Original<bool(__cdecl *)(cITSNeighbor *, void **)>(0x54a990) : &OutfitOfNeighbor;
            Log("outfit " + N(outfitOf(neighbor, &held)) + Tag(held));
            if (held) static_cast<cIGZUnknown *>(held)->Release();

            held = nullptr;
            ifaces::cITSPerson *const person = missing == 4 ? nullptr : s.person.As<ifaces::cITSPerson>();
            const auto modelOf =
                s.side == 0 ? s.ctx.Original<bool(__cdecl *)(ifaces::cITSPerson *, void **)>(0x54af30) : &ModelOfPerson;
            Log("model " + N(modelOf(person, missing == 5 ? nullptr : &held)) + Tag(held));
            if (held) static_cast<ModelAggregate *>(static_cast<ModelShape *>(held))->Release();
        });
    }
}

// ---- coats ----

DIFF_TEST(CoatEquality_LayersAndShapes, 0x7530e8) // with 0x752b21 and 0x5ff7ab
{
    Stands stands;
    using namespace nTSCASCore;
    const char *const kTexts[] = {"", "a", "b", "a text longer than sixteen", "a text longer than sixteem"};
    const auto sameLayer = ctx.Original<bool(__thiscall *)(const CoatLayer *, const CoatLayer *)>(0x7530e8);
    const auto sameShape = ctx.Original<bool(__cdecl *)(const CoatShapeMod *, const CoatShapeMod *)>(0x752b21);
    const auto copyShape = ctx.Original<CoatShapeMod *(__thiscall *)(CoatShapeMod *, const CoatShapeMod *)>(0x5ff7ab);
    int equal = 0;
    for (const char *const first : kTexts) {
        for (const char *const second : kTexts) {
            for (const int change : {0, 1, 2, 3}) {
                ++ctx.cases;
                CoatLayer a, b;
                a.mTexture.FromChar(first);
                b.mTexture.FromChar(change == 1 ? second : first);
                a.mMask.FromChar(second);
                b.mMask.FromChar(change == 2 ? first : second);
                a.mMaskAmount = 5;
                b.mMaskAmount = change == 3 ? 6 : 5;
                const bool layers = sameLayer(&a, &b);
                equal += layers;
                if (layers != CoatEqualityAdapters::SameLayer(&a, nullptr, &b))
                    ctx.Fail("layers %s %s %d", first, second, change);
                CoatShapeMod x, y;
                x.mName.FromChar(first);
                y.mName.FromChar(change == 1 ? second : first);
                x.mAmount = change == 2 ? -0.0f : 0.0f;
                y.mAmount = change == 3 ? 0.25f : 0.0f;
                if (sameShape(&x, &y) != (x == y)) ctx.Fail("shapes %s %s %d", first, second, change);
            }
        }
    }
    if (equal == 0) ctx.Fail("no two layers were the same");
    for (const int side : {0, 1}) {
        ++ctx.cases;
        CoatShapeMod source;
        source.mName.FromChar("a text longer than sixteen");
        source.mAmount = 0.75f;
        alignas(CoatShapeMod) uint8_t memory[sizeof(CoatShapeMod)];
        std::memset(memory, 0xa7, sizeof memory);
        auto *const copy = reinterpret_cast<CoatShapeMod *>(memory);
        CoatShapeMod *const result =
            side == 0 ? copyShape(copy, &source) : CoatEqualityAdapters::CopyShapeMod(copy, nullptr, &source);
        const char *const from = source.mName.mString.c_str();
        const char *const name = copy->mName.mString.c_str();
        if (result != copy || name == from || std::strcmp(name, from) != 0 || copy->mAmount != 0.75f)
            ctx.Fail("a copied shape, side %d", side);
        copy->CoatShapeMod::~CoatShapeMod();
    }
}

// ---- shared copies ----

DIFF_TEST(SimEditor_ZeroKeyCopy, 0x5e2b9d)
{
    const auto original = ctx.Original<bool(__thiscall *)(const Key *)>(0x5e2b9d);
    for (int bits = 0; bits < 16; ++bits) {
        ++ctx.cases;
        const Key key = K(bits & 1 ? 1 : 0, bits & 2 ? 0x80000000u : 0, bits & 4 ? 0x100 : 0, bits & 8 ? 1 : 0);
        const bool ours = nTSCASCore::CASFilterAdapters::IsZeroKey(vanity::AsSkinKey(&key), nullptr);
        if (original(&key) != ours) ctx.Fail("key %s", KeyText(&key).c_str());
    }
}

DIFF_TEST(SimEditor_GenePairDestructor, 0x2cbb50)
{
    Stands stands;
    for (int held = 0; held < 4; ++held) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            Thing first("first"), second("second");
            for (Thing *t : {&first, &second}) {
                t->Do(2, 0, [t](const uint32_t *) {
                    Log(t->obj.label + ".Release");
                    return 0u;
                });
            }
            void *pair[2] = {held & 1 ? first.get() : nullptr, held & 2 ? second.get() : nullptr};
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x2cbb50)(pair);
            else cTSUISimEditorBaseAdapters::DestroyGenePair(reinterpret_cast<nTSGenetics::GenePair *>(pair), nullptr);
            logs[side] = gLog;
        }
        SameLogs(ctx, "held " + N(held), logs[0], logs[1]);
    }
    gLog.clear();
}

} // namespace simedit
