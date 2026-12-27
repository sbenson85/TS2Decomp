// The interpreter's recording of trees (TreeReplay.h): a tree marked replayable runs once for each set of arguments; the
// next call with the same ones takes the recorded exit.
#include "areas.h"
#include "sim_world.h"

#include "simantics/TreeReplay.h"

namespace golden {
namespace {

enum TreeFlag { kReplayable = 8, kAnyStackObject = 0x10 };

// A tree that counts its runs in attribute 5, leaves twice its parameter in temps 2 and 3, and answers whether the
// parameter is above ten; and a tree that calls it.
class Recording {
public:
    explicit Recording(uint32_t flags) : mSelf(mWorld.AddObject())
    {
        mWorld.AddObject();
        mWorld.AddObject();
        cTSBehaviorTree &checked = mWorld.AddTree(0x1001, 1, 0,
                                                  {
                                                      Expression(MyAttribute(5), kExprAdd, Literal(1), 1),
                                                      Expression(Temp(2), kExprAssign, Param(0), 2),
                                                      Expression(Temp(2), kExprMultiply, Literal(2), 3),
                                                      Expression(Temp(3), kExprAssign, Temp(2), 4),
                                                      Expression(Param(0), kExprGreater, Literal(10), kTrue, kFalse),
                                                  });
        checked.SetFlags(flags);
        checked.SetCacheFlags(1 << 2); // temp 2 is its result
        mWorld.AddTree(0x1000, 1, 0, {golden::Call(0x1001, {Param(0)}, kTrue, kFalse)});
        mSelf.mTreeSim.mRecording = 1;
    }

    // The exit, how often the tree has run, and temps 2 and 3, which are cleared before.
    std::string Call(int argument, int stackObject = 2)
    {
        mSelf.mTemps[2] = mSelf.mTemps[3] = 0;
        const std::string exit = mWorld.Call(mSelf, 0x1000, {argument}, stackObject);
        return exit + ", run " + std::to_string(mSelf.mAttributes[5]) + ", " + std::to_string(mSelf.mTemps[2]) + " " +
               std::to_string(mSelf.mTemps[3]);
    }
    SimObject &Self() { return mSelf; }

private:
    SimWorld mWorld;
    SimObject &mSelf;
};

void Recorded(Test &t)
{
    Recording tree(kReplayable);
    t.Equal("the first call", tree.Call(12), "true, run 1, 24 24");
    t.Equal("the same again: only its result comes back", tree.Call(12), "true, run 1, 24 0");
    t.Equal("another argument", tree.Call(4), "false, run 2, 8 8");
    t.Equal("the false exit again", tree.Call(4), "false, run 2, 8 0");
    t.Equal("the first argument again", tree.Call(12), "true, run 2, 24 0");
    t.Equal("another stack object", tree.Call(12, 3), "true, run 3, 24 24");
    t.Equal("that one again", tree.Call(12, 3), "true, run 3, 24 0");
    tree.Self().mTreeSim.ClearReplayCache(0);
    t.Equal("after forgetting", tree.Call(12), "true, run 4, 24 24");
}

void AnyStackObject(Test &t)
{
    Recording tree(kReplayable | kAnyStackObject);
    t.Equal("the first call", tree.Call(12), "true, run 1, 24 24");
    t.Equal("the stack object does not matter", tree.Call(12, 3), "true, run 1, 24 0");
    t.Equal("the argument does", tree.Call(11, 3), "true, run 2, 22 22");
}

void NotRecorded(Test &t)
{
    Recording plain(0);
    t.Equal("a tree that is not marked", plain.Call(12), "true, run 1, 24 24");
    t.Equal("runs again", plain.Call(12), "true, run 2, 24 24");
    Recording marked(kReplayable);
    marked.Self().mTreeSim.mRecording = 0;
    t.Equal("a marked tree while nothing is recorded", marked.Call(12), "true, run 1, 24 24");
    t.Equal("runs again too", marked.Call(12), "true, run 2, 24 24");
    marked.Self().mTreeSim.mRecording = 1;
    t.Equal("nothing had been kept", marked.Call(12), "true, run 3, 24 24");
}

void Table(Test &t)
{
    TreeReplayMap table;
    const auto key = [](uint32_t i) { return TreeReplayKey{0x1000 + i * 7, i << 16 | (i % 3)}; };
    const auto add = [&](uint32_t i) {
        TreeReplayMap::InsertResult inserted{};
        const TreeReplayKey added = key(i);
        table.Insert(&inserted, &added);
        return inserted;
    };
    t.True("empty", table.Find(key(0)) == nullptr);
    t.Equal("eight buckets", table.mBucketCount, 8);
    for (uint32_t i = 0; i < 8; ++i) add(i).mNode->mRows.push_back({{static_cast<uint16_t>(i)}, i % 2, {}});
    t.Equal("eight keys fit", table.mBucketCount, 8);
    for (uint32_t i = 8; i < 40; ++i) add(i).mNode->mRows.push_back({{static_cast<uint16_t>(i)}, i % 2, {}});
    t.Equal("the ninth made it grow eightfold", table.mBucketCount, 64);
    t.Equal("the keys", table.mList.mSize, 40);
    for (uint32_t i = 0; i < 40; ++i) {
        TreeReplayNode *const node = table.Find(key(i));
        if (!t.True("key " + std::to_string(i) + " is found", node != nullptr)) continue;
        t.Equal("its rows " + std::to_string(i), node->mRows.size(), 1);
        t.Equal("its argument " + std::to_string(i), node->mRows[0].mArgs[0], i);
        t.Equal("its exit " + std::to_string(i), node->mRows[0].mResult, i % 2);
    }
    const auto again = add(5);
    t.Equal("a key is added once", static_cast<bool>(again.mInserted), false);
    t.True("the node it has", again.mNode == table.Find(key(5)));
    t.True("a key that differs in one half", table.Find({key(5).mTreeIdentity, key(6).mCallSite}) == nullptr);
    table.Clear();
    t.Equal("cleared", table.mList.mSize, 0);
    t.True("nothing is found", table.Find(key(5)) == nullptr);
    t.Equal("and it can be filled again", static_cast<bool>(add(5).mInserted), true);
}

} // namespace

Area ReplayTests()
{
    return {"Recorded trees", {
        {"a recorded tree runs once for each call", &Recorded},
        {"a recorded tree for any stack object", &AnyStackObject},
        {"trees that are not recorded", &NotRecorded},
        {"the table of recorded calls", &Table},
    }};
}

} // namespace golden
