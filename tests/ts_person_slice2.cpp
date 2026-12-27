// Differential tests for cTSPerson slice 2: behaviour constants of the linked, school and major objects, the rankings
// built on them, more Person Data getters and the target ids (src/ts/cTSPersonSlice2.cpp). Each case builds the
// personworld (tests/ts_person_world.h, BuildSlice2) twice from one seed: GUID pairs planted zero, half-zero or random,
// an object chain (context -> object table -> found object -> tree owner -> constants) whose links are each sometimes
// null, GetConstants answers with al zero or not, and small signed constants so the ranking comparisons tie often. It
// runs the original on one copy and ours on the other and compares the return value, every call the fakes recorded
// (slot, object, arguments; GetConstants' out pointer is a caller local and is not recorded) and every changed byte.
//
// Return values are compared as wide as the original defines them: the low word for the constants and Person Data
// answers (the helpers set only ax, and RankPersonData04 / RankMajorConstant2002 set only ax on their last arm), the
// low byte for the bool copies, the full eax for GetSemesterYear, GetSemester, FindMajorConstantAbove999,
// GetReversedADNibble and GetScaledLinkedConstant's product, and object infos as world offsets (Rel).
//
// Narrowing (also in the status rows' notes): the constants helpers (0x5197d0, 0x51b170) and the slots built on them
// run with the object table present: the original does not check it for null and would fault, as would ours.
#include "difftest.h"
#include "ts_person_world.h"

#include <cstdint>
#include <iterator>
#include <random>

using namespace personworld;
using tsworld::Rel;
using tsworld::World;

namespace {

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using FnPtr0 = void *(__thiscall *)(void *);
using FnVoid1 = void(__thiscall *)(void *, uint32_t);

constexpr uint32_t kCases = 400;
constexpr uint32_t kByte = 0xff;
constexpr uint32_t kWord = 0xffff;
constexpr uint32_t kDword = 0xffffffffu;

// Semester words on and around GetSemester's clamps (1 and 8), negatives and random words.
constexpr uint16_t kSemesterEdges[] = {0, 1, 2, 7, 8, 9, 0x7fff, 0x8000, 0xffff, 0x101, 0x108};

// A word answer of a face recorder: garbage high half, a small signed low word (sometimes any word).
uint32_t PickSmallAnswer(std::mt19937 &rng)
{
    return (rng() & 0xffff0000u) | PickRankWord(rng);
}

// Plants the words the slice-2 bodies read besides the GUIDs, and the face recorders' small answers.
void Plant(World &w, std::mt19937 &rng)
{
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonLinkFlag), PickRankWord(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonSemester),
                    (rng() >> 8) % 4 == 0 ? static_cast<uint16_t>(rng())
                                          : kSemesterEdges[(rng() >> 8) % std::size(kSemesterEdges)]);
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonData53), PickRankWord(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonLinkScaled), PickSmall(rng));
    w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonSpecies), PickSpecies(rng));
    gAnswer[kPersonFake][95] = PickSmallAnswer(rng);  // GetSemester
    gAnswer[kPersonFake][101] = PickSmallAnswer(rng); // GetPersonData04
    gAnswer[kPersonFake][103] = (rng() >> 8) % 3 == 0 ? rng() : (rng() & 0xffffff00u) | (1 + (rng() >> 8) % 16);
}

// One case per seed of a body: the world is built and planted, `tweak` adjusts it, and the original (`orig`, given the
// face) and ours (`ours`, given the face) are compared under `mask`.
template <typename Orig, typename Ours, typename Tweak>
void Run(difftest::Context &ctx, const char *name, bool tableAlways, uint32_t mask, Orig orig, Ours ours, Tweak tweak)
{
    InstallVtables();
    InstallSlice2Vtables();
    PointerCellsScope pointerCells;
    tsworld::Compare(
        ctx, name, kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = BuildSlice2(w, seed, tableAlways);
            Plant(w, rng);
            tweak(w, rng);
        },
        [&](World &w) { return static_cast<uint32_t>(orig(w)) & mask; },
        [&](World &w) { return static_cast<uint32_t>(ours(Person(w))) & mask; });
}

