// Differential tests for the description of a whole behaviour node (src/ts/cEdithLanguage.cpp): which describer an opcode
// leads to, the primitives described on the spot, and the words around the operands (slot 5). Compared: the text, the strings
// asked for and in which order, and that nothing is left allocated or held.
//
// The world is that of tests/ts_edith_language_l1b.h, with what the other describers ask besides: an object's own file and
// groups, wants, sounds, and the node itself. Each side's language holds the object for the length of a call.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md), besides those of tests/ts_edith_language_l1b.h:
// all: which calls the describers make on the object's world is compared by the tests of each describer
//   (tests/ts_edith_language_descriptions.cpp, ts_edith_language_l1a.cpp, ts_edith_language_l1b_*.cpp), not again here. The
//   answers depend on what is asked, so a wrong question still shows in the text.
// 0x444450: an expression asks for the name of its left variable twice (0x43e5dd), so for opcode 2 each question for a string
//   counts once. The animations of list 0x80 are left out for opcodes 0x6a to 0x6c: the originals look those up in a set
//   numbered by a variable they never set (0x43975b, 0x438e50, 0x43a2a8; compared in the tests of the three).
// 0x44a280: without the simulation service (0x44a31b) the describers that need it can't run, in the original either; there is
//   no object then, so no operands are described.
#include "ts_edith_language_l1b.h"

using namespace edithl1b;

namespace {

constexpr uint32_t kSimSystemCell = 0x10cc290;

// More parts of the world, after those of Part.
enum MorePart : unsigned { kNode = 12, kCalledTree, kSource, kWants, kWant, kFramework, kSound };
constexpr unsigned kHeld[] = {kObject, kSemiGlobals, kSource, kCalledTree, kWant, kSound}; // nothing may stay counted

// What a case is about, besides gWorld and the operands.
struct Case {
    uint16_t opcode = 0;
    uint32_t treeId = 0;
    XPrimParam param;
    bool hasObject = true, hasBehavior = true, hasSystem = true;
    uint32_t kind = 0; // of the tree the node calls; 0: it is a primitive
    bool callsTree = false;
    uint8_t treeFlags = 0, cacheFlags = 0;
    std::string initial;
};
Case gCase;

// The seed's own case: operands of any value, or small ones that mean something to most primitives.
Case DrawCase(std::mt19937 &r, uint16_t opcode)
{
    Case drawn;
    drawn.opcode = opcode;
    drawn.treeId = r() & 0xffff;
    drawn.param = RandomParam(r);
    if (r() % 4) {
        const uint32_t limit = r() % 2 ? 0x38 : 9;
        for (uint8_t &byte : drawn.param.mData) byte = static_cast<uint8_t>(r() % limit);
        drawn.param.mVersion = static_cast<uint8_t>(r() % limit);
    }
    if (r() % 4 == 0) drawn.param.Word(r() % 2 ? 4 : 6) = 0;
    const uint32_t unset = r() % 16; // operands never set are -1; half of them unset is no such node
    if (unset < 2 || unset == 3) drawn.param.Dword(4) = 0xffffffff;
    if (unset < 3) drawn.param.Dword(8) = 0xffffffff;
    if (opcode >= 0x6a && opcode <= 0x6c)
        for (const uint32_t list : {0xa, 0xd})
            if (drawn.param.Byte(list) == 0x80) drawn.param.Byte(list) = 0x86; // the narrowing
    drawn.initial = r() % 3 ? TextFor(r()) : "";
    return drawn;
}

// The parts of the world tests/ts_edith_language_l1b.h doesn't have, by gCase and gWorld.
void PlaceMore(Globals &globals)
{
    difftest::NotCounted bookkeeping;
    static cRZString wantName;
    const uint32_t seed = gWorld.seed;
    wantName.FromChar(TextFor(Mix(seed, 1)).c_str());

    Obj &node = F(kNode);
    node.value[0] = seed << 16 | gCase.opcode; // 16 bits are the answer
    node.Set(3, "", 0, &Getter<0>);
    node.Set(15, "p", 0, [](Obj *, uint32_t *args) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &gCase.param, sizeof gCase.param);
        return args[0];
    });

    Obj &object = F(kObject);
    if (!gCase.hasBehavior) object.value[0] = 0;
    object.value[2] = Mix(seed, 2) | 1;
    object.value[3] = P(&F(kSource));
    object.value[4] = Mix(seed, 3) | 1;
    object.Set(66, "", 0, &Getter<2>);
    object.Set(67, "", 0, &Getter<3>);
    object.Set(69, "", 0, &Getter<4>);
    F(kSource).value[0] = Mix(seed, 4) | 1;
    F(kSource).Set(11, "", 0, &Getter<0>);
    F(kBehavior).Set(14, "", &F(kSemiGlobals));
    F(kBehavior).Set(16, "", &F(kSource));
    F(kBehavior).Set(23, "d", 0, [](Obj *, uint32_t *args) {
        if (args[0] == gCase.opcode) return gCase.callsTree ? P(&F(kCalledTree)) : 0u;
        return gWorld.hasTree ? P(&F(kTree)) : 0u;
    });

    Obj &called = F(kCalledTree); // 16 and 8 bits are the answers
    called.value[0] = seed << 16 | static_cast<uint16_t>(gWorld.treeVersion);
    called.value[1] = seed << 8 | gCase.treeFlags;
    called.value[2] = seed << 8 | gCase.cacheFlags;
    called.Set(6, "", 0, &Getter<0>);
    called.Set(16, "", 0, &Getter<1>);
    called.Set(18, "", 0, &Getter<2>);

    F(kSimSystem).Set(61, "d", 0, [](Obj *, uint32_t *args) {
        return args[0] << 16 | (args[0] == gCase.opcode ? gCase.kind : 0); // 16 bits are the answer
    });
    F(kGlobals).Set(4, "", &F(kWants));
    F(kWants).Set(23, "d", gWorld.hasDefinition ? P(&F(kWant)) : 0);
    F(kWant).Set(4, "", &wantName);
    F(kWant).Set(16, "", Mix(seed, 5) % 7);
    F(kDefinition).Set(7, "p", 0, [](Obj *, uint32_t *args) { return SetText(args[0], gWorld.definitionName), 1u; });

    F(kFramework).Set(3, "ddp", 0, [](Obj *, uint32_t *args) {
        const bool made = gWorld.hasProperties;
        if (made) *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = P(&F(kSound)), ++F(kSound).refs;
        return fuzz::DirtyBool(made, args[0]);
    });
    F(kSound).Set(3, "pd", 0, [](Obj *, uint32_t *args) { return fuzz::DirtyBool(gWorld.hasDefinition, args[1]); });
    F(kSound).Set(5, "p", 0, [](Obj *, uint32_t *args) { return SetText(args[0], TextFor(gWorld.seed)), 1u; });
    gFrameworkIndex = kFramework;
    globals.Set(kSimSystemCell, gCase.hasSystem ? &F(kSimSystem) : nullptr);
}

