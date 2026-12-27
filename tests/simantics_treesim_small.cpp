// Differential tests for the small cTSTreeSim slots (queries on the stack, accessors, the shutdown) and for the trace log
// functions the interpreter calls (SimTraceLog), on the fake world of simantics_treesim.h.
#include "fuzz_helpers.h"
#include "simantics_treesim_world.h"

#include <stdexcept>
#include <string>

namespace {

using namespace tsw;

uint32_t PtrBits(const void *p)
{
    return Norm(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)));
}

SimTraceLog *Log()
{
    return SimTraceLog::Get();
}

void NoSetup(World &, uint32_t) {}

// GetPosition masks the tree word of the top frame: give it words with bit 14 set, and the "none" marker, among others.
void TopTreeWord(World &w)
{
    static const uint16_t words[] = {0x4000, 0x4001, 0x7fff, 0xffff, 0x8000, 0xc123, 0x0042};
    if (!Frames(w).empty()) reinterpret_cast<cTSTreeStackElem *>(Frames(w).back())->mTreeWord = words[gSeed % 7];
}

} // namespace

#define SMALL_TEST(name, rva, seeds, origCall, oursCall)                                                       \
    DIFF_TEST(TreeSim_##name, rva)                                                                             \
    {                                                                                                          \
        Stats st;                                                                                              \
        Compare(ctx, #name, seeds, NoSetup, [&](World &w) { return static_cast<uint32_t>(origCall); },        \
                [&](World &w) { return static_cast<uint32_t>(oursCall); }, st);                                \
        Report(#name, st);                                                                                     \
    }

#define ORIG(rva, Sig) SimSlot<Sig>(ctx, rva)

SMALL_TEST(ClearErrorCode, 0x5761d0, 3000, (ORIG(0x5761d0, void(__thiscall *)(void *))(Sim(w)), 0),
           (cTSTreeSimAdapters::ClearErrorCode(Sim(w), nullptr), 0))
SMALL_TEST(ClearResult, 0x577e70, 3000, (ORIG(0x577e70, void(__thiscall *)(void *))(Sim(w)), 0), (cTSTreeSimAdapters::ClearResult(Sim(w), nullptr), 0))
SMALL_TEST(GetResult, 0x5773f0, 3000, ORIG(0x5773f0, uint32_t(__thiscall *)(void *))(Sim(w)) & 0xffff, cTSTreeSimAdapters::GetResult(Sim(w), nullptr) & 0xffff)
SMALL_TEST(ReturnedTrue, 0x5772b0, 3000, ORIG(0x5772b0, uint32_t(__thiscall *)(void *))(Sim(w)) & 0xff, cTSTreeSimAdapters::ReturnedTrue(Sim(w), nullptr))
SMALL_TEST(GetStepLimit, 0x577360, 3000, ORIG(0x577360, uint32_t(__thiscall *)(void *))(Sim(w)), cTSTreeSimAdapters::GetStepLimit(Sim(w), nullptr))
SMALL_TEST(SetStepLimit, 0x5782d0, 3000, (ORIG(0x5782d0, void(__thiscall *)(void *, uint32_t))(Sim(w), gSeed * 7), 0),
           (cTSTreeSimAdapters::SetStepLimit(Sim(w), nullptr, static_cast<int32_t>(gSeed * 7)), 0))
SMALL_TEST(GetRunFlag, 0x5779b0, 3000, ORIG(0x5779b0, uint32_t(__thiscall *)(void *))(Sim(w)) & 0xff, cTSTreeSimAdapters::GetRunFlag(Sim(w), nullptr))

SMALL_TEST(GetTopFrame, 0x577040, 5000, PtrBits(ORIG(0x577040, void *(__thiscall *)(void *))(Sim(w))), PtrBits(cTSTreeSimAdapters::GetTopFrame(Sim(w), nullptr)))
SMALL_TEST(GetFrameAt, 0x577370, 8000, PtrBits(ORIG(0x577370, void *(__thiscall *)(void *, uint32_t))(Sim(w), gSeed % 7 - 1 + (gSeed & 0x400 ? 0x10000 : 0) + (gSeed & 0x200 ? 0x100 : 0))),
           PtrBits(cTSTreeSimAdapters::GetFrameAt(Sim(w), nullptr, static_cast<int32_t>(gSeed % 7 - 1 + (gSeed & 0x400 ? 0x10000 : 0) + (gSeed & 0x200 ? 0x100 : 0)))))
SMALL_TEST(NewFrame, 0x5761f0, 3000,
           ([&] {
               void *out = nullptr;
               const uint32_t ok = ORIG(0x5761f0, uint32_t(__thiscall *)(void *, uint32_t, void **))(Sim(w), 0x7a53b3dd, &out) & 0xff;
               return ok | PtrBits(out) << 1;
           }()),
           ([&] {
               void *out = nullptr;
               const uint32_t ok = cTSTreeSimAdapters::NewFrame(Sim(w), nullptr, 0x7a53b3dd, &out) & 0xff;
               return ok | PtrBits(out) << 1;
           }()))
SMALL_TEST(PrepareStack, 0x5779d0, 3000,
           (ORIG(0x5779d0, void(__thiscall *)(void *, uint32_t, void *))(Sim(w), gSeed & 15, gSeed & 1 ? static_cast<void *>(w.defaultArgs) : nullptr), 0),
           (cTSTreeSimAdapters::PrepareStack(Sim(w), nullptr, gSeed & 15, gSeed & 1 ? w.defaultArgs : nullptr), 0))
SMALL_TEST(GetPosition, 0x577060, 10000,
           ([&] {
               TopTreeWord(w);
               uint16_t out[2] = {0x1111, 0x2222};
               ORIG(0x577060, void(__thiscall *)(void *, uint16_t *, uint16_t *))(Sim(w), &out[0], &out[1]);
               return static_cast<uint32_t>(out[0]) << 16 | out[1];
           }()),
           ([&] {
               TopTreeWord(w);
               uint16_t out[2] = {0x1111, 0x2222};
               cTSTreeSimAdapters::GetPosition(Sim(w), nullptr, &out[0], &out[1]);
               return static_cast<uint32_t>(out[0]) << 16 | out[1];
           }()))
SMALL_TEST(FindOwnerBaseFrame, 0x577220, 10000, PtrBits(ORIG(0x577220, void *(__thiscall *)(void *))(Sim(w))),
           PtrBits(cTSTreeSimAdapters::FindOwnerBaseFrame(Sim(w), nullptr)))
SMALL_TEST(FindLastRealFrame, 0x5772e0, 10000, PtrBits(ORIG(0x5772e0, void *(__thiscall *)(void *))(Sim(w))),
           PtrBits(cTSTreeSimAdapters::FindLastRealFrame(Sim(w), nullptr)))
SMALL_TEST(GetCurrentOpcode, 0x5770e0, 10000, ORIG(0x5770e0, uint32_t(__thiscall *)(void *))(Sim(w)) & 0xffff,
           cTSTreeSimAdapters::GetCurrentOpcode(Sim(w), nullptr) & 0xffff)
SMALL_TEST(Detach, 0x578450, 5000, (ORIG(0x578450, void(__thiscall *)(void *))(Sim(w)), 0), (cTSTreeSimAdapters::Detach(Sim(w), nullptr), 0))
SMALL_TEST(QueryInterface, 0x577af0, 5000,
           ([&] {
               void *out = nullptr;
               const uint32_t iid = gSeed % 3 == 0 ? 0x3ac12b12u : (gSeed % 3 == 1 ? 1u : 0x99u);
               const uint32_t ok = ORIG(0x577af0, uint32_t(__thiscall *)(void *, uint32_t, void **))(Sim(w), iid, &out) & 0xff;
               return ok | PtrBits(out) << 1;
           }()),
           ([&] {
               void *out = nullptr;
               const uint32_t iid = gSeed % 3 == 0 ? 0x3ac12b12u : (gSeed % 3 == 1 ? 1u : 0x99u);
               const uint32_t ok = cTSTreeSimAdapters::QueryInterface(Sim(w), nullptr, iid, &out) & 0xff;
               return ok | PtrBits(out) << 1;
           }()))

// The slots whose bodies the game shares with other classes (never hooked): the game's table entry against ours.
DIFF_TEST(TreeSim_SharedSlots, 0x450fe0)
{
    struct SharedSlot {
        unsigned slot;
        uint32_t mask; // the bits of eax that are the result
    };
    static constexpr SharedSlot kShared[] = {{1, ~0u},  {2, ~0u},  {3, ~0u},   {4, ~0u},  {9, 0},   {17, 0xffff},
                                             {23, ~0u}, {25, ~0u}, {29, 0xff}, {34, ~0u}, {35, ~0u}};
    using Get = uint32_t(__thiscall *)(void *);
    void *const *const ours = vtpair::OurTable(cTSTreeSim::kVTable);
    if (!ours) {
        ctx.Fail("no table of ours is registered for cTSTreeSim");
        return;
    }
    const auto setup = [](World &w, uint32_t seed) {
        Sim(w)->mRefCount = 2 + seed % 3;
        Sim(w)->mErrorCode = static_cast<uint16_t>(seed * 40503u);
        Sim(w)->mLastBranch = static_cast<uint8_t>(seed * 7);
        Sim(w)->mStepCount = seed * 2654435761u;
    };
    const auto call = [](World &w, void *const *table) {
        for (const SharedSlot &s : kShared)
            gTrace.push_back(Norm(reinterpret_cast<Get>(table[s.slot])(Sim(w)) & s.mask));
        return 0u;
    };
    Stats st;
    Compare(
        ctx, "SharedSlots", 4000, setup, [&](World &w) { return call(w, shape::GameVTable(cTSTreeSim::kVTable)); },
        [&](World &w) { return call(w, ours); }, st);
    Report("SharedSlots", st);
}

// Slot 0 of the +4 table: the thunk to QueryInterface.
DIFF_TEST(TreeSim_UnknownFaceQuery, 0x577b17)
{
    void *const *const ours = vtpair::OurTable(cTSTreeSim::kUnknownVTable);
    if (!ours) {
        ctx.Fail("no table of ours is registered for cTSTreeSim's +4 face");
        return;
    }
    const auto call = [](World &w, void *const *table) {
        void *out = nullptr;
        const uint32_t iid = gSeed % 3 == 0 ? cTSTreeSim::kIidTreeSim : (gSeed % 3 == 1 ? 1u : 0x99u);
        void *const face = static_cast<cRZUnknown *>(Sim(w));
        const auto query = reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, void **)>(table[0]);
        gTrace.push_back(query(face, iid, &out) & 0xff);
        return PtrBits(out);
    };
    Stats st;
    Compare(
        ctx, "UnknownFaceQuery", 4000, NoSetup,
        [&](World &w) { return call(w, shape::GameVTable(cTSTreeSim::kUnknownVTable)); },
        [&](World &w) { return call(w, ours); }, st);
    Report("UnknownFaceQuery", st);
}

// ---- the trace log -------------------------------------------------------------------------------------------------

SMALL_TEST(SimTraceLog_IsActive, 0x526fb0, 2000, ORIG(0x526fb0, uint32_t(__thiscall *)(void *))(Log()) & 0xff, Log()->IsActive())
SMALL_TEST(SimTraceLog_LogCall, 0x526e20, 6000,
           (ORIG(0x526e20, void(__thiscall *)(void *, int32_t, int32_t, const char *))(Log(), static_cast<int16_t>(gSeed), static_cast<int16_t>(gSeed >> 4), "bhav42"), 0),
           (Log()->LogCall(static_cast<int16_t>(gSeed), static_cast<int16_t>(gSeed >> 4), "bhav42"), 0))
SMALL_TEST(SimTraceLog_LogErrored, 0x526be0, 3000, (ORIG(0x526be0, void(__thiscall *)(void *))(Log()), 0), (Log()->LogErrored(), 0))
// WriteIndent writes through the sink without testing it: the worlds without one are skipped on both sides.
SMALL_TEST(SimTraceLog_WriteIndent, 0x527540, 3000,
           (Log()->mSink ? (ORIG(0x527540, void(__thiscall *)(void *))(Log()), 0) : 0),
           (Log()->mSink ? (Log()->WriteIndent(), 0) : 0))

namespace {

void *FrameFor(World &w, uint32_t seed)
{
    std::mt19937 r(seed ^ 0x5eed5eedu);
    switch (r() % 5) {
    case 0: return nullptr;
    case 1: return &w.frame[kFrames - 1];
    default: return Frames(w)[r() % Frames(w).size()];
    }
}

// LogNode: the debug service's text for the node. The line is formatted into 256 bytes ("    Node text: ", the text and a
// newline), so 239 characters are the longest text it holds with its terminator. Longer ones are left out: 0x527245 is a
// plain _snprintf, which then writes no terminator, and the sink would read on into the original's own frame.
constexpr uint32_t kLongestNodeText = 239;
std::string gNodeText;
uint32_t gWholeLines = 0; // lines with a text the sink was given (both sides)

uint32_t __fastcall NodeText(void *self, void *, uint32_t owner, uint32_t treeId, uint32_t nodeIndex)
{
    Rec(self, 4, {owner, treeId, nodeIndex});
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gNodeText.c_str()));
}

