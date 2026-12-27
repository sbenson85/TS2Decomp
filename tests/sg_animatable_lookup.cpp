// Differential tests of nTSSG::cAnimatable's animation lookups (lane 261127f; src/sg/AnimatableAnimLookup.cpp) on the
// shared fixture tests/sg_animatable_fx.h. Each is one of the object's own primary slots, called with `this` the block
// (no thunk), the original's body against ours patched over it:
//
//   SG_AnimatableLookup_AnimTableFor           0x26e5d0  primary 40
//   SG_AnimatableLookup_LookUpSimAnimation     0x26fea0  primary 41
//   SG_AnimatableLookup_LookUpTableAnimation   0x2702f0  primary 42
//   SG_AnimatableLookup_LookUpPersonAnimation  0x26ec50  primary 43 (slots 40 and 42 stood in on the object's table)
//
// Slot 40 calls AnimPrefixFor / AnimPrefixToFor (0x270660 / 0x270750, ours, verified) unstood: each side runs its own.
// Its person and target are fake cITSPerson faces from cTSPerson's table: GetPersonData (slot 10, 0x51aa40, two words)
// answers a drawn species and age with garbage above the 16 bits both read; IsHuman, IsTeen, IsElderHuman and IsPet
// (38, 42, 45, 46: 0x51c090, 0x51c190, 0x51c010, 0x51bf20, no arguments) drawn bools with high garbage, independent
// of the species (a superset of what cTSPerson answers); its objects 132 / 133 (0x518d80 / 0x518da0) the holder fakes,
// 133 null or not. The holder (class not established) answers the site from slot 63; the site's QueryInterface
// (cIGZUnknown) writes the target, counts it and answers a true with high garbage.
//
// The name and prefix are recording strings (tests/rz_recording_string.h) on both sides; their log and final texts are
// compared. The bodies' own local strings are each side's.
//
// Stood in on both sides: cTSString's loading constructor 0x1d0df0 (ours, verified; consumers: both bodies, CAS's
// FillNames) logs its table and entry (16 bits), group, flags (low byte) and type, and loads a drawn text of at most 8
// characters (empty included, the case both bodies branch on).
//
// Fakes, each from a producer or consumer: the primary table's ParseAnimSpec (23, 0x26e2a0, ours) writes a drawn parsed
// name (empty included) into its out string and AnimTableFor (40, 0x26e5d0) writes a drawn suffix and answers a drawn
// table id with high garbage; the scene graph system's slot 26 (cTSSGSystem 0x24a510: name, out reference, 0) answers
// a bool with high garbage and writes the found animation (gw.objs.found, counted through its virtual base) or not,
// independently. The person: the owner's QueryInterface 0x5a69d3d5 as in tests/sg_animatable_names.cpp (producer:
// cTSPerson's), drawn true with the person written, false with nothing written, false with the person written; the
// person is only passed on and released (cITSPerson Release, slot 2). Slot 42's source (receiver class not established:
// its slots 18 and 70 as 0x2702f0 calls them, no arguments) answers group objects (their slot 11, no arguments, a
// drawn group); slot 18's answer is never null (the body uses it unchecked), slot 70's is null or not.
//
// Narrowings (written down for the report): texts are at most 15 characters (the image's string code would allocate
// from the game's heap otherwise); the bodies return a bool in al, compared by its low byte; the receiver of slot 42's
// source is not established, so its slots' `ret` could not be checked against a body; slot 43 is given a prefix of at
// least two characters (it reads index 2 for the pet table). Slot 40: inputs the original throws on (the dog table
// for a person that is no pet; the pet-to-sim table with no site or a false QueryInterface) are left out, as throws
// cannot run in the harness, and so is the pet-to-sim table for a species outside the four (the prefix functions
// answer null and the original measures it); its holder's receiver is not established either.
#include "rz_recording_string.h"
#include "sg_animatable_fx.h"

#include "sg/cAnimatableFaces.h"
#include "ts/cTSString.h"

#include <cstring>
#include <string>

