#pragma once
// What the tests of src/ui/cTSUIThumbnailFactoryFamily.h share (ui_thumbnail_factory_family.cpp: its life, the scene and
// the messages; ui_thumbnail_factory_family_poses.cpp: who belongs together, stands where, and how).
// fakes: cITSNeighbor, cITSFamilyRelationshipArray, cITSFamilyRelationship, cITSUIBridge, cITSUIBridgeRelationshipInfo
//
// A factory is built on raw memory by its side's constructor, and its functions run on it: the original's by RVA, ours by
// the access struct. The outside is recording fakes (tests/drawfx_core.h) that answer from a script seeded with the case;
// a byte or 16-bit answer has junk above it. The getters without side effects are left out of the logs (kQuiet): how often
// they are asked is not compared, only what comes of the answers.
//
// The people are in map nodes of the test's own (Household::node), which move from the one side's factory to the other's.
// So a person is at the same address on both sides, and a unit's sets, which are sorted by address, are in the same order.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSNeighbor.h"
#include "ui/cTSUIThumbnailFactoryFamily.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <span>
#include <string>
#include <vector>

struct cTSUIThumbnailFactoryFamilyTestAccess {
    using Family = cTSUIThumbnailFactoryFamily;
    using Person = Family::cPerson;
    using Unit = Family::cFamilyUnit;
    using People = Family::PersonMap;

    static auto &Backdrop(Family &f) { return f.mBackdrop; }
    static auto &MessageIds(Family &f) { return f.mMessageIds; }
    static auto &PeopleOf(Family &f) { return f.mPeople; }
    static auto &ByAge(Family &f) { return f.mByAge; }
    static auto &Couples(Family &f) { return f.mCouples; }
    static auto &Units(Family &f) { return f.mUnits; }
    static auto &UnitOf(Family &f) { return f.mUnitOf; }
    static auto &FreeSpots(Family &f) { return f.mFreeSpots; }
    static auto &Text(Family &f) { return f.mUnidentified190; }
    static auto &Transform(Family &f) { return f.mTransform; }
    static auto &Scene(Family &f) { return f.mScene; }
    static auto &Model(Family &f) { return f.mModel; }
    static auto &AnimManager(Family &f) { return f.mAnimManager; }
    static auto &Context(Family &f) { return f.mContext; }
    static int32_t &Width(Family &f) { return f.mDefaultWidth; }
    static int32_t &Height(Family &f) { return f.mDefaultHeight; }

