// Differential tests for cTSObjectProbe and its records (src/ts/cTSObjectProbe.h): Create, the deleting destructor, every slot
// through the side's own vtable (tests/ts_resource_faces.h), sequences of the recording slots, and the records' own members.
//
// The stopwatches run for real over a counter the test advances: the image's reader 0x1c95c4 is stood in for, ours goes through
// cRZStopwatch::sPerformanceCounterOverride; the scales and the overhead are set. The simulator is a fake whose tick count the
// test scripts. Compared: the results, the whole object (the 300 frames with their trees, steps, names and watches; the samples
// written), the vector capacities, the calls on the fakes and on the object itself, and what is left on the heap.
//
// Results are compared at the width of their type (a bool in al).
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// - 0x4de6c0 (Create): allocation failure is not injected, so its null return (0x4de6f4) is not compared; neither are the frame
//   times before they are written (0x4de729 stores the block as operator new[] left it) and the average before
//   GetAverageFrameTime computes it (0x4de9a9 is its only store; ours starts at 0).
// - 0xc0bb3a, 0xc0ba76, 0x4dd9f0 (the records' constructors and the tree's copy): cRZStopwatch::mUnused is not compared: the
//   watch's constructor never writes it (called at 0xc0bb5f and 0xc0ba9f), and the copy carries the garbage along (0x4dda97).
// - 0x4ddd80 (the deleting destructor): the fields of an object destroyed but not freed are not compared; its caller, Release,
//   passes 1 and frees it (0x4ddda5 tests the flag).
#include "ts_resource_faces.h"

#include "rz/cRZStopwatch.h"
#include "ts/cTSObjectProbe.h"

#include <memory>
#include <new>

namespace {
using namespace resfx;
using svcfx::F;
using Probe = cTSObjectProbe;

Face<0x20> &ProbeFace()
{
    static Face<0x20> face(Probe::kVTable, {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 4, 0, 0, 1, 1});
    if (!face.OursTable()) {
        Probe *probe = Probe::Create();
        face.SetOurs(shape::VTableAt(probe, 0));
        delete probe;
    }
    return face;
}
const vtpair::Entry kProbePairs[] = {
    {"cTSObjectProbe", Probe::kVTable, [] { return static_cast<const void *>(ProbeFace().OursTable()); }},
};
REGISTER_VT_PAIRS(kProbePairs);

enum : unsigned { kGlobals, kSimulator };

uint64_t gNow; // moves on with every reading, so that a call's readings are told apart
int32_t __cdecl StandCounter(uint64_t *out)
{
    *out = gNow;
    gNow += 7;
    return 1;
}
void StandCounterOurs(uint64_t *out) { StandCounter(out); }

// The game's cells and the counter, for a test's whole scope.
struct World {
    svcfx::Globals globals;
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&StandCounter)};
    World()
    {
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
        for (uint32_t i = 0; i < 5; ++i) globals.SetWord(cRZStopwatch::kScalesRva + 4 * i, i == 1 ? 0x40000000 : 0x3f800000); // mode 3: 2.0f
        globals.SetWord(cRZStopwatch::kOverheadRva, 1);
        globals.SetWord(cRZStopwatch::kOverheadRva + 4, 0);
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        ProbeFace(); // learnt before any recorder runs
        svcfx::gEv.reserve(1 << 14);
    }
    ~World() { cRZStopwatch::sPerformanceCounterOverride = nullptr; }
    static void BeginSide()
    {
        svcfx::ResetAll();
        F(kGlobals).Set(3, "", &F(kSimulator));
        F(kSimulator).Set(18, "", 0x1000);
        gNow = 0x500000000ull;
    }
};

Probe *New(difftest::Context &ctx, int side)
{
    return side ? Probe::Create() : ctx.Original<Probe *(__cdecl *)()>(0x4de6c0)();
}
void Free(Probe *t)
{
    shape::VTableAt(t, 0) = const_cast<void **>(ProbeFace().OursTable());
    delete t;
}

