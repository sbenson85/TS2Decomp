// Differential tests for neighbourhood load-stack leaf helpers (lane 261216l):
//   0xc0b150, 0xc0b1b9  BuildNeighborhoodCharactersPath / FromChars
//   0xc0b232, 0xc0b29b  BuildNeighborhoodLotsPath / FromChars
//   0xc0b314, 0xc0b362  BuildNeighborhoodPath / FromChars
//   0xc0b3c0            BuildNeighborhoodStorytellingPath
//   0xc0b429, 0xc0b492  BuildNeighborhoodThumbnailsPath / FromChars
//   0x4a5570            ForgetVisitedNeighborhood
//   0x4eaa70            RemoveUnknownGroupResources
//   0x54c930            GetLotBusinessInfo
//   0x54ca20            ComputeBusinessLotValue
#include "difftest.h"
#include "app/AppInit.h"
#include "code_patch.h"
#include "game/game.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "rz/nGZLog.h"
#include "simantics/ServiceRefVector.h"
#include "ts/PersistKey.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSNeighborhoodInternal.h"
#include "ts_services_fixture.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

// Writes a pointer into a mapped image global slot for differential testing against the original.
void SetImagePtr(uint32_t rva, void *value)
{
    std::memcpy(GameAddress<void>(rva), &value, sizeof(value));
}

void *GetImagePtr(uint32_t rva)
{
    void *value = nullptr;
    std::memcpy(&value, GameAddress<void>(rva), sizeof(value));
    return value;
}

struct ScopedImagePtr {
    uint32_t rva;
    void *saved;
    explicit ScopedImagePtr(uint32_t r) : rva(r), saved(GetImagePtr(r)) {}
    ScopedImagePtr(uint32_t r, void *initial) : rva(r), saved(GetImagePtr(r)) { SetImagePtr(r, initial); }
    ~ScopedImagePtr() { SetImagePtr(rva, saved); }
};

// ---- Path builder tests (0xc0b150 .. 0xc0b492) ----

struct OptionCall {
    uint32_t id = 0;
    uint32_t a = 0;
    uint32_t b = 0;
    int32_t mask = 0;
    bool operator==(const OptionCall &o) const
    {
        return id == o.id && a == o.a && b == o.b && mask == o.mask;
    }
};

std::vector<OptionCall> gOptionCalls;
const char *gUserRoot = "C:/User/Neighborhoods/";
const char *gBaseRoot = "C:/Base/Neighborhoods/";

bool __cdecl FakeGetAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    gOptionCalls.push_back({id, a, b, mask});
    if (out) {
        const char *text = (id == 0x4c4324c5u) ? gUserRoot : (id == 0x8ce453edu) ? gBaseRoot : "ERR/";
        out->FromChar(text, static_cast<uint32_t>(std::strlen(text)));
    }
    return true;
}

using PathStrOrigFn = uint8_t(__cdecl *)(const cIGZString *, cIGZString *, uint8_t, int32_t);
using PathCharsOrigFn = uint8_t(__cdecl *)(const char *, cIGZString *, uint8_t, int32_t);
using PathStrOursFn = bool(__cdecl *)(const cIGZString *, cIGZString *, bool, int32_t);
using PathCharsOursFn = bool(__cdecl *)(const char *, cIGZString *, bool, int32_t);

void CheckPathStr(difftest::Context &ctx, uint32_t rva, PathStrOursFn oursFn, const char *label, const char *name,
                  const char *expectedSuffix)
{
    auto origFn = ctx.Original<PathStrOrigFn>(rva);
    cRZString nameStr(name);

    // Null out parameter.
    gOptionCalls.clear();
    const bool origNull = origFn(nameStr.AsInterface(), nullptr, 1, -1) != 0;
    const auto origNullCalls = gOptionCalls;

    gOptionCalls.clear();
    const bool oursNull = oursFn(nameStr.AsInterface(), nullptr, true, -1);
    const auto oursNullCalls = gOptionCalls;

    if (origNull != oursNull || oursNull || origNullCalls != oursNullCalls || !oursNullCalls.empty())
        ctx.Fail("%s: null out mismatch", label);

    // Both userData=true and userData=false with distinct masks.
    for (int mode = 0; mode < 2; ++mode) {
        const bool userData = (mode == 0);
        const int32_t mask = userData ? 0x1234 : -1;

        cRZString origOut("stale");
        gOptionCalls.clear();
        const bool origOk = origFn(nameStr.AsInterface(), origOut.AsInterface(), userData ? 1 : 0, mask) != 0;
        const auto origCalls = gOptionCalls;

        cRZString oursOut("stale");
        gOptionCalls.clear();
        const bool oursOk = oursFn(nameStr.AsInterface(), oursOut.AsInterface(), userData, mask);
        const auto oursCalls = gOptionCalls;

        if (origOk != oursOk || !oursOk) ctx.Fail("%s: ok mismatch", label);
        if (origOut.mString != oursOut.mString) ctx.Fail("%s: path mismatch", label);
        if (origCalls != oursCalls) ctx.Fail("%s: GetAppOptionText calls mismatch", label);

        const std::string expected = std::string(userData ? gUserRoot : gBaseRoot) + name + expectedSuffix;
        if (oursOut.mString != expected) ctx.Fail("%s: unexpected path %s", label, oursOut.mString.c_str());
    }
}

