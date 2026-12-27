// Differential tests for cTSPerson slice 1: the cITSPerson face's Person Data, motives, age and species slots
// (src/ts/cTSPersonSlice1.cpp). Each case builds the personworld (tests/ts_person_world.h) twice from one seed, with
// Person Data words planted on every band edge the bodies test, runs the original on one copy and ours on the other,
// and compares the return value, every call the fakes recorded (slot, object, arguments) and every byte that changed.
//
// Return values are compared as wide as the original defines them: the low byte for byte answers (only al is set),
// the low word for word answers, the full eax for dword answers (slots 19, 21, 22, 23, 52), float answers as bits, and
// pointers into the world as world offsets (Rel). The action-string fields (vf60/61) hold the world's random bytes, not
// pointers, so those answers compare as raw dwords.
//
// Narrowings (also in each status row's notes):
// - SetPersonData (vf11, 0x520a70) gets indices inside the Person Data array (< 0xe7): callers pass Person Data
//   indices, and a wider index writes outside the person.
// - SetMotive (vf14, 0x520a30) is not given signalling NaN values: a float argument may pass through the x87 stack on
//   either side, which quiets it; no caller passes one.
// - GetMappedAgeStage (vf18, 0x517b40) and the GetMotive-backed slots with no motives object (vf14-16) are run only
//   with the object present: the original does not check for null and would fault, as would ours.
#include "difftest.h"
#include "ts_person_world.h"

#include <bit>
#include <cstdint>
#include <random>

using namespace personworld;
using tsworld::Rel;
using tsworld::World;

namespace {

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn3 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using FnPtr0 = void *(__thiscall *)(void *);
using FnPtr1 = void *(__thiscall *)(void *, uint32_t);
using FnFloat1 = float(__thiscall *)(void *, uint32_t);
using FnVoid1 = void(__thiscall *)(void *, uint32_t);
using FnVoidUF = void(__thiscall *)(void *, uint32_t, float);

constexpr uint32_t kCases = 400;
constexpr uint32_t kByte = 0xff;
constexpr uint32_t kWord = 0xffff;
constexpr uint32_t kDword = 0xffffffffu;

// Seeds below this sweep every age edge with a human and a pet, young-adult word 0 and 1, so each band boundary is
// planted whatever the random stream draws.
constexpr uint32_t kSweptSeeds = static_cast<uint32_t>(std::size(kAgeEdges)) * 4;

// Plants the Person Data words the slice-1 bodies read: species, age code, young-adult and gender words, the flag
// words 0x4a, 0x54 and 0x9e, and the link word 0x39.
void Plant(World &w, std::mt19937 &rng, uint32_t seed)
{
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonSpecies), PickSpecies(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonAge), PickAge(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonYoungAdult), PickSmall(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonGender), PickSmall(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonFlags4A), PickSmall(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonFlags54), static_cast<uint16_t>(rng() & (rng() % 2 ? 0x800 : 0xffff)));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonFlags9E), PickSmall(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonLinkFlag), PickSmall(rng));
    if (seed < kSweptSeeds) {
        w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonAge), kAgeEdges[seed / 4]);
        w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonSpecies), seed % 2 ? static_cast<uint16_t>(1 + rng() % 3) : 0);
        w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonYoungAdult), static_cast<uint16_t>(seed / 2 % 2));
    }
}

// A life stage or age category answer: mostly 0..15 (14 is young adult), sometimes any dword.
uint32_t PickCategory(std::mt19937 &rng)
{
    return rng() % 4 == 0 ? rng() : rng() % 16;
}

// One case per seed of a no-argument body: the world is built and planted, `tweak` adjusts the answers, and the
// returned eax is compared under `mask`.
template <typename Ours, typename Tweak>
void CompareNoArg(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, Ours ours, Tweak tweak)
{
    ServiceCells cells;
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<Fn0>(rva);
    tsworld::Compare(
        ctx, name, kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed, seed % 8 != 0);
            Plant(w, rng, seed);
            ServiceCells::Point(w, rng() % 4 != 0);
            tweak(w, rng);
        },
        [&](World &w) { return orig(w.At(kSub)) & mask; },
        [&](World &w) { return static_cast<uint32_t>(ours(Person(w))) & mask; });
}

auto NoTweak = [](World &, std::mt19937 &) {};

} // namespace

DIFF_TEST(TSPerson_vf11_SetPersonData, 0x520a70)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<Fn3>(0x520a70);
    uint32_t index = 0, value = 0, flag = 0;
    tsworld::Compare(
        ctx, "vf11", kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            index = rng() % cTSPersonITS::kPersonDataCount;
            value = rng();
            flag = rng();
        },
        [&](World &w) { return (orig(w.At(kSub), index, value, flag), 0u); },
        [&](World &w) { return (Person(w)->SetPersonData(index, value, flag), 0u); });
}

DIFF_TEST(TSPerson_vf12_GetPersonDataTable, 0x51aa50)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnPtr0>(0x51aa50);
    tsworld::Compare(
        ctx, "vf12", 50, [&](World &w, uint32_t seed) { Build(w, seed); },
        [&](World &w) { return Rel(orig(w.At(kSub))); }, [&](World &w) { return Rel(Person(w)->GetPersonDataTable()); });
}