    static void Clear(Family &f) { f.Clear(); }
    static bool AddPerson(Family &f, cITSNeighbor *neighbor) { return f.AddPerson(neighbor); }
    static void BuildUnits(Family &f) { f.BuildUnits(); }
    static void AddUnits(Family &f, int32_t age) { f.AddUnits(age); }
    static void AddUnit(Family &f, uint16_t id) { f.AddUnit(id); }
    static Unit *NewUnit(Family &f) { return f.NewUnit(); }
    static bool AddToUnit(Family &f, Person *person, Unit *unit) { return f.AddToUnit(person, unit); }
    static void FindCouples(Family &f) { f.FindCouples(); }
    static void AddCouple(Family &f, Person *first, Person *second) { f.AddCouple(first, second); }
    static uint32_t CountAdults(Family &f) { return f.CountAdults(); }
    static uint32_t CountChildren(Family &f) { return f.CountChildren(); }
    static uint32_t CountPets(Family &f) { return f.CountPets(); }
    static void ReserveSpots(Family &f) { f.ReserveSpots(); }
    static bool IsSpotFree(Family &f, uint32_t spot) { return f.IsSpotFree(spot); }
    static uint32_t TakePetSpot(Family &f) { return f.TakePetSpot(); }
    static uint32_t TakeSpot(Family &f, uint32_t kind) { return f.TakeSpot(static_cast<Family::SpotKind>(kind)); }
    static void AssignSpot(Family &f, Person *person) { f.AssignSpot(person); }
    static void AssignCoupleSpots(Family &f, Person *first, Person *second) { f.AssignCoupleSpots(first, second); }
    static bool IsAnyoneAt(Family &f, uint32_t spot) { return f.IsAnyoneAt(spot); }
    static void PoseEveryone(Family &f) { f.PoseEveryone(); }
    static void AssignSpots(Family &f) { f.AssignSpots(); }
    static void HoldBabies(Family &f, Person *first, Person *second, const std::set<Person *> &babies)
    {
        f.HoldBabies(first, second, babies);
    }
    static void HoldChildren(Family &f, Person *holder, Person *first, Person *second, bool rightArm)
    {
        f.HoldChildren(holder, first, second, rightArm);
    }
    static void PoseCouple(Family &f, Person *first, Person *second) { f.PoseCouple(first, second); }
    static cRZString ClosePose(uint32_t which, uint32_t side) { return Family::ClosePose(which, side); }
    static cRZString SidePose(uint32_t firstSpot, uint32_t side, bool disgruntled)
    {
        return Family::SidePose(firstSpot, side, disgruntled);
    }
    static void CheckCouple(Family &f, Person *first, Person *second) { f.CheckCouple(first, second); }
    static void CheckParents(Family &f, Person *person) { f.CheckParents(person); }
    static void ChoosePose(Family &f, Person *person) { f.ChoosePose(person); }
    static void PlacePerson(Family &f, Person *person) { f.PlacePerson(person); }
    static const char *ChooseCamera(Family &f) { return f.ChooseCamera(); }

    static auto AddPersonMember() { return &Family::AddPerson; }
    static auto PoseEveryoneMember() { return &Family::PoseEveryone; }
};

namespace familyfx {

using Access = cTSUIThumbnailFactoryFamilyTestAccess;
using Family = Access::Family;
using Person = Access::Person;
using Unit = Access::Unit;
using People = Access::People;
using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cITransformNode;
using U = uint32_t;

// ---- the fakes' interfaces ----

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
};
constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<Used> used, bool unknown)
{
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    if (unknown) {
        out[0] = Slot{2, Ret::Int, true, "QueryInterface", "ua"};
        out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
        out[2] = Slot{0, Ret::Int, true, "Release", ""};
    }
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), Ret::Int, true, u.name, u.kinds};
    return out;
}
#define FAMILY_IFACE_OF(id, count, unknown, ...)                                                                     \
    inline constexpr auto id##Slots = Slots<count>({__VA_ARGS__}, unknown);                                          \
    inline constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}
#define FAMILY_IFACE(id, count, ...) FAMILY_IFACE_OF(id, count, true, __VA_ARGS__)
// An interface whose cIGZUnknown is a virtual base: its first slots are its own.
#define FAMILY_VB_IFACE(id, count, ...) FAMILY_IFACE_OF(id, count, false, __VA_ARGS__)

FAMILY_IFACE(kPlain, 3, {0, "QueryInterface", "ua"});
FAMILY_IFACE(kNode, 95, {22, "AddExtension", "a"}, {34, "GetParent", ""}, {44, "MakeIterator44", "aua"},
             {45, "AddChild", "a"}, {46, "RemoveChild", "a"}, {53, "GetLocalTransform", "a"},
             {54, "GetWorldTransform", "a"}, {64, "SetTranslation", "F3"}, {65, "SetRotation", "F4"},
             {81, "SetLayerTag", "u"}, {91, "SetLightFlag", "b"}, {94, "AddShape", "a"});
// The neighbour. Its getters answer 8, 16 or 32 bits.
FAMILY_IFACE(kNeighbor, 54, {8, "GetId", ""}, {10, "GetPersonData", ""}, {15, "GetPersonDataId", ""},
             {16, "GetAttribute", "u"}, {22, "IsHuman", ""}, {23, "IsPet", ""}, {26, "IsBaby", ""}, {33, "GetLifeStage", ""});
