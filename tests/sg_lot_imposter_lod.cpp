// Differential tests for scene-graph LOD queries (0xb61760 GetResourceNodeLods, 0xb616c0 ResourceNodeHasLod,
// 0x3a97f0 ObjectHasLod) and nTSSG::cObjectImposterCommand's real C++ vtable slots (0xdbb480).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/CommandParser.h"
#include "gz/cIGZString.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cDataListExtension.h"
#include "sg/cLotImposterDesignModes.h"
#include "sg/cLotImposterManager.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace sg_lod_test {

using LodVec = std::vector<int32_t, GZServiceAllocator<int32_t>>;

struct FakeDataList {
    void **vt;
    struct Entry {
        const char *name;
        std::string value;
    };
    std::vector<Entry> entries;
    std::vector<uint32_t> log;
};

static bool __fastcall FakeListGetString(FakeDataList *self, void *, const char *name, cIGZString *out)
{
    {
        difftest::NotCounted nc;
        self->log.push_back(18);
    }
    for (const auto &e : self->entries) {
        if (e.name && name && _stricmp(e.name, name) == 0) {
            out->FromChar(e.value.c_str());
            return true;
        }
    }
    return false;
}

static const char *__fastcall FakeListGetItemName(FakeDataList *self, void *, int32_t index)
{
    difftest::NotCounted nc;
    self->log.push_back(0x1600u | uint32_t(index & 0xff));
    if (index < 0 || size_t(index) >= self->entries.size()) return nullptr;
    return self->entries[size_t(index)].name;
}

static uint32_t __fastcall FakeListGetCount(FakeDataList *self, void *)
{
    difftest::NotCounted nc;
    self->log.push_back(26);
    return static_cast<uint32_t>(self->entries.size());
}

static void *gFakeListVT[28];
static void InitFakeListVT()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::memset(gFakeListVT, 0, sizeof(gFakeListVT));
    gFakeListVT[18] = reinterpret_cast<void *>(&FakeListGetString);
    gFakeListVT[22] = reinterpret_cast<void *>(&FakeListGetItemName);
    gFakeListVT[26] = reinterpret_cast<void *>(&FakeListGetCount);
}

static FakeDataList *gActiveList = nullptr;
static std::vector<uint32_t> *gFindLog = nullptr;
static void *gExpectedNode = nullptr;

static nGZSceneGraph::cIDataListExtension *__cdecl StandFindDataList(nGZSceneGraph::cICompositionTreeNode *node,
                                                                     const char *name,
                                                                     nGZSceneGraph::cIDataListExtension *after)
{
    difftest::NotCounted nc;
    if (gFindLog) {
        gFindLog->push_back(node == gExpectedNode ? 1u : 0u);
        gFindLog->push_back(name && std::strcmp(name, "GameData") == 0 ? 1u : 0u);
        gFindLog->push_back(after == nullptr ? 1u : 0u);
    }
    return reinterpret_cast<nGZSceneGraph::cIDataListExtension *>(gActiveList);
}

static void *__cdecl GameNew(size_t n) { return ::operator new(n); }
static void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Minimal fake tree node for ObjectHasLod (0x3a97f0): slot 0 QueryInterface, slot 2 Release, slot 38 GetNextSibling,
// slot 42 GetChildren.
struct FakeNode {
    void **vt;
    FakeNode *firstChild = nullptr;
    FakeNode *nextSibling = nullptr;
    FakeNode *qiTarget = nullptr;
    bool qiAnswer = false;
    bool qiWritesOut = true;
    int32_t refs = 0;
    FakeDataList *dataList = nullptr;
};

static std::vector<uint32_t> *gNodeLog = nullptr;

static bool __fastcall FakeNodeQI(FakeNode *self, void *, uint32_t iid, void **out)
{
    difftest::NotCounted nc;
    if (gNodeLog) gNodeLog->push_back(0x1000u ^ iid);
    if (self->qiWritesOut && out) *out = self->qiTarget;
    if (self->qiAnswer && self->qiTarget) ++self->qiTarget->refs;
    return self->qiAnswer;
}

static uint32_t __fastcall FakeNodeRelease(FakeNode *self, void *)
{
    difftest::NotCounted nc;
    if (gNodeLog) gNodeLog->push_back(0x2000u);
    --self->refs;
    return static_cast<uint32_t>(self->refs);
}