void CheckPathChars(difftest::Context &ctx, uint32_t rva, PathCharsOursFn oursFn, const char *label, const char *name,
                    const char *expectedSuffix)
{
    auto origFn = ctx.Original<PathCharsOrigFn>(rva);

    // Null out parameter.
    gOptionCalls.clear();
    const bool origNull = origFn(name, nullptr, 1, -1) != 0;
    const auto origNullCalls = gOptionCalls;

    gOptionCalls.clear();
    const bool oursNull = oursFn(name, nullptr, true, -1);
    const auto oursNullCalls = gOptionCalls;

    if (origNull != oursNull || oursNull || origNullCalls != oursNullCalls || !oursNullCalls.empty())
        ctx.Fail("%s: null out mismatch", label);

    for (int mode = 0; mode < 2; ++mode) {
        const bool userData = (mode == 0);
        const int32_t mask = userData ? 0x5678 : -1;

        cRZString origOut("stale");
        gOptionCalls.clear();
        const bool origOk = origFn(name, origOut.AsInterface(), userData ? 1 : 0, mask) != 0;
        const auto origCalls = gOptionCalls;

        cRZString oursOut("stale");
        gOptionCalls.clear();
        const bool oursOk = oursFn(name, oursOut.AsInterface(), userData, mask);
        const auto oursCalls = gOptionCalls;

        if (origOk != oursOk || !oursOk) ctx.Fail("%s: ok mismatch", label);
        if (origOut.mString != oursOut.mString) ctx.Fail("%s: path mismatch", label);
        if (origCalls != oursCalls) ctx.Fail("%s: GetAppOptionText calls mismatch", label);

        const std::string expected = std::string(userData ? gUserRoot : gBaseRoot) + name + expectedSuffix;
        if (oursOut.mString != expected) ctx.Fail("%s: unexpected path %s", label, oursOut.mString.c_str());
    }
}

} // namespace

DIFF_TEST(NeighborhoodPaths_Characters_Str, 0xc0b150)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathStr(ctx, 0xc0b150, &BuildNeighborhoodCharactersPath, "CharactersStr", "N001", "/Characters/");
}

DIFF_TEST(NeighborhoodPaths_Characters_Chars, 0xc0b1b9)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathChars(ctx, 0xc0b1b9, &BuildNeighborhoodCharactersPathFromChars, "CharactersChars", "N002", "/Characters/");
}

DIFF_TEST(NeighborhoodPaths_Lots_Str, 0xc0b232)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathStr(ctx, 0xc0b232, &BuildNeighborhoodLotsPath, "LotsStr", "N003", "/Lots/");
}

DIFF_TEST(NeighborhoodPaths_Lots_Chars, 0xc0b29b)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathChars(ctx, 0xc0b29b, &BuildNeighborhoodLotsPathFromChars, "LotsChars", "N004", "/Lots/");
}

DIFF_TEST(NeighborhoodPaths_Root_Str, 0xc0b314)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathStr(ctx, 0xc0b314, &BuildNeighborhoodPath, "RootStr", "N005", "/");
}

DIFF_TEST(NeighborhoodPaths_Root_Chars, 0xc0b362)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathChars(ctx, 0xc0b362, &BuildNeighborhoodPathFromChars, "RootChars", "N006", "/");
}

DIFF_TEST(NeighborhoodPaths_Storytelling_Str, 0xc0b3c0)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathStr(ctx, 0xc0b3c0, &BuildNeighborhoodStorytellingPath, "StorytellingStr", "N007", "/Storytelling/");
}

