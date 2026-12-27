// Differential tests for cEdithObject's own slots (src/simantics/cEdithObject.h) in the standalone shape. Every object is
// ours (EdithProbe, a concrete subclass built by our constructors); each function runs on it by four routes: the original,
// the game's vtable entry for it (which covers the face's this-adjusting thunks), the same slot of our object's vtable, and
// the hook's adapter with a trap in that slot (an adapter that dispatched virtually would land there). The components are
// recording fakes of cIEdithObjectAggregate with random answers, some of which add or drop components while they are told
// something.
#include "counted_vector_world.h"
#include "free_recorder.h"
#include "game_allocator.h"
#include "shape.h"
#include "simantics_treesim_services.h"
#include "vt_pairs.h"

#include "sg/cObject.h"
#include "simantics/cEdithObject.h"

#include <algorithm>
#include <cstring>
#include <random>

namespace {

using namespace tsw;
using shape::P;

constexpr uint32_t kEdithFace = 0x70;

// The three faces, with their game tables.
struct Face {
    uint32_t offset, table;
    unsigned slots;
};
constexpr Face kFaces[] = {{0, cEdithObject::kVTable, 50},
                           {4, cEdithObject::kUnknownVTable, 6},
                           {kEdithFace, cEdithObject::kEdithVTable, 14}};

const Face &FaceAt(uint32_t offset)
{
    return offset == 0 ? kFaces[0] : offset == 4 ? kFaces[1] : kFaces[2];
}

// cEdithObject leaves four slots to cTSObject; nothing here calls them.
class EdithProbe : public cEdithObject {
public:
    int32_t RunNode(cTSTreeStackElem *, ifaces::cTSBehaviorNode *) override { return 0; }
    uint16_t ReadOperand(uint32_t, uint32_t, void *, void *, void *, uint32_t, uint32_t) override { return 0; }
    uint32_t HandleError(uint32_t) override { return 0; }
    cITSTreeSim *GetTreeSim() override { return this; }
};
static_assert(sizeof(EdithProbe) == sizeof(cEdithObject));

constexpr unsigned kComponentFakes = 8;
constexpr unsigned kReserved = 12; // room for what the fakes add: no component vector moves under a running message

struct Fake { // begins as cvw::Counted, whose vector helpers read the id
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t salt;
};

// What a fake does to the component list when it is told something.
enum class Meddle { None, Add, DropLast, DropSelf };

struct EdithWorld {
    LifeFx life;
    Fake fakes[kComponentFakes];
    EdithProbe *object;
    int32_t result; // RunEdithNode's out parameter
    void *out;      // the query slots' one
    Meddle meddle;
    uint32_t meddleAt; // the message (from 0) that does it
    uint32_t messages;
    uint32_t seed;
};
EdithWorld gEdith; // one world for every route: the trace holds addresses of it

std::vector<cEdithObject::Component> &Components() { return gEdith.object->mComponents; }

void Log(uint32_t word) { gTrace.push_back(word); }

uint32_t Answer(const Fake *self, unsigned slot)
{
    const uint32_t mixed = (self->salt ^ (slot * 0x9e3779b9u) ^ (gEdith.messages * 0x85ebca6bu)) * 0x2545f491u;
    // Mostly plain false or true, at times another byte, under junk in the rest of eax.
    const uint32_t kind = mixed >> 29;
    const uint32_t low = kind < 4 ? 0 : kind < 7 ? 1 : (mixed >> 8) & 0xff;
    return (mixed & 0xffffff00u) | low;
}

void DoMeddle()
{
    const uint32_t message = gEdith.messages++;
    if (message != gEdith.meddleAt) return;
    auto &components = Components();
    if (gEdith.meddle == Meddle::Add && components.size() < components.capacity()) {
        auto *const fake = reinterpret_cast<cIEdithObjectAggregate *>(&gEdith.fakes[gEdith.seed % kComponentFakes]);
        components.push_back({0x500, cRZAutoRefCount<cIEdithObjectAggregate>(fake)});
    } else if (gEdith.meddle == Meddle::DropLast && message + 1 < components.size()) {
        components.pop_back(); // not the one being told
    } else if (gEdith.meddle == Meddle::DropSelf && message + 1 < components.size()) {
        // The one being told (message n goes to component n). Not the last one: the original then steps past the end.
        components.erase(components.begin() + message);
    }
}

uint32_t __fastcall FakeAddRef(Fake *self, void *)
{
    Log(0xa0000000u | self->id);
    return static_cast<uint32_t>(++self->refs);
}

uint32_t __fastcall FakeRelease(Fake *self, void *)
{
    Log(0xb0000000u | self->id);
    return static_cast<uint32_t>(--self->refs);
}

uint32_t __fastcall FakeQuery(Fake *self, void *, uint32_t iid, void **out)
{
    Log(0xc0000000u | self->id);
    Log(iid);
    Log(P(out));
    const uint32_t answer = Answer(self, 0);
    if (answer & 0xff) *out = self;
    DoMeddle();
    return answer;
}

template <unsigned Slot, class... A> uint32_t __fastcall FakeMessage(Fake *self, void *, A... args)
{
    Log(0xd0000000u | (Slot << 16) | self->id);
    (Log(args), ...);
    const uint32_t answer = Answer(self, Slot);
    if (Slot == 15 && (answer & 0xff)) gEdith.result = static_cast<int32_t>(answer >> 8);
    DoMeddle();
    return answer;
}

template <unsigned Slot, class... A> void *Message() { return reinterpret_cast<void *>(&FakeMessage<Slot, A...>); }

void **FakeVTable()
{
    using W = uint32_t;
    static void *table[] = {reinterpret_cast<void *>(&FakeQuery), reinterpret_cast<void *>(&FakeAddRef),
                            reinterpret_cast<void *>(&FakeRelease), Message<3, W>(), Message<4, W, W>(), Message<5>(),
                            Message<6>(), Message<7, W>(), Message<8, W>(), Message<9>(), Message<10>(), Message<11>(),
                            Message<12, W>(), Message<13>(), Message<14, W>(), Message<15, W, W, W>(),
                            Message<16, W, W>(), Message<17>(), Message<18, W>(), Message<19, W>()};
    static_assert(std::size(table) == 20);
    return table;
}

// The visitor VisitComponents calls.
uint32_t __fastcall VisitorVisit(void *self, void *, void *component, uint32_t first, uint32_t second)
{
    Log(0xe0000000u);
    Log(P(self));
    Log(cvw::IdOf(component));
    Log(first);
    Log(second);
    DoMeddle();
    return 0x5a5a5a00u;
}
void *gVisitorVt[4] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&VisitorVisit)};
void **gVisitor = gVisitorVt;

