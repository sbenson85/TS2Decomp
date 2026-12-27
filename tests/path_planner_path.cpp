// Differential tests for the path planner's result and portal objects (lane 261211q, row WL-P1a):
// nPathPlanner::cPath (constructor 0x204660, destructor 0x204790, deleting destructor 0x204840, factory 0x204960, face
// slots QueryInterface 0x204b28, PointCount 0x204b10, PointAt 0x204ad0, Length 0x204a00), cPathObstacleInfo
// (constructor 0x2046c0, destructor 0x2047c0, deleting destructor 0x204860, factory 0x204990, QueryInterface 0x204b80,
// AddObstacle 0x204890, ObstacleCount 0x204adb, FirstAt 0x204c20, SecondAt 0x2049d6), their shared AddRef 0x204940 and Release 0x204bf0,
// and cPortal (constructor 0x204c30, destructor 0x204d40, QueryInterface 0x204f40, Release 0x204f70).
//
// The image's face slots are called with ecx the face. QueryInterface, ObstacleCount and SecondAt are called at their
// vtordisp entries (0x204b28, 0x204b80, 0x204adb, 0x2049d6: db function starts that adjust by the vtordisp and fall into
// their bodies), so the adjustment is under test too; the rest at their bodies. Ours go through our face's table. Objects are compared byte for byte with the vtable pairs
// below, so a table stored at the wrong offset, or a missing one, fails. Blocks are compared by the frees they make
// (sizes, sorted: difftest::FreeRecorder) and the vectors by contents and capacity.
//
// Narrowings (docs/verification.md): the slots' indexes stay in range and Length's path is never empty (0x204a2b clamps
// `last` to count - 1, which wraps for an empty path and the loop then reads past it: never reached, the planner only
// measures the paths it built). The bool arguments of the portal's constructor carry drawn high bytes (the image reads
// bytes: 0x204c30 `mov al, [esp+...]`).
#include "difftest.h"
#include "vt_pairs.h"
#include "worldfx.h"

#include "world/PathPlannerPath.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

using namespace nPathPlanner;

#pragma comment(linker, "/alternatename:_ts2_PP_cPath_vftable=??_7cPath@nPathPlanner@@6B01@@")
#pragma comment(linker, "/alternatename:_ts2_PP_cPath_face_vftable=??_7cPath@nPathPlanner@@6BcIPath@1@@")
#pragma comment(linker, "/alternatename:_ts2_PP_cPath_vbtable=??_8cPath@nPathPlanner@@7B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cPathObstacleInfo_vftable=??_7cPathObstacleInfo@nPathPlanner@@6B01@@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_PP_cPathObstacleInfo_face_vftable=??_7cPathObstacleInfo@nPathPlanner@@6BcIPathObstacleInfo@1@@")
#pragma comment(linker, "/alternatename:_ts2_PP_cPathObstacleInfo_vbtable=??_8cPathObstacleInfo@nPathPlanner@@7B@")
#pragma comment(linker, "/alternatename:_ts2_PP_cPortal_vftable=??_7cPortal@nPathPlanner@@6B@")
extern "C" const void *const ts2_PP_cPath_vftable[];
extern "C" const void *const ts2_PP_cPath_face_vftable[];
extern "C" const int32_t ts2_PP_cPath_vbtable[];
extern "C" const void *const ts2_PP_cPathObstacleInfo_vftable[];
extern "C" const void *const ts2_PP_cPathObstacleInfo_face_vftable[];
extern "C" const int32_t ts2_PP_cPathObstacleInfo_vbtable[];
extern "C" const void *const ts2_PP_cPortal_vftable[];

