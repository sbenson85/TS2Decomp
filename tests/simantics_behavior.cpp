// cTSBehavior (lane GU): differential tests in the standalone shape (docs/standalone-shape.md, "Tests").
//
// Two routes per case, each on its own behaviour object seeded alike in a fake world rebuilt from the case's seed:
//   route 0: the object built by the original factory 0x469e70 (game vtable), the original function called at its RVA;
//   route 1: the object built by our factory (cTSBehavior::Create), the function called through our vtable, in the slot where
//            the game's vtable holds that RVA (shape::SlotOf).
// Calls the bodies make on `this` go through the object's own vtable, so route 0 runs original code throughout and route 1
// ours. The fake world: tree sources, the primitive set, trees and their nodes, the resource cache (GetCachedSingletonC's
// cache 0x10cc290), the resource service (cache 0x10faf6c) and its database, the framework (through the COM director's vtable
// at 0x10c9390), records, string sets, constants and the checker. Each fake logs every call (its id, slot, arguments with
// pointers mapped to ids, the key words where a slot takes a key) and answers from the seed; out-parameters are written
// whole. Compared: the result (masked to the slot's return width), the log, the object's fields, every fake's reference
// count, the strings handed in, and the static breakpoint list (the game's vector at 0x10da9f4: text, ids, nodes, size,
// capacity). Route 1 also checks AdaptersRoute (a third route) for the hooks kept as adapters.
#include "code_patch.h"
#include "difftest.h"
#include "game_allocator.h"
#include "kept_file.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "gz/cIGZString.h"
#include "rz/RZMemory.h"
#include "shape.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSBehavior.h"