static FakeNode *__fastcall FakeNodeNextSibling(FakeNode *self, void *)
{
    difftest::NotCounted nc;
    if (gNodeLog) gNodeLog->push_back(0x3800u);
    return self->nextSibling;
}

static nGZSceneGraph::cChildRange *__fastcall FakeNodeGetChildren(FakeNode *self, void *,
                                                                  nGZSceneGraph::cChildRange *out)
{
    difftest::NotCounted nc;
    if (gNodeLog) gNodeLog->push_back(0x4200u);
    auto *first = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(self->firstChild);
    out->mCurrent = first;
    out->mBegin = first;
    out->mEnd = nullptr;
    return out;
}

static void *gFakeNodeVT[44];
static void InitFakeNodeVT()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::memset(gFakeNodeVT, 0, sizeof(gFakeNodeVT));
    gFakeNodeVT[0] = reinterpret_cast<void *>(&FakeNodeQI);
    gFakeNodeVT[2] = reinterpret_cast<void *>(&FakeNodeRelease);
    gFakeNodeVT[38] = reinterpret_cast<void *>(&FakeNodeNextSibling);
    gFakeNodeVT[42] = reinterpret_cast<void *>(&FakeNodeGetChildren);
}

static nGZSceneGraph::cIDataListExtension *__cdecl StandFindDataListByNode(nGZSceneGraph::cICompositionTreeNode *node,
                                                                           const char *name,
                                                                           nGZSceneGraph::cIDataListExtension *after)
{
    if (!node || !name || std::strcmp(name, "GameData") != 0 || after != nullptr) return nullptr;
    return reinterpret_cast<nGZSceneGraph::cIDataListExtension *>(reinterpret_cast<FakeNode *>(node)->dataList);
}

} // namespace sg_lod_test

DIFF_TEST(LotImposter_GetResourceNodeLods, 0xb61760)
{
    using namespace sg_lod_test;
    InitFakeListVT();
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn findList{0xaeb5b0, &nGZSceneGraph::FindDataList, &StandFindDataList};

    using Fn = void(__cdecl *)(nGZSceneGraph::cIResourceNode *, LodVec *);
    const Fn orig = ctx.Original<Fn>(0xb61760);

    static const char *const kLodStrings[] = {
        "", "0", "90", "-5", "15,30,90", "15, 30, 90", "90,", ",90", "1,2,3,4,5,6,7,8,9,10,11,12",
        "abc,42,-100,0", "123456789,90",
    };
    static const char *const kKeys[] = {"LODs", "lods", "LoDs", "Other", "LOD", nullptr};

    uint32_t dummyNode = 0;
    auto *const nodePtr = reinterpret_cast<nGZSceneGraph::cIResourceNode *>(&dummyNode);
    std::mt19937 gen(0xb61760u);

    for (uint32_t seed = 0; seed < 400; ++seed) {
        const bool nullNode = (seed % 17 == 0);
        const bool nullList = (seed % 11 == 0);
        const uint32_t count = seed % 5;
        const bool hasLods = (seed % 4 != 0);
        const uint32_t lodPos = count ? (gen() % count) : 0;
        const char *const lodKeyName = kKeys[gen() % 3];
        const char *const lodValue = kLodStrings[gen() % std::size(kLodStrings)];
        const uint32_t prefill = seed % 3;

        FakeDataList list{gFakeListVT};
        for (uint32_t i = 0; i < count; ++i) {
            if (hasLods && i == lodPos) {
                list.entries.push_back({lodKeyName, lodValue});
            } else {
                list.entries.push_back({kKeys[3 + (gen() % 3)], "ignored"});
            }
        }

        std::vector<int32_t> vals[2];
        std::vector<uint32_t> logs[2];
        long long blocks[2] = {};

        for (int side = 0; side < 2; ++side) {
            list.log.clear();
            std::vector<uint32_t> findLog;
            gFindLog = &findLog;
            gExpectedNode = nullNode ? nullptr : nodePtr;
            gActiveList = nullList ? nullptr : &list;

            difftest::AllocationCounter counter;
            {
                LodVec out;
                for (uint32_t p = 0; p < prefill; ++p) out.push_back(int32_t(100 + p));
                if (side == 0) orig(nullNode ? nullptr : nodePtr, &out);
                else nTSSG::GetResourceNodeLods(nullNode ? nullptr : nodePtr, &out);
                difftest::NotCounted nc;
                vals[side].assign(out.begin(), out.end());
            }
            blocks[side] = counter.Blocks();
            logs[side] = findLog;
            logs[side].insert(logs[side].end(), list.log.begin(), list.log.end());
        }
        gFindLog = nullptr;
        ++ctx.cases;
        if (vals[0] != vals[1] || logs[0] != logs[1] || blocks[0] != blocks[1]) {
            ctx.Fail("seed %u: vals(%zu vs %zu) logs(%zu vs %zu) blocks(%lld vs %lld)", seed, vals[0].size(),
                     vals[1].size(), logs[0].size(), logs[1].size(), blocks[0], blocks[1]);
            return;
        }
    }
}