void Capture(Blob &b, const cRZStopwatch &watch)
{
    b.insert(b.end(), {uint32_t(watch.mMode), uint32_t(watch.mStart), uint32_t(watch.mStart >> 32), uint32_t(watch.mAccumulated),
                       uint32_t(watch.mAccumulated >> 32)});
}
void Capture(Blob &b, const ObjectProbeStats &s)
{
    b.push_back(uint32_t(s.mId));
    AddString(b, s.mName);
    b.insert(b.end(), {s.mCalls, s.mCount, s.mFlaggedCalls, s.mElapsed, s.mUnidentified34, s.mUnidentified36, uint32_t(s.mLongest)});
}
void Capture(Blob &b, const ObjectProbeTree &tree)
{
    b.push_back(uint32_t(tree.mSteps.size()));
    b.push_back(uint32_t(tree.mSteps.capacity()));
    for (const auto &step : tree.mSteps) Capture(b, step);
    Capture(b, tree.mStepTimer);
    b.push_back(tree.mUnidentified28);
    Capture(b, tree.mStats);
    Capture(b, tree.mTimer);
}
void Capture(Blob &b, const ObjectProbeFrame &frame)
{
    b.push_back(uint32_t(frame.mTrees.size()));
    b.push_back(uint32_t(frame.mTrees.capacity()));
    for (const auto &tree : frame.mTrees) Capture(b, tree);
    Capture(b, frame.mUnidentified10);
    Capture(b, frame.mUnidentified28);
    b.insert(b.end(), {uint32_t(frame.mUnidentified40), uint32_t(frame.mCurrentTree), uint32_t(frame.mTime)});
}
// `frames`: all of them, or the current one and its neighbours.
void Capture(Blob &b, const Probe *t, bool frames)
{
    b.insert(b.end(), {ProbeFace().Code(shape::Word(t, 0)), t->mRefCount});
    Capture(b, t->mFrameTimer);
    b.insert(b.end(), {uint32_t(t->mFrameTimeCount), uint32_t(t->mFrameTimeCapacity), *reinterpret_cast<const uint8_t *>(&t->mAverageStale),
                       uint32_t(t->mFrames.size()), uint32_t(t->mFrames.capacity()), uint32_t(t->mFrameIndex),
                       *reinterpret_cast<const uint8_t *>(&t->mDisabled)});
    const auto addDouble = [&](double value) {
        uint32_t w[2];
        std::memcpy(w, &value, 8);
        b.insert(b.end(), {w[0], w[1]});
    };
    if (!t->mAverageStale) addDouble(t->mAverageFrameTime);
    for (int32_t i = 0; i < t->mFrameTimeCount && i < t->mFrameTimeCapacity; ++i) addDouble(t->mFrameTimes[i]);
    const auto count = int32_t(t->mFrames.size());
    if (frames)
        for (const auto &frame : t->mFrames) Capture(b, frame);
    else
        for (int32_t i = -1; i <= 1; ++i) Capture(b, t->mFrames[(t->mFrameIndex + count + i) % count]);
}
void AddEvents(Blob &b)
{
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}
// Blocks and bytes a call left allocated (a frame's destruction frees more blocks than a FreeRecorder lists).
void AddHeap(Blob &b, const difftest::AllocationCounter &counter)
{
    b.insert(b.end(), {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

const char *const kNames[] = {"unknown tree", "", "Main", "main", "Eat - a name past the sixteen of a short string", "Sleep"};

using Void = void(__thiscall *)(Probe *);
// One recording call; `kind` is the slot.
void Record(void *const *table, Probe *t, unsigned slot, std::mt19937 &r, unsigned names)
{
    if (slot == 14) Slot<void(__thiscall *)(Probe *, int32_t)>(table, 14)(t, int32_t(r() % (r() % 8 && names ? 6 : 200)) - 1);
    else if (slot == 15) {
        cRZString name(kNames[r() % std::size(kNames)]);
        if (names) name.mString = "tree " + std::to_string(r() % names);
        const uint32_t a = r(), c = r();
        Slot<void(__thiscall *)(Probe *, const cRZString *, uint32_t, uint32_t, uint32_t)>(table, 15)(t, &name, a, c, r() & 1);
    } else if (slot == 8) Slot<double(__thiscall *)(Probe *)>(table, 8)(t); // its value: TSObjectProbe_Slots; what it stores: Capture
    else
        Slot<Void>(table, slot)(t);
}
} // namespace

DIFF_TEST(TSObjectProbe_Create, 0x4de6c0)
{
    World world;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        world.BeginSide();
        DirtyHeap(Probe::kSize);
        DirtyHeap(sizeof(ObjectProbeFrame) * Probe::kFrames);
        difftest::AllocationCounter made;
        Probe *t = New(ctx, side);
        made.Stop();
        Blob &b = blobs[side];
        AddHeap(b, made);
        if (t) Capture(b, t, true), Free(t);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
    ++ctx.cases;
    if (blobs[0].size() < 300 * 50) ctx.Fail("not 300 frames: %zu words", blobs[0].size());
}

// Slot 19 (0x4ddd80): the frames and the frame times freed, the block by bit 0.
DIFF_TEST(TSObjectProbe_DeletingDestructor, 0x4ddd80)
{
    World world;
    ProbeFace().Expect(ctx, 19, 0x4ddd80);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r = Rng(seed, 3);
            world.BeginSide();
            Probe *t = New(ctx, side);
            for (unsigned i = 0; i < 20; ++i) Record(ProbeFace().Table(side), t, 6 + r() % 11 % 3 * 4 + (r() & 1), r, 5); // slots 6, 7, 10, 11, 14, 15
            const uint32_t flags = seed & 1;
            difftest::AllocationCounter counter;
            void *res = Slot<void *(__thiscall *)(void *, uint32_t)>(ProbeFace().Table(side), 19)(t, flags);
            counter.Stop();
            blobs[side].push_back(res == t);
            AddHeap(blobs[side], counter);
            if (!flags) ::operator delete(t);
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// The slots that record nothing: 0 to 5, 8, 17 and 18, each from laid fields.
DIFF_TEST(TSObjectProbe_Slots, 0x4de910)
{
    static const uint32_t rvas[] = {0x4dea80, 0x148fb0, 0x44cc60, 0x4dea70, 0x4deae0, 0x4dea60, 0x4ddec0, 0x4de550, 0x4de910, 0x4dde00,
                                    0x4dde00, 0x4dde30, 0x4de2d0, 0x4dde70, 0x4de380, 0x4de010, 0x4de640, 0x4de2b0, 0x4dea20};
    static const uint32_t iids[] = {0, 1, 2, Probe::kIid, Probe::kIid - 1, Probe::kIid + 1};
    World world;
    const Face<0x20> &face = ProbeFace();
    for (unsigned slot = 0; slot < std::size(rvas); ++slot) face.Expect(ctx, slot, rvas[slot]);
    for (unsigned slot : {0, 1, 3, 4, 5, 8, 17, 18}) {
        world.BeginSide();
        Probe *objects[2] = {New(ctx, 0), New(ctx, 1)};
        for (uint32_t k = 0; k < 150; ++k) {
            const uint32_t seed = slot * 1000 + k;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed, 11);
                Probe *t = objects[side];
                static const int32_t counts[] = {0, 1, 3, 4, 5, 299, 300, 301, 70000};
                t->mRefCount = r();
                t->mDisabled = r() % 2;
                t->mFrameIndex = int32_t(r() % 1000);
                t->mFrameTimeCount = r() % 2 ? counts[r() % 9] : int32_t(r() % 400);
                t->mAverageStale = r() % 3 != 0;
                t->mAverageFrameTime = double(int32_t(r())) / 1024;
                const uint32_t scale = r() % 3 ? 5000 : 0x7fffffff;
                for (int32_t i = 0; i < Probe::kFrames; ++i) t->mFrameTimes[i] = r() % scale;
                face.Dress(t, 0, side);
                const uint32_t iid = iids[r() % std::size(iids)];
                const int32_t offset = r() % 4 ? int32_t(r() % 700) - 350 : int32_t(r());
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                void *const *table = face.Table(side);
                Blob &b = blobs[side];
                svcfx::gEv.clear();
                uint32_t res = 0;
                switch (slot) {
                case 0: res = Slot<bool(__thiscall *)(Probe *, uint32_t, void **)>(table, 0)(t, iid, &out); break;
                case 5: res = Slot<bool(__thiscall *)(Probe *)>(table, 5)(t); break;
                case 8: {
                    const double average = Slot<double(__thiscall *)(Probe *)>(table, 8)(t);
                    uint32_t w[2];
                    std::memcpy(w, &average, 8);
                    b.insert(b.end(), {w[0], w[1]});
                    break;
                }
                case 18:
                    res = shape::P(Slot<void *(__thiscall *)(Probe *, int32_t)>(table, 18)(t, offset)) - shape::P(t->mFrames.data());
                    break;
                default: res = Slot<uint32_t(__thiscall *)(Probe *)>(table, slot)(t); if (slot == 3 || slot == 4) res = 0; break; // void ones
                }
                b.push_back(res);
                b.push_back(Where(out, t, Probe::kSize));
                Capture(b, t, false);
                AddEvents(b);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
        Free(objects[0]), Free(objects[1]);
    }
}

// Slot 2 (0x44cc60): the last reference deletes through slot 19.
DIFF_TEST(TSObjectProbe_Release, 0x44cc60)
{
    World world;
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu};
    for (uint32_t seed = 0; seed < std::size(refs); ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            world.BeginSide();
            Probe *t = New(ctx, side);
            t->mRefCount = refs[seed];
            ProbeFace().Dress(t, 0, side);
            difftest::AllocationCounter counter;
            Blob &b = blobs[side];
            const uint32_t res = Slot<uint32_t(__thiscall *)(Probe *)>(ProbeFace().Table(side), 2)(t);
            counter.Stop();
            b.push_back(res);
            AddHeap(b, counter);
            AddEvents(b);
            if (counter.Blocks() == 0) b.push_back(t->mRefCount), Free(t);
        }
        if (!Same(ctx, blobs[0], blobs[1], "Release", seed)) return;
    }
}

// Sequences of the recording slots, compared after every call.
DIFF_TEST(TSObjectProbe_Recording, 0x4de010)
{
    World world;
    unsigned grownTrees = 0, grownSteps = 0, wrapped = 0;
    for (uint32_t seed = 0; seed < 24; ++seed) {
        world.BeginSide();
        Probe *objects[2] = {New(ctx, 0), New(ctx, 1)};
        const unsigned names = seed % 3 == 0 ? 0 : seed % 3 == 1 ? 8 : 90; // the fixed ones, or many: past the 50 reserved
        // Two frames before the ring wraps, or not.
        const unsigned start = seed % 4; // each start meets each set of names in 12 seeds
        for (Probe *t : objects) t->mFrameIndex = start == 3 ? 298 : start == 2 ? 3 * 300 - 1 : 0;
        for (uint32_t k = 0; k < 500; ++k) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed * 1000 + k, 29);
                static const uint32_t steps[] = {0, 1, 2, 100, 5000, 0x90000000u};
                gNow = 0x500000000ull + k * 0x100000ull + steps[r() % 6];
                Probe *t = objects[side];
                ProbeFace().Dress(t, 0, side);
                svcfx::ResetAll();
                F(kGlobals).Set(3, "", &F(kSimulator));
                F(kSimulator).Set(18, "", r());
                static const unsigned slots[] = {6, 7, 8, 9, 10, 11, 12, 13, 13, 14, 14, 15, 15, 15, 16, 16, 14, 14, 15};
                const unsigned slot = r() % 5 && names != 8 ? 14 + (names && r() % 2) : slots[r() % std::size(slots)];
                if (r() % 25 == 0) t->mDisabled = true;
                else if (r() % 3 == 0) t->mDisabled = false;
                // A running longest time above the next span as well as below it.
                if (r() % 9 == 0) t->mFrames[t->mFrameIndex % 300].mTrees[0].mStats.mLongest = int32_t(r());
                difftest::AllocationCounter counter;
                Record(ProbeFace().Table(side), t, slot, r, names);
                counter.Stop();
                Blob &b = blobs[side];
                AddHeap(b, counter);
                Capture(b, t, k == 499);
                AddEvents(b);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Recording", seed * 1000 + k)) return;
        }
        for (const auto &frame : objects[0]->mFrames) {
            grownTrees += frame.mTrees.size() > 50;
            for (const auto &tree : frame.mTrees) grownSteps += tree.mSteps.size() > 50;
        }
        wrapped += objects[0]->mFrameIndex > 300 && start == 3;
        Free(objects[0]), Free(objects[1]);
    }
    ctx.cases += 3;
    if (!grownTrees || !grownSteps || !wrapped)
        ctx.Fail("trees past 50: %u, steps past 50: %u, wrapped: %u", grownTrees, grownSteps, wrapped);
}

