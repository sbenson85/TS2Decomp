#pragma once
// The world trees run in: a package of trees, the objects that run them, and the game's step per tick. The services around
// the interpreter are bhav_run_env.h's.
#include "areas.h"
#include "tree_builder.h"

#include "tests/core/package.h"

#include "bhav_run_env.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

// Caches of services this environment stands in for (as standalone/bhav_run.cpp has them).
TS2_OWNED_STATIC(void *, 10cc288); // standalone/owned_statics.cpp
TS2_OWNED_STATIC(void *, 10cc290); // GetCachedSingletonC
TS2_OWNED_STATIC(void *, 10f51b4); // GetCachedSoundProbe

namespace golden {

class TreeWorld {
public:
    TreeWorld() : mFile(".package") {}
    ~TreeWorld()
    {
        mRuntime.ObjectTable().Clear();
        mObjects.clear();
        if (mBehavior) mBehavior->Release();
        mRuntime.Shutdown();
        ts2_rva_10cc288 = nullptr;
        ts2_rva_10cc290 = nullptr;
        ts2_rva_10f51b4 = nullptr;
    }
    TreeWorld(const TreeWorld &) = delete;
    TreeWorld &operator=(const TreeWorld &) = delete;

    // Trees from 0x1000 are the objects' own; the others are everybody's.
    void AddTree(uint16_t id, const char *name, uint8_t params, uint8_t locals, const std::vector<Node> &nodes)
    {
        mTrees.push_back({id, TreeBytes(*MakeTree(name, params, locals, nodes))});
    }

    bool Start(Test &t)
    {
        {
            const Package package(mFile.Path(), Package::Access::kWrite);
            for (const TreeRecord &tree : mTrees) {
                const uint32_t group = tree.id < 0x1000 ? bhavrun::kGroupGlobal : kPrivateGroup;
                if (!package.Write({bhavrun::kTypeBhav, group, tree.id, 0}, tree.bytes)) {
                    t.Fail("cannot write tree " + Hex(tree.id));
                    return false;
                }
            }
        }
        if (!mRuntime.Start(mFile.Path())) {
            t.Fail(mRuntime.Error());
            return false;
        }
        mBehavior = mRuntime.MakeBehavior(kPrivateGroup, "Test object");
        return true;
    }

    // A new object; ids count from 1.
    bhavrun::BhavObject &AddObject()
    {
        const auto id = static_cast<uint16_t>(mObjects.size() + 1);
        mObjects.push_back(std::make_unique<bhavrun::BhavObject>(id, &mRuntime.ObjectTable()));
        mRuntime.ObjectTable().Register(id, mObjects.back().get());
        return *mObjects.back();
    }

    // Runs a tree to its end; answers what it returned.
    bool Call(bhavrun::BhavObject &self, uint16_t tree, std::array<int, 4> params = {}, uint16_t stackObject = 0)
    {
        uint16_t words[8] = {};
        for (size_t i = 0; i < params.size(); ++i) words[i] = static_cast<uint16_t>(params[i]);
        self.mTreeSim.ClearErrorCode();
        self.mTreeSim.ResetStats();
        return self.mTreeSim.CallTree(Behavior(), stackObject, tree, self.mObjectId, 0, words, 0, 0) != 0;
    }

    // Puts a tree on an object's empty stack, for Tick to run.
    void Begin(bhavrun::BhavObject &self, uint16_t tree, int param)
    {
        // The bottom frame has no tree: the run is over when it is on top again.
        void *made = nullptr;
        self.mTreeSim.NewFrame(cTSTreeStackElem::kIidFrame, &made);
        auto *const bottom = static_cast<cTSTreeStackElem *>(made);
        bottom->SetResumeState(1);
        bottom->SetTreeId(0xffffffffu);
        self.mTreeSim.GetStack()->Push(bottom, 0, nullptr);
        bottom->Release();
        uint16_t params[8] = {static_cast<uint16_t>(param)};
        self.mTreeSim.PushTree(Behavior(), params, tree, 0, self.mObjectId, self.mObjectId, 0);
    }

    enum class Outcome { kWaits, kEnds, kGoesOn };

    // Runs the object's tree as the game does each tick: until it waits or ends.
    static Outcome Tick(bhavrun::BhavObject &self)
    {
        for (int step = 0; step < 1000; ++step) {
            cTSTreeStackElem *const top = self.mTreeSim.GetTopFrame();
            if (top->GetTreeId() == -1) return Outcome::kEnds;
            if (self.mTreeSim.DoNodeAction(top, 0) != cTSTreeSim::kStepContinue) return Outcome::kWaits;
        }
        return Outcome::kGoesOn;
    }

    ifaces::TreeOwner *Behavior() { return As<ifaces::TreeOwner>(mBehavior); }

private:
    static constexpr uint32_t kPrivateGroup = 0x7f0d0001;

    struct TreeRecord {
        uint16_t id;
        std::vector<uint8_t> bytes;
    };

    TemporaryFile mFile;
    std::vector<TreeRecord> mTrees;
    bhavrun::BhavRuntime mRuntime;
    cTSBehavior *mBehavior = nullptr;
    std::vector<std::unique_ptr<bhavrun::BhavObject>> mObjects;
};

} // namespace golden