namespace {

const vtpair::Entry kPathPlannerPairs[] = {
    {"nPathPlanner::cPath", 0xda7560, [] { return static_cast<const void *>(ts2_PP_cPath_vftable); }},
    {"nPathPlanner::cPath_face", 0xda7568, [] { return static_cast<const void *>(ts2_PP_cPath_face_vftable); }},
    {"nPathPlanner::cPath_vbtable", 0xda7580, [] { return static_cast<const void *>(ts2_PP_cPath_vbtable); }},
    {"nPathPlanner::cPathObstacleInfo", 0xda758c,
     [] { return static_cast<const void *>(ts2_PP_cPathObstacleInfo_vftable); }},
    {"nPathPlanner::cPathObstacleInfo_face", 0xda7594,
     [] { return static_cast<const void *>(ts2_PP_cPathObstacleInfo_face_vftable); }},
    {"nPathPlanner::cPathObstacleInfo_vbtable", 0xda75b0,
     [] { return static_cast<const void *>(ts2_PP_cPathObstacleInfo_vbtable); }},
    {"nPathPlanner::cPortal", 0xda75cc, [] { return static_cast<const void *>(ts2_PP_cPortal_vftable); }},
};
REGISTER_VT_PAIRS(kPathPlannerPairs);

constexpr uint32_t kFace = 0x1c; // both classes' face: object + 0x1c

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
template <class Fn> Fn Entry(const uint8_t &symbol) { return reinterpret_cast<Fn>(reinterpret_cast<uintptr_t>(&symbol)); }

using CtorFn = void *(__thiscall *)(void *, int);
using DtorFn = void(__thiscall *)(void *);
using DeletingFn = void *(__thiscall *)(void *, unsigned);
using FactoryFn = void *(__cdecl *)();

// An object's bytes laid as drawn words, so a word the constructor should leave alone shows.
void Draw(std::mt19937 &rng, uint8_t *at, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) {
        const uint32_t w = rng();
        std::memcpy(at + i, &w, 4);
    }
}

void CompareBytes(difftest::Context &ctx, const char *what, int c, const uint8_t *orig, const uint8_t *ours, size_t n)
{
    ++ctx.cases;
    const size_t at = vtpair::FirstDiffBytes(orig, ours, n);
    if (at != n) {
        uint32_t a, b;
        std::memcpy(&a, orig + (at & ~size_t(3)), 4);
        std::memcpy(&b, ours + (at & ~size_t(3)), 4);
        ctx.Fail("%s case %d: byte +0x%zx differs (original word %08x, ours %08x)", what, c, at, a, b);
    }
}

// The frees a call made: how many and their sizes, sorted.
std::vector<size_t> Frees(const difftest::FreeRecorder &rec)
{
    std::vector<size_t> sizes(64);
    sizes.resize(rec.SortedSizes(sizes.data(), sizes.size()));
    return sizes;
}

// Our deleting destructor: slot 0 of the object's primary table.
DeletingFn PrimarySlot0(const void *object) { return (*static_cast<const DeletingFn *const *>(object))[0]; }

// A path filled with `count` drawn points (our vector, our heap: the image's operator delete frees it, one heap).
template <class T> void FillPath(T &path, std::mt19937 &rng, uint32_t count, bool spread)
{
    std::uniform_real_distribution<float> coord(-200.0f, 200.0f);
    path.mPoints.clear();
    for (uint32_t i = 0; i < count; ++i) {
        cPathPoint p;
        p.x = coord(rng) * (spread && i % 5 == 0 ? 1.0e6f : 1.0f);
        p.y = coord(rng);
        // The words after the position (level onward), drawn raw: the slots must carry them untouched.
        uint32_t words[(sizeof(cPathPoint) - offsetof(cPathPoint, mLevel)) / 4];
        for (uint32_t &w : words) w = rng();
        std::memcpy(reinterpret_cast<unsigned char *>(&p) + offsetof(cPathPoint, mLevel), words, sizeof(words));
        path.mPoints.push_back(p);
    }
}

} // namespace

// Our tables' contents where the image reads them: the vbtables' face offsets.
DIFF_TEST(PathPlanner_VbTables, 0xda7580)
{
    const auto *gamePath = ctx.image.At<int32_t>(0xda7580);
    const auto *gameInfo = ctx.image.At<int32_t>(0xda75b0);
    for (int i = 0; i < 2; ++i) {
        ++ctx.cases;
        if (gamePath[i] != ts2_PP_cPath_vbtable[i])
            ctx.Fail("cPath vbtable word %d: original %d, ours %d", i, gamePath[i], ts2_PP_cPath_vbtable[i]);
        if (gameInfo[i] != ts2_PP_cPathObstacleInfo_vbtable[i])
            ctx.Fail("cPathObstacleInfo vbtable word %d: original %d, ours %d", i, gameInfo[i],
                     ts2_PP_cPathObstacleInfo_vbtable[i]);
    }
}