namespace {

using animfx::gw;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 160;
constexpr uint32_t kIidPerson = 0x5a69d3d5;
const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 0xffffff01};

// The person (cITSPerson as cTSPerson's table answers it): only released here.
inline constexpr auto kPersonSlots = [] {
    auto r = animfx::NoneSlots<3>();
    r[2] = {0, Ret::Int, true, "Release", ""};
    return r;
}();
inline constexpr drawfx::Iface kPerson{"cITSPerson", 3, kPersonSlots.data(), false, drawfx::kTestTable};
// Slot 42's source: slots 18 and 70 as 0x2702f0 calls them (class not established).
inline constexpr auto kSourceSlots = [] {
    auto r = animfx::NoneSlots<71>();
    r[18] = {0, Ret::Int, true, "Groups18", ""};
    r[70] = {0, Ret::Int, true, "Groups70", ""};
    return r;
}();
inline constexpr drawfx::Iface kSource{"TableSource", 71, kSourceSlots.data(), false, drawfx::kTestTable};
// What the source's slots answer: an object whose slot 11 (no arguments) is the group.
inline constexpr auto kGroupSlots = [] {
    auto r = animfx::NoneSlots<12>();
    r[11] = {0, Ret::Int, true, "Group", ""};
    return r;
}();
inline constexpr drawfx::Iface kGroup{"TableGroup", 12, kGroupSlots.data(), false, drawfx::kTestTable};
Fake gPerson, gSource, gGroup[2];

void BuildPlain(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kNoThunk[] = {{0, 0}};
    animfx::BuildWorld(seed, cells, kNoThunk, 1, animfx::kAnimFace);
    gPerson.Reset<kPerson>(400);
    gSource.Reset<kSource>(401);
    gGroup[0].Reset<kGroup>(402);
    gGroup[1].Reset<kGroup>(403);
}

// Calls a primary slot's body with `this` the block (ours patched over it).
template <class Fn, class... Args>
auto CallPlain(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(bodyRva)(static_cast<void *>(gw.block), args...);
}

void NoteStrings()
{
    for (const std::string &line : recstr::gLog) sgfx::NoteText("string log", line.c_str());
    recstr::gLog.clear();
}
void NoteText(const char *label, recstr::RecString &s) { sgfx::NoteText(label, recstr::TextOf(s.s).c_str()); }

// ---- the drawn answers, a queue each (refilled per call) ----
constexpr unsigned kQueue = 4;
const char *const kEntries[] = {"", "", "walk", "(idle)a", "x-y", "12345678"};
const char *const kParsed[] = {"", "", "walk", "a", "idle-x"};
const char *const kSuffixes[] = {"", "-c", "_toddler"};
const char *gEntry[kQueue], *gParse[kQueue], *gSuffix[kQueue];
uint32_t gTable[kQueue], gFindAnswer[kQueue], gFindWrites[kQueue];
unsigned gEntryAt, gParseAt, gSuffixAt, gTableAt, gFindAt;

cTSString *__fastcall StandLoad(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                uint32_t type)
{
    drawfx::Note("load", {table & 0xffff, entry & 0xffff, group, flags & 0xff, type});
    self->ConstructEmpty();
    self->mString.FromChar(gEntry[gEntryAt++ % kQueue]);
    return self;
}
uint32_t Parse(Fake &, const uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[1]))->FromChar(gParse[gParseAt++ % kQueue]);
    return 0x1234u;
}
uint32_t TableFor(Fake &, const uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[2]))->FromChar(gSuffix[gSuffixAt++ % kQueue]);
    return gTable[gTableAt++ % kQueue];
}
uint32_t FindAnimation(Fake &, const uint32_t *a)
{
    const unsigned i = gFindAt++ % kQueue;
    if (gFindWrites[i]) {
        ++gw.foundBase.refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.found;
    }
    return gFindAnswer[i];
}

unsigned gQiMode; // 0 true with the person, 1 false and nothing written, 2 false with the person written
uint32_t gQiAnswer;
uint32_t OwnerQI(Fake &, const uint32_t *a)
{
    if (a[0] != kIidPerson) return 0;
    if (gQiMode != 1) {
        ++gPerson.refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gPerson;
    }
    return gQiAnswer;
}

