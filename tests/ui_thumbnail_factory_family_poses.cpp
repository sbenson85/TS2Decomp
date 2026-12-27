// Differential tests for src/ui/cTSUIThumbnailFactoryFamilyPoses.size.cpp (lane 261225zf): who of the family belongs
// together, who stands where in the picture, and in which pose. The fakes and the household: the fixture's header.
//
// Each test puts a made-up household into a factory of either side, fills in what the callers before the function would
// have left there, and runs the function: the original's by RVA, ours by the access struct. A log holds the calls to the
// outside, what the function answered, everything the factory knows about the people afterwards, and each fake's reference
// count once the factory is gone.
//
// Stood in for on both sides (verified by their own tests): FindNodeByName 0xae7490, AttachAnimation 0xae1f50; the slot
// LoadViewer (24) of the factory itself.
//
// Narrowings (what the callers and the game's data guarantee):
// - 0x73067a FindCouples: ties to spouses are mutual, and nobody is the spouse of two. Otherwise the original goes on from a
//   node it has erased (0x73081f; DEVIATION(ub-fix) in the source).
// - 0x730c22 ReserveSpots: at most four couples (0x730ca3 indexes the table of eight spots by them unchecked), and two
//   adults in the household for each (the count of 0x730d15 would wrap): a household has eight sims, and FindCouples counts
//   each adult once.
// - 0x730b1b HoldChildren: the first little one is there (0x730b3c uses it unchecked; both callers take it from a set that
//   is not empty).
// - 0x7308a9 ClosePose: one of the two names (0x7308d3 leaves the name empty for any other; 0x72ff34 lets only 0 and 1 through).
// - 0x73116e PlacePerson: the person has a transform node (0x7313aa uses it unchecked; AddPerson made it), and
//   0x7300d0 ChoosePose, 0x72febb PoseCouple: a person with a spot has a neighbour (0x7300f6, 0x72ff25; AddPerson got it).
// - 0x730fed HoldBabies: what the original leaves in eax is not compared: neither caller (0x730530, 0x7305d6) looks.
#include "ui_thumbnail_factory_family_fixture.h"

#include <algorithm>

namespace {

using namespace familyfx;

constexpr const char *kPoses[] = {"", "", "", "a pose with a name longer than fifteen", "sit"};

// A household of random people, and their factory: `call(family, side)` runs the function on it.
template <class Call>
void ComparePoses(difftest::Context &ctx, const char *name, uint32_t seeds, Call call, std::initializer_list<Scenario> scenarios)
{
    CommonStands stands;
    const auto run = [&](Side side, uint32_t seed) {
        drawfx::Cells cells;
        Family &f = gW.Factory();
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                const unsigned sims = gW.Chance(15) ? 1 : gW.Below(9), pets = gW.Chance(50) ? 0 : gW.Below(7);
                MakeHousehold(sims, pets);
                MakeTies(sims);
                BuildMembers();
                cells.Set(kStateServiceCell, &gW.state);
                cells.Set(kGlobalsCell, &gW.globals);
                Construct(ctx, gW.object, side);
                UseTables(gW.object, {24});
                EnterHousehold(f);
                Access::Backdrop(f) = To<cICompositionTreeNode>(&gW.backdrop);
                Access::AnimManager(f) = gW.animManager.As<nGZSceneDBAnim::cIAnimManager>();
                drawfx::gLog.clear();
            },
            [&] {
                call(f, side);
                NoteFactory(f);
                LeaveHousehold(f);
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
                DropQuietCalls();
            });
    };
    CompareSeeds(ctx, name, seeds, run, scenarios);
}

// Somebody of the household; nobody at times (always when it is empty).
Person *Somebody(Family &f, uint32_t percentNobody)
{
    if (gW.members == 0 || gW.Chance(percentNobody)) return nullptr;
    return PersonOf(f, gW.Below(gW.members));
}

uint16_t SomeId(uint32_t percentStranger)
{
    return gW.members == 0 || gW.Chance(percentStranger) ? uint16_t(0x4444) : gW.member[gW.Below(gW.members)].id;
}