#include <algorithm>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {
namespace gu {
using B = cTSBehavior;
using Blob = std::vector<uint32_t>;
using shape::P;

constexpr uint32_t kFactory = 0x469e70;
constexpr uint32_t kCacheC = 0x10cc290;      // GetCachedSingletonC's cache
constexpr uint32_t kServiceCache = 0x10faf6c; // CachedServiceGetter<ts2_rva_10faf6c, ...>'s cache
constexpr uint32_t kDirector = 0x10c9390, kDirectorGuard = 0x10c93f4; // the COM director singleton (vtable word) and its guard
constexpr uint32_t kSizeGuardA = 0x10daa0c, kSizeGuardB = 0x10daa1c;  // slot 30's thread-safe static guards
constexpr uint32_t kSizeVecA = 0x10daa00, kSizeVecB = 0x10daa10;      // slot 30's static vectors (begin, end, capacity)

// ---- fakes ----

enum Kind { kSource, kPrims, kTree, kNode, kCache, kService, kDb, kRecord, kPersist, kStrings, kConstants, kChecker, kFramework,
            kTarget, kKinds };
struct SlotSpec {
    unsigned slot, words;
    int keyArg; // the argument that points at a 16-byte key (logged), -1 none
};
const std::vector<SlotSpec> kSpecs[kKinds] = {
    /* kSource */ {{1, 0, -1}, {2, 0, -1}, {11, 0, -1}, {14, 1, -1}, {16, 0, -1}, {19, 3, -1}, {22, 3, -1}, {23, 2, -1}},
    /* kPrims */ {{1, 0, -1}, {2, 0, -1}, {5, 4, -1}, {6, 4, -1}, {7, 2, -1}},
    /* kTree */ {{0, 2, -1}, {1, 0, -1}, {2, 0, -1}, {8, 0, -1}, {20, 0, -1}, {22, 1, -1}, {28, 1, -1}, {30, 1, -1}, {32, 0, -1},
                 {33, 1, -1}},
    /* kNode */ {{1, 0, -1}, {2, 0, -1}, {3, 0, -1}, {6, 0, -1}, {8, 0, -1}, {15, 1, -1}, {19, 1, -1}},
    /* kCache */ {{72, 3, 0}},
    /* kService */ {{3, 0, -1}, {5, 5, 0}, {16, 2, -1}, {28, 1, -1}, {34, 3, 0}, {36, 3, -1}},
    /* kDb */ {{7, 5, 0}, {10, 1, 0}, {34, 2, 0}},
    /* kRecord */ {{1, 0, -1}, {2, 0, -1}, {26, 1, 0}},
    /* kPersist */ {{1, 0, -1}, {2, 0, -1}, {4, 1, 0}},
    /* kStrings */ {{1, 0, -1}, {2, 0, -1}, {5, 1, -1}},
    /* kConstants */ {{1, 0, -1}, {2, 0, -1}, {13, 1, -1}},
    /* kChecker */ {{1, 0, -1}, {2, 0, -1}, {5, 2, -1}, {9, 2, -1}},
    /* kFramework */ {{3, 3, -1}},
    /* kTarget */ {{3, 0, -1}, {5, 0, -1}, {7, 0, -1}, {9, 0, -1}, {11, 0, -1}, {14, 0, -1}},
};
constexpr unsigned kSlots = 80;

struct Fake {
    void **vt;
    uint32_t id;
    Kind kind;
    uint32_t refs;
    uint32_t ret[kSlots];
    bool writes[kSlots];
    char name[12];
};

constexpr unsigned kSources = 4, kTrees = 6, kNodes = 10;
struct World {
    Fake sources[kSources], prims, trees[kTrees], nodes[kNodes], cache, service, db, record, persist, strings, constants, checker,
        framework, target;
    uint32_t treeNodes[kTrees]; // node count per tree (slot 20)
    uint32_t nodeOperands[kNodes][6];
};
World gW;
void *gVTables[kKinds][kSlots];
union TreeName { cRZString s; TreeName() {} ~TreeName() {} };
TreeName gTreeNames[kTrees];
Blob gLog;
uintptr_t gStackTop;
const void *gThis;           // the behaviour object under test
cRZString *gStrings[4];      // strings the case hands in
bool gFailedSlot;

// The dump cases: the source names are long (a name under 16 characters is the original's formatting bug, see
// DumpSourceTrees), the trees' nodes may be missing, ListKeys answers the ids in gKeyIds, the dump target's list of
// sources already dumped and its base path are these.
bool gDumpWorld;
std::vector<uint32_t> gKeyIds;
struct DumpedList {
    void *first, *last, *end;
} gDumped;
std::string gBasePath;

Fake *AllFakes(unsigned &count)
{
    count = sizeof(World) / sizeof(Fake);
    return reinterpret_cast<Fake *>(&gW);
}
static_assert(offsetof(World, treeNodes) == (kSources + 1 + kTrees + kNodes + 10) * sizeof(Fake), "fakes first");

uint32_t Map(uint32_t v)
{
    unsigned count;
    Fake *all = AllFakes(count);
    for (unsigned i = 0; i < count; ++i)
        if (v == P(&all[i])) return 0xF0000000u | all[i].id;
    if (v && v == P(gThis)) return 0xB0B0B0B0u;
    for (unsigned i = 0; i < 4; ++i)
        if (gStrings[i] && v == P(gStrings[i])) return 0x57000000u | i;
    for (unsigned i = 0; i < kTrees; ++i)
        if (v == P(&gTreeNames[i].s)) return 0x5A000000u | i;
    uint32_t here = 0;
    if (v >= P(&here) && v < gStackTop) return 0x5AC0u;
    return v;
}

void Text(Fake *self, void *out, unsigned salt)
{
    char text[24];
    std::snprintf(text, sizeof text, "%s-%u", self->name, salt);
    static_cast<cIGZString *>(out)->FromChar(text);
}

template <class T> T *AddRefd(T *p)
{
    if (p) ++p->refs;
    return p;
}

uint32_t Handle(Fake *self, unsigned slot, const uint32_t *a, unsigned n)
{
    gLog.insert(gLog.end(), {0xCA11u, self->id, slot});
    int keyArg = -1;
    for (const SlotSpec &s : kSpecs[self->kind])
        if (s.slot == slot) keyArg = s.keyArg;
    for (unsigned i = 0; i < n; ++i) {
        gLog.push_back(Map(a[i]));
        if (int(i) == keyArg) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(a[i]);
            gLog.insert(gLog.end(), {key[0], key[1], key[2], key[3]});
        }
    }
    const uint32_t r = self->ret[slot];
    const bool w = self->writes[slot];
    if (slot == 1 && self->kind != kCache && self->kind != kService && self->kind != kDb) return ++self->refs;
    if (slot == 2 && self->kind != kCache && self->kind != kService && self->kind != kDb) return --self->refs;
    switch (self->kind) {
    case kSource:
        if (slot == 14 && gDumpWorld) {
            char text[32];
            std::snprintf(text, sizeof text, "dumped-source-%s", self->name);
            static_cast<cIGZString *>(reinterpret_cast<void *>(a[0]))->FromChar(text);
        } else if (slot == 14) {
            Text(self, reinterpret_cast<void *>(a[0]), 0);
        }
        if (slot == 19 && w) *reinterpret_cast<Fake **>(a[2]) = AddRefd(r & 0x10 ? &gW.record : nullptr);
        // FindTree (0x46c0c5) tests only the low word of the answer: 0x10000 ("not found" with upper bits) comes up too.
        if (slot == 22 && w) *reinterpret_cast<uint32_t *>(a[2]) = (r & 0x10001) ^ 1;
        if (slot == 23) Text(self, reinterpret_cast<void *>(a[1]), a[0] & 0xff);
        return r;
    case kPrims:
        if (slot == 5 && w) Text(self, reinterpret_cast<void *>(a[3]), 5);
        if (slot == 6) Text(self, reinterpret_cast<void *>(a[3]), 6);
        if (slot == 7) Text(self, reinterpret_cast<void *>(a[1]), a[0] & 0xffff);
        return r;
    case kTree: {
        const unsigned t = unsigned(self - gW.trees);
        if (slot == 0) *reinterpret_cast<Fake **>(a[1]) = AddRefd(&gW.persist);
        if (slot == 20) return (r & 0xffff0000u) | gW.treeNodes[t];
        if (slot == 22) {
            if (gDumpWorld && (self->ret[22] & 0x20) && a[0] % 3 == 2) return 0; // no such node
            return P(&gW.nodes[(t * 3 + a[0]) % kNodes]);
        }
        if (slot == 32) return P(&gTreeNames[t].s);
        return r;
    }
    case kNode:
        if (slot == 15) {
            uint32_t *out = reinterpret_cast<uint32_t *>(a[0]);
            std::memcpy(out, gW.nodeOperands[self - gW.nodes], 0x18);
            return a[0];
        }
        return r;
    case kCache: {
        const uint32_t instance = reinterpret_cast<const uint32_t *>(a[0])[2];
        // A found key (al != 0) always comes with its resource: GetTree (0x46a22b) uses it without a null test. Not found
        // answers depend on the instance id (instance % 7 == 6 misses) and never write.
        if (instance % 7 == 6) return r & ~0xffu;
        Fake *answer = &gW.trees[instance % kTrees];
        if (reinterpret_cast<const uint32_t *>(a[0])[0] == B::kConstantsType) answer = &gW.constants;
        if (r & 0xff) *reinterpret_cast<Fake **>(a[2]) = AddRefd(answer);
        (void)w;
        return r;
    }
    case kService:
        if (slot == 3) return P(&gW.db);
        if (slot == 5 && (r & 0xff)) *reinterpret_cast<Fake **>(a[2]) = AddRefd(&gW.strings); // GetStringCount (0x469e3e) uses it untested
        if (slot == 34 && (r & 0xff)) *reinterpret_cast<Fake **>(a[2]) = AddRefd(&gW.record); // found: always a record
        if (slot == 36) { // ListKeys(keys, group, type): the block of 16-byte keys {type, group, id, 0}
            uint32_t *keys = reinterpret_cast<uint32_t *>(a[0]);
            const uint32_t count = uint32_t(gKeyIds.size());
            uint32_t *block = count ? static_cast<uint32_t *>(RZMemory::Malloc(count * 16)) : nullptr;
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t key[4] = {a[2], a[1], gKeyIds[i], 0};
                std::memcpy(block + i * 4, key, 16);
            }
            keys[0] = P(block);
            keys[1] = P(block + count * 4);
            keys[2] = keys[1];
            return count;
        }
        return r;
    case kDb:
        if (slot == 7) *reinterpret_cast<Fake **>(a[2]) = AddRefd(&gW.trees[a[1] % kTrees]); // always (CreateTree uses it)
        if (slot == 34 && (r & 0xff)) *reinterpret_cast<Fake **>(a[1]) = AddRefd(&gW.record); // UncacheTree (0x46dccd) uses it untested
        return r;
    case kConstants:
        if (slot == 13) Text(self, reinterpret_cast<void *>(a[0]), 13);
        return r;
    case kTarget:
        if (slot == 11) return P(&gDumped);
        if (slot == 14) return P(gBasePath.c_str());
        // The target's flags are bools: al is 0 or 1 (the original keeps the byte and prints the numeric id too for any other
        // value, which no caller makes), the rest of eax is whatever.
        if (slot == 3 || slot == 5 || slot == 7 || slot == 9) return (r & ~0xffu) | (r & 1);
        return r;
    case kFramework:
        if (slot == 3) *reinterpret_cast<Fake **>(a[2]) = AddRefd(&gW.checker); // always (CheckFramework uses it)
        return r;
    default: return r;
    }
}

template <unsigned S, unsigned... I> uint32_t __fastcall SlotThunk(Fake *self, void *, shape::StackWord<I>... w)
{
    const uint32_t args[] = {0u, static_cast<uint32_t>(w)...};
    return Handle(self, S, args + 1, sizeof...(I));
}
template <unsigned S, unsigned... I> void *ThunkAddress(std::integer_sequence<unsigned, I...>)
{
    return reinterpret_cast<void *>(&SlotThunk<S, I...>);
}
template <unsigned S> void *ThunkFor(unsigned words)
{
    switch (words) {
    case 0: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 0>{});
    case 1: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 1>{});
    case 2: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 2>{});
    case 3: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 3>{});
    case 4: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 4>{});
    default: return ThunkAddress<S>(std::make_integer_sequence<unsigned, 5>{});
    }
}
template <unsigned... S> void *ThunkOf(unsigned slot, unsigned words, std::integer_sequence<unsigned, S...>)
{
    void *result = nullptr;
    ((slot == S ? (result = ThunkFor<S>(words), 0) : 0), ...);
    return result;
}
uint32_t BadSlot(void *, unsigned) { gFailedSlot = true; return 0; }