uint32_t Garbage(std::mt19937 &rng) { return rng() % 2 ? 0 : rng() & 0xffff0000u; }

void DrawAnswers(std::mt19937 &rng)
{
    gEntryAt = gParseAt = gSuffixAt = gTableAt = gFindAt = 0;
    for (unsigned i = 0; i < kQueue; ++i) {
        gEntry[i] = kEntries[rng() % std::size(kEntries)];
        gParse[i] = kParsed[rng() % std::size(kParsed)];
        gSuffix[i] = kSuffixes[rng() % std::size(kSuffixes)];
        static const uint16_t kTables[] = {0x81, 0x82, 0x8d, 0, 0xffff};
        gTable[i] = kTables[rng() % std::size(kTables)] | Garbage(rng);
        gFindAnswer[i] = kBools[rng() % 6];
        gFindWrites[i] = rng() % 2;
    }
    gw.primary.On(23, &Parse);
    gw.primary.On(40, &TableFor);
    gw.state.On(26, &FindAnimation);
}

void DrawPerson(std::mt19937 &rng)
{
    gQiMode = rng() % 3;
    gQiAnswer = gQiMode == 0 ? (rng() % 2 ? 1u : 0xffffff01u) : (rng() % 2 ? 0u : 0xffffff00u);
    gw.owner.On(0, &OwnerQI);
}

// Entries around the 16-bit wrap of entry + 1.
uint32_t Entry(std::mt19937 &rng)
{
    static const uint32_t kWords[] = {0, 1, 5, 0xfffe, 0xffff, 0x10000, 0xffffffffu, 0x7fffffffu};
    return rng() % 4 ? kWords[rng() % std::size(kWords)] : rng();
}

const char *const kInitial[] = {"", "x", "old-text", "123456789012345"};
const char *const kShortInitial[] = {"", "x", "old"};
const char *const kPrefixes[] = {"", "a2o-", "c-", "female-"};

// ---- slot 43: slots 40 and 42 on the object's own table, both stood in ----
// The prefix texts slot 40 writes (the age and species prefixes AnimPrefixFor / AnimPrefixToFor answer, 0x270660 /
// 0x270750, and object-to-sim forms): the species letter at index 2 is what slot 43's fallback reads, every species
// letter and the chain's stop included, shorter ones (no letter) and two alike in their first letter.
const char *const kPrefixTexts[] = {"", "a-", "a2k-", "a2w-", "o2l-", "x2f-", "k2d-", "d2a-", "lk", "w2", "a2l", "a2f-"};
// The prefix slot 43 is given: at least two characters (it reads index 2 when the table is the pet table).
const char *const kEntryPrefixes[] = {"ab", "a2k-", "a2w-", "a2l-", "a2f-", "a2d-", "c2x-"};
const char *gPrefixText[kQueue];
uint32_t gLookAnswer[8];
unsigned gPrefixAt, gLookAt;

uint32_t PrefixFor(Fake &, const uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[2]))->FromChar(gPrefixText[gPrefixAt++ % kQueue]);
    return gTable[gTableAt++ % kQueue];
}
uint32_t LookUpTable(Fake &, const uint32_t *a)
{
    drawfx::Note("table id", a[3] & 0xffff); // compared as its low byte by the slot's kinds; the callee reads 16 bits
    return gLookAnswer[gLookAt++ % 8];
}

template <class Run> void Check(difftest::Context &ctx, const char *what, Run &&run)
{
    recstr::SetUpStrings(ctx);
    shape::StandIn load{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                            &cTSString::Construct),
                        &StandLoad};
    sgfx::CheckSides(ctx, what, kSeeds, &BuildPlain, [&](bool original, std::mt19937 &rng) {
        recstr::gLog.clear();
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            DrawAnswers(rng);
            run(original, rng);
            NoteStrings();
            animfx::NoteState();
            drawfx::Note("person refs", uint32_t(gPerson.refs));
        }
    });
}

