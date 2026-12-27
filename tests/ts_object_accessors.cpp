// Differential tests for the small cTSObject / cTSPerson / cEdithObject accessors and QueryInterface slots, the
// object module's lookup and the multi-tile face's host. Each case builds the same world (random bytes with the fields the
// function reads set up) twice, runs the original on one and ours on the other, and compares the return value, the calls
// the fakes saw (slot, object, arguments) and the bytes changed. Pointers into a world compare as offsets.
#include "difftest.h"
#include "simantics/cEdithMTObject.h"
#include "simantics/cEdithObject.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSPerson.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

constexpr size_t kBytes = 0x2800;
constexpr size_t kDefinition = 0x2000;
constexpr size_t kSelector = 0x2010;
constexpr size_t kComponents = 0x2020;     // up to eight {id, object} entries
constexpr size_t kComponentObjects = 0x2080;
constexpr size_t kModuleEntries = 0x2100;  // up to 16 words
constexpr size_t kName = 0x2400;
constexpr size_t kPosition = 0x2500;
constexpr size_t kOut = 0x2600;

struct World {
    alignas(8) uint8_t data[kBytes];
};

std::vector<uint32_t> gTrace;
World *gW = nullptr;
uint32_t gRetWord = 0;  // GetWordField and GetCategory
uint32_t gRetBool = 0;  // component QueryInterface

uint32_t Rel(const void *p)
{
    if (!p) return ~0u; // unlike the world's first byte, which is offset 0
    const auto a = reinterpret_cast<uintptr_t>(p);
    const auto base = reinterpret_cast<uintptr_t>(gW->data);
    if (a >= base && a < base + kBytes) return static_cast<uint32_t>(a - base);
    return static_cast<uint32_t>(a);
}

void Note(uint32_t slot, const void *self)
{
    gTrace.push_back(slot);
    gTrace.push_back(Rel(self));
}

uint32_t __fastcall AddRefFake(void *self, void *)
{
    Note(1, self);
    return 2;
}

int32_t __fastcall WordFieldFake(void *self, void *, uint32_t field)
{
    Note(5, self);
    gTrace.push_back(field);
    return static_cast<int32_t>(gRetWord);
}

const char *__fastcall NameTextFake(void *self, void *)
{
    Note(8, self);
    return reinterpret_cast<const char *>(gW->data + kName);
}

void *__fastcall PositionFake(void *self, void *)
{
    Note(33, self);
    return gW->data + kPosition;
}

uint32_t __fastcall LevelFake(void *self, void *)
{
    Note(36, self);
    return gRetWord;
}

uint32_t __fastcall ComponentQueryFake(void *self, void *, uint32_t iid, void **out)
{
    Note(100, self);
    gTrace.push_back(iid);
    gTrace.push_back(Rel(out));
    return gRetBool;
}

void *gObjectVt[40];
void *gDefinitionVt[8];
void *gSelectorVt[12];
void *gComponentVt[2];
void *gRefVt[4];

struct VtableSetup {
    VtableSetup()
    {
        gObjectVt[1] = reinterpret_cast<void *>(&AddRefFake);
        gObjectVt[33] = reinterpret_cast<void *>(&PositionFake);
        gObjectVt[36] = reinterpret_cast<void *>(&LevelFake);
        gDefinitionVt[5] = reinterpret_cast<void *>(&WordFieldFake);
        gSelectorVt[8] = reinterpret_cast<void *>(&NameTextFake);
        gComponentVt[0] = reinterpret_cast<void *>(&ComponentQueryFake);
        gRefVt[1] = reinterpret_cast<void *>(&AddRefFake);
    }
} const gVtableSetup;

template <typename T> void Put(World &w, size_t at, T value)
{
    std::memcpy(w.data + at, &value, sizeof(value));
}