DIFF_TEST(TSPerson_vf13_GetMotive, 0x519d30)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnFloat1>(0x519d30);
    uint32_t motive = 0;
    tsworld::Compare(
        ctx, "vf13", kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed, seed % 4 != 0);
            motive = rng() % 3 == 0 ? rng() : rng() % 16;
        },
        [&](World &w) { return std::bit_cast<uint32_t>(orig(w.At(kSub), motive)); },
        [&](World &w) { return std::bit_cast<uint32_t>(Person(w)->GetMotive(motive)); });
}

DIFF_TEST(TSPerson_vf14_SetMotive, 0x520a30)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnVoidUF>(0x520a30);
    uint32_t motive = 0;
    float value = 0.0f;
    tsworld::Compare(
        ctx, "vf14", kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            motive = rng() % 3 == 0 ? rng() : rng() % 16;
            uint32_t bits = PickFloatBits(rng);
            const bool nan = (bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0;
            if (nan) bits |= 0x00400000u; // quiet NaN only (see the header)
            value = std::bit_cast<float>(bits);
        },
        [&](World &w) { return (orig(w.At(kSub), motive, value), 0u); },
        [&](World &w) { return (Person(w)->SetMotive(motive, value), 0u); });
}

DIFF_TEST(TSPerson_vf15_GetAutonomyScoreTable, 0x519d60)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnPtr1>(0x519d60);
    uint32_t motive = 0;
    tsworld::Compare(
        ctx, "vf15", 100,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            motive = rng();
        },
        [&](World &w) { return Rel(orig(w.At(kSub), motive)); },
        [&](World &w) { return Rel(Person(w)->GetAutonomyScoreTable(motive)); });
}

DIFF_TEST(TSPerson_vf16_GetOldMotivePtr, 0x51a960)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnPtr1>(0x51a960);
    uint32_t motive = 0;
    tsworld::Compare(
        ctx, "vf16", 100,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            motive = rng();
        },
        [&](World &w) { return Rel(orig(w.At(kSub), motive)); },
        [&](World &w) { return Rel(Person(w)->GetOldMotivePtr(static_cast<int32_t>(motive))); });
}

DIFF_TEST(TSPerson_vf17_GetMotives, 0x519d70)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnPtr0>(0x519d70);
    tsworld::Compare(
        ctx, "vf17", 50, [&](World &w, uint32_t seed) { Build(w, seed, seed % 4 != 0); },
        [&](World &w) { return Rel(orig(w.At(kSub))); }, [&](World &w) { return Rel(Person(w)->GetMotives()); });
}

DIFF_TEST(TSPerson_vf18_GetMappedAgeStage, 0x517b40)
{
    ServiceCells cells;
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<Fn0>(0x517b40);
    tsworld::Compare(
        ctx, "vf18", kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            Plant(w, rng, seed);
            ServiceCells::Point(w, true);
        },
        [&](World &w) { return orig(w.At(kSub)); }, [&](World &w) { return Person(w)->GetMappedAgeStage(); });
}

