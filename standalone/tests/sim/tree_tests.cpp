// What a behavior tree knows about itself without being run: its graph, and what its nodes may do.
#include "tree_world.h"

#include <cstdio>

namespace golden {
namespace {

// Writes down what VisitGraph reports: "node>true target/false target", "from@depth=>to@depth" for a jump back.
class GraphLog final : public cITSBehaviorTreeVisitor {
public:
    void Begin() override { mText += "begin "; }
    void OnNode(uint16_t node, uint16_t trueTarget, uint16_t falseTarget) override
    {
        Add("%x>%x/%x ", node, trueTarget, falseTarget);
    }
    void OnBackEdge(uint16_t parent, uint16_t parentDepth, uint16_t node, uint16_t depth) override
    {
        Add("%x@%x=>%x", parent, parentDepth, node);
        Add("@%x ", depth);
    }
    void OnUnreachableNode(uint16_t node) override { Add("lost:%x ", node); }
    void End() override { mText += "end"; }

    const std::string &Text() const { return mText; }

private:
    template <class... Numbers> void Add(const char *format, Numbers... numbers)
    {
        char text[32];
        std::snprintf(text, sizeof text, format, static_cast<unsigned>(numbers)...);
        mText += text;
    }

    std::string mText;
};

std::string Graph(cTSBehaviorTree &tree)
{
    GraphLog log;
    tree.VisitGraph(&log);
    return log.Text();
}

Node Step(uint16_t onTrue, uint16_t onFalse) { return {2, {}, onTrue, onFalse}; }

void Graphs(Test &t)
{
    const TreePointer line = MakeTree("Line", 0, 0, {Step(1, kFalse), Step(2, kFalse), Step(kTrue, kFalse)});
    t.Equal("a line", Graph(*line), "begin 0>1/fffe 1>2/fffe 2>fffd/fffe end");
    // 0 leads to 1 or 2, 1 to 3, 3 back to 0; nothing leads to 4.
    const TreePointer loop =
        MakeTree("Loop", 0, 0, {Step(1, 2), Step(3, kFalse), Step(kTrue, kFalse), Step(0, kTrue), Step(1, kTrue)});
    t.Equal("a loop with a lost node", Graph(*loop),
            "begin 0>1/2 1>3/fffe 3>0/fffd 3@2=>0@0 2>fffd/fffe lost:4 end");
    t.Equal("a loop's first node is a target", loop->IsJumpTarget(0), true);
    t.Equal("a node inside is a target", loop->IsJumpTarget(3), true);
    t.Equal("the lost node is none", loop->IsJumpTarget(4), false);
    t.Equal("a line's first node is none", line->IsJumpTarget(0), false);
    t.Equal("a node past the end is none", line->IsJumpTarget(3), false);
    const TreePointer self = MakeTree("Self", 0, 0, {Step(0, kTrue)});
    t.Equal("a node's jump to itself does not count", self->IsJumpTarget(0), false);
}

void Effects(Test &t)
{
    constexpr uint8_t kAnalysed = 1, kFirstEffect = 2, kSecondEffect = 4;
    constexpr uint16_t kBoth = 20, kFirst = 126, kSecond = 50; // primitives with these effects
    const auto one = [](uint16_t opcode) { return Node{opcode, {}, kTrue, kFalse}; };
    TreeWorld world;
    world.AddTree(0x100, "Harmless", 0, 0, {Expression(Temp(0), kExprAssign, Literal(1), kTrue)});
    world.AddTree(0x101, "First", 0, 0, {one(kFirst)});
    world.AddTree(0x102, "Second, two calls below", 0, 0, {Call(0x103, {}, kTrue, kFalse)});
    world.AddTree(0x103, "Second, one call below", 0, 0, {Call(0x104, {}, kTrue, kFalse)});
    world.AddTree(0x104, "Second", 0, 0, {one(kSecond)});
    if (!world.Start(t)) return;
    auto *const behavior = As<ifaces::cTSBehavior>(world.Behavior());

    struct Case {
        const char *name;
        std::vector<Node> nodes;
        int flags;
    };
    const Case cases[] = {
        {"no nodes", {}, kAnalysed},
        {"a call of a harmless tree", {Call(0x100, {}, kTrue, kFalse)}, kAnalysed},
        {"its own effect", {one(kSecond)}, kAnalysed | kSecondEffect},
        {"a primitive with both effects", {one(kBoth)}, kAnalysed | kFirstEffect | kSecondEffect},
        {"a called tree's effect", {Call(0x101, {}, kTrue, kFalse)}, kAnalysed | kFirstEffect},
        {"an effect three calls below", {Call(0x102, {}, kTrue, kFalse)}, kAnalysed | kSecondEffect},
        {"the effects of two called trees",
         {Call(0x101, {}, 1, kFalse), Call(0x102, {}, kTrue, kFalse)},
         kAnalysed | kFirstEffect | kSecondEffect},
    };
    for (const Case &c : cases) {
        const TreePointer tree = MakeTree(c.name, 0, 0, c.nodes);
        tree->AnalyseFlags(behavior);
        t.Equal(c.name, tree->GetFlags(), c.flags);
    }
}

void Copies(Test &t)
{
    const TreePointer source = MakeTree("Source", 2, 5,
                                        {Expression(Temp(3), kExprMultiply, Literal(-9), 1, kTrue),
                                         Call(0x1005, {Param(1)}, 0, kFalse)});
    source->SetTreeType(4);
    source->SetTreeVersion(0x01020304);
    source->SetCacheFlags(0x15);
    source->SetFlags(7);
    const TreePointer copy = MakeTree("Copy", 1, 1, {Step(kTrue, kTrue), Step(kTrue, kTrue), Step(kTrue, kTrue)});
    source->ExportTo(copy.get());
    t.Equal("the name stays", copy->GetName()->ToChar(), "Copy");
    t.Equal("the type", copy->GetTreeType(), 4);
    t.Equal("the parameters", copy->GetArgCount(), 2);
    t.Equal("the locals", copy->GetLocalCount(), 5);
    t.Equal("the version", Hex(copy->GetTreeVersion()), "0x01020304");
    t.Equal("the cache flags", copy->GetCacheFlags(), 0x15);
    t.Equal("the flags, to be analysed again", copy->GetFlags(), 6);
    if (!t.Equal("the nodes", copy->GetNodeCount(), 2)) return;
    t.Equal("an operand", static_cast<int16_t>(copy->GetNode(0)->GetOperand(1)), -9);
    t.Equal("a call", copy->GetNode(1)->GetOpcode(), 0x1005);

    // The header's fields through a record.
    const TreePointer loaded = NewTree();
    if (!t.True("Read", ReadTree(*loaded, TreeBytes(*copy)))) return;
    t.Equal("the type read", loaded->GetTreeType(), 4);
    t.Equal("the version read", Hex(loaded->GetTreeVersion()), "0x01020304");
    t.Equal("the cache flags read", loaded->GetCacheFlags(), 0x15);
    t.Equal("the flags read", loaded->GetFlags(), 6);
    t.Equal("the graph read", Graph(*loaded), "begin 0>1/fffd 1>0/fffe 1@1=>0@0 end");
}

} // namespace

Area TreeTests()
{
    return {"behavior trees",
            {{"the graph of the nodes", &Graphs},
             {"what a tree's nodes and calls may do", &Effects},
             {"a tree copied into another", &Copies}}};
}

} // namespace golden