void *__fastcall DirectorFramework(void *, void *) { return &gW.framework; }
void *gDirectorVt[16];

void BuildVTables()
{
    static bool built;
    if (built) return;
    built = true;
    for (unsigned k = 0; k < kKinds; ++k) {
        for (unsigned s = 0; s < kSlots; ++s) gVTables[k][s] = shape::TrapFor<BadSlot>(0);
        for (const SlotSpec &spec : kSpecs[k])
            gVTables[k][spec.slot] = ThunkOf(spec.slot, spec.words, std::make_integer_sequence<unsigned, kSlots>{});
    }
    for (void *&slot : gDirectorVt) slot = shape::TrapFor<BadSlot>(0);
    gDirectorVt[12] = reinterpret_cast<void *>(&DirectorFramework);
}

void Init(Fake &f, Kind kind, uint32_t id, std::mt19937 &r)
{
    f.vt = gVTables[kind];
    f.id = id;
    f.kind = kind;
    f.refs = 1 + r() % 3;
    for (unsigned s = 0; s < kSlots; ++s) {
        // Byte-valued answers include 0x100 / 0xff01 (al 0 or 1 with the upper bits set): a caller reading eax shows.
        const uint32_t pick = r() % 8;
        f.ret[s] = pick < 3 ? 0u : pick < 6 ? 1u : pick == 6 ? 0x100u : (r() | 1u);
        f.writes[s] = r() % 5 != 0;
    }
    std::snprintf(f.name, sizeof f.name, "f%u", id % 3);
}

void BuildWorld(uint32_t seed)
{
    BuildVTables();
    std::mt19937 r(seed);
    uint32_t id = 1;
    for (Fake &f : gW.sources) Init(f, kSource, id++, r);
    Init(gW.prims, kPrims, id++, r);
    for (Fake &f : gW.trees) Init(f, kTree, id++, r);
    for (Fake &f : gW.nodes) Init(f, kNode, id++, r);
    Init(gW.cache, kCache, id++, r);
    Init(gW.service, kService, id++, r);
    Init(gW.db, kDb, id++, r);
    Init(gW.record, kRecord, id++, r);
    Init(gW.persist, kPersist, id++, r);
    Init(gW.strings, kStrings, id++, r);
    Init(gW.constants, kConstants, id++, r);
    Init(gW.checker, kChecker, id++, r);
    Init(gW.framework, kFramework, id++, r);
    Init(gW.target, kTarget, id++, r);
    for (unsigned t = 0; t < kTrees; ++t) gW.treeNodes[t] = r() % 5 == 0 ? 0u : r() % 7;
    for (unsigned i = 0; i < kNodes; ++i) {
        uint32_t *o = gW.nodeOperands[i];
        for (unsigned j = 0; j < 6; ++j) o[j] = r();
        if (r() % 3 == 0) o[1] = o[2] = 0xffffffffu;
        else if (r() % 3 == 0) o[1] = 0xffffffffu;
        // node opcodes: primitives, tree calls into the fake trees' ids, and odd ones
        const uint32_t pick = r() % 4;
        gW.nodes[i].ret[3] = pick == 0 ? r() % 0x100 : pick == 1 ? 0x100 + r() % 8 : pick == 2 ? 0x1000 + r() % 8 : r();
    }
    // Branch targets (node slots 6 and 8): the three named values, small numbers and any word of 16 bits.
    std::mt19937 targets(seed ^ 0x7a11u);
    const auto target = [&]() -> uint32_t {
        const uint32_t pick = targets() % 6;
        return pick < 3 ? 0xfffcu + pick : pick == 3 ? targets() % 10 : targets() & 0xffff;
    };
    for (Fake &node : gW.nodes) node.ret[6] = target(), node.ret[8] = target();
    for (unsigned t = 0; t < kTrees; ++t) {
        char text[16];
        std::snprintf(text, sizeof text, "tree%u", t);
        // An empty name (the dump falls back to the id) and a one-character one, besides the longer ones.
        gTreeNames[t].s.Construct(t % 4 == 3 ? "" : t % 4 == 2 ? "x" : text);
    }
}

void TearDownWorld()
{
    for (TreeName &n : gTreeNames) n.s.Destruct();
}

// The world's globals, saved and restored around a case.
struct Globals {
    uint32_t saved[8];
    const uint32_t rvas[8] = {kCacheC, kServiceCache, kDirector, kDirectorGuard, kSizeGuardA, kSizeGuardB, 0, 0};
    Globals()
    {
        for (unsigned i = 0; i < 6; ++i) saved[i] = *GameAddress<uint32_t>(rvas[i]);
        *GameAddress<void *>(kCacheC) = &gW.cache;
        *GameAddress<void *>(kServiceCache) = &gW.service;
        *GameAddress<void *>(kDirector) = gDirectorVt;
        *GameAddress<int32_t>(kDirectorGuard) = INT32_MIN;
        *GameAddress<int32_t>(kSizeGuardA) = INT32_MIN; // the statics count as built: the init path needs the CRT
        *GameAddress<int32_t>(kSizeGuardB) = INT32_MIN;
    }
    ~Globals()
    {
        for (unsigned rva : {kSizeVecA, kSizeVecB}) {
            uint32_t *v = GameAddress<uint32_t>(rva);
            if (v[0]) ::operator delete(reinterpret_cast<void *>(v[0]));
            v[0] = v[1] = v[2] = 0;
        }
        for (unsigned i = 0; i < 6; ++i) *GameAddress<uint32_t>(rvas[i]) = saved[i];
    }
};

// ---- breakpoints ----

void SeedBreakpoints(std::mt19937 &r)
{
    cTSBehaviorBreakpoints &list = B::Breakpoints();
    const uint32_t count = r() % 3 == 0 ? 0 : r() % 7;
    for (uint32_t i = 0; i < count; ++i) {
        cTSBehaviorBreakpoint bp;
        char text[12];
        std::snprintf(text, sizeof text, r() % 4 == 0 ? "zz" : "f%u-0", r() % 3);
        bp.mName.mString = text;
        const uint32_t pick = r() % 4;
        bp.mTreeId = pick == 0 ? int32_t(0x100 + r() % 8) : pick == 1 ? int32_t(0x1000 + r() % 8) : pick == 2 ? int32_t(0x2000 + r() % 4) : int32_t(r() % 0x3000);
        bp.mNode = r() % 5 == 0 ? -1 : int32_t(r() % 8);
        list.push_back(bp);
    }
}