// The constructors, most-derived (flag 1) and as a base (flag 0: the vbptr already laid, the image's or ours).
static void ConstructCases(difftest::Context &ctx, const char *what, uint32_t rva, const uint8_t &ours, uint32_t vbtable,
                           const void *ourVbtable)
{
    const auto orig = ctx.Original<CtorFn>(rva);
    const auto mine = Entry<CtorFn>(ours);
    std::mt19937 rng(rva);
    for (int c = 0; c < 64; ++c) {
        alignas(8) uint8_t a[0x20], b[0x20];
        Draw(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        const int flag = c % 2 == 0 ? 1 : 0;
        if (!flag) {
            const uint32_t game = P(ctx.image.At<void>(vbtable)), mineVb = P(ourVbtable);
            std::memcpy(a + 4, &game, 4);
            std::memcpy(b + 4, &mineVb, 4);
        }
        void *const ra = orig(a, flag);
        void *const rb = mine(b, flag);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("%s case %d: returned this+%d / this+%d", what, c, int(P(ra) - P(a)), int(P(rb) - P(b)));
        CompareBytes(ctx, what, c, a, b, sizeof(a));
    }
}

DIFF_TEST(PathPlanner_cPath_Construct, 0x204660)
{
    ConstructCases(ctx, "cPath()", 0x204660, PP_cPath_Constructor, 0xda7580, ts2_PP_cPath_vbtable);
}

DIFF_TEST(PathPlanner_cPathObstacleInfo_Construct, 0x2046c0)
{
    ConstructCases(ctx, "cPathObstacleInfo()", 0x2046c0, PP_cPathObstacleInfo_Constructor, 0xda75b0,
                   ts2_PP_cPathObstacleInfo_vbtable);
}

// The destructor (0x204790, hooked) and the deleting destructor (0x204840, slot 0 of the primary table): the tables
// stored back, the points freed (counts up to 60: past 0x1000 bytes the vector's block sits behind an aligned header),
// the object freed only with flag bit 0.
DIFF_TEST(PathPlanner_cPath_Destruct, 0x204790)
{
    const auto origDtor = ctx.Original<DtorFn>(0x204790);
    const auto origDeleting = ctx.Original<DeletingFn>(0x204840);
    const auto mineDtor = Entry<DtorFn>(PP_cPath_Destructor);
    std::mt19937 rng(0x204790);
    for (int c = 0; c < 120; ++c) {
        const bool deleting = c % 3 != 0;
        const unsigned flag = c % 3 == 1 ? 1u : (c % 3 == 2 ? 2u : 0u); // 2: bit 0 clear, the object kept
        const uint32_t count = c < 60 ? uint32_t(c) : uint32_t(rng() % 70);
        cPath *const pa = new cPath;
        cPath *const pb = new cPath;
        FillPath(*pa, rng, count, false);
        pb->mPoints.reserve(pa->mPoints.capacity()); // the same block size on both sides
        pb->mPoints.assign(pa->mPoints.begin(), pa->mPoints.end());
        pa->mRefCount = pb->mRefCount = rng();
        std::vector<size_t> fa, fb;
        {
            difftest::FreeRecorder rec;
            if (deleting) origDeleting(pa, flag);
            else origDtor(pa);
            rec.Stop();
            fa = Frees(rec);
        }
        {
            difftest::FreeRecorder rec;
            if (deleting) PrimarySlot0(pb)(pb, flag);
            else mineDtor(pb);
            rec.Stop();
            fb = Frees(rec);
        }
        ++ctx.cases;
        if (fa != fb)
            ctx.Fail("case %d (%u points, %s %u): %zu frees, ours %zu (first sizes %zu / %zu)", c, count,
                     deleting ? "deleting" : "destructor", flag, fa.size(), fb.size(), fa.empty() ? 0 : fa[0],
                     fb.empty() ? 0 : fb[0]);
        if (!deleting || !(flag & 1)) {
            CompareBytes(ctx, deleting ? "cPath deleting destructor" : "~cPath", c, reinterpret_cast<uint8_t *>(pa),
                         reinterpret_cast<uint8_t *>(pb), cPath::kSize);
            ::operator delete(pa);
            ::operator delete(pb);
        }
    }
}

DIFF_TEST(PathPlanner_cPathObstacleInfo_Destruct, 0x2047c0)
{
    const auto origDtor = ctx.Original<DtorFn>(0x2047c0);
    const auto origDeleting = ctx.Original<DeletingFn>(0x204860);
    std::mt19937 rng(0x2047c0);
    for (int c = 0; c < 120; ++c) {
        const bool deleting = c % 3 != 0;
        const unsigned flag = c % 3 == 1 ? 1u : (c % 3 == 2 ? 2u : 0u);
        const uint32_t count = c < 60 ? uint32_t(c * 10) : uint32_t(rng() % 700);
        auto *const pa = new cPathObstacleInfo;
        auto *const pb = new cPathObstacleInfo;
        for (uint32_t i = 0; i < count; ++i) pa->mObstacles.push_back({rng(), rng()});
        pb->mObstacles.reserve(pa->mObstacles.capacity());
        pb->mObstacles.assign(pa->mObstacles.begin(), pa->mObstacles.end());
        pa->mRefCount = pb->mRefCount = rng();
        std::vector<size_t> fa, fb;
        {
            difftest::FreeRecorder rec;
            if (deleting) origDeleting(pa, flag);
            else origDtor(pa);
            rec.Stop();
            fa = Frees(rec);
        }
        {
            difftest::FreeRecorder rec;
            if (deleting) PrimarySlot0(pb)(pb, flag);
            else pb->~cPathObstacleInfo();
            rec.Stop();
            fb = Frees(rec);
        }
        ++ctx.cases;
        if (fa != fb)
            ctx.Fail("case %d (%u obstacles, %s %u): %zu frees, ours %zu", c, count, deleting ? "deleting" : "destructor",
                     flag, fa.size(), fb.size());
        if (!deleting || !(flag & 1)) {
            CompareBytes(ctx, deleting ? "cPathObstacleInfo deleting destructor" : "~cPathObstacleInfo", c,
                         reinterpret_cast<uint8_t *>(pa), reinterpret_cast<uint8_t *>(pb), cPathObstacleInfo::kSize);
            ::operator delete(pa);
            ::operator delete(pb);
        }
    }
}

// The factories: a new object, constructed, its face returned (uncounted).
static void FactoryCases(difftest::Context &ctx, const char *what, uint32_t rva, FactoryFn mine, uint32_t deleting)
{
    const auto orig = ctx.Original<FactoryFn>(rva);
    for (int c = 0; c < 8; ++c) {
        auto *const fa = static_cast<uint8_t *>(orig());
        auto *const fb = static_cast<uint8_t *>(mine());
        ++ctx.cases;
        if (!fa || !fb) {
            ctx.Fail("%s case %d: null face", what, c);
            return;
        }
        CompareBytes(ctx, what, c, fa - kFace, fb - kFace, 0x20);
        ctx.Original<DeletingFn>(deleting)(fa - kFace, 1);
        ctx.Original<DeletingFn>(deleting)(fb - kFace, 1);
    }
}

DIFF_TEST(PathPlanner_cPath_Create, 0x204960)
{
    FactoryCases(ctx, "cPath::Create", 0x204960, reinterpret_cast<FactoryFn>(&cPath::Create), 0x204840);
}

DIFF_TEST(PathPlanner_cPathObstacleInfo_Create, 0x204990)
{
    FactoryCases(ctx, "cPathObstacleInfo::Create", 0x204990, reinterpret_cast<FactoryFn>(&cPathObstacleInfo::Create),
                 0x204860);
}

// QueryInterface (entries 0x204b28 / 0x204b80): the face for the unknown and the interface ids, the object for the class id;
// AddRef'd through the face; nothing for any other id or a null out pointer.
template <class T, class I>
static void QueryCases(difftest::Context &ctx, const char *what, uint32_t rva, uint32_t iid, uint32_t classId)
{
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const auto orig = ctx.Original<QiFn>(rva);
    std::mt19937 rng(rva);
    for (int c = 0; c < 200; ++c) {
        T a, b;
        a.mRefCount = b.mRefCount = rng() % 5;
        const uint32_t ids[] = {1, iid, classId, rng(), iid + 1, classId - 1};
        const uint32_t riid = ids[c % 6];
        const bool nullOut = c % 7 == 3;
        void *outA = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a)), *outB = outA;
        const uint8_t ra = uint8_t(orig(reinterpret_cast<uint8_t *>(&a) + kFace, riid, nullOut ? nullptr : &outA));
        const uint8_t rb = uint8_t(static_cast<I *>(&b)->QueryInterface(riid, nullOut ? nullptr : &outB));
        ++ctx.cases;
        const int32_t offA = outA == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a)) ? -1 : int32_t(P(outA) - P(&a));
        const int32_t offB = outB == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a)) ? -1 : int32_t(P(outB) - P(&b));
        if (ra != rb || offA != offB || a.mRefCount != b.mRefCount)
            ctx.Fail("%s case %d (riid %08x%s): original %u at %d count %u, ours %u at %d count %u", what, c, riid,
                     nullOut ? ", null out" : "", ra, offA, a.mRefCount, rb, offB, b.mRefCount);
    }
}