FAMILY_IFACE(kGlobals, 59, {9, "GetFamilyManager", ""}, {10, "GetNeighborManager", ""}, {15, "GetUIBridge", ""},
             {23, "GetGameStateController", ""}, {29, "GetUnidentified84", ""});
FAMILY_IFACE(kTree, 18, {7, "GetRelationship", "b"}); // 16 bits: the handler notes them
FAMILY_IFACE(kTies, 15, {3, "GetTie", "ua"}, {5, "GetChildren", "a"}, {6, "GetSiblings", "a"});
FAMILY_IFACE(kBridge, 14, {13, "GetRelationshipInfo", "aaua"});
FAMILY_IFACE(kOpinion, 17, {9, "GetDailyScore", ""}, {16, "IsInLove", ""});
FAMILY_IFACE(kSystem, 104, {26, "FindAnimation", "sab"}, {49, "GetLightingManager", ""}, {50, "GetShadowManager", ""});
FAMILY_IFACE(kSelf, 35, {19, "SetModel", "aa"}, {24, "LoadViewer", "ass"}, {26, "SetUpAnimation", ""},
             {28, "UpdateAnimation", ""});
FAMILY_VB_IFACE(kQueue, 85, {17, "AddHandler", "a"}, {30, "SetSkipFlag", "u"}, {35, "RefreshNodes", ""},
                {40, "CollectIKTargets", "b"});
FAMILY_VB_IFACE(kAnimManager, 19, {6, "AddQueue", "a"});
FAMILY_VB_IFACE(kAnimation, 49, {48, "RecordField8Bits8To11", ""});
FAMILY_VB_IFACE(kHeldOnly, 1, {0, "none", ""});

// Getters: their calls are not compared.
struct QuietSlot {
    const Iface *iface;
    unsigned slot;
};
inline constexpr QuietSlot kQuiet[] = {
    {&kNeighbor, 8},  {&kNeighbor, 10}, {&kNeighbor, 15}, {&kNeighbor, 16}, {&kNeighbor, 22}, {&kNeighbor, 23},
    {&kNeighbor, 26}, {&kNeighbor, 33}, {&kGlobals, 9},   {&kGlobals, 10},  {&kGlobals, 15},  {&kGlobals, 23},
    {&kGlobals, 29},
};
inline void DropQuietCalls(std::span<const QuietSlot> quietSlots = kQuiet)
{
    std::vector<drawfx::Call> &calls = drawfx::gLog;
    std::erase_if(calls, [quietSlots](const drawfx::Call &call) {
        for (const QuietSlot &quiet : quietSlots)
            if (call.iface == quiet.iface && call.slot == quiet.slot) return true;
        return false;
    });
}

// ---- the world ----

inline constexpr uint32_t kStateServiceCell = 0x10cc458, kGlobalsCell = 0x10cc288;

// An object with a table of its own whose cIGZUnknown is its first virtual base: a fake for each table.
struct VirtualBaseFake {
    static constexpr int32_t kBases[2] = {-4, 4}; // from the base table pointer
    Fake face, unknown;
    struct {
        const void *table;
        const int32_t *bases;
        const void *unknownTable;
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        unknown.Reset<kPlain>(id + 1);
        object.bases = kBases;
        face.Embed(&object.table);
        unknown.Embed(&object.unknownTable);
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
    template <class T> T *As() { return reinterpret_cast<T *>(&object); }
};

template <class T> T *To(Fake *fake) { return reinterpret_cast<T *>(fake); }
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }

inline uint32_t Hash(const char *text)
{
    if (text == nullptr) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h | 1;
}

// The members of a household, as the script made them up: at most eight sims and six pets.
constexpr unsigned kMaxMembers = 14;
constexpr unsigned kAbsent = 0xffff; // not in the picture
struct Member {
    uint16_t id;
    int32_t stage;
    uint16_t age, gender, body;
    uint32_t dataId;
    unsigned spouse, mother, father; // members, or kAbsent
    bool hasTies;                    // false: the family tree does not know the sim
    std::vector<uint16_t> children, siblings;