DIFF_TEST(NeighborhoodPaths_Thumbnails_Str, 0xc0b429)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathStr(ctx, 0xc0b429, &BuildNeighborhoodThumbnailsPath, "ThumbnailsStr", "N008", "/Thumbnails/");
}

DIFF_TEST(NeighborhoodPaths_Thumbnails_Chars, 0xc0b492)
{
    shape::StandIn opt(0x1d0c00, &appinit::GetAppOptionText, &FakeGetAppOptionText);
    CheckPathChars(ctx, 0xc0b492, &BuildNeighborhoodThumbnailsPathFromChars, "ThumbnailsChars", "N009", "/Thumbnails/");
}

// ---- ForgetVisitedNeighborhood (0x4a5570) ----

namespace {

struct TestVisitedNode {
    TestVisitedNode *next = nullptr;
    TestVisitedNode *prev = nullptr;
    char keyBuf[16] = {};
    uint32_t keySize = 0;
    uint32_t keyCap = 0xfu;
    uint32_t valLo = 0;
    uint32_t valHi = 0;
};
static_assert(sizeof(TestVisitedNode) == 0x28, "TestVisitedNode layout");

struct TestVisitedBucket {
    TestVisitedNode *first = nullptr;
    TestVisitedNode *last = nullptr;
};

struct TestVisitedMap {
    uint32_t header = 0; // +0x00
    float loadFactor = 1.0f; // +0x04
    TestVisitedNode *head = nullptr; // +0x08
    uint32_t size = 0; // +0x0c
    TestVisitedBucket *buckets = nullptr; // +0x10
    TestVisitedBucket *bucketsEnd = nullptr; // +0x14
    TestVisitedBucket *bucketsCap = nullptr; // +0x18
    uint32_t mask = 0; // +0x1c
};
static_assert(offsetof(TestVisitedMap, head) == 0x08, "TestVisitedMap head offset");
static_assert(offsetof(TestVisitedMap, buckets) == 0x10, "TestVisitedMap buckets offset");
static_assert(offsetof(TestVisitedMap, mask) == 0x1c, "TestVisitedMap mask offset");

struct VisitedFixture {
    TestVisitedNode *head = nullptr;
    TestVisitedBucket buckets[4];
    TestVisitedMap map;
    bool returnNullMap = false;
    uint32_t releaseCount = 0;
    std::string lastKey;
    void *fwVtbl[16] = {};
    void *propsVtbl[16] = {};
    struct Obj {
        void **vt;
    } fw{}, props{};

    void Build(const std::vector<std::string> &keys)
    {
        head = static_cast<TestVisitedNode *>(AllocateThroughAllocatorService(sizeof(TestVisitedNode)));
        std::memset(head, 0, sizeof(TestVisitedNode));
        head->next = head;
        head->prev = head;
        head->keyCap = 0xfu;

        for (auto &b : buckets) {
            b.first = head;
            b.last = head;
        }
        map.head = head;
        map.size = 0;
        map.buckets = buckets;
        map.bucketsEnd = buckets + 4;
        map.bucketsCap = buckets + 4;
        map.mask = 3u;

        // Place all inserted nodes into their matching hash bucket linked list.
        for (const std::string &k : keys) {
            auto *n = static_cast<TestVisitedNode *>(AllocateThroughAllocatorService(sizeof(TestVisitedNode)));
            std::memset(n, 0, sizeof(TestVisitedNode));
            n->keySize = static_cast<uint32_t>(k.size());
            if (k.size() > 0xfu) {
                char *buf = static_cast<char *>(AllocateThroughAllocatorService(static_cast<uint32_t>(k.size() + 1)));
                std::memcpy(buf, k.c_str(), k.size() + 1);
                std::memcpy(n->keyBuf, &buf, sizeof(buf));
                n->keyCap = static_cast<uint32_t>(k.size());
            } else {
                std::memcpy(n->keyBuf, k.c_str(), k.size() + 1);
                n->keyCap = 0xfu;
            }
            const uint32_t h = nGZLog::HashChars(k.c_str());
            TestVisitedBucket &b = buckets[h & map.mask];
            if (b.last == head) {
                n->prev = head->prev;
                n->next = head;
                head->prev->next = n;
                head->prev = n;
                b.first = n;
                b.last = n;
            } else {
                n->prev = b.last;
                n->next = b.last->next;
                b.last->next->prev = n;
                b.last->next = n;
                b.last = n;
            }
            ++map.size;
        }
    }