DIFF_TEST(PathPlanner_cPath_QueryInterface, 0x204b28)
{
    QueryCases<cPath, cIPath>(ctx, "cPath::QueryInterface", 0x204b28, cIPath::kIid, cPath::kClassId);
}

DIFF_TEST(PathPlanner_cPathObstacleInfo_QueryInterface, 0x204b80)
{
    QueryCases<cPathObstacleInfo, cIPathObstacleInfo>(ctx, "cPathObstacleInfo::QueryInterface", 0x204b80,
                                                      cIPathObstacleInfo::kIid, cPathObstacleInfo::kClassId);
}

// Release (0x204bf0, both classes'): the count decremented and returned; at zero the object deleted through its primary
// table and 0 returned.
template <class T, class I> static void ReleaseCases(difftest::Context &ctx, const char *what)
{
    using ReleaseFn = uint32_t(__thiscall *)(void *);
    const auto orig = ctx.Original<ReleaseFn>(0x204bf0);
    std::mt19937 rng(0x204bf0);
    for (int c = 0; c < 64; ++c) {
        T *const a = new T;
        T *const b = new T;
        const uint32_t count = c % 4 == 0 ? 1u : (c % 4 == 1 ? 2u : rng() % 9 + 1);
        a->mRefCount = b->mRefCount = count;
        std::vector<size_t> fa, fb;
        uint32_t ra, rb, leftA = 0, leftB = 0;
        {
            difftest::FreeRecorder rec;
            ra = orig(reinterpret_cast<uint8_t *>(a) + kFace);
            rec.Stop();
            fa = Frees(rec);
        }
        {
            difftest::FreeRecorder rec;
            rb = static_cast<I *>(b)->Release();
            rec.Stop();
            fb = Frees(rec);
        }
        if (count > 1) leftA = a->mRefCount, leftB = b->mRefCount;
        ++ctx.cases;
        if (ra != rb || fa != fb || leftA != leftB)
            ctx.Fail("%s case %d (count %u): original %u (%zu frees, left %u), ours %u (%zu frees, left %u)", what, c,
                     count, ra, fa.size(), leftA, rb, fb.size(), leftB);
        if (count > 1) {
            delete a;
            delete b;
        }
    }
}