auto NoTweak = [](World &, std::mt19937 &) {};

// A no-argument face slot compared under `mask`.
template <typename Ours>
void RunFace(difftest::Context &ctx, const char *name, uint32_t rva, bool tableAlways, uint32_t mask, Ours ours)
{
    const auto orig = ctx.Original<Fn0>(rva);
    Run(ctx, name, tableAlways, mask, [&](World &w) { return orig(w.At(kSub)); }, ours, NoTweak);
}

// A face slot answering an object info, compared as a world offset.
template <typename Ours> void RunInfo(difftest::Context &ctx, const char *name, uint32_t rva, Ours ours)
{
    const auto orig = ctx.Original<FnPtr0>(rva);
    Run(ctx, name, false, kDword, [&](World &w) { return Rel(orig(w.At(kSub))); },
        [&](OurFace *face) { return Rel(ours(face)); }, NoTweak);
}

// A catalog copy slot: `out` is any word (the fake records it).
template <typename Ours> void RunCopy(difftest::Context &ctx, const char *name, uint32_t rva, Ours ours)
{
    const auto orig = ctx.Original<Fn1>(rva);
    uint32_t out = 0;
    Run(ctx, name, false, kByte, [&](World &w) { return orig(w.At(kSub), out); },
        [&](OurFace *face) { return ours(face, reinterpret_cast<void *>(static_cast<uintptr_t>(out))); },
        [&](World &, std::mt19937 &rng) { out = rng(); });
}

OurPerson *Primary(cTSPersonITS *face)
{
    return reinterpret_cast<OurPerson *>(reinterpret_cast<uint8_t *>(face) - kSub);
}

} // namespace

// ---- cTSPerson helpers (__thiscall on the primary object) ----

DIFF_TEST(TSPerson_GetLinkedConstant, 0x5197d0)
{
    const auto orig = ctx.Original<Fn1>(0x5197d0);
    uint32_t id = 0;
    Run(ctx, "0x5197d0", true, kWord, [&](World &w) { return orig(w.At(0), id); },
        [&](OurFace *face) { return Primary(face)->GetLinkedConstant(id); },
        [&](World &, std::mt19937 &rng) { id = rng(); });
}

DIFF_TEST(TSPerson_GetSchoolConstant, 0x51b170)
{
    const auto orig = ctx.Original<Fn1>(0x51b170);
    uint32_t id = 0;
    Run(ctx, "0x51b170", true, kWord, [&](World &w) { return orig(w.At(0), id); },
        [&](OurFace *face) { return Primary(face)->GetSchoolConstant(id); },
        [&](World &, std::mt19937 &rng) { id = rng(); });
}

DIFF_TEST(TSPerson_GetMajorConstant, 0x518420)
{
    const auto orig = ctx.Original<Fn2>(0x518420);
    uint32_t id = 0, index = 0;
    Run(ctx, "0x518420", false, kWord, [&](World &w) { return orig(w.At(0), id, index); },
        [&](OurFace *face) { return Primary(face)->GetMajorConstant(id, static_cast<int32_t>(index)); },
        [&](World &, std::mt19937 &rng) {
            id = rng();
            switch ((rng() >> 8) % 4) {
            case 0: index = ~0u; break; // the current semester
            case 1: index = rng(); break;
            default: index = (rng() >> 8) % 8; break;
            }
        });
}

// ---- Linked object ----

DIFF_TEST(TSPerson_vf65_GetLinkedConstant100D, 0x519c50)
{
    RunFace(ctx, "vf65", 0x519c50, true, kWord, [](OurFace *p) { return p->GetLinkedConstant100D(); });
}

DIFF_TEST(TSPerson_vf72_GetLinkedConstant1002, 0x5196c0)
{
    RunFace(ctx, "vf72", 0x5196c0, true, kWord, [](OurFace *p) { return p->GetLinkedConstant1002(); });
}