// The log swallows every C++ error, not only the shorts the fakes of the shared world throw: here the sink throws other types.
uint32_t gSinkCalls = 0, gSinkThrowsAt = 0, gSinkThrew = 0;
uint32_t __fastcall SinkText(void *self, void *edx, uint32_t text)
{
    if (++gSinkCalls == gSinkThrowsAt) {
        ++gSinkThrew;
        gTrace.push_back(0xdead0002u);
        if (gSeed % 2) throw std::runtime_error("sink");
        throw 0x66;
    }
    if (reinterpret_cast<const char *>(static_cast<uintptr_t>(text))[0] == ' ') ++gWholeLines;
    return SkText(self, edx, text);
}

void SetUpLogNode(World &w, uint32_t seed)
{
    if (const uint32_t offset = fuzz::SeedOffset()) { // (Compare counts its seeds from 0)
        FreeWorld(w);
        Build(w, seed + offset);
    }
    std::mt19937 r(gSeed ^ 0x0de7e87u);
    gNodeText.assign(r() % 3 ? r() % (kLongestNodeText + 1) : kLongestNodeText - r() % 3, 'x');
    for (char &c : gNodeText) c = static_cast<char>(r() % 12 ? 'a' + r() % 26 : '%');
    w.vtDebug[4] = reinterpret_cast<void *>(&NodeText);
    w.vtSink[14] = reinterpret_cast<void *>(&SinkText);
    gSinkCalls = 0;
    gSinkThrowsAt = r() % 6 == 0 ? 1 + r() % 10 : 0;
}