DIFF_TEST(LotImposter_ResourceNodeHasLod, 0xb616c0)
{
    using namespace sg_lod_test;
    InitFakeListVT();
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn findList{0xaeb5b0, &nGZSceneGraph::FindDataList, &StandFindDataList};

    using Fn = uint8_t(__cdecl *)(nGZSceneGraph::cIResourceNode *, int32_t);
    const Fn orig = ctx.Original<Fn>(0xb616c0);

    static const char *const kLodStrings[] = {"", "90", "15,30,90", "-5,0,42", "1,2,3,4,5,6,7,8,9"};
    static const int32_t kQueryLods[] = {-5, 0, 1, 15, 30, 42, 90, 99, 9};
    uint32_t dummyNode = 0;
    auto *const nodePtr = reinterpret_cast<nGZSceneGraph::cIResourceNode *>(&dummyNode);
    int hitTrue = 0, hitFalse = 0;

    for (uint32_t i = 0; i < std::size(kLodStrings) * std::size(kQueryLods) + 2; ++i) {
        const bool nullNode = (i == 0);
        const bool noList = (i == 1);
        const char *const text = kLodStrings[(i / std::size(kQueryLods)) % std::size(kLodStrings)];
        const int32_t lod = kQueryLods[i % std::size(kQueryLods)];

        FakeDataList list{gFakeListVT};
        list.entries.push_back({"LODs", text});
        gExpectedNode = nullNode ? nullptr : nodePtr;
        gActiveList = noList ? nullptr : &list;

        bool res[2] = {};
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            res[side] = side == 0 ? (orig(nullNode ? nullptr : nodePtr, lod) != 0)
                                  : nTSSG::ResourceNodeHasLod(nullNode ? nullptr : nodePtr, lod);
            blocks[side] = counter.Blocks();
        }
        ++ctx.cases;
        if (res[0] != res[1] || blocks[0] != blocks[1]) {
            ctx.Fail("case %u (text='%s', lod=%d): res %d vs %d, blocks %lld vs %lld", i, text, lod, int(res[0]),
                     int(res[1]), blocks[0], blocks[1]);
            return;
        }
        if (res[0]) ++hitTrue;
        else ++hitFalse;
    }
    if (hitTrue < 8 || hitFalse < 10) ctx.Fail("coverage: true=%d false=%d", hitTrue, hitFalse);
}