    Fake neighbor, ties, opinion, transform, model;
    VirtualBaseFake queue;
    People::node_type node; // the person, while it is in no factory
};

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    unsigned members;
    Member member[kMaxMembers];
    Fake self, globals, tree, bridge, state, backdrop, spot[10], parent;
    VirtualBaseFake animManager, animation, instance;
    float placement[11][7]; // the spots', then where a person's node is
    alignas(8) uint8_t object[sizeof(Family)];
    void *primary[35], *face[10], *message[4];

    Family &Factory() { return *reinterpret_cast<Family *>(object); }
    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list)[N]) { return list[args() % N]; }
    template <class T> T Of(std::initializer_list<T> list) { return list.begin()[args() % list.size()]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    // A byte answer with junk above it.
    uint32_t Truth(uint32_t percent) { return Byte(script() % 100 < percent, script()); }
    static uint32_t Byte(bool answer, uint32_t junk) { return uint32_t(answer) | (junk % 3) << 8 | (junk % 5) << 21; }
};
inline World gW;

inline void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    At<void *>(out) = &fake;
}
inline void Give(uint32_t out, VirtualBaseFake &fake)
{
    ++fake.unknown.refs;
    At<void *>(out) = &fake.object;
}
template <class F> uint32_t GiveIf(uint32_t percent, uint32_t out, F &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if ((answer & 0xff) != 0) Give(out, fake);
    return answer;
}

inline Member *FindMember(uint32_t id)
{
    for (unsigned i = 0; i < gW.members; ++i)
        if (gW.member[i].id == uint16_t(id)) return &gW.member[i];
    return nullptr;
}
inline unsigned IndexOf(const Member &member) { return unsigned(&member - gW.member); }

// Who is in the household. The ages of the stages are the game's; those of adults and elders also the limits.
inline void MakeHousehold(unsigned sims, unsigned pets)
{
    constexpr uint16_t kFirstId = 0x7ffa; // some ids are negative as a short
    gW.members = sims + pets;
    for (unsigned i = 0; i < gW.members; ++i) {
        Member &m = gW.member[i];
        m.id = uint16_t(kFirstId + 3 * i);
        m.gender = uint16_t(gW.Below(2));
        m.body = uint16_t(gW.args());
        m.dataId = gW.Chance(15) ? 0xffffffffu - gW.Below(12) : uint32_t(gW.args());
        m.spouse = m.mother = m.father = kAbsent;
        m.hasTies = gW.Chance(92);
        m.children.clear();
        m.siblings.clear();
        if (i >= sims) {
            m.stage = Family::kLargeDog + int32_t(gW.Below(8));
            m.age = uint16_t(gW.Of({3, 27, 54}));
            continue;
        }
        const uint32_t roll = i == 0 ? gW.Below(70) : gW.Below(100);
        if (roll < 35)
            m.stage = gW.Chance(12) ? Family::kYoungAdult : Family::kAdult, m.age = uint16_t(gW.Of({19, 20, 27, 27, 50}));
        else if (roll < 45) m.stage = Family::kElder, m.age = uint16_t(gW.Of({51, 54, 90}));
        else if (roll < 58) m.stage = Family::kTeen, m.age = uint16_t(gW.Of({16, 16, 18}));
        else if (roll < 70) m.stage = Family::kChild, m.age = uint16_t(gW.Of({3, 14, 15}));
        else if (roll < 83) m.stage = Family::kToddler, m.age = 2;
        else m.stage = Family::kBaby, m.age = 1;
    }
}