    void Destroy()
    {
        if (!head) return;
        TestVisitedNode *cur = head->next;
        while (cur != head) {
            TestVisitedNode *next = cur->next;
            if (cur->keyCap > 0xfu) {
                char *buf = nullptr;
                std::memcpy(&buf, cur->keyBuf, sizeof(buf));
                FreeThroughAllocatorService(buf, 1);
            }
            FreeThroughAllocatorService(cur, 1);
            cur = next;
        }
        FreeThroughAllocatorService(head, 1);
        head = nullptr;
    }

    std::vector<std::string> Remaining() const
    {
        std::vector<std::string> out;
        for (TestVisitedNode *cur = head->next; cur != head; cur = cur->next) {
            if (cur->keyCap > 0xfu) {
                char *buf = nullptr;
                std::memcpy(&buf, cur->keyBuf, sizeof(buf));
                out.emplace_back(buf, cur->keySize);
            } else {
                out.emplace_back(cur->keyBuf, cur->keySize);
            }
        }
        return out;
    }
};

VisitedFixture *gVF = nullptr;

uint32_t __fastcall VFFwGetService(void *, void *, uint32_t, uint32_t, void **out)
{
    *out = &gVF->props;
    return 0;
}

uint32_t __fastcall VFPropsRelease(void *, void *)
{
    ++gVF->releaseCount;
    return 0;
}

void *__fastcall VFPropsGet(void *, void *, const GZServiceString *key)
{
    gVF->lastKey.assign(key->c_str(), key->size());
    return gVF->returnNullMap ? nullptr : &gVF->map;
}

void InitVF(VisitedFixture &vf)
{
    vf.fwVtbl[5] = reinterpret_cast<void *>(&VFFwGetService);
    vf.propsVtbl[2] = reinterpret_cast<void *>(&VFPropsRelease);
    vf.propsVtbl[8] = reinterpret_cast<void *>(&VFPropsGet);
    vf.fw.vt = vf.fwVtbl;
    vf.props.vt = vf.propsVtbl;
    SetImagePtr(0x10c9378u, &vf.fw);
    gVF = &vf;
}

using ForgetFn = uint8_t(__cdecl *)(const char *, const char *);

void CheckForgetCase(difftest::Context &ctx, const char *label, const std::vector<std::string> &keys,
                     const char *listName, const char *target, bool nullMap)
{
    auto origFn = ctx.Original<ForgetFn>(0x4a5570);

    VisitedFixture origF, oursF;
    origF.returnNullMap = nullMap;
    oursF.returnNullMap = nullMap;
    origF.Build(keys);
    oursF.Build(keys);

    InitVF(origF);
    const bool origRes = origFn(listName, target) != 0;
    const auto origLeft = origF.Remaining();
    const uint32_t origSize = origF.map.size;
    const uint32_t origRel = origF.releaseCount;
    const std::string origKey = origF.lastKey;

    InitVF(oursF);
    const bool oursRes = ForgetVisitedNeighborhood(listName, target);
    const auto oursLeft = oursF.Remaining();
    const uint32_t oursSize = oursF.map.size;
    const uint32_t oursRel = oursF.releaseCount;
    const std::string oursKey = oursF.lastKey;

    origF.Destroy();
    oursF.Destroy();

    if (origRes != oursRes) ctx.Fail("%s: return mismatch", label);
    if (origLeft != oursLeft) ctx.Fail("%s: remaining keys mismatch", label);
    if (origSize != oursSize) ctx.Fail("%s: size mismatch", label);
    if (origRel != oursRel) ctx.Fail("%s: release count mismatch", label);
    if (origKey != oursKey) ctx.Fail("%s: list key mismatch", label);
}

} // namespace

DIFF_TEST(ForgetVisitedNeighborhood_MatchesOriginal, 0x4a5570)
{
    svcfx::AllocatorScope alloc;
    ScopedImagePtr saveFw(0x10c9378u);
    CheckForgetCase(ctx, "null_map", {"N001"}, "visitedNeighborhoods", "N001", true);
    CheckForgetCase(ctx, "missing_key", {"N001", "N002"}, "visitedNeighborhoods", "N999", false);
    CheckForgetCase(ctx, "only_node", {"N001"}, "visitedNeighborhoods", "N001", false);
    CheckForgetCase(ctx, "long_key_and_list",
                    {"NeighborhoodVeryLongName12345", "OtherNeighborhoodLongName67890"},
                    "visitedNeighborhoodsNoNeighborhoodForEP1", "NeighborhoodVeryLongName12345", false);
    // Bucket collisions (head, middle, tail) using keys sharing hash & 3.
    std::vector<std::string> collide;
    for (int i = 0; i < 40 && collide.size() < 3; ++i) {
        std::string cand = "H" + std::to_string(i);
        if ((nGZLog::HashChars(cand.c_str()) & 3u) == 0) collide.push_back(cand);
    }
    if (collide.size() == 3) {
        CheckForgetCase(ctx, "bucket_first", collide, "visitedNeighborhoods", collide[0].c_str(), false);
        CheckForgetCase(ctx, "bucket_mid", collide, "visitedNeighborhoods", collide[1].c_str(), false);
        CheckForgetCase(ctx, "bucket_last", collide, "visitedNeighborhoods", collide[2].c_str(), false);
    }
}