DIFF_TEST(LotImposter_ObjectHasLod, 0x3a97f0)
{
    using namespace sg_lod_test;
    InitFakeListVT();
    InitFakeNodeVT();
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn findList{0xaeb5b0, &nGZSceneGraph::FindDataList, &StandFindDataListByNode};

    using Fn = uint8_t(__cdecl *)(nGZSceneGraph::cICompositionTreeNode *, int32_t);
    const Fn orig = ctx.Original<Fn>(0x3a97f0);

    std::mt19937 gen(0x3a97f0u);
    static const char *const kLods[] = {"", "15,30", "90", "10,90,100"};
    int hitTrue = 0, hitFalse = 0;

    for (uint32_t seed = 0; seed < 300; ++seed) {
        const bool nullObj = (seed % 20 == 0);
        const uint32_t nChildren = seed % 5;
        const int32_t targetLod = (seed % 3 == 0) ? 90 : ((seed % 3 == 1) ? 30 : 77);

        FakeDataList lists[4];
        for (auto &l : lists) l.vt = gFakeListVT;
        bool qiAns[4] = {};
        bool qiWr[4] = {};
        for (uint32_t c = 0; c < nChildren; ++c) {
            lists[c].entries.push_back({"LODs", kLods[gen() % std::size(kLods)]});
            qiAns[c] = (gen() % 3 != 0);
            qiWr[c] = (gen() % 4 != 0);
        }

        bool res[2] = {};
        std::vector<uint32_t> logs[2];
        int32_t refsOut[2][4] = {};
        long long blocks[2] = {};

        for (int side = 0; side < 2; ++side) {
            FakeNode parent{gFakeNodeVT};
            FakeNode children[4];
            for (uint32_t c = 0; c < nChildren; ++c) {
                children[c] = FakeNode{gFakeNodeVT};
                children[c].qiTarget = &children[c];
                children[c].qiAnswer = qiAns[c];
                children[c].qiWritesOut = qiWr[c];
                children[c].dataList = &lists[c];
                if (c + 1 < nChildren) children[c].nextSibling = &children[c + 1];
            }
            if (nChildren > 0) parent.firstChild = &children[0];

            logs[side].clear();
            gNodeLog = &logs[side];
            auto *const arg = nullObj ? nullptr : reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&parent);
            difftest::AllocationCounter counter;
            res[side] = side == 0 ? (orig(arg, targetLod) != 0) : nTSSG::ObjectHasLod(arg, targetLod);
            blocks[side] = counter.Blocks();
            for (uint32_t c = 0; c < nChildren; ++c) refsOut[side][c] = children[c].refs;
        }
        gNodeLog = nullptr;
        ++ctx.cases;
        bool refsMatch = true;
        for (uint32_t c = 0; c < nChildren; ++c)
            if (refsOut[0][c] != refsOut[1][c]) refsMatch = false;
        if (res[0] != res[1] || logs[0] != logs[1] || !refsMatch || blocks[0] != blocks[1]) {
            ctx.Fail("seed %u: res %d vs %d, logs %zu vs %zu, refsMatch %d, blocks %lld vs %lld", seed, int(res[0]),
                     int(res[1]), logs[0].size(), logs[1].size(), int(refsMatch), blocks[0], blocks[1]);
            return;
        }
        if (res[0]) ++hitTrue;
        else ++hitFalse;
    }
    if (hitTrue < 30 || hitFalse < 30) ctx.Fail("coverage: true=%d false=%d", hitTrue, hitFalse);
}

// Verifies all slots of nTSSG::cObjectImposterCommand's real C++ vtable (0xdbb480).
DIFF_TEST(LotImposter_ObjectImposterCommandSlots, 0x369500)
{
    auto *cmd = new nTSSG::cObjectImposterCommand();
    nGZCommandParser::cICommand *iface = cmd;
    ++ctx.cases;

    // Slot 5: GetName
    if (std::strcmp(iface->GetName(), "objectImposter") != 0) {
        ctx.Fail("GetName='%s'", iface->GetName());
        delete cmd;
        return;
    }
    // Slots 6, 7, 8: GetHelp, ChecksSwitches, GetLevelOffset
    if (iface->GetHelp(0) != nullptr || iface->ChecksSwitches() != false || iface->GetLevelOffset() != 0) {
        ctx.Fail("base slots mismatch");
        delete cmd;
        return;
    }
    // Slot 3: SetContext (0x369510) stores parser and state as given
    auto *fakeParser = reinterpret_cast<nGZCommandParser::cIBaseParser *>(0x12345678u);
    void *fakeState = reinterpret_cast<void *>(0x87654321u);
    iface->SetContext(fakeParser, fakeState);
    if (cmd->mParser != fakeParser || cmd->mState != fakeState) {
        ctx.Fail("SetContext: parser=%p state=%p", cmd->mParser, cmd->mState);
        delete cmd;
        return;
    }
    // Slots 0, 1, 2: QueryInterface, AddRef, Release (deletes on 0)
    void *out = nullptr;
    if (!iface->QueryInterface(nGZCommandParser::cICommand::kIid, &out) || out != iface || cmd->mRefCount != 1) {
        ctx.Fail("QueryInterface(cICommand) failed");
        delete cmd;
        return;
    }
    if (iface->QueryInterface(0xdeadbeefu, &out) || iface->QueryInterface(1, nullptr)) {
        ctx.Fail("QueryInterface negative case failed");
        delete cmd;
        return;
    }
    if (iface->AddRef() != 2 || iface->Release() != 1 || iface->Release() != 0) {
        ctx.Fail("AddRef/Release mismatch");
        return;
    }
}