DIFF_TEST(TSPerson_vf73_GetLinkedConstant1001, 0x51b570)
{
    RunFace(ctx, "vf73", 0x51b570, true, kWord, [](OurFace *p) { return p->GetLinkedConstant1001(); });
}

DIFF_TEST(TSPerson_vf77_GetLinkedConstant101A, 0x518db0)
{
    RunFace(ctx, "vf77", 0x518db0, true, kWord, [](OurFace *p) { return p->GetLinkedConstant101A(); });
}

// The product path sets the full eax; the constant paths only ax.
DIFF_TEST(TSPerson_vf75_GetScaledLinkedConstant, 0x51b120)
{
    const auto orig = ctx.Original<Fn0>(0x51b120);
    uint32_t mask = kWord;
    Run(ctx, "vf75", true, kDword, [&](World &w) { return orig(w.At(kSub)) & mask; },
        [&](OurFace *p) { return static_cast<uint32_t>(p->GetScaledLinkedConstant()) & mask; },
        [&](World &w, std::mt19937 &rng) {
            w.Put<uint16_t>(PersonDataAt(cTSPersonITS::kPersonLinkScale), static_cast<uint16_t>(rng()));
            gAnswer[kPersonFake][72] = rng();
            mask = w.Get<uint16_t>(PersonDataAt(cTSPersonITS::kPersonLinkScaled)) != 0 ? kDword : kWord;
        });
}

// ---- Person Data getters ----

DIFF_TEST(TSPerson_vf74_GetPersonData3F, 0x51aa30)
{
    RunFace(ctx, "vf74", 0x51aa30, false, kWord, [](OurFace *p) { return p->GetPersonData3F(); });
}

DIFF_TEST(TSPerson_vf76_GetPersonData45, 0x51b780)
{
    RunFace(ctx, "vf76", 0x51b780, false, kWord, [](OurFace *p) { return p->GetPersonData45(); });
}

DIFF_TEST(TSPerson_vf83_GetPersonData38, 0x51b340)
{
    RunFace(ctx, "vf83", 0x51b340, false, kWord, [](OurFace *p) { return p->GetPersonData38(); });
}

DIFF_TEST(TSPerson_vf101_GetPersonData04, 0x5187c0)
{
    RunFace(ctx, "vf101", 0x5187c0, false, kWord, [](OurFace *p) { return p->GetPersonData04(); });
}

DIFF_TEST(TSPerson_vf106_GetPersonDataAD, 0x518510)
{
    RunFace(ctx, "vf106", 0x518510, false, kWord, [](OurFace *p) { return p->GetPersonDataAD(); });
}

DIFF_TEST(TSPerson_vf107_GetPersonDataAC, 0x518d10)
{
    RunFace(ctx, "vf107", 0x518d10, false, kWord, [](OurFace *p) { return p->GetPersonDataAC(); });
}

DIFF_TEST(TSPerson_vf113_GetPersonDataC8, 0x51b790)
{
    RunFace(ctx, "vf113", 0x51b790, false, kWord, [](OurFace *p) { return p->GetPersonDataC8(); });
}

// ---- Objects by Person Data GUID ----

DIFF_TEST(TSPerson_vf80_GetObjectInfoA8, 0x51ae30)
{
    RunInfo(ctx, "vf80", 0x51ae30, [](OurFace *p) { return p->GetObjectInfoA8(); });
}

DIFF_TEST(TSPerson_vf86_GetSchoolObjectInfo, 0x51b390)
{
    RunInfo(ctx, "vf86", 0x51b390, [](OurFace *p) { return p->GetSchoolObjectInfo(); });
}

DIFF_TEST(TSPerson_vf98_GetMajorObjectInfo, 0x518c60)
{
    RunInfo(ctx, "vf98", 0x518c60, [](OurFace *p) { return p->GetMajorObjectInfo(); });
}

// ---- School object ----

DIFF_TEST(TSPerson_vf82_GetSchoolConstant101A, 0x51b290)
{
    RunFace(ctx, "vf82", 0x51b290, true, kWord, [](OurFace *p) { return p->GetSchoolConstant101A(); });
}