void CaptureBreakpoints(Blob &out)
{
    cTSBehaviorBreakpoints &list = B::Breakpoints();
    out.insert(out.end(), {0xB9B9u, uint32_t(list.size()), uint32_t(list.capacity())});
    for (const cTSBehaviorBreakpoint &bp : list) {
        out.insert(out.end(), {vtpair::IsTable(P(bp.mName.mVTable), 0xd9b470) ? 1u : 0u, bp.mName.mRefCount,
                               uint32_t(bp.mTreeId), uint32_t(bp.mNode), uint32_t(bp.mName.mString.size())});
        for (char c : bp.mName.mString) out.push_back(uint8_t(c));
    }
    cTSBehaviorBreakpoints().swap(list);
}

// ---- the object ----

void Seed(B *b, std::mt19937 &r)
{
    b->mRefCount = 1 + r() % 3;
    Fake *pick[3];
    for (Fake *&f : pick) f = r() % 5 == 0 ? nullptr : &gW.sources[r() % kSources];
    b->mGlobalSource = reinterpret_cast<cTSBehaviorSource *>(pick[0]);
    b->mSemiGlobalSource = reinterpret_cast<cTSBehaviorSource *>(pick[1]);
    b->mPrivateSource = reinterpret_cast<cTSBehaviorSource *>(pick[2]);
    for (Fake *f : pick) AddRefd(f);
    b->mGlobalGroup = r();
    b->mSemiGlobalGroup = r();
    b->mPrivateGroup = r();
    b->mOwner = r();
    b->mPrimitives = r() % 6 == 0 ? nullptr : reinterpret_cast<cIGZUnknown *>(AddRefd(&gW.prims));
}

void CaptureObject(Blob &out, const B *b)
{
    for (uint32_t off = 4; off < B::kSize; off += 4) out.push_back(Map(shape::Word(b, off)));
}

void CaptureWorld(Blob &out)
{
    unsigned count;
    Fake *all = AllFakes(count);
    out.push_back(0xFEFEu);
    for (unsigned i = 0; i < count; ++i) out.push_back(all[i].refs);
    for (cRZString *s : gStrings)
        if (s) {
            out.push_back(uint32_t(s->mString.size()));
            for (char c : s->mString) out.push_back(uint8_t(c));
        }
}

unsigned Slot(uint32_t rva)
{
    const unsigned slot = shape::SlotOf(B::kOriginalVTable, B::kVTableSlots, rva);
    if (slot == ~0u) {
        std::printf("  no slot holds 0x%x\n", rva);
        std::abort();
    }
    return slot;
}

// Both routes call through the object's own vtable: the game's (slot n holds the RVA) on route 0, ours on route 1.
template <class... Args> uint32_t CallAt(void *b, unsigned slot, Args... args)
{
    using Fn = uint32_t(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(b))[slot](b, args...);
}
// Route 2 (the adapter route, for the slots whose RVA hook stays: the byte matches): the object built by the original
// factory carries a copy of the game's vtable with an arity-matched trap in the case's slot, and the hook's adapter is called
// (an adapter that dispatched virtually lands in the trap). Other cases run route 2 as route 0 and are not compared.
using A = cTSBehaviorAdapters;
struct AdapterOf {
    uint32_t rva;
    void *adapter;
};
const AdapterOf kAdapters[] = {
    {0x46d020, reinterpret_cast<void *>(&A::QueryInterface)},
    {0x46d7c0, reinterpret_cast<void *>(&A::ApplyAllBreakpoints)},
    {0x46e0e0, reinterpret_cast<void *>(&A::SetGlobalSource)},
    {0x46e2b0, reinterpret_cast<void *>(&A::SetSemiGlobalSource)},
    {0x46e270, reinterpret_cast<void *>(&A::SetPrivateSource)},
    {0x46a730, reinterpret_cast<void *>(&A::GetGroupForId)},
    {0x46bd90, reinterpret_cast<void *>(&A::GetSourceForId)},
    {0x46be30, reinterpret_cast<void *>(&A::GetSourceName)},
    {0x46bc50, reinterpret_cast<void *>(&A::DescribePrimitive)},
    {0x46c3e0, reinterpret_cast<void *>(&A::LoadBreakpoints)},
    {0x46c000, reinterpret_cast<void *>(&A::GetKindForId)},
};
void *gTrapVT[B::kVTableSlots];
bool gAdapterCalled;
uint32_t AdapterTrap(void *, unsigned)
{
    gLog.push_back(0x7A7A7A7Au);
    return 0;
}

template <class... Args> uint32_t CallRoute(difftest::Context &, int route, void *b, uint32_t rva, Args... args)
{
    const unsigned slot = Slot(rva);
    if (route == 2) {
        for (const AdapterOf &a : kAdapters) {
            if (a.rva != rva) continue;
            std::memcpy(gTrapVT, GameAddress<void>(B::kOriginalVTable), sizeof gTrapVT);
            gTrapVT[slot] = shape::TrapFor<&AdapterTrap>(sizeof...(Args));
            *static_cast<void **>(b) = gTrapVT;
            gAdapterCalled = true;
            using Fn = uint32_t(__fastcall *)(void *, void *, Args...);
            return reinterpret_cast<Fn>(a.adapter)(b, nullptr, args...);
        }
    }
    return CallAt(b, slot, args...);
}

// One case: the world and the object from `seed`, then `call(route, object, r)` with r drawn alike on both routes; the
// result masked by `mask`.
using Call = std::function<uint32_t(int route, B *b, std::mt19937 &r)>;

Blob RunRoute(difftest::Context &ctx, int route, uint32_t seed, uint32_t mask, const Call &call)
{
    BuildWorld(seed);
    Globals globals;
    std::mt19937 r(seed ^ 0x9e3779b9u);
    SeedBreakpoints(r);
    B *b = route == 1 ? B::Create() : static_cast<B *>(ctx.Original<void *(__cdecl *)()>(kFactory)());
    Seed(b, r);
    for (cRZString *&s : gStrings) {
        s = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
        s->Construct();
        if (r() % 2) s->mString.assign(r() % 20, char('a' + r() % 26));
    }
    gThis = b;
    uint32_t top = 0;
    gStackTop = P(&top);
    gLog.clear();
    gFailedSlot = false;
    const uint32_t result = call(route, b, r);
    Blob out = gLog;
    out.push_back(0xAAAAu);
    out.push_back(result & mask);
    out.push_back(gFailedSlot);
    CaptureObject(out, b);
    CaptureWorld(out);
    CaptureBreakpoints(out);
    for (cRZString *&s : gStrings) {
        s->Destruct();
        ::operator delete(s);
        s = nullptr;
    }
    ::operator delete(b); // the members are fakes: nothing else to free
    TearDownWorld();
    return out;
}

void Compare(difftest::Context &ctx, const char *name, uint32_t seed, const Blob &a, const Blob &b)
{
    if (a == b) {
        ++ctx.cases;
        return;
    }
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;    ctx.Fail("%s seed %u: differs at word %zu (%zu / %zu words): %08x / %08x", name, seed, at, a.size(), b.size(),
             at < a.size() ? a[at] : 0u, at < b.size() ? b[at] : 0u);
}