// A world of random bytes with the fields the functions under test read. The same seed gives the same world up to the
// addresses inside it.
void Build(World &w, uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 5);
    for (auto &b : w.data) b = static_cast<uint8_t>(rng());

    void *const primary = gObjectVt; // the primary face
    Put(w, 0x000, primary);
    void *const faces = gRefVt;
    Put(w, 0x004, faces); // cEdithObject / tree sim face
    Put(w, 0x008, faces); // the tree sim's cRZUnknown

    void *definitionVt = gDefinitionVt;
    Put(w, kDefinition, definitionVt);
    void *selectorVt = gSelectorVt;
    Put(w, kSelector, selectorVt);
    void *const definition = rng() % 4 ? w.data + kDefinition : nullptr;
    Put(w, 0x238, definition);
    void *const selector = w.data + kSelector;
    Put(w, 0x240, selector);

    // The containment slot vector (+0x248).
    const size_t slots = rng() % 9;
    void *const slotsFirst = w.data + kComponentObjects;
    void *const slotsLast = w.data + kComponentObjects + 4 * slots;
    Put(w, 0x248, slotsFirst);
    Put(w, 0x24c, slotsLast);

    // Position and level.
    Put(w, kPosition, static_cast<int32_t>(rng()));
    Put(w, kPosition + 4, static_cast<int32_t>(rng() % 3 ? rng() % 0x400000 : rng()));
    gRetWord = rng();
    gRetBool = (rng() & 0xffffff00u) | (rng() & 1u); // al is a bool; the rest is noise
}

struct Outcome {
    uint32_t ret = 0;
    std::vector<uint32_t> trace;
    std::vector<std::pair<size_t, uint8_t>> changes;
};

// `prepare` may add fields after Build (it runs on each world with that world current).
template <typename Prepare, typename Call> Outcome Run(World &w, uint32_t seed, Prepare prepare, Call call)
{
    Build(w, seed);
    gW = &w;
    prepare(w, seed);
    World before = w;
    gTrace.clear();
    Outcome out;
    out.ret = call(w);
    out.trace = gTrace;
    // A pointer written to the out slot compares as an offset.
    uint32_t written = 0, old = 0;
    std::memcpy(&written, w.data + kOut, 4);
    std::memcpy(&old, before.data + kOut, 4);
    if (written != old) {
        const uint32_t rel = Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(written)));
        Put(w, kOut, rel);
    }
    for (size_t i = 0; i < kBytes; ++i)
        if (before.data[i] != w.data[i]) out.changes.push_back({i, w.data[i]});
    gW = nullptr;
    return out;
}

template <typename Prepare, typename OrigCall, typename OursCall>
void Compare(difftest::Context &ctx, const char *name, uint32_t cases, Prepare prepare, OrigCall origCall, OursCall oursCall)
{
    static World a, b;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        const Outcome oa = Run(a, seed, prepare, origCall);
        const Outcome ob = Run(b, seed, prepare, oursCall);
        ++ctx.cases;
        if (oa.ret != ob.ret || oa.trace != ob.trace || oa.changes != ob.changes)
            ctx.Fail("%s seed %u: returned 0x%x / 0x%x, %zu / %zu trace words, %zu / %zu bytes changed", name, seed, oa.ret,
                     ob.ret, oa.trace.size(), ob.trace.size(), oa.changes.size(), ob.changes.size());
    }
}

void Nothing(World &, uint32_t) {}

using NoArgRet32 = uint32_t(__thiscall *)(void *);
using OneArgRet32 = uint32_t(__thiscall *)(void *, uint32_t);
using QueryRet32 = uint32_t(__thiscall *)(void *, uint32_t, void **);
using ComponentRet32 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void **);

cTSObject *Object(World &w) { return reinterpret_cast<cTSObject *>(w.data); }

uint32_t PickIid(std::mt19937 &r)
{
    const uint32_t known[] = {0x99c7f5b, 0x5a69d3d5, 0x99c7f5a, 0x9b25d761, 0xe4fda3d4, 0x9b25d760, 0x3ac12b12, 1, 0, 0x9b25d75f, 0x99c7f59};
    return r() % 8 ? known[r() % std::size(known)] : r();
}

uint32_t QueryIid(uint32_t seed)
{
    std::mt19937 r(seed * 97u + 3);
    return PickIid(r);
}

void **Out(World &w) { return static_cast<void **>(static_cast<void *>(w.data + kOut)); }

} // namespace