DIFF_TEST(TSPerson_vf84_GetSchoolConstant1002, 0x51b350)
{
    RunFace(ctx, "vf84", 0x51b350, true, kWord, [](OurFace *p) { return p->GetSchoolConstant1002(); });
}

DIFF_TEST(TSPerson_vf85_GetSchoolConstant1001, 0x51b590)
{
    RunFace(ctx, "vf85", 0x51b590, true, kWord, [](OurFace *p) { return p->GetSchoolConstant1001(); });
}

DIFF_TEST(TSPerson_vf89_CopySchoolName, 0x51b370)
{
    RunCopy(ctx, "vf89", 0x51b370, [](OurFace *p, void *out) { return p->CopySchoolName(out); });
}

// ---- Major object ----

DIFF_TEST(TSPerson_vf96_CopyMajorName, 0x518c40)
{
    RunCopy(ctx, "vf96", 0x518c40, [](OurFace *p, void *out) { return p->CopyMajorName(out); });
}

DIFF_TEST(TSPerson_vf97_CopyMajorText, 0x518c20)
{
    RunCopy(ctx, "vf97", 0x518c20, [](OurFace *p, void *out) { return p->CopyMajorText(out); });
}

DIFF_TEST(TSPerson_vf92_GetMajorConstant1002, 0x518400)
{
    RunFace(ctx, "vf92", 0x518400, false, kWord, [](OurFace *p) { return p->GetMajorConstant1002(); });
}

DIFF_TEST(TSPerson_vf93_GetMajorConstant1003Total, 0x518330)
{
    const auto orig = ctx.Original<Fn0>(0x518330);
    Run(ctx, "vf93", false, kWord, [&](World &w) { return orig(w.At(kSub)); },
        [](OurFace *p) { return p->GetMajorConstant1003Total(); },
        [](World &, std::mt19937 &rng) { gAnswer[kPersonFake][92] = rng(); });
}

DIFF_TEST(TSPerson_vf94_GetSemesterYear, 0x518d20)
{
    RunFace(ctx, "vf94", 0x518d20, false, kDword, [](OurFace *p) { return p->GetSemesterYear(); });
}

DIFF_TEST(TSPerson_vf95_GetSemester, 0x518cc0)
{
    RunFace(ctx, "vf95", 0x518cc0, false, kDword, [](OurFace *p) { return p->GetSemester(); });
}

DIFF_TEST(TSPerson_vf100_RankPersonData04, 0x518ab0)
{
    const auto orig = ctx.Original<Fn0>(0x518ab0);
    Run(ctx, "vf100", false, kWord, [&](World &w) { return orig(w.At(kSub)); },
        [](OurFace *p) { return p->RankPersonData04(); },
        [](World &, std::mt19937 &rng) {
            // Sometimes the lowest word, below every threshold but an equal one, so the no-rank arm is taken often.
            if ((rng() >> 8) % 4 == 0) gAnswer[kPersonFake][101] = (rng() & 0xffff0000u) | 0x8000;
        });
}

DIFF_TEST(TSPerson_vf102_FindMajorConstantAbove999, 0x518840)
{
    const auto orig = ctx.Original<Fn0>(0x518840);
    Run(ctx, "vf102", false, kDword, [&](World &w) { return orig(w.At(kSub)); },
        [](OurFace *p) { return p->FindMajorConstantAbove999(); },
        [](World &, std::mt19937 &rng) {
            // Constants on and around 999, so the first one above it falls at any of the nine ids.
            static constexpr uint16_t kNear999[] = {998, 999, 1000, 0x8000, 0x7fff};
            for (auto &answer : gConstantAnswer)
                if ((rng() >> 8) % 3 == 0) answer = (rng() & 0xffff0000u) | kNear999[(rng() >> 8) % std::size(kNear999)];
            if ((rng() >> 8) % 4 == 0) gAnswer[kPersonFake][95] = (rng() >> 8) % 16; // spread the semester index
        });
}

DIFF_TEST(TSPerson_vf103_GetReversedADNibble, 0x5187d0)
{
    RunFace(ctx, "vf103", 0x5187d0, false, kDword, [](OurFace *p) { return p->GetReversedADNibble(); });
}