void Run(difftest::Context &ctx, const char *name, uint32_t seeds, uint32_t mask, const Call &call)
{
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        const Blob original = RunRoute(ctx, 0, seed, mask, call);
        const Blob ours = RunRoute(ctx, 1, seed, mask, call);
        Compare(ctx, name, seed, original, ours);
        gAdapterCalled = false;
        const Blob adapter = RunRoute(ctx, 2, seed, mask, call);
        if (gAdapterCalled) Compare(ctx, (std::string(name) + " (adapter)").c_str(), seed, original, adapter);
        if (ctx.failures.size() > 8) return;
    }
}

uint32_t TreeId(std::mt19937 &r)
{
    switch (r() % 10) {
    case 8:
    case 9: { // the edges of the id ranges exactly (16-bit compares), with and without upper bits
        const uint32_t edges[] = {0xff, 0x100, 0xfff, 0x1000, 0x1fff, 0x2000, 0x2710, 0x2711, 0x7fff, 0x8000, 0xffff, 0};
        const uint32_t edge = edges[r() % 12];
        return r() % 3 == 0 ? (r() & 0xffff0000u) | edge : edge;
    }
    case 0: return r() % 0x100;
    case 1: return 0x100 + r() % 8;
    case 2: return 0x1000 + r() % 8;
    case 3: return 0x2000 + r() % 8;
    case 4: return r();
    case 5: return 0x7fff;
    case 6: return 0xfff + r() % 3;
    default: return (r() & 0xffff0000u) | (0x2700 + r() % 32);
    }
}
// A kind argument: 0..4, and the edges of its 16-bit signed switch (-1, 0x8000, upper bits over 1 and 3).
uint32_t Kind(std::mt19937 &r)
{
    const uint32_t kinds[] = {0, 1, 2, 3, 4, 0xffff, 0xffffffffu, 0x8000, 0x10001, 0xffff0003u};
    return r() % 3 ? r() % 5 : kinds[r() % 10];
}
uint32_t Word(std::mt19937 &r) { return r() % 3 == 0 ? r() % 6 : r(); }
uint32_t Flag(std::mt19937 &r) { return r() % 3 == 0 ? 0u : r() % 2 ? 1u : (r() & 0xffffff00u) | 1u; }
uint32_t Str(std::mt19937 &r) { return P(gStrings[r() % 4]); }
uint32_t Src(std::mt19937 &r) { return r() % 4 == 0 ? 0u : P(&gW.sources[r() % kSources]); }

} // namespace gu
} // namespace

using namespace gu;

// Small slots: QueryInterface, AddRef/Release above zero, the source setters and getters, ids, kinds, names of sources.
DIFF_TEST(Behavior_Slots, 0x46d020)
{
    struct Case {
        uint32_t rva;
        uint32_t mask;
        Call call;
    };
    const Case cases[] = {
        {0x46d020, 0xff, [&](int route, B *b, std::mt19937 &r) {
             static void *out;
             out = nullptr;
             const uint32_t iids[] = {1, B::kInterfaceId, r(), 0x1b269450};
             const uint32_t result = CallRoute(ctx, route, b, 0x46d020, iids[r() % 4], P(&out));
             gLog.push_back(Map(P(out)));
             return result;
         }},
        {0x46c350, 0xff, [&](int route, B *b, std::mt19937 &r) {
             const uint32_t prims = r() % 3 == 0 ? 0u : r() % 2 ? P(&gW.prims) : P(b->mPrimitives);
             return CallRoute(ctx, route, b, 0x46c350, Word(r), prims, Src(r), Src(r), Src(r));
         }},
        {0x46e0e0, 0, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46e0e0, Word(r), r() % 3 ? Src(r) : P(b->mGlobalSource)); }},
        {0x46e2b0, 0, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46e2b0, Word(r), r() % 3 ? Src(r) : P(b->mSemiGlobalSource)); }},
        {0x46e270, 0, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46e270, Word(r), r() % 3 ? Src(r) : P(b->mPrivateSource)); }},
        {0x46a730, ~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a730, TreeId(r)); }},
        {0x46bd90, ~0u, [&](int route, B *b, std::mt19937 &r) { return Map(CallRoute(ctx, route, b, 0x46bd90, TreeId(r))); }},
        {0x46a780, ~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a780, Kind(r)); }},
        {0x46bde0, ~0u, [&](int route, B *b, std::mt19937 &r) { return Map(CallRoute(ctx, route, b, 0x46bde0, Kind(r))); }},
        {0x46a700, 0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a700, Str(r)); }},
        {0x46be60, 0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46be60, Str(r)); }},
        {0x46bd60, 0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46bd60, Str(r)); }},
        {0x46be30, 0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46be30, TreeId(r), r() % 5 ? Str(r) : 0u); }},
        {0x46a130, ~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a130, Kind(r)); }},
        {0x46a800, ~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a800, Kind(r)); }},
        {0x46a280, 0, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a280, Kind(r), Str(r)); }},
        {0x46c000, ~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46c000, TreeId(r)); }},
        {0x46bc50, 0, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46bc50, Word(r), Word(r), Str(r)); }},
        // folded slots: AddRef, Release above one, the getters, the empty slots, AsBehavior
        // (Release keeps the object: the count starts at 2 or more; the last reference is Behavior_Lifetime's.)
        {0x148fb0, ~0u, [&](int, B *b, std::mt19937 &r) {
             const unsigned folded[] = {1, 2, 9, 10, 11, 14, 15, 16, 28, 37, 38, 42, 48, 49};
             b->mRefCount = 2 + r() % 3;
             const unsigned slot = folded[r() % 14];
             gLog.push_back(slot);
             const uint32_t result = Map(CallAt(b, slot));
             return slot == 28 || slot == 42 ? 0u : result; // the empty slots return void (eax is the call target)
         }},
    };
    for (const Case &c : cases) Run(ctx, "slot", 80, c.mask, c.call);
}