DIFF_TEST(PathPlanner_cPath_Release, 0x204bf0)
{
    ReleaseCases<cPath, cIPath>(ctx, "cPath::Release");
    ReleaseCases<cPathObstacleInfo, cIPathObstacleInfo>(ctx, "cPathObstacleInfo::Release");
}

// AddRef (0x204940, both classes', and nGZSceneDBAnim's path classes' through their own thunks): the count incremented
// and returned. Called at the body with ecx the face.
template <class T, class I> static void AddRefCases(difftest::Context &ctx, const char *what)
{
    using AddRefFn = uint32_t(__thiscall *)(void *);
    const auto orig = ctx.Original<AddRefFn>(0x204940);
    std::mt19937 rng(0x204940);
    for (int c = 0; c < 64; ++c) {
        T a, b;
        const uint32_t count = c < 4 ? uint32_t(c) : (c == 4 ? 0xffffffffu : uint32_t(rng()));
        a.mRefCount = b.mRefCount = count;
        const uint32_t ra = orig(reinterpret_cast<uint8_t *>(&a) + kFace);
        const uint32_t rb = static_cast<I &>(b).AddRef();
        ++ctx.cases;
        if (ra != rb || a.mRefCount != b.mRefCount)
            ctx.Fail("%s case %d (count %u): original %u (left %u), ours %u (left %u)", what, c, count, ra,
                     a.mRefCount, rb, b.mRefCount);
    }
}