uint32_t TrapHit(void *, unsigned words)
{
    Log(0xdead7000u | words);
    return 0;
}

// How a test's objects are set up, apart from the seed.
struct Setup {
    bool nullComponents = false; // the function does not call through every component
    bool meddle = false;         // the components (or the visitor) change the list
    bool tight = false;          // the list may be full
};

// An object with up to six components (ids 0..7, so some are taken twice), on our constructor's tables.
void BuildObject(uint32_t seed, const Setup &how, void *memory)
{
    std::mt19937 r(seed * 2654435761u + 17);
    BuildLife(gEdith.life, seed);
    gSeed = seed;
    gTrace.reserve(4096); // FreeRecorder: no reallocation of ours in a run
    gTrace.clear();
    gHitCount = 0;
    gThrowAt = 0;
    for (unsigned i = 0; i < kComponentFakes; ++i)
        gEdith.fakes[i] = {FakeVTable(), i + 1, static_cast<int32_t>(2 + r() % 4), static_cast<uint32_t>(r())};
    gEdith.object = memory ? ::new (memory) EdithProbe : new EdithProbe;
    gEdith.result = 0x1234567;
    gEdith.out = &gEdith;
    gEdith.seed = seed;
    const uint32_t count = r() % 7;
    Components().reserve(how.tight ? count + (r() & 1) : kReserved);
    for (uint32_t i = 0; i < count; ++i) {
        Fake *const fake = how.nullComponents && r() % 5 == 0 ? nullptr : &gEdith.fakes[r() % kComponentFakes];
        auto *const component = reinterpret_cast<cIEdithObjectAggregate *>(fake);
        Components().push_back({r() % 8, cRZAutoRefCount<cIEdithObjectAggregate>(component)});
    }
    gEdith.object->mRefCount = 2 + r() % 5;
    gEdith.messages = 0;
    const uint32_t meddle = how.meddle ? r() % 4 : 0;
    gEdith.meddle = static_cast<Meddle>(meddle);
    gEdith.meddleAt = r() % (count + 1);
    gTrace.clear();
}