DIFF_TEST(TSObject_QueryInterface, 0x53b060)
{
    auto orig = ctx.Original<QueryRet32>(0x53b060);
    static uint32_t iid;
    Compare(
        ctx, "QueryInterface", 3000, [](World &, uint32_t seed) { iid = QueryIid(seed); },
        [&](World &w) { return orig(w.data, iid, Out(w)) & 0xffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::QueryInterface(iid, Out(w)); });
}

DIFF_TEST(TSPerson_QueryInterface, 0x51e870)
{
    auto orig = ctx.Original<QueryRet32>(0x51e870);
    static uint32_t iid;
    Compare(
        ctx, "PersonQueryInterface", 3000, [](World &, uint32_t seed) { iid = QueryIid(seed); },
        [&](World &w) { return orig(w.data, iid, Out(w)) & 0xffu; },
        [](World &w) -> uint32_t { return reinterpret_cast<cTSPerson *>(w.data)->cTSPerson::QueryInterface(iid, Out(w)); });
}

DIFF_TEST(EdithObject_QueryInterface, 0x5792d0)
{
    auto orig = ctx.Original<QueryRet32>(0x5792d0);
    static uint32_t iid;
    Compare(
        ctx, "EdithQueryInterface", 3000, [](World &, uint32_t seed) { iid = QueryIid(seed); },
        [&](World &w) { return orig(w.data + 4, iid, Out(w)) & 0xffu; },
        [](World &w) -> uint32_t { return cEdithObjectAdapters::QueryInterface(reinterpret_cast<cEdithObject *>(w.data + 4), nullptr, iid, Out(w)); });
}

DIFF_TEST(EdithObject_QueryComponent, 0x578e50)
{
    auto orig = ctx.Original<ComponentRet32>(0x578e50);
    static uint32_t id;
    auto prepare = [](World &w, uint32_t seed) {
        std::mt19937 r(seed * 31u + 1);
        const uint32_t count = r() % 7;
        for (uint32_t i = 0; i < count; ++i) {
            void *const vt = gComponentVt;
            Put(w, kComponentObjects + 4 * i, vt);
            Put(w, kComponents + 8 * i, static_cast<uint32_t>(r() % 4));
            void *const object = w.data + kComponentObjects + 4 * i;
            Put(w, kComponents + 8 * i + 4, object);
        }
        void *const first = w.data + kComponents;
        void *const last = w.data + kComponents + 8 * count;
        Put(w, 4, first);
        Put(w, 8, last);
        id = r() % 6;
    };
    Compare(
        ctx, "QueryComponent", 3000, prepare, [&](World &w) { return orig(w.data, id, 0x1234, Out(w)) & 0xffu; },
        [](World &w) -> uint32_t {
            return cEdithObjectAdapters::QueryComponent(reinterpret_cast<cIEdithObject *>(w.data), nullptr, id, 0x1234, Out(w));
        });
}

DIFF_TEST(EdithObjectModule_Find, 0x4281f0)
{
    auto orig = ctx.Original<OneArgRet32>(0x4281f0);
    static int32_t number;
    auto prepare = [](World &w, uint32_t seed) {
        std::mt19937 r(seed * 17u + 9);
        const uint32_t count = r() % 9;
        for (uint32_t i = 0; i < count; ++i) Put(w, kModuleEntries + 4 * i, static_cast<uint32_t>(r() % 3 ? r() : 0));
        void *const first = w.data + kModuleEntries;
        void *const last = w.data + kModuleEntries + 4 * count;
        Put(w, 0x1a24, first);
        Put(w, 0x1a28, last);
        const int32_t odd[] = {0, -1, INT32_MIN, INT32_MAX, static_cast<int32_t>(count), static_cast<int32_t>(count) + 1, 1};
        number = r() % 2 ? odd[r() % std::size(odd)] : static_cast<int32_t>(r() % 12) - 2;
    };
    Compare(
        ctx, "Find", 3000, prepare, [&](World &w) { return orig(w.data, static_cast<uint32_t>(number)); },
        [](World &w) -> uint32_t {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<cEdithObjectModule *>(w.data)->Find(number)));
        });
}