// ---- RemoveUnknownGroupResources (0x4eaa70) ----

namespace {

struct SegFixture {
    std::vector<PersistKey> keys;
    std::vector<PersistKey> deleted;
    uint32_t flushed = 0;
    uint32_t released = 0;
    uint32_t findCalls = 0;
    PersistKey findKey{};
    uint32_t findIid = 0;
    bool findReturnsSeg = true;
    void *segVtbl[32] = {};
    void *persistVtbl[40] = {};
    struct Obj {
        void **vt;
    } seg{}, persist{};
};

SegFixture *gSF = nullptr;

uint32_t __fastcall SFSegRelease(void *, void *)
{
    ++gSF->released;
    return 0;
}

uint8_t __fastcall SFSegFlush(void *, void *)
{
    ++gSF->flushed;
    return 1;
}

uint32_t __fastcall SFSegGetKeys(void *, void *, ServiceBlockVector *out, void *)
{
    const size_t bytes = gSF->keys.size() * sizeof(PersistKey);
    auto *buf = static_cast<PersistKey *>(AllocateThroughAllocatorService(static_cast<uint32_t>(bytes ? bytes : 1)));
    if (bytes) std::memcpy(buf, gSF->keys.data(), bytes);
    out->mFirst = buf;
    out->mLast = buf + gSF->keys.size();
    out->mEnd = buf + gSF->keys.size();
    return static_cast<uint32_t>(gSF->keys.size());
}

void __fastcall SFSegDeleteRecord(void *, void *, const PersistKey *key)
{
    gSF->deleted.push_back(*key);
}

uint8_t __fastcall SFPersistFindSegment(void *, void *, const PersistKey *key, uint32_t iid, void **out)
{
    ++gSF->findCalls;
    gSF->findKey = *key;
    gSF->findIid = iid;
    *out = gSF->findReturnsSeg ? &gSF->seg : nullptr;
    return gSF->findReturnsSeg ? 1 : 0;
}

void InitSF(SegFixture &sf)
{
    std::memset(sf.segVtbl, 0, sizeof(sf.segVtbl));
    std::memset(sf.persistVtbl, 0, sizeof(sf.persistVtbl));
    sf.segVtbl[2] = reinterpret_cast<void *>(&SFSegRelease);
    sf.segVtbl[10] = reinterpret_cast<void *>(&SFSegFlush);
    sf.segVtbl[19] = reinterpret_cast<void *>(&SFSegGetKeys);
    sf.segVtbl[26] = reinterpret_cast<void *>(&SFSegDeleteRecord);
    sf.persistVtbl[34] = reinterpret_cast<void *>(&SFPersistFindSegment);
    sf.seg.vt = sf.segVtbl;
    sf.persist.vt = sf.persistVtbl;
    SetImagePtr(0x10faf6cu, &sf.persist);
    gSF = &sf;
}

bool SameKey(const PersistKey &a, const PersistKey &b)
{
    return a.mWords[0] == b.mWords[0] && a.mWords[1] == b.mWords[1] && a.mWords[2] == b.mWords[2] &&
           a.mWords[3] == b.mWords[3];
}

using RemoveFn = int32_t(__cdecl *)(KnownResourceIds *, uint32_t, cIGZPersistDBSegment *);

void CheckRemoveCase(difftest::Context &ctx, const char *label, const std::vector<int32_t> &knownList,
                     const std::vector<PersistKey> &segKeys, bool passSegment, bool findReturnsSeg)
{
    auto origFn = ctx.Original<RemoveFn>(0x4eaa70);

    KnownResourceIds origKnown(knownList.begin(), knownList.end());
    KnownResourceIds oursKnown(knownList.begin(), knownList.end());

    SegFixture origS, oursS;
    origS.keys = segKeys;
    oursS.keys = segKeys;
    origS.findReturnsSeg = findReturnsSeg;
    oursS.findReturnsSeg = findReturnsSeg;

    InitSF(origS);
    auto *origSegArg = passSegment ? reinterpret_cast<cIGZPersistDBSegment *>(&origS.seg) : nullptr;
    const int32_t origCount = origFn(&origKnown, 0x1234u, origSegArg);

    InitSF(oursS);
    auto *oursSegArg = passSegment ? reinterpret_cast<cIGZPersistDBSegment *>(&oursS.seg) : nullptr;
    const int32_t oursCount = RemoveUnknownGroupResources(&oursKnown, 0x1234u, oursSegArg);

    if (origCount != oursCount) ctx.Fail("%s: return count mismatch", label);
    if (origS.flushed != oursS.flushed) ctx.Fail("%s: flush mismatch", label);
    if (origS.released != oursS.released) ctx.Fail("%s: release mismatch", label);
    if (origS.findCalls != oursS.findCalls) ctx.Fail("%s: find calls mismatch", label);
    if (origS.findCalls && (!SameKey(origS.findKey, oursS.findKey) || origS.findIid != oursS.findIid))
        ctx.Fail("%s: find key/iid mismatch", label);
    if (origS.deleted.size() != oursS.deleted.size()) ctx.Fail("%s: deleted count mismatch", label);
    for (size_t i = 0; i < origS.deleted.size(); ++i) {
        if (!SameKey(origS.deleted[i], oursS.deleted[i])) ctx.Fail("%s: deleted key mismatch", label);
    }
}

} // namespace