// The family tree of the household: spouses are each other's and nobody else's.
inline void MakeTies(unsigned sims)
{
    const auto isGrown = [](const Member &m) {
        return m.stage == Family::kAdult || m.stage == Family::kYoungAdult || m.stage == Family::kElder;
    };
    for (unsigned i = 0; i < sims; ++i) {
        Member &m = gW.member[i];
        if (!isGrown(m) || m.spouse != kAbsent || !gW.Chance(75)) continue;
        for (unsigned k = i + 1; k < sims; ++k) {
            Member &other = gW.member[k];
            if (!isGrown(other) || other.spouse != kAbsent) continue;
            m.spouse = k;
            other.spouse = i;
            break;
        }
    }
    // A married teen of an adult's age is in no unit yet when the couples get theirs.
    for (unsigned i = 0; i < sims; ++i)
        if (gW.member[i].spouse != kAbsent && gW.Chance(5)) gW.member[i].stage = Family::kTeen;
    for (unsigned i = 0; i < sims; ++i) {
        Member &m = gW.member[i];
        if (isGrown(m) && !gW.Chance(20)) continue;
        for (unsigned *const parent : {&m.mother, &m.father}) {
            const unsigned who = gW.Below(sims);
            if (who == i || !isGrown(gW.member[who]) || who == m.mother || !gW.Chance(85)) continue;
            *parent = who;
            gW.member[who].children.push_back(m.id);
        }
        for (unsigned k = 0; k < i; ++k) {
            Member &other = gW.member[k];
            if ((m.mother == kAbsent || other.mother != m.mother) && !gW.Chance(8)) continue;
            m.siblings.push_back(other.id);
            other.siblings.push_back(m.id);
        }
        if (gW.Chance(15)) m.siblings.push_back(uint16_t(0x1111)); // somebody who lives elsewhere
        if (gW.Chance(15)) m.children.push_back(uint16_t(0x2222));
    }
}

inline void AnswerTies(Fake &ties)
{
    ties.On(3, [](Fake &self, const uint32_t *a) {
        const Member &m = gW.member[self.value[0]];
        const unsigned who = a[0] == kFamilyTieMother   ? m.mother
                             : a[0] == kFamilyTieFather ? m.father
                             : a[0] == kFamilyTieSpouse ? m.spouse
                                                        : (Note("unexpected tie", a[0]), kAbsent);
        if (who == kAbsent) {
            if (self.value[1] % 3 != 0) return World::Byte(false, self.value[1]);
            At<uint16_t>(a[1]) = 0x3333; // somebody who lives elsewhere
            return World::Byte(true, self.value[1]);
        }
        At<uint16_t>(a[1]) = gW.member[who].id;
        return World::Byte(true, self.value[1]);
    });
    const auto list = [](const std::vector<uint16_t> &ids, uint32_t out, uint32_t junk) {
        for (const uint16_t id : ids) At<SimIdVector>(out).push_back(id);
        return World::Byte(!ids.empty(), junk);
    };
    static const auto kList = list;
    ties.On(5, [](Fake &self, const uint32_t *a) { return kList(gW.member[self.value[0]].children, a[0], self.value[1]); });
    ties.On(6, [](Fake &self, const uint32_t *a) { return kList(gW.member[self.value[0]].siblings, a[0], self.value[1]); });
}

inline void AnswerNeighbor(Member &m)
{
    Fake &n = m.neighbor;
    const auto junk = [] { return uint32_t(gW.args()) << 16; };
    const int32_t stage = m.stage;
    const bool pet = stage >= Family::kLargeDog && stage <= Family::kKitten;
    n.value[0] = IndexOf(m);
    n.Returns(8, junk() | m.id);
    n.Returns(15, m.dataId);
    n.Returns(22, World::Byte(!pet, gW.args()));
    n.Returns(23, World::Byte(pet, gW.args()));
    n.Returns(26, World::Byte(stage == Family::kBaby, gW.args()));
    n.Returns(33, junk() | uint32_t(stage));
    n.value[1] = junk();
    n.On(16, [](Fake &self, const uint32_t *a) {
        const Member &who = gW.member[self.value[0]];
        switch (a[0]) {
        case 0x3a: return self.value[1] | who.age;
        case 0x41: return self.value[1] | who.gender;
        case 0x51: return self.value[1] | who.body;
        default: return Note("unexpected attribute", a[0]), 0u;
        }
    });
}