// Trees and resources: GetTree, CreateTree, UncacheTree, SaveTree, ReloadTree, GetConstants, GetConstantsName,
// GetStringCount, CheckFramework, FindTree, GetTreeSize.
DIFF_TEST(Behavior_Trees, 0x46a1a0)
{
    static void *out;
    const std::pair<uint32_t, std::pair<uint32_t, Call>> cases[] = {
        {0x46a1a0, {~0u, [&](int route, B *b, std::mt19937 &r) { return Map(CallRoute(ctx, route, b, 0x46a1a0, TreeId(r))); }}},
        {0x469820, {0xff, [&](int route, B *b, std::mt19937 &r) {
             out = nullptr;
             const uint32_t result = CallRoute(ctx, route, b, 0x469820, TreeId(r), Word(r), P(&out), Word(r));
             gLog.push_back(Map(P(out)));
             return result;
         }}},
        {0x46dc40, {0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46dc40, TreeId(r)); }}},
        // SaveTree is a bool: its callers test the byte, the original passes the callee's al on, ours the truth value.
        {0x46dd10, {0xff, [&](int route, B *b, std::mt19937 &r) { return uint32_t((CallRoute(ctx, route, b, 0x46dd10, TreeId(r)) & 0xff) != 0); }}},
        {0x46dbe0, {0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46dbe0, TreeId(r)); }}},
        // GetConstants: its callers read al only (the upper bits of the callee's answer are not part of the result).
        {0x46a2a0, {0xff, [&](int route, B *b, std::mt19937 &r) {
             out = nullptr;
             const uint32_t result = CallRoute(ctx, route, b, 0x46a2a0, TreeId(r), Word(r), P(&out));
             gLog.push_back(Map(P(out)));
             return result;
         }}},
        {0x46a300, {0, [&](int route, B *b, std::mt19937 &r) {
             // the constants come from the resource cache (slot 72 answers a BCON key with the constants fake)
             return CallRoute(ctx, route, b, 0x46a300, TreeId(r), Str(r));
         }}},
        {0x469dd0, {0xffff, [&](int route, B *b, std::mt19937 &) { return CallRoute(ctx, route, b, 0x469dd0); }}},
        {0x46be90, {0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46be90, Word(r), Word(r), Word(r)); }}},
        {0x46c010, {~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46c010, TreeId(r), Flag(r), Flag(r)); }}},
        {0x46a3b0, {~0u, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46a3b0, TreeId(r)); }}},
    };
    unsigned n = 0;
    for (const auto &c : cases) Run(ctx, ("tree case " + std::to_string(n++)).c_str(), 150, c.second.first, c.second.second);
}

// Names and text: GetTreeName, DescribeNode.
DIFF_TEST(Behavior_Names, 0x46c120)
{
    // Both name primitives through +0x24 without a null test (0x46c14c, and DescribeNode's primitive branch): Init always
    // sets it in game, so the cases here keep it.
    Run(ctx, "tree name", 300, 0, [&](int route, B *b, std::mt19937 &r) {
        if (!b->mPrimitives) b->mPrimitives = reinterpret_cast<cIGZUnknown *>(AddRefd(&gW.prims));
        return CallRoute(ctx, route, b, 0x46c120, TreeId(r), Str(r));
    });
    Run(ctx, "describe node", 300, 0, [&](int route, B *b, std::mt19937 &r) {
        if (!b->mPrimitives) b->mPrimitives = reinterpret_cast<cIGZUnknown *>(AddRefd(&gW.prims));
        return CallRoute(ctx, route, b, 0x46b950, Word(r), P(&gW.nodes[r() % kNodes]), Str(r));
    });
}

// Breakpoints: ApplyBreakpoints, ApplyAllBreakpoints, the per-source walk (static, by RVA and ours), SetBreakpoint, and Init
// (which applies them all).
DIFF_TEST(Behavior_Breakpoints, 0x46d7f0)
{
    Run(ctx, "apply", 300, 0xff, [&](int route, B *b, std::mt19937 &r) { return CallRoute(ctx, route, b, 0x46d7f0, TreeId(r)); });
    Run(ctx, "apply all", 300, 0, [&](int route, B *b, std::mt19937 &) { return CallRoute(ctx, route, b, 0x46d7c0); });
    Run(ctx, "source walk", 300, 0, [&](int route, B *b, std::mt19937 &r) {
        const uint32_t source = Src(r);
        if (route == 0) ctx.Original<void(__cdecl *)(void *, uint32_t)>(0x46da40)(b, source);
        else B::ApplySourceBreakpoints(b, reinterpret_cast<cTSBehaviorSource *>(source));
        return 0u;
    });
    Run(ctx, "set", 400, 0, [&](int route, B *b, std::mt19937 &r) {
        const uint32_t node = r() % 3 == 0 ? r() : r() % 8;
        return CallRoute(ctx, route, b, 0x46de90, TreeId(r), node, Flag(r));
    });
    // The tree and node of a breakpoint already in the list (removed when off, kept when on, if the source's name matches).
    Run(ctx, "set existing", 300, 0, [&](int route, B *b, std::mt19937 &r) {
        const cTSBehaviorBreakpoints &list = B::Breakpoints();
        uint32_t tree = TreeId(r), node = r() % 8;
        if (!list.empty()) {
            const cTSBehaviorBreakpoint &bp = list[r() % list.size()];
            tree = uint32_t(bp.mTreeId);
            node = uint32_t(bp.mNode) & 0xff;
        }
        return CallRoute(ctx, route, b, 0x46de90, tree, node, Flag(r));
    });
    Run(ctx, "init", 200, 0xff, [&](int route, B *b, std::mt19937 &r) {
        return CallRoute(ctx, route, b, 0x46c350, Word(r), P(&gW.prims), Src(r), Src(r), Src(r));
    });
}

// The static helpers by RVA against ours: KindName 0x46f1c0, KindForId 0x46f230.
DIFF_TEST(Behavior_Kinds, 0x46f230)
{
    for (uint32_t v = 0; v < 0x10000; v += 1) {
        const uint32_t word = v | (v * 0x9e3779b9u & 0xffff0000u);
        const uint32_t a = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x46f230)(word), b = B::KindForId(word);
        if (a != b) ctx.Fail("KindForId(0x%x): %u / %u", word, a, b);
        ++ctx.cases;
    }
    Run(ctx, "kind name", 40, 0, [&](int route, B *, std::mt19937 &r) {
        const uint32_t kind = r() % 3 ? r() % 6 : r();
        cIGZString *out = gStrings[r() % 4]->AsInterface();
        if (route == 0) ctx.Original<void(__cdecl *)(uint32_t, cIGZString *)>(0x46f1c0)(kind, out);
        else B::KindName(kind, out);
        return 0u;
    });
}

// ---- the file functions: LoadBreakpointFile 0x46f290, DumpSourceTrees 0x46c610, DumpNode 0x46ca20, FormatTarget 0x46bf50 ----
//
// Both routes work on real files in the sandbox directory (the same name for both): the text a case writes (or the dump a case
// reads back, byte for byte) goes into the compared log. The original route opens its files with the original's C runtime
// (fopen 0x83aa0f, fclose 0x838ff4: DumpNode takes the FILE it writes to), ours with ours.
std::string Scratch(const char *tag, int route)
{
    const std::wstring &wide = difftest::SandboxDir();
    std::string dir;
    for (const wchar_t c : wide) dir += static_cast<char>(c);
    (void)route; // the routes run one after the other, so one name serves all and the logged paths agree
    return dir + "ts2_zt_" + tag + ".txt";
}