DIFF_TEST(TSPerson_vf104_GetMajorConstantForAD, 0x518810)
{
    RunFace(ctx, "vf104", 0x518810, false, kWord, [](OurFace *p) { return p->GetMajorConstantForAD(); });
}

DIFF_TEST(TSPerson_vf105_GetMajorConstantForKey, 0x518960)
{
    const auto orig = ctx.Original<Fn1>(0x518960);
    uint32_t key = 0;
    Run(ctx, "vf105", false, kWord, [&](World &w) { return orig(w.At(kSub), key); },
        [&](OurFace *p) { return p->GetMajorConstantForKey(key); },
        [&](World &, std::mt19937 &rng) {
            // Every key around the table (0x1004..0x100b), with random high words (only the low word is the key).
            key = 0x1002 + (rng() >> 8) % 12;
            if ((rng() >> 8) % 3 == 0) key |= rng() & 0xffff0000u;
            if ((rng() >> 8) % 8 == 0) key = rng();
        });
}

DIFF_TEST(TSPerson_vf108_GetMajorConstant2002_0, 0x518cf0)
{
    RunFace(ctx, "vf108", 0x518cf0, false, kWord, [](OurFace *p) { return p->GetMajorConstant2002_0(); });
}

DIFF_TEST(TSPerson_vf109_GetMajorConstant2002_4, 0x5187a0)
{
    RunFace(ctx, "vf109", 0x5187a0, false, kWord, [](OurFace *p) { return p->GetMajorConstant2002_4(); });
}

DIFF_TEST(TSPerson_vf110_RankPersonData53, 0x518a40)
{
    RunFace(ctx, "vf110", 0x518a40, false, kWord, [](OurFace *p) { return p->RankPersonData53(); });
}

DIFF_TEST(TSPerson_vf111_RankMajorConstant2002, 0x5180f0)
{
    RunFace(ctx, "vf111", 0x5180f0, false, kWord, [](OurFace *p) { return p->RankMajorConstant2002(); });
}

DIFF_TEST(TSPerson_vf112_GetMajorConstant2002_1, 0x518270)
{
    RunFace(ctx, "vf112", 0x518270, false, kWord, [](OurFace *p) { return p->GetMajorConstant2002_1(); });
}

// ---- Target ids ----

DIFF_TEST(TSPerson_vf116_GetTargetObjectId, 0x51aa70)
{
    RunFace(ctx, "vf116", 0x51aa70, false, kWord, [](OurFace *p) { return p->GetTargetObjectId(); });
}

DIFF_TEST(TSPerson_vf117_GetTargetContainerId, 0x51ac50)
{
    RunFace(ctx, "vf117", 0x51ac50, false, kWord, [](OurFace *p) { return p->GetTargetContainerId(); });
}

DIFF_TEST(TSPerson_vf118_GetUnidentified5B6, 0x51a970)
{
    RunFace(ctx, "vf118", 0x51a970, false, kWord, [](OurFace *p) { return p->GetUnidentified5B6(); });
}

DIFF_TEST(TSPerson_vf119_SetTargetObjectId, 0x520bb0)
{
    const auto orig = ctx.Original<FnVoid1>(0x520bb0);
    uint32_t id = 0;
    Run(ctx, "vf119", false, kDword, [&](World &w) { return (orig(w.At(kSub), id), 0u); },
        [&](OurFace *p) { return (p->SetTargetObjectId(id), 0u); }, [&](World &, std::mt19937 &rng) { id = rng(); });
}

DIFF_TEST(TSPerson_vf120_SetTargetContainerId, 0x520bc0)
{
    const auto orig = ctx.Original<FnVoid1>(0x520bc0);
    uint32_t id = 0;
    Run(ctx, "vf120", false, kDword, [&](World &w) { return (orig(w.At(kSub), id), 0u); },
        [&](OurFace *p) { return (p->SetTargetContainerId(id), 0u); }, [&](World &, std::mt19937 &rng) { id = rng(); });
}