// ---- slot 40: the person and its interaction target as cITSPerson faces (cTSPerson's table), the person's object and
// the target's site ----
inline constexpr auto kSimSlots = [] {
    auto r = animfx::NoneSlots<134>();
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[10] = {2, Ret::Int, true, "GetPersonData", "uu"};
    r[38] = {0, Ret::Int, true, "IsHuman", ""};
    r[42] = {0, Ret::Int, true, "IsTeen", ""};
    r[45] = {0, Ret::Int, true, "IsElderHuman", ""};
    r[46] = {0, Ret::Int, true, "IsPet", ""};
    r[132] = {0, Ret::Int, true, "Object2cc", ""};
    r[133] = {0, Ret::Int, true, "Object2d4", ""};
    return r;
}();
inline constexpr drawfx::Iface kSim{"cITSPerson", 134, kSimSlots.data(), false, drawfx::kTestTable};
// The person's object (cTSPerson +0x2cc / +0x2d4, class not established): its slot 63 as 0x26e5d0 calls it, no
// arguments.
inline constexpr auto kHolderSlots = [] {
    auto r = animfx::NoneSlots<64>();
    r[63] = {0, Ret::Int, true, "Site", ""};
    return r;
}();
inline constexpr drawfx::Iface kHolder{"PersonObject", 64, kHolderSlots.data(), false, drawfx::kTestTable};
// What that slot answers: a cIGZUnknown asked for the sim face 0x5a69d3d5.
inline constexpr auto kSiteSlots = [] {
    auto r = animfx::NoneSlots<3>();
    r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    return r;
}();
inline constexpr drawfx::Iface kSite{"TargetSite", 3, kSiteSlots.data(), false, drawfx::kTestTable};
Fake gSim[2], gHolder[2], gSite; // gSim[0] the person, gSim[1] the target
uint32_t gSpecies[2], gAge[2], gSiteAnswer;

void BuildSims(uint32_t seed, drawfx::Cells &cells)
{
    BuildPlain(seed, cells);
    gSim[0].Reset<kSim>(404);
    gSim[1].Reset<kSim>(405);
    gHolder[0].Reset<kHolder>(406);
    gHolder[1].Reset<kHolder>(407);
    gSite.Reset<kSite>(408);
}

// cTSPerson's GetPersonData (0x51aa40) as both bodies read it: the field's value in the low half, garbage above.
uint32_t PersonData(Fake &f, const uint32_t *a)
{
    const unsigned who = &f == &gSim[0] ? 0 : 1;
    const uint32_t value = a[0] == 0xba ? gSpecies[who] : a[0] == 0x3a ? gAge[who] : 0x5555;
    return value | 0xabcd0000u;
}
// The site's QueryInterface (a cIGZUnknown's): the target written and counted, a drawn true.
uint32_t SiteQI(Fake &, const uint32_t *a)
{
    if (a[0] != kIidPerson) return 0;
    ++gSim[1].refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gSim[1];
    return gSiteAnswer;
}

} // namespace