DIFF_TEST(RemoveUnknownGroupResources_MatchesOriginal, 0x4eaa70)
{
    svcfx::AllocatorScope alloc;
    ScopedImagePtr savePersist(0x10faf6cu);
    const std::vector<PersistKey> keys = {
        {{0xaf74f8cdu, 0x1234u, 10u, 0u}},        // known -> keep
        {{0xaf74f8cdu, 0x1234u, 11u, 0u}},        // unknown -> delete
        {{0xaf74f8e0u, 0x1234u, 20u, 0u}},        // unknown -> delete
        {{0x4f6fd33du, 0x1234u, 0xfffffffeu, 0}}, // negative (-2) unknown -> delete
        {{0x4f6fd33du, 0x1234u, 0xffffffffu, 0}}, // negative (-1) known -> keep
        {{0x12345678u, 0x1234u, 99u, 0u}},        // unrelated type -> keep
    };
    const std::vector<int32_t> known = {-1, 10};

    CheckRemoveCase(ctx, "explicit_seg", known, keys, true, true);
    CheckRemoveCase(ctx, "lookup_seg_ok", known, keys, false, true);
    CheckRemoveCase(ctx, "lookup_seg_null", known, keys, false, false);
    CheckRemoveCase(ctx, "empty_keys", known, {}, true, true);
}

// ---- GetLotBusinessInfo (0x54c930) & ComputeBusinessLotValue (0x54ca20) ----

namespace {

struct BizFixture {
    bool nullGlobals = false;
    bool nullProvider = false;
    bool nullLotInfo = false;
    bool nullContext = false;
    bool getResourceResult = true;
    int32_t baseValue = 0;
    uint32_t lotFileId = 7;
    uint32_t lotGroup = 0x44u;
    float baseScale = 1.0f;
    float itemScale = 1.0f;
    std::vector<uint16_t> itemIds;
    std::vector<BusinessPair> items;
    uint32_t neighborMgrCalls = 0;
    uint32_t bizReleaseCalls = 0;
    uint32_t queriedLot = 0;
    uint32_t queriedCtx = 0;
    uint32_t queriedIid = 0;
    PersistKey queriedKey{};