template <class R, class... A> R CallSlot(void *language, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(language))[slot])(language, args...);
}

// Runs `describe(language, node, out)` on both sides, each language bound to the case's object. Null: they differ.
class Nodes {
public:
    explicit Nodes(difftest::Context &ctx) : mContext(ctx), mFixture(ctx) {}

    template <class Describe> bool Compare(Describe describe, Seen &original)
    {
        if (gCase.opcode != mWarm) Observe(0, describe), Observe(1, describe), mWarm = gCase.opcode; // what first calls allocate for good
        original = Observe(0, describe);
        const Seen ours = Observe(1, describe);
        if (mFixture.Same(original, ours)) return true;
        mContext.Fail("  opcode %x", gCase.opcode);
        return false;
    }

private:
    template <class Describe> Seen Observe(int side, Describe describe)
    {
        Seen seen = mFixture.Observe(side, gCase.initial, [&](void *language, cIGZString *out) {
            PlaceMore(mGlobals);
            CallSlot<bool>(language, 3, gCase.hasObject ? &F(kObject) : nullptr);
            describe(side, language, static_cast<void *>(&F(kNode)), out);
            CallSlot<bool>(language, 3, static_cast<Obj *>(nullptr));
        });
        seen.calls.clear();
        for (const Part part : kCounted) seen.calls.push_back(uint32_t(F(part).refs));
        for (const unsigned part : kHeld) seen.calls.push_back(uint32_t(F(part).refs));
        if (gCase.opcode == 2) {
            std::vector<tsfake::Ask> once;
            for (const tsfake::Ask &ask : seen.asks)
                if (std::find(once.begin(), once.end(), ask) == once.end()) once.push_back(ask);
            seen.asks = once;
        }
        return seen;
    }