DIFF_TEST(SG_AnimatableLookup_AnimTableFor, 0x26e5d0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, cIGZString *, uint32_t, uint32_t);
    recstr::SetUpStrings(ctx);
    // Ages at each band's edges and the signed 16-bit ends; species the four and others.
    static const uint32_t kAges[] = {0, 1, 2, 3, 15, 16, 18, 19, 50, 51, 0x7fff, 0x8000, 0xffff};
    static const uint32_t kPets[] = {1, 2, 3};
    static const uint32_t kAnySpecies[] = {0, 1, 2, 3, 4, 0x8000, 0xffff};
    static const uint32_t kTableWords[] = {0x81, 0x81, 0x8d, 0x8c, 0x8c, 0x83, 0x83, 0x83,
                                           0x83, 0x83, 0x82, 0,    0x8001, 0xffff};
    static const uint32_t kFlags[] = {0, 1, 1, 0, 2, 0xff};
    static const uint32_t kTrue[] = {1, 0x101, 0xffffff01};
    static const uint32_t kFalse[] = {0, 0x100, 0xffffff00};
    // The pet-to-sim table's focused draws: ages at the grown and elder edges, so every pet prefix (elder or not) is
    // made and every letter and species swap taken.
    static const uint32_t kFocusAges[] = {16, 18, 19, 50, 51, 0x7fff};
    const char *const kSuffixInitial[] = {"", "xyz", "123456789012345"};
    sgfx::CheckSides(ctx, "AnimTableFor", kSeeds, &BuildSims, [&](bool original, std::mt19937 &rng) {
        recstr::gLog.clear();
        // Many calls a seed (they are cheap): half of them focused on the sim, dog and cat tables with the person's
        // species one of the four and the flag's low byte 0 or 1, so every table, species, age edge and flag together
        // is drawn several times over the seeds.
        const unsigned calls = 10 + rng() % 21;
        for (unsigned k = 0; k < calls; ++k) {
            static const uint32_t kSimTables[] = {0x81, 0x8d, 0x8c};
            const bool tableFocus = rng() % 2 == 0;
            const uint32_t table = (tableFocus ? kSimTables[rng() % 3]
                                    : rng() % 8 ? kTableWords[rng() % std::size(kTableWords)]
                                                : rng()) |
                                   Garbage(rng);
            const uint16_t asked = uint16_t(table);
            // Inputs the original throws or crashes on are left out (a written narrowing): the dog table for a person
            // that is no pet, and for the pet-to-sim table a species outside the four (the prefix functions answer
            // null, which the body measures) for the person or the target.
            const bool petOnly = asked == 0x8d;
            const bool known = asked == 0x83;
            // Three in four pet-to-sim calls focused on the generic-letter and species-swap paths: neither sim a teen
            // or elder human, the target a pet, grown or elder ages (the other bools still drawn).
            const bool focus = known && rng() % 4 != 0;
            for (unsigned who = 0; who < 2; ++who) {
                gSpecies[who] = petOnly && who == 0 ? kPets[rng() % 3]
                                : focus && who == 1 ? kPets[rng() % 3]
                                : tableFocus        ? rng() % 4
                                : known             ? rng() % 4
                                                    : kAnySpecies[rng() % std::size(kAnySpecies)];
                gAge[who] = focus ? kFocusAges[rng() % std::size(kFocusAges)] : kAges[rng() % std::size(kAges)];
                gSim[who].On(10, &PersonData);
                gSim[who].Returns(38, kBools[rng() % 6]);
                gSim[who].Returns(42, focus ? kFalse[rng() % 3] : kBools[rng() % 6]);
                gSim[who].Returns(45, focus ? kFalse[rng() % 3] : kBools[rng() % 6]);
                gSim[who].Returns(46, focus && who == 1 ? kTrue[rng() % 3] : kBools[rng() % 6]);
            }
            gSim[0].Returns(133, rng() % 2 ? static_cast<void *>(&gHolder[1]) : nullptr);
            gSim[0].Returns(132, static_cast<void *>(&gHolder[0]));
            gHolder[0].Returns(63, static_cast<void *>(&gSite));
            gHolder[1].Returns(63, static_cast<void *>(&gSite));
            gSite.On(0, &SiteQI);
            gSiteAnswer = kTrue[rng() % std::size(kTrue)];
            recstr::RecString prefix(kSuffixInitial[rng() % std::size(kSuffixInitial)]);
            const uint32_t alternate = (tableFocus ? rng() % 2 : kFlags[rng() % std::size(kFlags)]) | Garbage(rng);
            const uint32_t alternateTarget = kFlags[rng() % std::size(kFlags)] | Garbage(rng);
            const uint32_t answer =
                CallPlain<Fn>(ctx, original, 0x26e5d0, Code(&A::AnimTableFor), static_cast<void *>(&gSim[0]), table,
                              prefix.I(), alternate, alternateTarget);
            drawfx::Note("table", answer);
            NoteStrings();
            NoteText("prefix", prefix);
            drawfx::Note("refs", {uint32_t(gSim[0].refs), uint32_t(gSim[1].refs)});
        }
    });
}