DIFF_TEST(TSPerson_vf19_GetAgeCategory, 0x51b480)
{
    CompareNoArg(ctx, "vf19", 0x51b480, kDword, [](OurFace *p) { return p->GetAgeCategory(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf20_GetLifeStage, 0x51aa60)
{
    CompareNoArg(ctx, "vf20", 0x51aa60, kDword, [](OurFace *p) { return p->GetLifeStage(); },
                 [](World &, std::mt19937 &rng) { gAnswer[kPersonFake][19] = rng() % 3 == 0 ? 14 : PickCategory(rng); });
}

DIFF_TEST(TSPerson_vf21_BodyKind, 0x51b0f0)
{
    CompareNoArg(ctx, "vf21", 0x51b0f0, kDword, [](OurFace *p) { return p->BodyKind(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf22_GetAgeFlag, 0x51b080)
{
    CompareNoArg(ctx, "vf22", 0x51b080, kDword, [](OurFace *p) { return p->GetAgeFlag(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf23_GetGenderFlag, 0x51b0e0)
{
    CompareNoArg(ctx, "vf23", 0x51b0e0, kDword, [](OurFace *p) { return p->GetGenderFlag(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf29_HasLinkedObjectInfo, 0x51c040)
{
    CompareNoArg(ctx, "vf29", 0x51c040, kByte, [](OurFace *p) { return p->HasLinkedObjectInfo(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf31_IsAutonomyEnabled, 0x51c0d0)
{
    CompareNoArg(ctx, "vf31", 0x51c0d0, kByte, [](OurFace *p) { return p->IsAutonomyEnabled(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf35_GetPersonFlags4A, 0x51b7d0)
{
    CompareNoArg(ctx, "vf35", 0x51b7d0, kWord, [](OurFace *p) { return p->GetPersonFlags4A(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf36_IsMale, 0x51c0b0)
{
    CompareNoArg(ctx, "vf36", 0x51c0b0, kByte, [](OurFace *p) { return p->IsMale(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf37_IsFemale, 0x51c070)
{
    CompareNoArg(ctx, "vf37", 0x51c070, kByte, [](OurFace *p) { return p->IsFemale(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf38_IsHuman, 0x51c090)
{
    CompareNoArg(ctx, "vf38", 0x51c090, kByte, [](OurFace *p) { return p->IsHuman(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf39_IsBaby, 0x51bf60)
{
    CompareNoArg(ctx, "vf39", 0x51bf60, kByte, [](OurFace *p) { return p->IsBaby(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf40_IsToddler, 0x51c1c0)
{
    CompareNoArg(ctx, "vf40", 0x51c1c0, kByte, [](OurFace *p) { return p->IsToddler(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf41_IsChild, 0x51bf80)
{
    CompareNoArg(ctx, "vf41", 0x51bf80, kByte, [](OurFace *p) { return p->IsChild(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf42_IsTeen, 0x51c190)
{
    CompareNoArg(ctx, "vf42", 0x51c190, kByte, [](OurFace *p) { return p->IsTeen(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf43_IsYoungAdult, 0x51c220)
{
    CompareNoArg(ctx, "vf43", 0x51c220, kByte, [](OurFace *p) { return p->IsYoungAdult(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf44_IsAdult, 0x51bef0)
{
    CompareNoArg(ctx, "vf44", 0x51bef0, kByte, [](OurFace *p) { return p->IsAdult(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf45_IsElder, 0x51c010)
{
    CompareNoArg(ctx, "vf45", 0x51c010, kByte, [](OurFace *p) { return p->IsElder(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf46_IsPet, 0x51bf20)
{
    CompareNoArg(ctx, "vf46", 0x51bf20, kByte, [](OurFace *p) { return p->IsPet(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf47_IsYoungPet, 0x51bf30)
{
    CompareNoArg(ctx, "vf47", 0x51bf30, kByte, [](OurFace *p) { return p->IsYoungPet(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf48_IsPetCode19To50, 0x51bec0)
{
    CompareNoArg(ctx, "vf48", 0x51bec0, kByte, [](OurFace *p) { return p->IsPetCode19To50(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf49_IsPetCodeAbove50, 0x51bfe0)
{
    CompareNoArg(ctx, "vf49", 0x51bfe0, kByte, [](OurFace *p) { return p->IsPetCodeAbove50(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf51_IsMotive11Negative, 0x51c170)
{
    CompareNoArg(ctx, "vf51", 0x51c170, kByte, [](OurFace *p) { return p->IsMotive11Negative(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf52_GetAgeMask, 0x517f70)
{
    CompareNoArg(ctx, "vf52", 0x517f70, kDword, [](OurFace *p) { return p->GetAgeMask(); },
                 [](World &, std::mt19937 &rng) { gAnswer[kPersonFake][20] = PickCategory(rng); });
}

DIFF_TEST(TSPerson_vf54_IsSimObjectFlag2Set, 0x51c140)
{
    CompareNoArg(ctx, "vf54", 0x51c140, kByte, [](OurFace *p) { return p->IsSimObjectFlag2Set(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf55_GetPersonFlags9EBit3, 0x51c130)
{
    CompareNoArg(ctx, "vf55", 0x51c130, kByte, [](OurFace *p) { return p->GetPersonFlags9EBit3(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf56_IsAutonomyForced, 0x51c0c0)
{
    CompareNoArg(ctx, "vf56", 0x51c0c0, kByte, [](OurFace *p) { return p->IsAutonomyForced(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf60_GetActionStringInteractions, 0x51b760)
{
    CompareNoArg(ctx, "vf60", 0x51b760, kDword, [](OurFace *p) { return reinterpret_cast<uintptr_t>(p->GetActionStringInteractions()); },
                 NoTweak);
}

DIFF_TEST(TSPerson_vf61_GetActionStringEntries, 0x51b770)
{
    CompareNoArg(ctx, "vf61", 0x51b770, kDword, [](OurFace *p) { return reinterpret_cast<uintptr_t>(p->GetActionStringEntries()); },
                 NoTweak);
}

DIFF_TEST(TSPerson_vf66_GetPersonLinkFlag, 0x518d90)
{
    CompareNoArg(ctx, "vf66", 0x518d90, kWord, [](OurFace *p) { return p->GetPersonLinkFlag(); }, NoTweak);
}

DIFF_TEST(TSPerson_vf71_GetLinkedObjectName, 0x518040)
{
    InstallVtables();
    PointerCellsScope pointerCells;
    const auto orig = ctx.Original<FnVoid1>(0x518040);
    uint32_t text = 0;
    tsworld::Compare(
        ctx, "vf71", kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = Build(w, seed);
            text = rng();
        },
        [&](World &w) { return (orig(w.At(kSub), text), 0u); },
        [&](World &w) { return (Person(w)->GetLinkedObjectName(reinterpret_cast<void *>(static_cast<uintptr_t>(text))), 0u); });
}