void DescribeFakes()
{
    for (const Fake &fake : gEdith.fakes) Log(static_cast<uint32_t>(fake.refs));
}

void DescribeObject()
{
    Log(0xf0f0f0f0u);
    Log(gEdith.object->mRefCount);
    Log(static_cast<uint32_t>(gEdith.result));
    Log(P(gEdith.out));
    Log(static_cast<uint32_t>(Components().size()));
    Log(static_cast<uint32_t>(Components().capacity()));
    for (const cEdithObject::Component &component : Components()) {
        Log(component.mId);
        Log(cvw::IdOf(component.mObject.Get()));
    }
    DescribeFakes();
}

enum Route { kOriginal, kGameTable, kOurTable, kAdapter, kRoutes };
const char *const kRouteNames[] = {"original", "game table", "our table", "adapter"};

using TraceWords = std::vector<uint32_t>;

void ReportDifference(difftest::Context &ctx, const char *name, uint32_t seed, const char *route, const TraceWords &want,
                      const TraceWords &got)
{
    size_t k = 0;
    while (k < want.size() && k < got.size() && want[k] == got[k]) ++k;
    ctx.Fail("%s seed %u, %s: %zu/%zu words, first difference at %zu: 0x%x/0x%x", name, seed, route, want.size(),
             got.size(), k, k < want.size() ? want[k] : 0xdeadu, k < got.size() ? got[k] : 0xdeadu);
}

// Runs one function by every route. `Fn` is its __thiscall type; `call(fn)` calls it, `fn(args...)` with `this` bound, and
// logs what it returned.
template <class Fn, class Call>
void RunRoutes(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t face, void *adapter, const Setup &how,
               Call call, uint32_t seeds = 4000)
{
    const Face &f = FaceAt(face);
    const unsigned slot = shape::SlotOf(f.table, f.slots, rva);
    if (slot == ~0u) {
        ctx.Fail("%s: 0x%x is not in the game's table 0x%x", name, rva, f.table);
        return;
    }
    void *const *const registered = vtpair::OurTable(f.table);
    if (!registered) {
        ctx.Fail("%s: no table of ours is registered for 0x%x", name, f.table);
        return;
    }
    bool sawEffect = false;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        TraceWords traces[kRoutes];
        for (int route = 0; route < kRoutes; ++route) {
            const InstalledServices services(gEdith.life, seed % 3 != 0);
            BuildObject(seed, how, nullptr);
            void **&word = shape::VTableAt(gEdith.object, face);
            void **const own = word;
            void *patched[50];
            void *code = adapter;
            if (route == kOriginal) code = reinterpret_cast<void *>(ctx.Original<Fn>(rva));
            if (route == kGameTable) code = shape::GameVTable(f.table)[slot];
            if (route == kOurTable) code = own[slot];
            if (route == kAdapter) {
                std::copy_n(own, f.slots, patched);
                patched[slot] = shape::TrapFor<TrapHit>(shape::Sig<Fn>::kWords);
                word = patched;
            }
            const auto self = shape::SelfAt<Fn>(gEdith.object, face);
            call([&](auto... args) { return reinterpret_cast<Fn>(code)(self, args...); });
            word = own;
            if (route == kOriginal && !gTrace.empty()) sawEffect = true;
            if (registered[slot] != own[slot])
                ctx.Fail("%s: cEdithObject's registered table has another function in slot %u", name, slot);
            DescribeObject();
            traces[route] = gTrace;
            delete gEdith.object;
        }
        ++ctx.cases;
        for (int route = kGameTable; route < kRoutes; ++route)
            if (traces[route] != traces[kOriginal])
                ReportDifference(ctx, name, seed, kRouteNames[route], traces[kOriginal], traces[route]);
    }
    gBase = nullptr;
    gBaseSize = 0;
    if (!sawEffect) ctx.Fail("%s: no run did anything the test saw", name);
}