DIFF_TEST(SG_AnimatableLookup_LookUpSimAnimation, 0x26fea0)
{
    using Fn = uint32_t(__thiscall *)(void *, cIGZString *, uint32_t);
    Check(ctx, "LookUpSimAnimation", [&](bool original, std::mt19937 &rng) {
        DrawPerson(rng);
        recstr::RecString name(kInitial[rng() % std::size(kInitial)]);
        const uint32_t found = CallPlain<Fn>(ctx, original, 0x26fea0, Code(&A::LookUpSimAnimation), name.I(), Entry(rng));
        drawfx::Note("found", found & 0xff);
        NoteText("name", name);
    });
}

DIFF_TEST(SG_AnimatableLookup_LookUpTableAnimation, 0x2702f0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, cIGZString *, const cIGZString *, uint32_t, void *);
    Check(ctx, "LookUpTableAnimation", [&](bool original, std::mt19937 &rng) {
        const unsigned first = rng() % 2;
        gSource.Returns(18, static_cast<void *>(&gGroup[first]));
        gSource.Returns(70, rng() % 3 ? static_cast<void *>(&gGroup[1 - first]) : nullptr);
        gGroup[0].Returns(11, rng() % 2 ? 0x7fd46cd0u : rng());
        gGroup[1].Returns(11, rng() % 2 ? 0x7fd46cd0u : rng());
        // The prefix goes in front of the entry's text: name texts are replaced, so any of them; prefix and entry
        // together stay within 15 characters.
        recstr::RecString name(kShortInitial[rng() % std::size(kShortInitial)]);
        recstr::RecString prefix(kPrefixes[rng() % std::size(kPrefixes)]);
        const uint32_t table = (rng() % 2 ? 0x81u : rng() & 0xffffu) | Garbage(rng);
        const uint32_t found = CallPlain<Fn>(ctx, original, 0x2702f0, Code(&A::LookUpTableAnimation), Entry(rng), name.I(),
                                             static_cast<const cIGZString *>(prefix.I()), table,
                                             static_cast<void *>(&gSource));
        drawfx::Note("found", found & 0xff);
        NoteText("name", name);
        NoteText("prefix", prefix);
    });
}

DIFF_TEST(SG_AnimatableLookup_LookUpPersonAnimation, 0x26ec50)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, cIGZString *, void *, uint32_t, cIGZString *, void *);
    Check(ctx, "LookUpPersonAnimation", [&](bool original, std::mt19937 &rng) {
        gPrefixAt = gLookAt = 0;
        for (unsigned i = 0; i < kQueue; ++i) gPrefixText[i] = kPrefixTexts[rng() % std::size(kPrefixTexts)];
        // Found about one call in four, so the species chain runs to its end as often as it stops early.
        for (uint32_t &answer : gLookAnswer) answer = rng() % 4 ? kBools[2 * (rng() % 3)] : kBools[1 + 2 * (rng() % 3)];
        gw.primary.On(40, &PrefixFor);
        gw.primary.On(42, &LookUpTable);
        // The pet table exactly, the same in its low half only, the sim table, any.
        static const uint32_t kTableWords[] = {0x83, 0x10083, 0x81};
        const uint32_t table = rng() % 4 ? kTableWords[rng() % std::size(kTableWords)] : rng();
        recstr::RecString prefix(kEntryPrefixes[rng() % std::size(kEntryPrefixes)]);
        recstr::RecString name(kShortInitial[rng() % std::size(kShortInitial)]);
        const uint32_t found =
            CallPlain<Fn>(ctx, original, 0x26ec50, Code(&A::LookUpPersonAnimation), table, prefix.I(),
                          static_cast<void *>(&gPerson), Entry(rng), name.I(), static_cast<void *>(&gSource));
        drawfx::Note("found", found & 0xff);
        NoteText("name", name);
        NoteText("prefix", prefix);
    });
}