// Any non-zero word means true.
uint32_t NodeResult()
{
    static constexpr uint32_t kResults[] = {0, 1, 0x100, 0, 0x80000000u, 2};
    return kResults[gSeed % 6];
}

} // namespace

DIFF_TEST(TreeSim_SimTraceLog_LogNode, 0x5270a0)
{
    gWholeLines = gSinkThrew = 0;
    Stats st;
    Compare(
        ctx, "SimTraceLog_LogNode", 40000, SetUpLogNode,
        [&](World &w) {
            ORIG(0x5270a0, void(__thiscall *)(void *, void *, uint32_t))(Log(), FrameFor(w, gSeed), NodeResult());
            return 0u;
        },
        [&](World &w) {
            Log()->LogNode(FrameFor(w, gSeed), NodeResult());
            return 0u;
        },
        st);
    Report("SimTraceLog_LogNode", st);
    fuzz::RequireOccurred(ctx, "a line with the node's text", gWholeLines, 2000);
    fuzz::RequireOccurred(ctx, "an error of another type than short", gSinkThrew, 2000);
}

// HasNoOperands (0x577990) reads a node parameter block directly, so it needs no world: blocks whose bytes +4..+0xb are
// all 0xff, ones with a single byte there that is not 0xff (every position), and random ones.
DIFF_TEST(TreeSim_HasNoOperands, 0x577990)
{
    auto original = ctx.Original<uint32_t(__thiscall *)(const void *)>(0x577990);
    std::mt19937 r(0x0b5e55edu);
    for (int i = 0; i < 4000; ++i) {
        uint8_t block[16];
        for (uint8_t &b : block) b = static_cast<uint8_t>(r());
        if (i % 3 != 2) {
            for (int k = 4; k < 12; ++k) block[k] = 0xff;
            if (i % 3 == 1) block[4 + r() % 8] = static_cast<uint8_t>(r() % 255);
        }
        const bool expected = (original(block) & 0xff) != 0;
        const bool ours = reinterpret_cast<const TreeNodeParam *>(block)->HasNoOperands();
        if (expected != ours) ctx.Fail("HasNoOperands case %d: original %d, ours %d", i, expected, ours);
    }
}