inline void AnswerTransforms(Member &m)
{
    m.transform.On(53, [](Fake &, const uint32_t *a) {
        std::memcpy(&At<float>(a[0]), gW.placement[10], sizeof(gW.placement[0]));
        return a[0];
    });
    m.transform.Returns(34, &gW.parent);
}

inline void BuildMembers()
{
    for (unsigned i = 0; i < gW.members; ++i) {
        Member &m = gW.member[i];
        const uint32_t id = 0x400 + 0x10 * i;
        m.neighbor.Reset<kNeighbor>(id);
        m.ties.Reset<kTies>(id + 1);
        m.ties.value[0] = i;
        m.ties.value[1] = gW.args();
        m.opinion.Reset<kOpinion>(id + 2);
        m.opinion.On(9, [](Fake &, const uint32_t *) {
            static const int32_t scores[] = {-100, -1, 0, 1, 1, 40, 60, 100};
            return uint32_t(scores[gW.script() % 8]);
        });
        m.opinion.On(16, [](Fake &, const uint32_t *) { return gW.Truth(65); });
        m.transform.Reset<kNode>(id + 3);
        m.model.Reset<kNode>(id + 4);
        m.queue.Reset<kQueue>(id + 5);
        AnswerNeighbor(m);
        AnswerTies(m.ties);
        AnswerTransforms(m);
    }
}

// The globals with the tree and the bridge, the backdrop's spots, the animations.
inline void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    drawfx::AddRange(gW.object, sizeof(gW.object), 0x71000000);
    for (auto &words : gW.placement)
        for (float &w : words) w = float(int32_t(gW.args() % 20001) - 10000) / 1000.0f;

    gW.globals.Reset<kGlobals>(200);
    gW.globals.Returns(15, &gW.bridge);
    gW.globals.Returns(29, &gW.tree);
    gW.tree.Reset<kTree>(201);
    gW.tree.On(7, [](Fake &, const uint32_t *a) {
        Note("the ties of", a[0] & 0xffff);
        Member *const m = FindMember(a[0]);
        return m != nullptr && m->hasTies ? shape::P(&m->ties) : 0u;
    });
    gW.bridge.Reset<kBridge>(202);
    gW.bridge.On(13, [](Fake &, const uint32_t *a) {
        for (unsigned i = 0; i < gW.members; ++i)
            if (a[0] == shape::P(&gW.member[i].neighbor)) return GiveIf(92, a[3], gW.member[i].opinion);
        return 0u;
    });
    gW.state.Reset<kSystem>(203);
    gW.state.On(26, [](Fake &, const uint32_t *a) { return GiveIf(90, a[1], gW.animation); });
    gW.backdrop.Reset<kNode>(204);
    gW.parent.Reset<kNode>(205);
    for (unsigned i = 0; i < 10; ++i) {
        gW.spot[i].Reset<kNode>(210 + i);
        gW.spot[i].value[0] = i;
        gW.spot[i].On(54, [](Fake &self, const uint32_t *a) {
            std::memcpy(&At<float>(a[0]), gW.placement[self.value[0]], sizeof(gW.placement[0]));
            return a[0];
        });
    }
    gW.animManager.Reset<kAnimManager>(220);
    gW.animation.Reset<kAnimation>(222);
    gW.animation.face.Returns(48, gW.Below(16));
    gW.instance.Reset<kHeldOnly>(224);
    gW.members = 0;
}

// ---- stand-ins (each verified by its own tests) ----