DIFF_TEST(PathPlanner_cPath_AddRef, 0x204940)
{
    AddRefCases<cPath, cIPath>(ctx, "cPath::AddRef");
    AddRefCases<cPathObstacleInfo, cIPathObstacleInfo>(ctx, "cPathObstacleInfo::AddRef");
}

// The path's reads (0x204b10 PointCount, 0x204ad0 PointAt, 0x204a00 Length): one object, the image's bodies with ecx the
// face, ours through the face's table and through the hook entries.
DIFF_TEST(PathPlanner_cPath_Points, 0x204a00)
{
    using CountFn = uint32_t(__thiscall *)(void *);
    using AtFn = cPathPoint *(__thiscall *)(void *, uint32_t);
    using LengthFn = float(__thiscall *)(void *, uint32_t, uint32_t);
    const auto origCount = ctx.Original<CountFn>(0x204b10);
    const auto origAt = ctx.Original<AtFn>(0x204ad0);
    const auto origLength = ctx.Original<LengthFn>(0x204a00);
    const auto hookCount = reinterpret_cast<CountFn>(&cPathAdapters::PointCount);
    const auto hookAt = reinterpret_cast<AtFn>(&cPathAdapters::PointAt);
    std::mt19937 rng(0x204a00);
    cPath path;
    cIPath *const face = &path;
    for (int c = 0; c < 600; ++c) {
        const uint32_t count = 1 + rng() % (c % 10 == 0 ? 80 : 12);
        FillPath(path, rng, count, c % 4 == 0);
        ++ctx.cases;
        const uint32_t na = origCount(face), nb = face->PointCount(), nh = hookCount(face);
        if (na != nb || na != nh) ctx.Fail("PointCount case %d: original %u, ours %u, hook entry %u", c, na, nb, nh);
        const uint32_t index = rng() % count;
        const cPathPoint *const pa = origAt(face, index), *const pb = face->PointAt(index), *const ph = hookAt(face, index);
        if (pa != pb || pa != ph) ctx.Fail("PointAt(%u) case %d: pointers differ", index, c);
        for (int k = 0; k < 6; ++k) {
            const uint32_t first = rng() % (count + 3), last = k == 0 ? 0xffffffffu : rng() % (count + 3);
            const float la = origLength(face, first, last), lb = face->Length(first, last);
            ++ctx.cases;
            if (std::bit_cast<uint32_t>(la) != std::bit_cast<uint32_t>(lb))
                ctx.Fail("Length(%u, %u) of %u points, case %d: original %.9g, ours %.9g", first, last, count, c, la, lb);
        }
    }
}

// The obstacle info's writes and reads: AddObstacle (0x204890: each side's vector grows on its own, the image's through
// its own allocation), then ObstacleCount (0x204adb), FirstAt (0x204c20) and SecondAt (0x2049d6) compared along the way.
DIFF_TEST(PathPlanner_cPathObstacleInfo_Obstacles, 0x204890)
{
    using AddFn = void(__thiscall *)(void *, uint32_t, uint32_t);
    using CountFn = uint32_t(__thiscall *)(void *);
    using AtFn = uint32_t(__thiscall *)(void *, uint32_t);
    const auto origAdd = ctx.Original<AddFn>(0x204890);
    const auto origCount = ctx.Original<CountFn>(0x204adb);
    const auto origFirst = ctx.Original<AtFn>(0x204c20);
    const auto origSecond = ctx.Original<AtFn>(0x2049d6);
    std::mt19937 rng(0x204890);
    for (int round = 0; round < 8; ++round) {
        cPathObstacleInfo a, b;
        cIPathObstacleInfo *const faceB = &b;
        void *const faceA = reinterpret_cast<uint8_t *>(&a) + kFace;
        const uint32_t total = round < 4 ? 40u : 700u; // 700: past 0x1000 bytes (an aligned block)
        for (uint32_t i = 0; i < total; ++i) {
            const uint32_t first = rng(), second = rng();
            origAdd(faceA, first, second);
            faceB->AddObstacle(first, second);
            ++ctx.cases;
            const uint32_t na = origCount(faceA), nb = faceB->ObstacleCount();
            if (na != nb || a.mObstacles.capacity() != b.mObstacles.capacity()) {
                ctx.Fail("round %d add %u: count %u / %u, capacity %zu / %zu", round, i, na, nb,
                         a.mObstacles.capacity(), b.mObstacles.capacity());
                break;
            }
            const uint32_t index = rng() % na;
            const uint32_t fa = origFirst(faceA, index), fb = faceB->FirstAt(index);
            const uint32_t sa = origSecond(faceA, index), sb = faceB->SecondAt(index);
            if (fa != fb || sa != sb)
                ctx.Fail("round %d at %u: original (%08x, %08x), ours (%08x, %08x)", round, index, fa, sa, fb, sb);
        }
    }
}