void WriteText(const std::string &path, const std::string &text)
{
    if (FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
}

// A text file the code only reads: the three routes of a seed get the same text, so it is written once for them.
class InputFile {
public:
    explicit InputFile(std::string path) : mPath(std::move(path)) {}
    ~InputFile() { std::remove(mPath.c_str()); }
    void Hold(const std::optional<std::string> &text) // none: no such file
    {
        const bool held = mSet && text == mText;
        if (!held && text) WriteText(mPath, *text);
        if (!held && !text) std::remove(mPath.c_str());
        mText = text;
        mSet = true;
    }

private:
    std::string mPath;
    std::optional<std::string> mText;
    bool mSet = false;
};

void LogBytes(const std::vector<uint8_t> &bytes)
{
    gLog.insert(gLog.end(), {0xF11Eu, uint32_t(bytes.size())});
    gLog.insert(gLog.end(), bytes.begin(), bytes.end());
}

// The file's bytes into the log (a missing file as its own marker), the file removed.
void TakeFile(const std::string &path, bool skipHeader = false)
{
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) {
        gLog.insert(gLog.end(), {0xF11Eu, 0xFFFFFFFFu});
        return;
    }
    std::vector<uint8_t> bytes;
    for (int c; (c = std::fgetc(f)) != EOF;) bytes.push_back(uint8_t(c));
    std::fclose(f);
    std::remove(path.c_str());
    if (skipHeader) {
        // ORIGINAL-BUG (DumpSourceTrees): the header line is the source name's std::string passed to fprintf by value, so %s
        // prints the bytes of the cRZString's vtable (code addresses) up to the first zero byte; ours prints the name. Only
        // that each such line is there and ended is compared. A header is the first line of the file or the one after the blank
        // line that closes the previous source's trees.
        std::vector<uint8_t> body;
        size_t pos = 0;
        bool header = true;
        while (pos < bytes.size()) {
            const auto eol = std::find(bytes.begin() + pos, bytes.end(), uint8_t('\n'));
            const size_t next = eol == bytes.end() ? bytes.size() : size_t(eol - bytes.begin()) + 1;
            if (header) {
                gLog.push_back(eol == bytes.end() ? 0u : 1u);
            } else {
                body.insert(body.end(), bytes.begin() + pos, bytes.begin() + next);
            }
            const size_t length = next - pos;
            header = !header && (length == 1 || (length == 2 && bytes[pos] == '\r'));
            pos = next;
        }
        bytes = body;
    }
    LogBytes(bytes);
}

std::string BreakpointFileText(std::mt19937 &r)
{
    const char *eol = r() % 3 == 0 ? "\r\n" : "\n";
    const int count = r() % 6 == 0 ? int(r() % 3) - 1 : int(r() % 5);
    std::string text = std::string(r() % 7 == 0 ? " " : "") + std::to_string(count) + eol;
    const unsigned entries = r() % 6; // the file may hold fewer or more than it says
    for (unsigned i = 0; i < entries; ++i) {
        const uint32_t pick = r() % 5;
        text += pick == 0 ? "" : pick == 1 ? "name with spaces" : "f" + std::to_string(r() % 3) + "-0";
        text += eol;
        const uint32_t id = r() % 6;
        text += id == 0 ? "abc" : id == 1 ? "-" + std::to_string(r() % 50) : id == 2 ? std::to_string(r() % 70000) + "x" : std::to_string(0x100 + r() % 0x3000);
        text += eol;
        text += r() % 6 == 0 ? "" : std::to_string(int(r() % 20) - 3);
        if (i + 1 < entries || r() % 2) text += eol;
    }
    return text;
}

// A tree id the fake cache answers (its instance is not one that misses), with upper bits now and then.
uint32_t DumpTreeId(std::mt19937 &r)
{
    uint32_t id = TreeId(r) & 0xffff;
    while (uint32_t(int32_t(int16_t(id))) % 7 == 6) ++id;
    return id & 0xffff;
}

// The world of a dump: long source names, trees that are always found, the keys the service lists, the target's list of
// sources already dumped (a few of the fake sources) and its base path.
void PrepareDump(int route, B *b, std::mt19937 &r)
{
    gDumpWorld = true;
    gW.cache.ret[72] |= 1;
    for (Fake &node : gW.nodes) node.ret[3] &= 0xffff;
    if (!b->mPrimitives) b->mPrimitives = reinterpret_cast<cIGZUnknown *>(AddRefd(&gW.prims));
    if (!b->mPrivateSource) b->mPrivateSource = reinterpret_cast<cTSBehaviorSource *>(AddRefd(&gW.sources[0]));
    gKeyIds.clear();
    for (unsigned n = r() % 5; n; --n) gKeyIds.push_back(DumpTreeId(r) | (r() % 6 == 0 ? r() & 0xffff0000u : 0u));
    static std::vector<void *> dumped;
    dumped.clear();
    for (unsigned n = r() % 4; n; --n) dumped.push_back(&gW.sources[r() % kSources]);
    gDumped = {dumped.data(), dumped.data() + dumped.size(), dumped.data() + dumped.size()};
    gBasePath = Scratch("dump", route);
}

void RemoveDump()
{
    for (const char *name : {"", "dumped-source-f0.txt", "dumped-source-f1.txt", "dumped-source-f2.txt"})
        std::remove((gBasePath + name).c_str());
}

void TakeDump()
{
    for (const char *name : {"", "dumped-source-f0.txt", "dumped-source-f1.txt", "dumped-source-f2.txt"})
        TakeFile(gBasePath + name, true);
    gDumpWorld = false;
}

// The image's C runtime is not initialised under the harness (its stream table is empty), so the original's fopen 0x83aa0f,
// fprintf 0x46f6a0, fclose 0x838ff4, _snprintf 0x176ff0 and atoi 0x830972 stand in with the toolchain's: library code, not
// what is tested.
FILE *__cdecl StandFopen(const char *path, const char *mode) { return std::fopen(path, mode); }
int __cdecl StandFclose(FILE *file) { return std::fclose(file); }
int __cdecl StandAtoi(const char *text) { return std::atoi(text); }
int __cdecl StandFprintf(FILE *file, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int n = std::vfprintf(file, format, args);
    va_end(args);
    return n;
}
int __cdecl StandSnprintf(char *buffer, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int n = _vsnprintf(buffer, size, format, args);
    va_end(args);
    return n;
}

// The original's operator new 0x824632 and sized delete 0x824624 (the dump's strings) stand in with the toolchain's, so what
// either side allocates the other may free.
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// While alive, the image's allocator service cache (0x10c95d4, guard 0x10c95d8) holds an object with the game's own allocator
// service vtable (0xda3cd4): the original copies the dumped-sources list with it and frees the key block (0x195720) through
// it, and the blocks are the game allocator's (RZMemory::Malloc) like ours.
struct AllocatorScope {
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    alignas(8) uint8_t object[16] = {};
    explicit AllocatorScope(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8)), savedCache(*cache), savedGuard(*guard)
    {
        const void *vtable = ctx.image.At<void>(0xda3cd4);
        std::memcpy(object, &vtable, sizeof(vtable));
        *cache = object;
        *guard = INT32_MIN;
    }
    AllocatorScope(const AllocatorScope &) = delete;
    ~AllocatorScope()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