// The records' own members: the constructors 0xc0ba4b, 0xc0bb3a, 0xc0ba76, the tree's copy 0x4dd9f0 and the destructors 0xc0bbd6 and
// 0xc0bbb6, each on dirty storage.
DIFF_TEST(TSObjectProbe_Records, 0xc0ba76)
{
    World world;
    struct Storage {
        alignas(8) unsigned char bytes[0x80];
        Storage() { std::memset(bytes, 0x5a, sizeof bytes); }
        void *At() { return bytes; }
    };
    using Ctor = void *(__thiscall *)(void *);
    using CopyCtor = void *(__thiscall *)(void *, const void *);
    using Dtor = void(__thiscall *)(void *);
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r = Rng(seed, 31);
            Blob &b = blobs[side];
            Storage statsAt, treeAt, copyAt, frameAt;
            difftest::AllocationCounter counter;
            auto *stats = side ? new (statsAt.At()) ObjectProbeStats : static_cast<ObjectProbeStats *>(ctx.Original<Ctor>(0xc0ba4b)(statsAt.At()));
            auto *tree = side ? new (treeAt.At()) ObjectProbeTree : static_cast<ObjectProbeTree *>(ctx.Original<Ctor>(0xc0bb3a)(treeAt.At()));
            auto *frame = side ? new (frameAt.At()) ObjectProbeFrame : static_cast<ObjectProbeFrame *>(ctx.Original<Ctor>(0xc0ba76)(frameAt.At()));
            counter.Stop();
            b.insert(b.end(), {uint32_t(stats == statsAt.At()), uint32_t(tree == treeAt.At()), uint32_t(frame == frameAt.At())});
            AddHeap(b, counter);
            Capture(b, *stats), Capture(b, *tree), Capture(b, *frame);

            // A tree with something in every field, copied.
            for (unsigned i = r() % 60; i > 0; --i) {
                stats->mId = int32_t(r());
                stats->mName.mString = Text(r, 30);
                stats->mName.mRefCount = r(); // a copy starts at 0
                stats->mCalls = r(), stats->mCount = r(), stats->mFlaggedCalls = r(), stats->mElapsed = r(), stats->mLongest = int32_t(r());
                stats->mUnidentified34 = uint16_t(r()), stats->mUnidentified36 = uint16_t(r());
                tree->mSteps.push_back(*stats);
                tree->mStats.mName.mString = Text(r, 30);
            }
            tree->mStepTimer.mMode = 5, tree->mStepTimer.mStart = r(), tree->mStepTimer.mAccumulated = r();
            tree->mTimer.mMode = 6, tree->mTimer.mStart = r(), tree->mTimer.mAccumulated = r();
            tree->mUnidentified28 = r();
            tree->mStats.mId = int32_t(r());
            tree->mStats.mName.mRefCount = r();
            tree->mStats.mCalls = r(), tree->mStats.mCount = r(), tree->mStats.mFlaggedCalls = r(), tree->mStats.mElapsed = r();
            tree->mStats.mUnidentified34 = uint16_t(r()), tree->mStats.mUnidentified36 = uint16_t(r()), tree->mStats.mLongest = int32_t(r());
            difftest::AllocationCounter *copying = new difftest::AllocationCounter;
            auto *copy = side ? new (copyAt.At()) ObjectProbeTree(*tree)
                              : static_cast<ObjectProbeTree *>(ctx.Original<CopyCtor>(0x4dd9f0)(copyAt.At(), tree));
            copying->Stop();
            b.push_back(copy == copyAt.At());
            AddHeap(b, *copying);
            delete copying;
            Capture(b, *copy), Capture(b, *tree);

            frame->mTrees.push_back(*tree);
            difftest::AllocationCounter destroying;
            if (side) {
                copy->ObjectProbeTree::~ObjectProbeTree();
                tree->ObjectProbeTree::~ObjectProbeTree();
                frame->ObjectProbeFrame::~ObjectProbeFrame();
            } else {
                ctx.Original<Dtor>(0xc0bbd6)(copy);
                ctx.Original<Dtor>(0xc0bbd6)(tree);
                ctx.Original<Dtor>(0xc0bbb6)(frame);
            }
            destroying.Stop();
            AddHeap(b, destroying);
            b.insert(b.end(), {uint32_t(tree->mSteps.size()), uint32_t(tree->mSteps.capacity()), uint32_t(frame->mTrees.size()),
                               uint32_t(frame->mTrees.capacity())});
            stats->~ObjectProbeStats();
        }
        if (!Same(ctx, blobs[0], blobs[1], "Records", seed)) return;
    }
}