template <class T> void *Code(T *adapter) { return reinterpret_cast<void *>(adapter); }

constexpr Setup kMessage = {.meddle = true};

// The words the messages pass on; the components only log them.
constexpr uint32_t kFrameWord = 0x11110000, kNodeWord = 0x22220000;

using NoArgs = void(__thiscall *)(void *);
using OneArg = void(__thiscall *)(void *, uint32_t);
using OneArgResult = uint32_t(__thiscall *)(void *, uint32_t);
using QueryFn = uint32_t(__thiscall *)(void *, uint32_t, void **);

constexpr uint32_t kIidUnknown = 1;

// QueryInterface's answer, with the pointer it gave as an offset into the object.
void LogQuery(uint32_t answer)
{
    Log(answer & 0xff);
    if (gEdith.out != &gEdith) gEdith.out = reinterpret_cast<void *>(P(gEdith.out) - P(gEdith.object));
}

} // namespace

#define EDITH_ADAPTER(name) Code(&cEdithObjectAdapters::name)

// A message without a result: `Fn` and its arguments.
#define EDITH_MESSAGE(name, rva, face, Fn, ...)                                                                        \
    DIFF_TEST(EdithObject_##name, rva)                                                                                 \
    {                                                                                                                  \
        RunRoutes<Fn>(ctx, #name, rva, face, EDITH_ADAPTER(name), kMessage, [](auto fn) { fn(__VA_ARGS__); });         \
    }

// --- the messages to the components ---------------------------------------------------------------------------------

EDITH_MESSAGE(UnidentifiedSlot40, 0x578f90, 0, NoArgs)
EDITH_MESSAGE(OnTreeSimInitialized, 0x578fc0, 0, NoArgs)
EDITH_MESSAGE(DetachComponents, 0x5791e0, 0, NoArgs)
EDITH_MESSAGE(LoadOrQueueModel, 0x579050, 0, NoArgs)
EDITH_MESSAGE(UnidentifiedSlot47, 0x579110, 0, NoArgs)
EDITH_MESSAGE(OnPhaseAdvance, 0x579020, 0, OneArg, gSeed * 7)
EDITH_MESSAGE(LoadFromFileRef, 0x578ff0, 0, OneArg, gSeed * 5)
EDITH_MESSAGE(SaveToFileRef, 0x5791b0, 0, OneArg, gSeed * 3)
EDITH_MESSAGE(OnRunStarting, 0x579140, kEdithFace, OneArg, gSeed * 11)
EDITH_MESSAGE(OnResetMain, 0x5790b0, kEdithFace, NoArgs)
EDITH_MESSAGE(OnResetComplete, 0x579080, kEdithFace, NoArgs)

DIFF_TEST(EdithObject_AfterEdithNode, 0x5790e0)
{
    RunRoutes<void(__thiscall *)(void *, uint32_t, uint32_t)>(
        ctx, "AfterEdithNode", 0x5790e0, 0, EDITH_ADAPTER(AfterEdithNode), kMessage,
        [](auto fn) { fn(kFrameWord + gSeed, kNodeWord + gSeed); });
}

DIFF_TEST(EdithObject_RunEdithNode, 0x579210)
{
    RunRoutes<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, int32_t *)>(
        ctx, "RunEdithNode", 0x579210, 0, EDITH_ADAPTER(RunEdithNode), kMessage,
        [](auto fn) { Log(fn(kFrameWord + gSeed, kNodeWord + gSeed, &gEdith.result) & 0xff); });
}

DIFF_TEST(EdithObject_ShouldSkipReset, 0x579170)
{
    RunRoutes<OneArgResult>(ctx, "ShouldSkipReset", 0x579170, 0, EDITH_ADAPTER(ShouldSkipReset), kMessage,
                            [](auto fn) { Log(fn(gSeed * 13) & 0xff); });
}

DIFF_TEST(EdithObject_ObjectRemoved, 0x578f50)
{
    RunRoutes<OneArgResult>(ctx, "ObjectRemoved", 0x578f50, 0, EDITH_ADAPTER(ObjectRemoved), kMessage,
                            [](auto fn) { Log(fn(gSeed * 17) & 0xff); });
}

// --- the component list ---------------------------------------------------------------------------------------------

DIFF_TEST(EdithObject_AddComponent, 0x578d50)
{
    RunRoutes<uint32_t(__thiscall *)(void *, uint32_t, void *)>(
        ctx, "AddComponent", 0x578d50, kEdithFace, EDITH_ADAPTER(AddComponent), {.nullComponents = true, .tight = true},
        [](auto fn) {
            void *const added = gSeed % 7 == 0 ? nullptr : &gEdith.fakes[gSeed % kComponentFakes];
            Log(fn(gSeed / 3 % 12, added) & 0xff);
        });
}

DIFF_TEST(EdithObject_QueryComponentRoutes, 0x578e50)
{
    RunRoutes<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void **)>(
        ctx, "QueryComponent", 0x578e50, kEdithFace, EDITH_ADAPTER(QueryComponent), {},
        [](auto fn) { Log(fn(gSeed % 9, gSeed * 7, &gEdith.out) & 0xff); });
}