    void *globalsVt[64] = {};
    void *providerVt[32] = {};
    void *lotVt[32] = {};
    void *resVt[16] = {};
    void *gscVt[40] = {};
    void *ctxVt[16] = {};
    void *bizVt[32] = {};
    void *simCVt[70] = {};
    void *tuningVt[16] = {};
    struct Obj {
        void **vt;
    } globals{}, provider{}, lot{}, res{}, gsc{}, context{}, biz{}, simC{}, tuning{};
};

BizFixture *gBF = nullptr;

void *__fastcall BFGlobalsSlot7(void *, void *) { return gBF->nullProvider ? nullptr : &gBF->provider; }
void *__fastcall BFGlobalsNeighborMgr(void *, void *)
{
    ++gBF->neighborMgrCalls;
    return nullptr;
}
void *__fastcall BFProviderGetLot(void *, void *, uint32_t lotNum)
{
    gBF->queriedLot = lotNum;
    return gBF->nullLotInfo ? nullptr : &gBF->lot;
}
uint32_t __fastcall BFLotGetNum(void *, void *) { return gBF->lotFileId; }
void *__fastcall BFLotAsRes(void *, void *) { return &gBF->res; }
uint32_t __fastcall BFResGetGroup(void *, void *) { return gBF->lotGroup; }
void *__fastcall BFGscGetCtx(void *, void *, uint32_t ctxId)
{
    gBF->queriedCtx = ctxId;
    return gBF->nullContext ? nullptr : &gBF->context;
}
uint8_t __fastcall BFCtxGetResource(void *, void *, const PersistKey *key, uint32_t iid, void **out)
{
    gBF->queriedKey = *key;
    gBF->queriedIid = iid;
    *out = gBF->getResourceResult ? &gBF->biz : nullptr;
    return gBF->getResourceResult ? 1 : 0;
}
uint32_t __fastcall BFBizRelease(void *, void *)
{
    ++gBF->bizReleaseCalls;
    return 0;
}
const int32_t *__fastcall BFBizBaseVal(void *, void *) { return &gBF->baseValue; }
void __fastcall BFBizGetItemIds(void *, void *, ServiceBlockVector *out)
{
    const size_t bytes = gBF->itemIds.size() * sizeof(uint16_t);
    auto *buf = static_cast<uint16_t *>(AllocateThroughAllocatorService(static_cast<uint32_t>(bytes ? bytes : 2)));
    if (bytes) std::memcpy(buf, gBF->itemIds.data(), bytes);
    out->mFirst = buf;
    out->mLast = buf + gBF->itemIds.size();
    out->mEnd = buf + gBF->itemIds.size();
}
const BusinessPair *__fastcall BFBizGetItem(void *, void *, uint32_t id)
{
    if (id == 0xffffu) return nullptr;
    if (id < gBF->items.size()) return &gBF->items[id];
    return nullptr;
}
void *__fastcall BFSimCGetTuning(void *, void *) { return &gBF->tuning; }
bool __fastcall BFTuningGetFloat(void *, void *, uint32_t id, float *out)
{
    if (id == 4) {
        *out = gBF->baseScale;
        return true;
    }
    if (id == 5) {
        *out = gBF->itemScale;
        return true;
    }
    return false;
}

void InitBF(BizFixture &bf)
{
    bf.globalsVt[7] = reinterpret_cast<void *>(&BFGlobalsSlot7);
    bf.globalsVt[10] = reinterpret_cast<void *>(&BFGlobalsNeighborMgr);
    bf.providerVt[18] = reinterpret_cast<void *>(&BFProviderGetLot);
    bf.lotVt[18] = reinterpret_cast<void *>(&BFLotGetNum);
    bf.lotVt[25] = reinterpret_cast<void *>(&BFLotAsRes);
    bf.resVt[6] = reinterpret_cast<void *>(&BFResGetGroup);
    bf.gscVt[34] = reinterpret_cast<void *>(&BFGscGetCtx);
    bf.ctxVt[3] = reinterpret_cast<void *>(&BFCtxGetResource);
    bf.bizVt[2] = reinterpret_cast<void *>(&BFBizRelease);
    bf.bizVt[16] = reinterpret_cast<void *>(&BFBizBaseVal);
    bf.bizVt[29] = reinterpret_cast<void *>(&BFBizGetItemIds);
    bf.bizVt[30] = reinterpret_cast<void *>(&BFBizGetItem);
    bf.simCVt[64] = reinterpret_cast<void *>(&BFSimCGetTuning);
    bf.tuningVt[5] = reinterpret_cast<void *>(&BFTuningGetFloat);

    bf.globals.vt = bf.globalsVt;
    bf.provider.vt = bf.providerVt;
    bf.lot.vt = bf.lotVt;
    bf.res.vt = bf.resVt;
    bf.gsc.vt = bf.gscVt;
    bf.context.vt = bf.ctxVt;
    bf.biz.vt = bf.bizVt;
    bf.simC.vt = bf.simCVt;
    bf.tuning.vt = bf.tuningVt;

    SetImagePtr(0x10cc288u, bf.nullGlobals ? nullptr : &bf.globals);
    SetImagePtr(0x10cc2a8u, &bf.gsc);
    SetImagePtr(0x10cc290u, &bf.simC);
    gBF = &bf;
}

using GetInfoFn = uint8_t(__cdecl *)(cITSBusinessInfo **, uint32_t);
using ComputeValFn = int32_t(__cdecl *)(int32_t);

} // namespace