// Spots, poses and moods, for some of the people.
void ScatterPeople(Family &f, uint32_t percentPlaced)
{
    for (unsigned i = 0; i < gW.members; ++i) {
        Person &p = *PersonOf(f, i);
        p.mSpot = gW.Chance(percentPlaced) ? 1 + gW.Below(10) : 0;
        p.mPose = gW.Of(kPoses);
        p.mDisgruntled = gW.Chance(20);
    }
}

// Lists of free spots, some of them wrapped around in the deque's blocks.
void ScatterSpots(Family &f)
{
    uint32_t order[10];
    for (uint32_t i = 0; i < 10; ++i) order[i] = i + 1;
    std::shuffle(std::begin(order), std::end(order), gW.args);
    for (const uint32_t spot : order) {
        const uint32_t kind = gW.Below(6);
        if (kind >= 4) continue;
        auto &spots = Access::FreeSpots(f)[kind];
        if (gW.Chance(30)) spots.push_front(spot);
        else spots.push_back(spot);
    }
}

bool IsAdultStage(int32_t stage) { return stage == Family::kAdult || stage == Family::kYoungAdult || stage == Family::kElder; }

} // namespace

// ---- who belongs together ----

DIFF_TEST(ThumbnailFactoryFamily_BuildUnits, 0x7313c9)
{
    ComparePoses(ctx, "BuildUnits", 1500, [&](Family &f, Side side) {
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x7313c9)(&f);
        else Access::BuildUnits(f);
    },
    {{"a unit with two parents", [](const Log &log) { return Noted(log, "both parents", 0, 1); }},
     {"two units", [](const Log &log) { return Notes(log, "unit") > 1; }},
     {"a couple", [](const Log &log) { return Notes(log, "couple") != 0; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AddUnits, 0x731708)
{
    ComparePoses(ctx, "AddUnits", 800, [&](Family &f, Side side) {
        for (int calls = 0; calls < 3; ++calls) {
            const auto age = int32_t(gW.Chance(60) ? gW.Of({0, 1, 2, 3, 4, 13}) : gW.Below(14));
            if (gW.Chance(10)) Access::ByAge(f)[age].push_front(nullptr);
            if (side == kOriginal) Original<void(__thiscall *)(void *, int32_t)>(ctx, 0x731708)(&f, age);
            else Access::AddUnits(f, age);
        }
    },
    {{"two units", [](const Log &log) { return Notes(log, "unit") > 1; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AddUnit, 0x7314f3)
{
    ComparePoses(ctx, "AddUnit", 1500, [&](Family &f, Side side) {
        for (int calls = 0; calls < 3; ++calls) {
            const uint32_t id = uint32_t(SomeId(8));
            if (side == kOriginal) Original<uint32_t(__thiscall *)(void *, uint32_t)>(ctx, 0x7314f3)(&f, id);
            else Access::AddUnit(f, uint16_t(id));
        }
    },
    {{"a unit of three", [](const Log &log) { return Notes(log, "in unit") >= 3; }},
     {"a stranger's unit", [](const Log &log) { return Notes(log, "unit") > Notes(log, "in unit"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_NewUnit, 0x72f9da)
{
    ComparePoses(ctx, "NewUnit", 20, [&](Family &f, Side side) {
        for (int calls = 0; calls < 3; ++calls) {
            Unit *const unit = side == kOriginal ? Original<Unit *(__thiscall *)(void *)>(ctx, 0x72f9da)(&f) : Access::NewUnit(f);
            Note("made", UnitIndex(f, unit));
        }
    },
    {{"three units", [](const Log &log) { return Notes(log, "unit") == 3; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AddToUnit, 0x72f8ee)
{
    ComparePoses(ctx, "AddToUnit", 500, [&](Family &f, Side side) {
        Unit *const units[] = {Access::NewUnit(f), Access::NewUnit(f)};
        for (int calls = 0; calls < 8; ++calls) {
            Person *const person = Somebody(f, 10);
            Unit *const unit = gW.Chance(10) ? nullptr : units[gW.Below(2)];
            NoteResult(side == kOriginal
                           ? Original<uint32_t(__thiscall *)(void *, Person *, Unit *)>(ctx, 0x72f8ee)(&f, person, unit)
                           : uint32_t(Access::AddToUnit(f, person, unit)));
        }
    },
    {{"taken in", [](const Log &log) { return Noted(log, "result", 0, 1); }},
     {"refused", [](const Log &log) { return Noted(log, "result", 0, 0); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_FindCouples, 0x73067a)
{
    ComparePoses(ctx, "FindCouples", 1500, [&](Family &f, Side side) {
        if (gW.Chance(30)) Access::AddCouple(f, Somebody(f, 0), Somebody(f, 0)); // of an earlier picture
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x73067a)(&f);
        else Access::FindCouples(f);
    },
    {{"two couples", [](const Log &log) { return Notes(log, "couple") > 1; }},
     {"no couple", [](const Log &log) { return Notes(log, "couple") == 0; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AddCouple, 0x72f4a9)
{
    ComparePoses(ctx, "AddCouple", 50, [&](Family &f, Side side) {
        for (int calls = 0; calls < 3; ++calls) {
            Person *const first = Somebody(f, 10), *const second = Somebody(f, 10);
            if (side == kOriginal) Original<void(__thiscall *)(void *, Person *, Person *)>(ctx, 0x72f4a9)(&f, first, second);
            else Access::AddCouple(f, first, second);
        }
    },
    {{"three couples", [](const Log &log) { return Notes(log, "couple") == 3; }}});
}

// ---- who stands where ----

DIFF_TEST(ThumbnailFactoryFamily_CountAdults, 0x730896)
{
    ComparePoses(ctx, "CountAdults", 300, [&](Family &f, Side side) {
        Note("count", side == kOriginal ? Original<U(__thiscall *)(void *)>(ctx, 0x730896)(&f) : Access::CountAdults(f));
    },
    {{"several", [](const Log &log) { return Noted(log, "count", 0, 3); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_CountChildren, 0x7309c0)
{
    ComparePoses(ctx, "CountChildren", 300, [&](Family &f, Side side) {
        Note("count", side == kOriginal ? Original<U(__thiscall *)(void *)>(ctx, 0x7309c0)(&f) : Access::CountChildren(f));
    },
    {{"several", [](const Log &log) { return Noted(log, "count", 0, 3); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_CountPets, 0x730aeb)
{
    ComparePoses(ctx, "CountPets", 300, [&](Family &f, Side side) {
        Note("count", side == kOriginal ? Original<U(__thiscall *)(void *)>(ctx, 0x730aeb)(&f) : Access::CountPets(f));
    },
    {{"several", [](const Log &log) { return Noted(log, "count", 0, 3); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_ReserveSpots, 0x730c22)
{
    ComparePoses(ctx, "ReserveSpots", 1500, [&](Family &f, Side side) {
        ScatterSpots(f); // of an earlier picture
        std::vector<unsigned> adults;
        for (unsigned i = 0; i < gW.members; ++i)
            if (IsAdultStage(gW.member[i].stage)) adults.push_back(i);
        const uint32_t couples = gW.Below(uint32_t(adults.size()) / 2 + 1);
        for (uint32_t i = 0; i < couples; ++i)
            Access::AddCouple(f, PersonOf(f, adults[2 * i]), PersonOf(f, adults[2 * i + 1]));
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x730c22)(&f);
        else Access::ReserveSpots(f);
    },
    {{"spots for couples", [](const Log &log) { return Noted(log, "free", 0, 0); }},
     {"a pet at the back", [](const Log &log) { return Noted(log, "free", 1, 9); }},
     {"children", [](const Log &log) { return Noted(log, "free", 0, 2); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_IsSpotFree, 0x730e77)
{
    ComparePoses(ctx, "IsSpotFree", 100, [&](Family &f, Side side) {
        ScatterSpots(f);
        for (uint32_t spot = 0; spot <= 11; ++spot)
            NoteResult(side == kOriginal ? Original<U(__thiscall *)(void *, U)>(ctx, 0x730e77)(&f, spot)
                                         : U(Access::IsSpotFree(f, spot)));
    },
    {{"a free one", [](const Log &log) { return Noted(log, "result", 0, 1); }},
     {"a taken one", [](const Log &log) { return Noted(log, "result", 0, 0); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_TakePetSpot, 0x730f5f)
{
    ComparePoses(ctx, "TakePetSpot", 400, [&](Family &f, Side side) {
        ScatterSpots(f);
        for (int calls = 0; calls < 3; ++calls)
            Note("spot", side == kOriginal ? Original<U(__thiscall *)(void *)>(ctx, 0x730f5f)(&f) : Access::TakePetSpot(f));
    },
    {{"none", [](const Log &log) { return Noted(log, "spot", 0, 0); }},
     {"one of the front", [](const Log &log) { return Noted(log, "spot", 0, 7); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_TakeSpot, 0x730a92)
{
    ComparePoses(ctx, "TakeSpot", 200, [&](Family &f, Side side) {
        ScatterSpots(f);
        for (int calls = 0; calls < 8; ++calls) {
            const uint32_t kind = gW.Below(4);
            Note("spot", side == kOriginal ? Original<U(__thiscall *)(void *, U)>(ctx, 0x730a92)(&f, kind)
                                           : Access::TakeSpot(f, kind));
        }
    },
    {{"none", [](const Log &log) { return Noted(log, "spot", 0, 0); }},
     {"one", [](const Log &log) { return Noted(log, "spot", 0, 7); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AssignSpot, 0x730422)
{
    ComparePoses(ctx, "AssignSpot", 600, [&](Family &f, Side side) {
        ScatterSpots(f);
        ScatterPeople(f, 25);
        for (int calls = 0; calls < 6; ++calls) {
            Person *const person = Somebody(f, 8);
            if (side == kOriginal) Original<void(__thiscall *)(void *, Person *)>(ctx, 0x730422)(&f, person);
            else Access::AssignSpot(f, person);
        }
    },
    {{"a spot", [](const Log &log) { return Noted(log, "person", 5, 1); }},
     {"no spot", [](const Log &log) { return Noted(log, "person", 5, 0); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_AssignCoupleSpots, 0x7303eb)
{
    ComparePoses(ctx, "AssignCoupleSpots", 400, [&](Family &f, Side side) {
        ScatterSpots(f);
        ScatterPeople(f, 25);
        for (int calls = 0; calls < 3; ++calls) {
            Person *const first = Somebody(f, 8), *const second = Somebody(f, 8);
            if (side == kOriginal) Original<void(__thiscall *)(void *, Person *, Person *)>(ctx, 0x7303eb)(&f, first, second);
            else Access::AssignCoupleSpots(f, first, second);
        }
    },
    {{"a spot", [](const Log &log) { return Noted(log, "person", 5, 1); }},
     {"no spot", [](const Log &log) { return Noted(log, "person", 5, 0); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_IsAnyoneAt, 0x730ee3)
{
    ComparePoses(ctx, "IsAnyoneAt", 200, [&](Family &f, Side side) {
        ScatterPeople(f, 80);
        for (uint32_t spot = 0; spot <= 11; ++spot)
            NoteResult(side == kOriginal ? Original<U(__thiscall *)(void *, U)>(ctx, 0x730ee3)(&f, spot)
                                         : U(Access::IsAnyoneAt(f, spot)));
    },
    {{"somebody", [](const Log &log) { return Noted(log, "result", 0, 1); }},
     {"nobody", [](const Log &log) { return Noted(log, "result", 0, 0); }}});
}

// ---- the poses ----

DIFF_TEST(ThumbnailFactoryFamily_AssignSpots, 0x73046e)
{
    ComparePoses(ctx, "AssignSpots", 4000, [&](Family &f, Side side) {
        Access::BuildUnits(f);
        if (gW.Chance(20)) ScatterPeople(f, 15);
        if (gW.Chance(10)) Access::UnitOf(f).clear();
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x73046e)(&f);
        else Access::AssignSpots(f);
    },
    {{"a baby held by two", [](const Log &log) { return Posed(log, "b2a-couple-simB-portraitPose-coupleHoldingBaby_anim"); }},
     {"two babies held by one", [](const Log &log) { return Posed(log, "A2b-portraitPose-holdTwoBabies_anim"); }},
     {"a toddler held", [](const Log &log) { return Posed(log, "p2a-portraitPose-holdInArms_anim"); }},
     {"a couple close together", [](const Log &log) { return Posed(log, "a2a-couple-simA-portraitPose-kissCheek_anim"); }},
     {"somebody unhappy", [](const Log &log) { return Sulked(log); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_HoldBabies, 0x730fed)
{
    ComparePoses(ctx, "HoldBabies", 1500, [&](Family &f, Side side) {
        ScatterPeople(f, 80);
        std::set<Person *> babies;
        for (uint32_t n = gW.Below(6); n && gW.members != 0; --n) babies.insert(Somebody(f, 0));
        Person *const first = Somebody(f, 8), *const second = Somebody(f, 30);
        if (side == kOriginal)
            Original<U(__thiscall *)(void *, Person *, Person *, const void *)>(ctx, 0x730fed)(&f, first, second, &babies);
        else
            Access::HoldBabies(f, first, second, babies);
    },
    {{"one held by two", [](const Log &log) { return Posed(log, "b2a-couple-simB-portraitPose-coupleHoldingBaby_anim"); }},
     {"a right arm", [](const Log &log) { return Posed(log, "A2b-portraitPose-holdRightArm_anim"); }},
     {"two held", [](const Log &log) { return Posed(log, "b2a-portraitPose-holdTwoBabies-right_anim"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_HoldChildren, 0x730b1b)
{
    ComparePoses(ctx, "HoldChildren", 1500, [&](Family &f, Side side) {
        if (gW.members == 0) return;
        ScatterPeople(f, 80);
        // Babies more often than chance has them.
        std::vector<unsigned> babies;
        for (unsigned i = 0; i < gW.members; ++i)
            if (gW.member[i].stage == Family::kBaby) babies.push_back(i);
        const auto little = [&] {
            return babies.empty() || gW.Chance(30) ? Somebody(f, 0) : PersonOf(f, babies[gW.Below(uint32_t(babies.size()))]);
        };
        Person *const holder = Somebody(f, 8), *const first = little(), *const second = gW.Chance(50) ? nullptr : little();
        const bool rightArm = gW.Chance(50);
        if (side == kOriginal)
            Original<void(__stdcall *)(Person *, Person *, Person *, U)>(ctx, 0x730b1b)(holder, first, second, rightArm);
        else
            Access::HoldChildren(f, holder, first, second, rightArm);
    },
    {{"no baby", [](const Log &log) { return Posed(log, "p2a-portraitPose-holdInArms_anim"); }},
     {"two babies", [](const Log &log) { return Posed(log, "b2a-portraitPose-holdTwoBabies-right_anim"); }},
     {"the right arm", [](const Log &log) { return Posed(log, "b2a-portraitPose-holdRightArm_anim"); }},
     {"the left arm", [](const Log &log) { return Posed(log, "b2a-portraitPose-holdLeftArm_anim"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_PoseCouple, 0x72febb)
{
    ComparePoses(ctx, "PoseCouple", 3000, [&](Family &f, Side side) {
        ScatterPeople(f, 90);
        Person *const first = Somebody(f, 5), *const second = Somebody(f, 5);
        if (first && second && first != second && gW.Chance(75)) {
            first->mSpot = 1 + gW.Below(8);
            second->mSpot = first->mSpot + 1;
        }
        if (side == kOriginal) Original<void(__stdcall *)(Person *, Person *)>(ctx, 0x72febb)(first, second);
        else Access::PoseCouple(f, first, second);
    },
    {{"bunny ears", [](const Log &log) { return Posed(log, "a2a-couple-simB-portraitPose-bunnyEars_anim"); }},
     {"a kiss", [](const Log &log) { return Posed(log, "a2a-couple-simB-portraitPose-kissCheek_anim"); }},
     {"side by side", [](const Log &log) { return Posed(log, "a2a-couple-simA-portraitPose-armBehindBack_anim"); }},
     {"both unhappy", [](const Log &log) { return Posed(log, "a2a-couple-simA-portraitPoseDisgruntled-armBehindBack_anim"); }},
     {"one unhappy", [](const Log &log) { return Posed(log, "a-solo-portraitPoseDisgruntled-slot02_anim"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_ClosePose, 0x7308a9)
{
    ComparePoses(ctx, "ClosePose", 1, [&](Family &, Side side) {
        for (uint32_t i = 0; i < 4; ++i) {
            const uint32_t which = i & 1, which2 = i >> 1;
            alignas(cRZString) uint8_t memory[sizeof(cRZString)];
            if (side == kOriginal) Original<void *(__cdecl *)(void *, U, U)>(ctx, 0x7308a9)(memory, which, which2);
            else ::new (memory) cRZString(Access::ClosePose(which, which2));
            auto &pose = *reinterpret_cast<cRZString *>(memory);
            Note("pose", Hash(pose.mString.c_str()));
            pose.~cRZString();
        }
    },
    {{"four poses", [](const Log &log) { return Notes(log, "pose") == 4; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_SidePose, 0x7309cd)
{
    ComparePoses(ctx, "SidePose", 1, [&](Family &, Side side) {
        for (uint32_t i = 0; i < 40; ++i) {
            const uint32_t spot = i / 4, which = i & 1, sad = i >> 1 & 1;
            alignas(cRZString) uint8_t memory[sizeof(cRZString)];
            if (side == kOriginal) Original<void *(__cdecl *)(void *, U, U, U)>(ctx, 0x7309cd)(memory, spot, which, sad);
            else ::new (memory) cRZString(Access::SidePose(spot, which, sad != 0));
            auto &pose = *reinterpret_cast<cRZString *>(memory);
            Note("pose", Hash(pose.mString.c_str()));
            pose.~cRZString();
        }
    },
    {{"every spot", [](const Log &log) { return Notes(log, "pose") == 40; }}});
}

DIFF_TEST(ThumbnailFactoryFamily_CheckCouple, 0x72fa59)
{
    ComparePoses(ctx, "CheckCouple", 1000, [&](Family &f, Side side) {
        ScatterPeople(f, 50);
        Person *const first = Somebody(f, 5), *const second = Somebody(f, 5);
        Person stranger;
        Person *const one = gW.Chance(5) ? &stranger : first, *const other = gW.Chance(5) ? &stranger : second;
        if (side == kOriginal) Original<void(__stdcall *)(Person *, Person *)>(ctx, 0x72fa59)(one, other);
        else Access::CheckCouple(f, one, other);
        Note("stranger", stranger.mDisgruntled);
    },
    {{"an opinion", [](const Log &log) { return Called(log, kOpinion, 16); }},
     {"somebody unhappy", [](const Log &log) { return Sulked(log); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_CheckParents, 0x72fb47)
{
    ComparePoses(ctx, "CheckParents", 1500, [&](Family &f, Side side) {
        Person *const person = Somebody(f, 3);
        if (person) person->mDisgruntled = gW.Chance(15);
        if (side == kOriginal) Original<void(__thiscall *)(void *, Person *)>(ctx, 0x72fb47)(&f, person);
        else Access::CheckParents(f, person);
    },
    {{"an opinion", [](const Log &log) { return Called(log, kOpinion, 9); }},
     {"somebody unhappy", [](const Log &log) { return Sulked(log); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_ChoosePose, 0x7300d0)
{
    ComparePoses(ctx, "ChoosePose", 4000, [&](Family &f, Side side) {
        for (int calls = 0; calls < 3; ++calls) {
            Person *const person = Somebody(f, 3);
            if (person) {
                person->mSpot = gW.Chance(90) ? 1 + gW.Below(10) : gW.Of({0u, 11u, 12u});
                person->mPose = gW.Chance(90) ? "" : "a pose";
                person->mDisgruntled = gW.Chance(10);
            }
            if (gW.members != 0 && gW.Chance(2)) gW.member[0].stage = 15, AnswerNeighbor(gW.member[0]); // no such stage: no letter
            if (side == kOriginal) Original<void(__thiscall *)(void *, Person *)>(ctx, 0x7300d0)(&f, person);
            else Access::ChoosePose(f, person);
        }
    },
    {{"a child's first", [](const Log &log) { return Posed(log, "c-solo-portraitPose-handsOnHead_anim"); }},
     {"a child's second", [](const Log &log) { return Posed(log, "c-solo-portraitPose-handsInAir_anim"); }},
     {"a teen's first", [](const Log &log) { return Posed(log, "t-solo-portraitPose-pointFront_anim"); }},
     {"a teen's second", [](const Log &log) { return Posed(log, "t-solo-portraitPose-armsCrossedCool_anim"); }},
     {"an unhappy teen", [](const Log &log) { return Posed(log, "t-solo-portraitPoseDisgruntled-slot01_anim"); }},
     {"a cat", [](const Log &log) { return Posed(log, "f-solo-portraitPose-slot07_anim"); }},
     {"a woman", [](const Log &log) { return Posed(log, "a-solo-female-portraitPose-slot01_anim"); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_PlacePerson, 0x73116e)
{
    ComparePoses(ctx, "PlacePerson", 1500, [&](Family &f, Side side) {
        if (gW.members == 0) return;
        ScatterPeople(f, 85);
        Person *const person = Somebody(f, 0);
        if (gW.Chance(70)) person->mPose = "a2a-solo-pose_anim";
        if (gW.Chance(5)) person->mQueue.Assign(nullptr);
        if (gW.Chance(5)) Access::AnimManager(f).Assign(nullptr);
        if (side == kOriginal) Original<void(__thiscall *)(void *, Person *)>(ctx, 0x73116e)(&f, person);
        else Access::PlacePerson(f, person);
    },
    {{"posed", [](const Log &log) { return Notes(log, "AttachAnimation") != 0; }},
     {"taken out", [](const Log &log) { return Called(log, kNode, 46); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_ChooseCamera, 0x730948)
{
    ComparePoses(ctx, "ChooseCamera", 2000, [&](Family &f, Side side) {
        ScatterPeople(f, 60);
        const char *const camera = side == kOriginal ? Original<const char *(__thiscall *)(void *)>(ctx, 0x730948)(&f)
                                                     : Access::ChooseCamera(f);
        Note("camera", Hash(camera));
    },
    {{"A", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_A")); }},
     {"B", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_B")); }},
     {"C", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_C")); }},
     {"D", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_D")); }},
     {"E", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_E")); }},
     {"F", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_F")); }},
     {"G", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_G")); }},
     {"H", [](const Log &log) { return Noted(log, "camera", 0, Hash("camera_thumbnail_casNeighborhoodPose_H")); }}});
}

DIFF_TEST(ThumbnailFactoryFamily_PoseEveryone, 0x730f07)
{
    ComparePoses(ctx, "PoseEveryone", 2500, [&](Family &f, Side side) {
        if (gW.Chance(4)) Access::Backdrop(f).Assign(nullptr);
        if (side == kOriginal) Original<void(__thiscall *)(void *)>(ctx, 0x730f07)(&f);
        else Access::PoseEveryone(f);
    },
    {{"a picture", [](const Log &log) { return Called(log, kSelf, 24); }},
     {"four posed", [](const Log &log) { return Notes(log, "AttachAnimation") >= 4; }}});
}