// The fakes may add a component while they are asked: the end is the one the search started with.
DIFF_TEST(EdithObject_QueryComponents, 0x578e90)
{
    RunRoutes<QueryFn>(ctx, "QueryComponents", 0x578e90, kEdithFace, EDITH_ADAPTER(QueryComponents), {}, [](auto fn) {
        if (gSeed % 2) gEdith.meddle = Meddle::Add;
        Log(fn(gSeed * 7, &gEdith.out) & 0xff);
    });
}

DIFF_TEST(EdithObject_RemoveComponent, 0x579290)
{
    RunRoutes<uint32_t(__thiscall *)(void *, void *)>(
        ctx, "RemoveComponent", 0x579290, kEdithFace, EDITH_ADAPTER(RemoveComponent), {.nullComponents = true},
        [](auto fn) {
            void *const removed = gSeed % 7 == 0 ? nullptr : &gEdith.fakes[gSeed % kComponentFakes];
            Log(fn(removed) & 0xff);
        });
}

DIFF_TEST(EdithObject_RemoveComponentById, 0x579250)
{
    RunRoutes<OneArgResult>(ctx, "RemoveComponentById", 0x579250, kEdithFace, EDITH_ADAPTER(RemoveComponentById),
                            {.nullComponents = true}, [](auto fn) { Log(fn(gSeed % 9) & 0xff); });
}

DIFF_TEST(EdithObject_VisitComponents, 0x578e10)
{
    RunRoutes<uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t)>(
        ctx, "VisitComponents", 0x578e10, kEdithFace, EDITH_ADAPTER(VisitComponents),
        {.nullComponents = true, .meddle = true},
        [](auto fn) { Log(fn(&gVisitor, gSeed * 3, gSeed * 5) & 0xff); });
}

DIFF_TEST(EdithObject_CollectHelpers, 0x578ed0)
{
    difftest_alloc::GameAllocatorFixture allocator;
    cvw::AllocatorServiceScope service(ctx);
    uint32_t reserved = 0, inserted = 0, inPlace = 0;
    RunRoutes<uint32_t(__thiscall *)(void *, ServiceRefVector *)>(
        ctx, "CollectHelpers", 0x578ed0, kEdithFace, EDITH_ADAPTER(CollectHelpers), {.nullComponents = true},
        [&](auto fn) {
            ServiceRefVector list{};
            const uint32_t capacity = gSeed % 5 == 0 ? 0 : gSeed % 4 + gSeed / 4 % 9;
            const uint32_t size = (std::min)(gSeed % 4, capacity);
            if (capacity) {
                list.mFirst = static_cast<void **>(RZMemory::Malloc(capacity * 4));
                for (uint32_t i = 0; i < size; ++i) list.mFirst[i] = &gEdith.fakes[i];
                list.mLast = list.mFirst + size;
                list.mEnd = list.mFirst + capacity;
            }
            const uint32_t count = static_cast<uint32_t>(Components().size());
            ++(count > capacity ? reserved : size + count > capacity ? inserted : inPlace);
            Log(fn(&list) & 0xff);
            cvw::DescribeVector(list, gTrace);
            if (list.mFirst) RZMemory::Free(list.mFirst);
        });
    if (!reserved || !inserted || !inPlace)
        ctx.Fail("coverage: reserved %u, inserted %u, in place %u", reserved, inserted, inPlace);
}