DIFF_TEST(GetLotBusinessInfo_MatchesOriginal, 0x54c930)
{
    ScopedImagePtr saveFw(0x10c9378u, nullptr);
    ScopedImagePtr saveGlobals(0x10cc288u);
    ScopedImagePtr saveGsc(0x10cc2a8u);
    ScopedImagePtr saveSimC(0x10cc290u);
    auto origFn = ctx.Original<GetInfoFn>(0x54c930);

    for (int mode = 0; mode < 6; ++mode) {
        BizFixture origB, oursB;
        origB.nullGlobals = oursB.nullGlobals = (mode == 0);
        origB.nullProvider = oursB.nullProvider = (mode == 1);
        origB.nullLotInfo = oursB.nullLotInfo = (mode == 2);
        origB.nullContext = oursB.nullContext = (mode == 3);
        origB.getResourceResult = oursB.getResourceResult = (mode != 5);

        cITSBusinessInfo *origOut = nullptr;
        cITSBusinessInfo *oursOut = nullptr;

        InitBF(origB);
        const bool origOk = origFn(&origOut, 42u) != 0;

        InitBF(oursB);
        const bool oursOk = GetLotBusinessInfo(&oursOut, 42u);

        if (origOk != oursOk) ctx.Fail("GetLotBusinessInfo: return mismatch mode %d", mode);
        if ((origOut != nullptr) != (oursOut != nullptr))
            ctx.Fail("GetLotBusinessInfo: out ptr nullness mismatch mode %d", mode);
        if (mode == 4) {
            if (!oursOk || !SameKey(origB.queriedKey, oursB.queriedKey) || origB.queriedCtx != oursB.queriedCtx ||
                origB.queriedIid != oursB.queriedIid || origB.queriedLot != oursB.queriedLot)
                ctx.Fail("GetLotBusinessInfo: query parameters mismatch");
        }
        if (mode == 5 && (oursOk || oursOut != nullptr))
            ctx.Fail("GetLotBusinessInfo: expected not-found mode 5 to return false and null out");
    }
}

DIFF_TEST(ComputeBusinessLotValue_MatchesOriginal, 0x54ca20)
{
    svcfx::AllocatorScope alloc;
    ScopedImagePtr saveFw(0x10c9378u, nullptr);
    ScopedImagePtr saveGlobals(0x10cc288u);
    ScopedImagePtr saveGsc(0x10cc2a8u);
    ScopedImagePtr saveSimC(0x10cc290u);
    auto origFn = ctx.Original<ComputeValFn>(0x54ca20);

    auto runCase = [&](const char *label, bool hasInfo, int32_t baseVal, float baseScale, float itemScale,
                       const std::vector<uint16_t> &ids, const std::vector<BusinessPair> &items, int32_t expectVal) {
        BizFixture origB, oursB;
        origB.getResourceResult = oursB.getResourceResult = hasInfo;
        origB.baseValue = oursB.baseValue = baseVal;
        origB.baseScale = oursB.baseScale = baseScale;
        origB.itemScale = oursB.itemScale = itemScale;
        origB.itemIds = oursB.itemIds = ids;
        origB.items = oursB.items = items;

        InitBF(origB);
        const int32_t origVal = origFn(17);

        InitBF(oursB);
        const int32_t oursVal = ComputeBusinessLotValue(17);

        if (origVal != oursVal) ctx.Fail("%s: value mismatch (orig=%d ours=%d)", label, origVal, oursVal);
        if (oursVal != expectVal) ctx.Fail("%s: unexpected value %d (expected %d)", label, oursVal, expectVal);
        if (origB.neighborMgrCalls != oursB.neighborMgrCalls)
            ctx.Fail("%s: GetNeighborManager calls mismatch", label);
        if (origB.bizReleaseCalls != oursB.bizReleaseCalls)
            ctx.Fail("%s: Release calls mismatch", label);
    };

    runCase("no_info", false, 0, 1.0f, 1.0f, {}, {}, 0);
    runCase("positive_items", true, 1000, 1.5f, 2.0f, {0, 0xffffu, 1}, {{0, 250}, {0, 50}}, 2100);
    runCase("clamped_negative", true, -500, 1.0f, 1.0f, {0}, {{0, 100}}, 0);
}