namespace {

// A portal's link: a counted object whose Release (slot 2) worldfx logs with its id.
struct Links {
    worldfx::Fake fakes[2];
    Links()
    {
        for (unsigned i = 0; i < 2; ++i) {
            fakes[i].Reset(700 + i);
            fakes[i].Set(1, 0, 1);
            fakes[i].Set(2, 0, 0);
        }
    }
};

using PortalCtorFn = void *(__thiscall *)(void *, uint32_t, uint32_t, float, float, int32_t, float, uint32_t,
                                          const cPortalSideWords *, float, float, int32_t, float, uint32_t,
                                          const cPortalSideWords *, float, uint32_t, uint32_t, uint32_t, uint32_t);

struct PortalArgs {
    uint32_t flags, id, extra0, extra1, blocked, marked, unidentified48, unidentified4c;
    int32_t level0, level1;
    float x0, y0, angle0, x1, y1, angle1, width;
    cPortalSideWords words0, words1;
};

PortalArgs DrawPortal(std::mt19937 &rng)
{
    std::uniform_real_distribution<float> f(-500.0f, 500.0f);
    PortalArgs p;
    p.flags = rng(), p.id = rng(), p.extra0 = rng(), p.extra1 = rng();
    // the bools: 0 or 1 in the low byte, drawn bytes above it (the image reads the byte)
    p.blocked = (rng() & 0xffffff00u) | (rng() & 1), p.marked = (rng() & 0xffffff00u) | (rng() & 1);
    p.unidentified48 = rng(), p.unidentified4c = rng();
    p.level0 = int32_t(rng()), p.level1 = int32_t(rng());
    p.x0 = f(rng), p.y0 = f(rng), p.angle0 = f(rng), p.x1 = f(rng), p.y1 = f(rng), p.angle1 = f(rng), p.width = f(rng);
    p.words0 = {rng(), rng()}, p.words1 = {rng(), rng()};
    return p;
}

void *Build(PortalCtorFn fn, void *at, const PortalArgs &p)
{
    return fn(at, p.flags, p.id, p.x0, p.y0, p.level0, p.angle0, p.extra0, &p.words0, p.x1, p.y1, p.level1, p.angle1,
              p.extra1, &p.words1, p.width, p.blocked, p.marked, p.unidentified48, p.unidentified4c);
}

} // namespace

// The portal's constructor (0x204c30, hooked): every field from its argument, the links empty, the open flags set.
DIFF_TEST(PathPlanner_cPortal_Construct, 0x204c30)
{
    const auto orig = ctx.Original<PortalCtorFn>(0x204c30);
    const auto mine = reinterpret_cast<PortalCtorFn>(&cPortalAdapters::Construct);
    std::mt19937 rng(0x204c30);
    for (int c = 0; c < 400; ++c) {
        alignas(8) uint8_t a[cPortal::kSize], b[cPortal::kSize];
        Draw(rng, a, sizeof(a));
        std::memcpy(b, a, sizeof(a));
        const PortalArgs p = DrawPortal(rng);
        void *const ra = Build(orig, a, p);
        void *const rb = Build(mine, b, p);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("case %d: returned this+%d / this+%d", c, int(P(ra) - P(a)), int(P(rb) - P(b)));
        CompareBytes(ctx, "cPortal()", c, a, b, sizeof(a));
    }
}