// --- the object's end -----------------------------------------------------------------------------------------------

DIFF_TEST(EdithObject_Detach, 0x579340)
{
    RunRoutes<NoArgs>(ctx, "Detach", 0x579340, 0, EDITH_ADAPTER(Detach), {.nullComponents = true}, [](auto fn) {
        fn();
        Log(gEdith.object->mStack.mFrames.empty());
        Log(gEdith.object->mContext.Get() == nullptr);
        Log(gEdith.object->mGate.Get() == nullptr);
    });
}

// The deleting destructor: the body and the adapter get the object, slot 3 of the +4 tables that face.
DIFF_TEST(EdithObject_DeletingDestructor, 0x578ce0)
{
    using Delete = void *(__thiscall *)(void *, uint32_t);
    alignas(16) static uint8_t local[sizeof(cEdithObject)];
    const auto original = ctx.Original<Delete>(0x578ce0);
    const auto gameThunk = reinterpret_cast<Delete>(shape::GameVTable(cEdithObject::kUnknownVTable)[3]);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        TraceWords traces[kRoutes];
        const uint32_t flags = seed & 3;
        for (int route = 0; route < kRoutes; ++route) {
            const InstalledServices services(gEdith.life, seed % 3 != 0);
            BuildObject(seed, {.nullComponents = true}, flags & 1 ? nullptr : local);
            void *const object = gEdith.object;
            void *const face = static_cast<uint8_t *>(object) + 4;
            void *const components = Components().data();
            const auto ourThunk = reinterpret_cast<Delete>(shape::VTableAt(object, 4)[3]);
            {
                size_t sizes[64];
                difftest::FreeRecorder frees;
                void *returned = nullptr;
                switch (route) {
                case kOriginal: returned = original(object, flags); break;
                case kGameTable: returned = gameThunk(face, flags); break;
                case kOurTable: returned = ourThunk(face, flags); break;
                default: returned = cEdithObjectAdapters::DeletingDestructor(gEdith.object, nullptr, flags);
                }
                frees.Stop();
                Log(returned == object);
                Log(frees.Freed(object));
                Log(frees.Freed(components));
                const size_t count = frees.SortedSizes(sizes, std::size(sizes));
                for (size_t i = 0; i < count; ++i) Log(static_cast<uint32_t>(sizes[i]));
            }
            if (!(flags & 1)) {
                uint8_t bytes[sizeof(cEdithObject)];
                std::memcpy(bytes, object, sizeof(bytes));
                vtpair::ToGameWords(bytes, sizeof(bytes));
                // As in simantics_treesim_life.cpp (the frame vector's words and the replay map apart), then what
                // cEdithObject adds.
                for (uint32_t off = 0; off < 0x4c; off += 4)
                    if (off < 0x1c || off >= 0x28) Log(shape::Word(bytes, off));
                for (uint32_t off = 0x74; off < sizeof(bytes); off += 4) Log(shape::Word(bytes, off));
            }
            DescribeFakes();
            traces[route] = gTrace;
        }
        ++ctx.cases;
        for (int route = kGameTable; route < kRoutes; ++route)
            if (traces[route] != traces[kOriginal])
                ReportDifference(ctx, "DeletingDestructor", seed, kRouteNames[route], traces[kOriginal], traces[route]);
    }
    gBase = nullptr;
    gBaseSize = 0;
}

// --- the faces ------------------------------------------------------------------------------------------------------