    difftest::Context &mContext;
    Fixture mFixture;
    Globals mGlobals;
    uint32_t mWarm = ~0u;
};

bool Has(const Seen &seen, const char *words) { return seen.text.find(words) != std::string::npos; }

} // namespace

// Every opcode there is a primitive for, those nobody describes, and ids of trees.
DIFF_TEST(EdithLanguage_DescribeOperands, 0x444450)
{
    using Original = void(__thiscall *)(void *, void *, void *, cIGZString *, uint32_t);
    const Original original = ctx.Original<Original>(0x444450);
    const auto describe = [&](int side, void *language, void *node, cIGZString *out) {
        if (side) static_cast<cEdithLanguage *>(language)->DescribeOperands(static_cast<cITSBehaviorNode *>(node), out, gCase.treeId);
        else original(language, &F(kBehavior), node, out, gCase.treeId);
    };
    Nodes nodes(ctx);
    Scenarios scenarios;
    std::vector<uint32_t> opcodes;
    for (uint32_t opcode = 0; opcode <= 0x101; ++opcode) opcodes.push_back(opcode);
    opcodes.insert(opcodes.end(), {0x1000, 0x7fff, 0x8000, 0x8002, 0xffff});
    for (const uint32_t opcode : opcodes) {
        uint64_t described = 0;
        for (const uint32_t seed : fuzz::Seeds(opcode < 0x80 ? 150 : 40)) {
            std::mt19937 r(seed * 2654435761u + opcode * 77 + 0x444450);
            gWorld = Fixture::Draw(seed, r);
            gCase = DrawCase(r, static_cast<uint16_t>(opcode));
            gCase.hasObject = r() % 16 != 0;
            gCase.hasBehavior = r() % 16 != 0;
            Seen seen;
            if (!nodes.Compare(describe, seen)) return;
            const bool bound = gCase.hasObject && gCase.hasBehavior;
            const bool unset = gCase.param.Dword(4) == 0xffffffff && gCase.param.Dword(8) == 0xffffffff;
            const bool changed = seen.text != gCase.initial;
            described += changed;
            if (changed && !bound) return ctx.Fail("seed %u: a description without an object", seed);
            scenarios.Note("no object", !gCase.hasObject);
            scenarios.Note("an object without a behaviour", !gCase.hasBehavior);
            scenarios.Note("a primitive never set", bound && unset && opcode < 0x100);
            scenarios.Note("a call of a tree with operands never set", bound && unset && opcode >= 0x100 && changed);
            if (!bound || unset) continue;
            switch (opcode) {
            case 0x00: scenarios.Note("idling", Has(seen, "(for ticks in ")); break;
            case 0x08: scenarios.Note("a random number", Has(seen, ":=random from 0 to <")); break;
            case 0x0f:
                scenarios.Note("a break not in the released game", Has(seen, "(IGNORE IN RELEASE)"));
                scenarios.Note("a break", Has(seen, "!=0)"));
                break;
            case 0x11:
                scenarios.Note("idling for the sub queue", Has(seen, "(Handle Sub Queue Interactions)"));
                scenarios.Note("idling with pushes", Has(seen, ", allow push)"));
                scenarios.Note("idling without pushes", gCase.param.Word(6) == 0 && Has(seen, ", do not allow push)"));
                break;
            case 0x25: scenarios.Note("interacting", Has(seen, "(me with stack obj.)")); break;
            case 0x30:
                scenarios.Note("the stack object's sounds", Has(seen, "(of stack object)"));
                scenarios.Note("my sounds", Has(seen, "(of me)"));
                break;
            case 0x31: scenarios.Note("notifying", Has(seen, "(...)")); break;
            }
        }
        // Every opcode says something, but one or two describers have words for few operands.
        fuzz::RequireOccurred(ctx, "a description of the opcode", described, opcode < 0x80 ? 5 : 1);
    }
    scenarios.Require(ctx, 2);
}