// 0x46f290 (original LoadBreakpointFile) assigns the path into the image's static cRZString at 0x1012914 (XC slot 221).
// Leaving a heap buffer there makes StaticInit_ObjectsOnImageTable snapshot and double-free it when both run in one shard.
struct BreakpointFilePathScope {
    uint8_t *slot;
    uint8_t saved[sizeof(cRZString)];
    explicit BreakpointFilePathScope(difftest::Context &ctx) : slot(ctx.image.At<uint8_t>(0x1012914))
    {
        std::memcpy(saved, slot, sizeof saved);
        reinterpret_cast<cRZString *>(slot)->Construct();
    }
    BreakpointFilePathScope(const BreakpointFilePathScope &) = delete;
    ~BreakpointFilePathScope()
    {
        reinterpret_cast<cRZString *>(slot)->Destruct();
        std::memcpy(slot, saved, sizeof saved);
    }
};

DIFF_TEST(Behavior_Files, 0x46f290)
{
    difftest_alloc::GameAllocatorFixture gameAllocator;
    AllocatorScope allocator(ctx);
    shape::CodePatch newPatch{0x824632, shape::CodeOf(&GameNew)}, deletePatch{0x824624, shape::CodeOf(&GameDelete)};
    BreakpointFilePathScope breakpointFilePath(ctx);
    shape::CodePatch fopenPatch{0x83aa0f, shape::CodeOf(&StandFopen)}, fclosePatch{0x838ff4, shape::CodeOf(&StandFclose)},
        atoiPatch{0x830972, shape::CodeOf(&StandAtoi)}, printPatch{0x46f6a0, shape::CodeOf(&StandFprintf)},
        snprintfPatch{0x176ff0, shape::CodeOf(&StandSnprintf)};
    // The breakpoint file: the slot (the hook's adapter on its third route) and the function by its address.
    const std::string loadPath = Scratch("load", 0);
    InputFile loadFile(loadPath);
    Run(ctx, "load breakpoints", 200, 0, [&](int route, B *b, std::mt19937 &r) {
        if (r() % 8) loadFile.Hold(BreakpointFileText(r));
        else loadFile.Hold(std::nullopt);
        gStrings[0]->mString = loadPath;
        CallRoute(ctx, route, b, 0x46c3e0, P(gStrings[0]));
        return 0u;
    });
    Run(ctx, "load breakpoint file", 200, 0, [&](int route, B *, std::mt19937 &r) {
        loadFile.Hold(BreakpointFileText(r));
        gStrings[0]->mString = loadPath;
        if (route == 1) B::LoadBreakpointFile(gStrings[0]->AsInterface());
        else ctx.Original<void(__cdecl *)(void *)>(0x46f290)(gStrings[0]);
        return 0u;
    });
    // FormatTarget: the three named values, numbers, a buffer from one byte up; the whole buffer is compared.
    Run(ctx, "format target", 300, 0, [&](int route, B *, std::mt19937 &r) {
        const int specials[] = {0xfffc, 0xfffd, 0xfffe, 0, -1, 0xffff, 0x10000, INT_MIN, INT_MAX, 7};
        const int value = r() % 3 == 0 ? specials[r() % 10] : int(r() % 100) - 20;
        const size_t size = 1 + r() % 0x50;
        char buffer[0x100];
        std::memset(buffer, 0xAA, sizeof buffer);
        if (route == 1) B::FormatTarget(value, buffer, size);
        else ctx.Original<void(__cdecl *)(int, char *, size_t)>(0x46bf50)(value, buffer, size);
        for (char c : buffer) gLog.push_back(uint8_t(c));
        return 0u;
    });
    // DumpNode: one node of one tree to a file, by name or by number.
    const std::string nodePath = Scratch("node", 0);
    std::optional<KeptFile> nodeFile(std::in_place, std::wstring(nodePath.begin(), nodePath.end()));
    Run(ctx, "dump node", 400, 0, [&](int route, B *b, std::mt19937 &r) {
        PrepareDump(route, b, r);
        const uint32_t tree = DumpTreeId(r), node = r() % 6;
        const bool byName = r() % 2;
        FILE *out = std::fopen(nodePath.c_str(), "w");
        if (route == 1) B::DumpNode(out, b, uint16_t(tree), int(node), byName);
        else ctx.Original<void(__cdecl *)(FILE *, void *, uint32_t, int, uint32_t)>(0x46ca20)(out, b, tree, int(node), byName);
        std::fclose(out);
        LogBytes(nodeFile->Bytes<uint8_t>());
        gDumpWorld = false;
        return 0u;
    });
    nodeFile.reset();
    std::remove(nodePath.c_str());
    // DumpSourceTrees: one source to the target's file(s), and DumpTrees (the slot) walking the three sources.
    Run(ctx, "dump source", 300, 0, [&](int route, B *b, std::mt19937 &r) {
        PrepareDump(route, b, r);
        RemoveDump();
        void *source = &gW.sources[r() % kSources];
        if (route == 1) B::DumpSourceTrees(b, reinterpret_cast<cTSBehaviorSource *>(source), reinterpret_cast<cIGZUnknown *>(&gW.target));
        else ctx.Original<void(__cdecl *)(void *, void *, void *)>(0x46c610)(b, source, &gW.target);
        TakeDump();
        return 0u;
    });
    Run(ctx, "dump trees", 200, 0, [&](int route, B *b, std::mt19937 &r) {
        PrepareDump(route, b, r);
        RemoveDump();
        if (!b->mSemiGlobalSource && r() % 2) b->mSemiGlobalSource = reinterpret_cast<cTSBehaviorSource *>(AddRefd(&gW.sources[1]));
        const uint32_t result = CallRoute(ctx, route, b, 0x46c5a0, P(&gW.target));
        TakeDump();
        return result;
    });
}

// The factory 0x469e70 and the end of life: the new object's words (+0x0c and +0x20 left out: the factory never writes them,
// see its listing, so they hold what the heap had), Release of the last reference (slot 50 with the delete: the held pointers
// released in the original's order), and slot 50 with flags 0.
DIFF_TEST(Behavior_Lifetime, 0x469560)
{
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Blob sides[2];
        for (int route = 0; route < 2; ++route) {
            BuildWorld(seed);
            Globals globals;
            std::mt19937 r(seed);
            B *b = route == 0 ? static_cast<B *>(ctx.Original<void *(__cdecl *)()>(kFactory)()) : B::Create();
            Blob &out = sides[route];
            for (uint32_t off = 4; off < B::kSize; off += 4)
                if (off != 0xc && off != 0x20) out.push_back(shape::Word(b, off));
            Seed(b, r);
            gThis = b;
            uint32_t top = 0;
            gStackTop = P(&top);
            gLog.clear();
            if (seed % 2) {
                b->mRefCount = r() % 2; // 0 and 1 both delete
                out.push_back(CallAt(b, 2));
            } else {
                const uint32_t result = CallAt(b, 50, 0u);
                out.push_back(result == P(b));
                ::operator delete(b);
            }
            out.insert(out.end(), gLog.begin(), gLog.end());
            CaptureWorld(out);
            TearDownWorld();
        }
        Compare(ctx, "lifetime", seed, sides[0], sides[1]);
    }
}