DIFF_TEST(EdithObject_QueryInterfaceRoutes, 0x5792d0)
{
    RunRoutes<QueryFn>(ctx, "QueryInterface", 0x5792d0, 0, EDITH_ADAPTER(QueryInterface), {}, [](auto fn) {
        const uint32_t iids[] = {cEdithObject::kIidEdithObject, cTSTreeSim::kIidTreeSim, kIidUnknown, gSeed};
        LogQuery(fn(iids[gSeed % 4], &gEdith.out));
    });
}

// QueryInterface, AddRef and Release of every face (the last reference too) through the game's table and through ours.
DIFF_TEST(EdithObject_FaceCounts, 0x579320)
{
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        const Face &face = kFaces[seed % 3];
        const unsigned slot = seed / 3 % 3;
        const bool hasAdapter = face.offset == 0 && slot != 0; // the other entries are thunks to these two
        TraceWords traces[3];
        for (int route = 0; route < (hasAdapter ? 3 : 2); ++route) { // the game's table, ours, the hook's adapter
            const InstalledServices services(gEdith.life, seed % 3 != 0);
            BuildObject(seed, {}, nullptr);
            if (seed / 9 % 3 == 0) gEdith.object->mRefCount = 1;
            void *const self = reinterpret_cast<uint8_t *>(gEdith.object) + face.offset;
            void **const table = route ? shape::VTableAt(gEdith.object, face.offset) : shape::GameVTable(face.table);
            bool gone = false;
            if (slot == 0) {
                const uint32_t iids[] = {cEdithObject::kIidEdithObject, cTSTreeSim::kIidTreeSim, kIidUnknown, seed};
                LogQuery(reinterpret_cast<QueryFn>(table[0])(self, iids[seed / 27 % 4], &gEdith.out));
            } else {
                gone = slot == 2 && gEdith.object->mRefCount == 1;
                if (route < 2) Log(reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[slot])(self));
                else Log((slot == 1 ? cEdithObjectAdapters::AddRef : cEdithObjectAdapters::Release)(gEdith.object, nullptr));
            }
            if (gone) DescribeFakes();
            else DescribeObject();
            traces[route] = gTrace;
            if (!gone) delete gEdith.object;
        }
        ++ctx.cases;
        if (traces[0] != traces[1]) ReportDifference(ctx, "FaceCounts", seed, "our table", traces[0], traces[1]);
        if (hasAdapter && traces[0] != traces[2])
            ReportDifference(ctx, "FaceCounts", seed, "adapter", traces[0], traces[2]);
    }
    gBase = nullptr;
    gBaseSize = 0;
}

// Where the game's cEdithObject keeps cTSTreeSim's function, ours does too, and where it has its own, so has ours.
DIFF_TEST(EdithObject_InheritedSlots, 0x578d30)
{
    const struct {
        uint32_t edith, treeSim;
        unsigned slots;
    } pairs[] = {{cEdithObject::kVTable, cTSTreeSim::kVTable, 38},
                 {cEdithObject::kUnknownVTable, cTSTreeSim::kUnknownVTable, 6}};
    for (const auto &pair : pairs) {
        void **const gameEdith = shape::GameVTable(pair.edith);
        void **const gameSim = shape::GameVTable(pair.treeSim);
        void *const *const ourEdith = vtpair::OurTable(pair.edith);
        void *const *const ourSim = vtpair::OurTable(pair.treeSim);
        if (!ourEdith || !ourSim) {
            ctx.Fail("no table of ours is registered for 0x%x or 0x%x", pair.edith, pair.treeSim);
            continue;
        }
        for (unsigned s = 0; s < pair.slots; ++s) {
            ++ctx.cases;
            const bool inherited = gameEdith[s] == gameSim[s];
            // The linker may fold cEdithObject's AddRef and Release with the cTSTreeSim ones they forward to.
            if (!inherited && (s == 1 || s == 2)) continue;
            if (inherited != (ourEdith[s] == ourSim[s]))
                ctx.Fail("table 0x%x slot %u: the game's is %s, ours is not", pair.edith, s,
                         inherited ? "inherited" : "its own");
        }
    }
}