// 0x444fbd: each age, and those there are no words for.
DIFF_TEST(EdithLanguage_DescribeAge, 0x444450)
{
    using Original = void(__thiscall *)(void *, void *, void *, cIGZString *, uint32_t);
    const Original original = ctx.Original<Original>(0x444450);
    const auto describe = [&](int side, void *language, void *node, cIGZString *out) {
        if (side) static_cast<cEdithLanguage *>(language)->DescribeOperands(static_cast<cITSBehaviorNode *>(node), out, gCase.treeId);
        else original(language, &F(kBehavior), node, out, gCase.treeId);
    };
    Nodes nodes(ctx);
    Scenarios scenarios;
    std::mt19937 r(*fuzz::Seeds(1).begin() * 2654435761u + 0x75);
    for (uint32_t age = 0; age < 0x100; ++age) {
        for (const uint8_t flags : {0x00, 0x01, 0xfe, 0xff}) {
            gWorld = Fixture::Draw(age, r);
            gCase = DrawCase(r, 0x75);
            gCase.param.Dword(8) = 0;
            gCase.param.Byte(4) = static_cast<uint8_t>(age);
            gCase.param.Byte(5) = flags;
            Seen seen;
            if (!nodes.Compare(describe, seen)) return;
            for (const char *const words : {" ((Expect Age in Temp 0))", "to Adult))", "to Child))", "to Toddler))", "to Teen))",
                                            "to Elder))", "to Baby))", "to Young Adult))"})
                scenarios.Note(words, Has(seen, words));
        }
    }
    scenarios.Require(ctx, 2);
}

// Slot 5: the node's name, whose tree it calls, its operands, and how the tree's results are kept.
DIFF_TEST(EdithLanguage_DescribeNode, 0x44a280)
{
    const auto describe = [](int, void *language, void *node, cIGZString *out) {
        CallSlot<void>(language, 5, static_cast<void *>(&F(kBehavior)), gCase.treeId, node, out);
    };
    Nodes nodes(ctx);
    Scenarios scenarios;
    uint64_t kinds[5] = {}, temps[8] = {};
    for (const uint16_t opcode : {0x02, 0x00, 0x01, 0x31, 0x75, 0x7e, 0xf0, 0x100, 0x1003, 0x2004, 0x8002}) {
        for (const uint32_t seed : fuzz::Seeds(500)) {
            std::mt19937 r(seed * 2654435761u + opcode * 77 + 0x44a280);
            gWorld = Fixture::Draw(seed, r);
            gCase = DrawCase(r, opcode);
            gCase.hasSystem = r() % 10 != 0;
            gCase.hasObject = gCase.hasSystem && r() % 8 != 0;
            gCase.kind = r() % 5;
            gCase.callsTree = r() % 5 != 0;
            gCase.treeFlags = static_cast<uint8_t>(r());
            if (r() % 2) gCase.treeFlags |= 8;
            gCase.cacheFlags = static_cast<uint8_t>(r() % 3 ? r() : r() % 2 ? 1u << r() % 8 : 0);
            Seen seen;
            if (!nodes.Compare(describe, seen)) return;
            const bool cached = gCase.callsTree && gCase.treeFlags & 8;
            scenarios.Note("an expression, whose text goes on", opcode == 2 && !gCase.initial.empty() &&
                                                                    seen.text.compare(0, gCase.initial.size(), gCase.initial) == 0);
            scenarios.Note("no simulation service", !gCase.hasSystem && opcode != 2);
            if (gCase.hasSystem && opcode != 2) ++kinds[gCase.kind];
            scenarios.Note("no tree", !gCase.callsTree && !Has(seen, "[Cacheable"));
            scenarios.Note("a tree whose results are not kept", gCase.callsTree && !cached && !Has(seen, "[Cacheable"));
            scenarios.Note("results by the stack object", cached && !Has(seen, "Ignore stack object"));
            scenarios.Note("results for any stack object", cached && Has(seen, " [Cacheable. Ignore stack object in cache key"));
            scenarios.Note("no temps", cached && !gCase.cacheFlags && Has(seen, "]"));
            for (unsigned temp = 0; temp < std::size(temps); ++temp)
                temps[temp] += cached && gCase.cacheFlags == 1u << temp && Has(seen, (". Temps: " + std::to_string(temp) + "]").c_str());
        }
    }
    scenarios.Require(ctx, 50);
    for (const uint64_t count : kinds) fuzz::RequireOccurred(ctx, "a primitive, a tree of each kind, and one of no known kind", count, 50);
    for (const uint64_t count : temps) fuzz::RequireOccurred(ctx, "each temp alone in the key", count, 20);
}