inline void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Note("FindNodeByName", {Hash(name), Ptr(node), uint32_t(skipFlag)});
    for (unsigned i = 0; i < 10; ++i)
        if (("simMark_" + std::to_string(i + 1)) == name) return gW.script() % 100 < 95 ? &gW.spot[i] : nullptr;
    return nullptr;
}
inline U __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now,
                             int32_t start, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *blend,
                             uint32_t a13, uint32_t a14, uint32_t a15, uint32_t a16, const uint32_t *a17, void *a18, void *a19,
                             uint32_t a20, uint32_t a21)
{
    Note("AttachAnimation", {Ptr(target), Ptr(scene), Ptr(placement), Ptr(animation), uint32_t(now), uint32_t(start), a7, a8,
                             a9, a10, a11, Ptr(blend), a13, a14, a15, a16, Ptr(a18), Ptr(a19), a20, a21, *out == nullptr});
    Note("placement", {a17[0], a17[1], a17[2], a17[3], a17[4], a17[5], a17[6]});
    return GiveIf(80, shape::P(out), gW.instance);
}

// The game's heap is ours, so either side's containers can be freed by the other.
inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct CommonStands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn find{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
};

// ---- the factory ----

enum Side { kOriginal, kOurs };

template <class Fn> Fn Original(difftest::Context &ctx, uint32_t rva) { return ctx.Original<Fn>(rva); }

inline void Construct(difftest::Context &ctx, void *memory, Side side)
{
    std::memset(memory, 0x5e, sizeof(Family));
    void *made = memory;
    if (side == kOriginal) made = Original<void *(__thiscall *)(void *)>(ctx, 0x72f046)(memory);
    else made = ::new (memory) Family;
    Note("constructed", made == memory);
}

// Copies of the object's tables, with the fake self in the primary table's slots `patched`.
inline void UseTables(void *memory, std::initializer_list<unsigned> patched)
{
    auto *const words = static_cast<void **>(memory);
    std::memcpy(gW.primary, words[0], sizeof(gW.primary));
    std::memcpy(gW.face, words[4], sizeof(gW.face));
    std::memcpy(gW.message, words[28], sizeof(gW.message));
    gW.self.Reset<kSelf>(250);
    for (const unsigned slot : {24u, 26u, 28u}) gW.self.On(slot, [](Fake &, const uint32_t *) { return gW.Truth(80); });
    gW.self.Embed(memory);
    for (const unsigned slot : patched) gW.primary[slot] = gW.self.etable[slot];
    words[0] = gW.primary;
    words[4] = gW.face;
    words[28] = gW.message;
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

inline void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}
inline void NoteResult(uint32_t result) { Note("result", result & 0xff); }

// A person by the member it is.
inline uint32_t Who(const Person *person)
{
    if (person == nullptr) return 0;
    return person->mNeighbor ? reinterpret_cast<const Fake *>(person->mNeighbor.Get())->id : 0xbad;
}
inline void NotePerson(const Person &p)
{
    Note("person", {Who(&p), Ptr(p.mTransform.Get()), Ptr(p.mModel.Get()), Ptr(p.mQueue.Get()), uint32_t(p.mInUnit), p.mSpot,
                    Hash(p.mPose.mString.c_str()), uint32_t(p.mDisgruntled)});
}

inline uint32_t UnitIndex(Family &f, const Unit *unit)
{
    uint32_t i = 1;
    for (const Unit &u : Access::Units(f)) {
        if (&u == unit) return i;
        ++i;
    }
    return unit == nullptr ? 0 : 0xbad;
}