DIFF_TEST(EdithMTObject_GetHost, 0x547520)
{
    auto orig = ctx.Original<NoArgRet32>(0x547520);
    auto prepare = [](World &w, uint32_t seed) {
        void *const host = seed % 2 ? w.data + 0x100 : nullptr;
        Put(w, 4, host);
    };
    Compare(
        ctx, "GetHost", 200, prepare, [&](World &w) { return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(orig(w.data)))); },
        [](World &w) {
            auto *const part = static_cast<cEdithMTObject *>(reinterpret_cast<cIEdithMTObject *>(w.data));
            return Rel(part->cEdithMTObject::GetHost());
        });
}

DIFF_TEST(TSObject_GetAttribute, 0x52f900)
{
    auto orig = ctx.Original<OneArgRet32>(0x52f900);
    static uint32_t index;
    Compare(
        ctx, "GetAttribute", 3000,
        [](World &, uint32_t seed) {
            std::mt19937 r(seed * 13u + 7);
            index = r() % 2 ? r() % 0x80 : (r() % 3 ? (r() << 16) | (r() % 0x80) : r());
        },
        [&](World &w) { return orig(w.data, index) & 0xffffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::GetAttribute(index); });
}

DIFF_TEST(TSObject_GetFixedPosition, 0x542b60)
{
    auto orig = ctx.Original<NoArgRet32>(0x542b60);
    Compare(
        ctx, "GetFixedPosition", 200, Nothing,
        [&](World &w) { return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(orig(w.data)))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetFixedPosition()); });
}

DIFF_TEST(TSObject_GetCategory, 0x542b50)
{
    auto orig = ctx.Original<NoArgRet32>(0x542b50);
    Compare(
        ctx, "GetCategory", 2000, Nothing, [&](World &w) { return orig(w.data) & 0xffffu; },
        [](World &w) -> uint32_t { return static_cast<uint16_t>(Object(w)->cTSObject::GetCategory()); });
}

DIFF_TEST(TSObject_GetDefinitionKey, 0x546a80)
{
    auto orig = ctx.Original<OneArgRet32>(0x546a80);
    Compare(
        ctx, "GetDefinitionKey", 3000, Nothing,
        [&](World &w) { return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(orig(w.data, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.data + kOut)))))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetDefinitionKey(reinterpret_cast<float *>(w.data + kOut))); });
}

DIFF_TEST(TSObject_GetObjectId, 0x52fbe0)
{
    auto orig = ctx.Original<NoArgRet32>(0x52fbe0);
    Compare(
        ctx, "GetObjectId", 500, Nothing, [&](World &w) { return orig(w.data) & 0xffffu; },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::GetObjectId(); });
}

DIFF_TEST(TSObject_GetObjectInfo, 0x530a10)
{
    auto orig = ctx.Original<NoArgRet32>(0x530a10);
    Compare(
        ctx, "GetObjectInfo", 500, Nothing,
        [&](World &w) { return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(orig(w.data)))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetObjectInfo()); });
}

DIFF_TEST(TSObject_GetSlotCount, 0x533fc0)
{
    auto orig = ctx.Original<NoArgRet32>(0x533fc0);
    Compare(
        ctx, "GetSlotCount", 1000, Nothing, [&](World &w) { return orig(w.data); },
        [](World &w) -> uint32_t { return Object(w)->cTSObject::GetSlotCount(); });
}

DIFF_TEST(TSObject_GetName, 0x530470)
{
    auto orig = ctx.Original<NoArgRet32>(0x530470);
    Compare(
        ctx, "GetName", 200, Nothing,
        [&](World &w) { return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(orig(w.data)))); },
        [](World &w) { return Rel(Object(w)->cTSObject::GetName()); });
}

DIFF_TEST(TSObject_ObjectKind, 0x530c90)
{
    auto orig = ctx.Original<NoArgRet32>(0x530c90);
    Compare(
        ctx, "ObjectKind", 3000, Nothing, [&](World &w) { return orig(w.data); },
        [](World &w) { return static_cast<uint32_t>(Object(w)->cTSObject::ObjectKind()); });
}