// The portal's destructor (0x204d40: its links released, the second first), QueryInterface (0x204f40: no null check of
// the out pointer, so it is never null here) and Release (0x204f70: deleted at a count of 1 or less, not decremented
// first). Objects built by our constructor; the links worldfx fakes, every Release logged.
DIFF_TEST(PathPlanner_cPortal_Slots, 0x204d40)
{
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    using ReleaseFn = uint32_t(__thiscall *)(void *);
    const auto origDtor = ctx.Original<DtorFn>(0x204d40);
    const auto origQi = ctx.Original<QiFn>(0x204f40);
    const auto origRelease = ctx.Original<ReleaseFn>(0x204f70);
    std::mt19937 rng(0x204d40);
    Links links;
    worldfx::gLog.reserve(256); // no growth (a free) while a recorder runs
    for (int c = 0; c < 300; ++c) {
        const PortalArgs p = DrawPortal(rng);
        void *const ma = ::operator new(cPortal::kSize), *const mb = ::operator new(cPortal::kSize);
        std::memset(ma, 0xcd, cPortal::kSize); // the padding byte +0x3f the same on both sides
        std::memset(mb, 0xcd, cPortal::kSize);
        auto *const a = static_cast<cPortal *>(Build(reinterpret_cast<PortalCtorFn>(&cPortalAdapters::Construct), ma, p));
        auto *const b = static_cast<cPortal *>(Build(reinterpret_cast<PortalCtorFn>(&cPortalAdapters::Construct), mb, p));
        const unsigned mask = rng() % 4;
        for (unsigned i = 0; i < 2; ++i)
            if (mask >> i & 1) {
                a->mNodes[i].Adopt(reinterpret_cast<cAStarGraphNode *>(&links.fakes[i]));
                b->mNodes[i].Adopt(reinterpret_cast<cAStarGraphNode *>(&links.fakes[i]));
            }
        // Release (kind 0) runs at c % 3 == 0: every other one at a count of 0 or 1 (deleted), the rest at 0..5.
        a->mRefCount = b->mRefCount = c % 6 == 0 ? rng() % 2 : rng() % 6;
        std::vector<uint32_t> logA, logB;
        std::vector<size_t> fa, fb;
        const int kind = c % 3;
        uint32_t ra = 0, rb = 0;
        const bool gone = a->mRefCount <= 1; // Release deletes at a count of 1 or less
        void *outA = nullptr, *outB = nullptr;
        const uint32_t ids[] = {1, cPortal::kIid, rng(), cPortal::kIid ^ 1};
        const uint32_t riid = ids[rng() % 4];
        for (int side = 0; side < 2; ++side) {
            cPortal *const o = side ? b : a;
            worldfx::gLog.clear();
            difftest::FreeRecorder rec;
            uint32_t r = 0;
            switch (kind) {
            case 0:
                r = side ? o->Release() : origRelease(o);
                break;
            case 1: side ? o->~cPortal() : origDtor(o); break;
            default: r = side ? uint8_t(o->QueryInterface(riid, &outB)) : uint8_t(origQi(o, riid, &outA)); break;
            }
            rec.Stop();
            (side ? fb : fa) = Frees(rec);
            (side ? logB : logA) = worldfx::gLog;
            (side ? rb : ra) = r;
        }
        ++ctx.cases;
        const int32_t offA = outA ? int32_t(P(outA) - P(a)) : -1, offB = outB ? int32_t(P(outB) - P(b)) : -1;
        if (ra != rb || fa != fb || logA != logB || offA != offB)
            ctx.Fail("case %d (kind %d, links %u, riid %08x): original %u (%zu frees, %zu log words, out %d), ours %u "
                     "(%zu frees, %zu log words, out %d)",
                     c, kind, mask, riid, ra, fa.size(), logA.size(), offA, rb, fb.size(), logB.size(), offB);
        if (kind == 0 && gone) continue; // both deleted
        if (kind != 1) CompareBytes(ctx, kind == 0 ? "cPortal::Release" : "cPortal::QueryInterface", c,
                                    reinterpret_cast<uint8_t *>(a), reinterpret_cast<uint8_t *>(b), cPortal::kSize);
        // Release the links without logging; the objects' own storage freed.
        for (cPortal *o : {a, b}) {
            if (kind != 1)
                for (auto &link : o->mNodes) *link.Address() = nullptr;
            ::operator delete(o);
        }
    }
}