// Everything the factory knows about the people.
inline void NoteFactory(Family &f)
{
    for (const auto &[id, person] : Access::PeopleOf(f)) {
        Note("key", id);
        NotePerson(person);
    }
    for (unsigned age = 0; age < Family::kLifeStageCount; ++age)
        for (const Person *p : Access::ByAge(f)[age]) Note("by age", {age, Who(p)});
    for (const auto &[first, second] : Access::Couples(f)) Note("couple", {Who(first), Who(second)});
    for (const Unit &unit : Access::Units(f)) {
        Note("unit", {Who(unit.mParents[0]), Who(unit.mParents[1])});
        if (unit.mParents[0] && unit.mParents[1]) Note("both parents", 1u);
        for (unsigned age = 0; age < Family::kLifeStageCount; ++age)
            for (const Person *p : unit.mByAge[age]) Note("in unit", {age, Who(p)});
    }
    for (const auto &[id, unit] : Access::UnitOf(f)) Note("unit of", {id, UnitIndex(f, unit)});
    for (unsigned kind = 0; kind < 4; ++kind)
        for (const uint32_t spot : Access::FreeSpots(f)[kind]) Note("free", {kind, spot});
}

// ---- the people ----

// Puts the household into the factory, as AddPerson does.
inline void EnterHousehold(Family &f)
{
    static People maker;
    for (unsigned i = 0; i < gW.members; ++i) {
        Member &m = gW.member[i];
        if (!m.node) {
            maker[0];
            m.node = maker.extract(uint16_t(0));
        }
        m.node.key() = m.id;
        m.node.mapped() = Person(To<cITSNeighbor>(&m.neighbor), To<cITransformNode>(&m.transform),
                                 To<cICompositionTreeNode>(&m.model), m.queue.As<nGZSceneDBAnim::cIChoreoQueue>());
        Person *const person = &m.node.mapped();
        Access::PeopleOf(f).insert(std::move(m.node));
        Access::ByAge(f)[m.stage == Family::kYoungAdult ? 0 : m.stage].push_back(person);
    }
}
inline Person *PersonOf(Family &f, unsigned member) { return &Access::PeopleOf(f).find(gW.member[member].id)->second; }

// Takes them out again: the nodes are the test's.
inline void LeaveHousehold(Family &f)
{
    for (unsigned i = 0; i < gW.members; ++i) {
        Member &m = gW.member[i];
        m.node = Access::PeopleOf(f).extract(m.id);
        m.node.mapped() = Person();
    }
}

// ---- the comparison ----

using drawfx::Log;
inline size_t Notes(const Log &log, const char *note)
{
    return size_t(std::count_if(log.begin(), log.end(),
                                [note](const drawfx::Call &c) { return !c.iface && !std::strcmp(c.note, note); }));
}
// Whether a note of the name has `value` as its word `index`.
inline bool Noted(const Log &log, const char *note, size_t index, uint32_t value)
{
    return std::any_of(log.begin(), log.end(), [=](const drawfx::Call &c) {
        return !c.iface && !std::strcmp(c.note, note) && index < c.words.size() && c.words[index] == value;
    });
}
inline bool Called(const Log &log, const Iface &iface, unsigned slot)
{
    return std::any_of(log.begin(), log.end(), [&](const drawfx::Call &c) { return c.iface == &iface && c.slot == slot; });
}
inline bool Posed(const Log &log, const char *pose) { return Noted(log, "person", 6, Hash(pose)); }
inline bool Sulked(const Log &log) { return Noted(log, "person", 7, 1); }

// Something a test is for, looked for in the original's log: it must have happened with some seed.
struct Scenario {
    const char *label;
    bool (*happened)(const Log &original);
};

// Runs `side(which, seed)` for the original and for ours; the logs must be the same.
template <class OneSide>
void CompareSeeds(difftest::Context &ctx, const char *name, uint32_t seeds, OneSide side, std::initializer_list<Scenario> scenarios)
{
    std::vector<uint32_t> times(scenarios.size());
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        const auto original = side(kOriginal, seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        const auto ours = side(kOurs, seed);
        if (!drawfx::Same(ctx, original.first, ours.first, name, seed, ours.second)) return;
        for (size_t i = 0; i < times.size(); ++i) times[i] += scenarios.begin()[i].happened(original.first);
    }
    for (size_t i = 0; i < times.size(); ++i) fuzz::RequireOccurred(ctx, scenarios.begin()[i].label, times[i]);
}

} // namespace familyfx
