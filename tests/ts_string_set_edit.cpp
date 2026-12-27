// Differential tests for the cTSStringSet editing, sorting, source-annotation, vector-resize helpers,
// and small/folded/+4 persist-face virtual slots (lane 261215l).
// Covers RVAs:
//   0x1eaca0 (cTSStringSetStringList::ConstructEmpty), 0x1ef460 (cTSStringSetStringList::Resize),
//   0x1eb250 (cTSStringSet::MarkNeedsText), 0x1eeca0 (CopyStringFrom), 0x1eed90 (SetString),
//   0x1ec360 (InsertString), 0x1ee3b0 (RemoveString), 0x1ee930 (SetComment), 0x1eefd0 (SortByText),
//   0x1ee690 (SetShowSource), 0x1ebb10 (GetShowSource, 4 B leaf — no db/status row per docs/verification.md, overridden in our vtable and tested/mutated),
//   0x1ebbc0 (shared_vf GetInstanceId), 0x1eeb80 (shared_vf SetGroupId),
//   0x1ebbd0 (+4 GetKey), 0x1eec50 (+4 SetKey), 0x1eefc0 (+4 SetType), 0x1eeb70 (+4 SetGroup),
//   0x1eec40 (+4 SetInstance), 0x1ee2d2 (+4 QueryInterface thunk), 0x1ee34a (+4 Release thunk).
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSStringSet.h"
#include "ts_string_set_load.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

using namespace tsload;

namespace {

using CtorFn = cTSStringSet *(__thiscall *)(cTSStringSet *);
using DtorFn = void(__thiscall *)(cTSStringSet *);

struct Key {
    uint32_t words[4] = {cTSStringSet::kTypeSTR, 0x1234, 0x20, 0};
};

// Builds a cTSStringSet in raw storage: real constructor on our side, original 0x1eace0 on the original side.
cTSStringSet *BuildSet(difftest::Context &ctx, uint8_t *memory, bool ours, const Key &key)
{
    std::memset(memory, 0xcd, sizeof(cTSStringSet));
    auto *set = reinterpret_cast<cTSStringSet *>(memory);
    if (ours) ::new (set) cTSStringSet();
    else ctx.Original<CtorFn>(0x1eace0)(set);
    std::memcpy(set->mKey, key.words, sizeof set->mKey);
    return set;
}

void DestroySet(difftest::Context &ctx, cTSStringSet *set, bool ours)
{
    if (ours) set->cTSStringSet::~cTSStringSet();
    else ctx.Original<DtorFn>(0x1eae50)(set);
}

std::string DumpFullSet(cTSStringSet *set)
{
    std::string out = DumpSet(set);
    out += "|key" + std::to_string(set->mKey[0]) + "," + std::to_string(set->mKey[1]) + "," +
           std::to_string(set->mKey[2]) + "," + std::to_string(set->mKey[3]);
    out += "|sort";
    for (uint32_t v : set->mSortOrder) out += "," + std::to_string(v);
    out += "|show" + std::to_string(set->mShowSource) + "|src[" + set->mSourceName.mString + "]";
    return out;
}

template <typename Body>
void CompareEdit(difftest::Context &ctx, Fixture &fixture, const char *what, int scenario, const Config &config,
                 const Key &key, Body &&body)
{
    std::string results[2];
    for (int side = 0; side < 2; ++side) {
        const bool ours = (side != 0);
        fixture.Reset(config);
        alignas(4) uint8_t memory[sizeof(cTSStringSet)];
        cTSStringSet *set = BuildSet(ctx, memory, ours, key);
        std::string r = body(set, ours);
        r += "|" + DumpFullSet(set) + "|" + DumpEvents();
        DestroySet(ctx, set, ours);
        results[side] = std::move(r);
    }
    if (results[0] != results[1]) {
        size_t at = 0;
        while (at < results[0].size() && at < results[1].size() && results[0][at] == results[1][at]) ++at;
        ctx.Fail("%s scenario %d differs at %zu:\n  original: %s\n  ours:     %s", what, scenario, at,
                 results[0].substr(at > 40 ? at - 40 : 0, 220).c_str(),
                 results[1].substr(at > 40 ? at - 40 : 0, 220).c_str());
    }
    ++ctx.cases;
}

void PushText(cRZStringVector &vec, const char *text)
{
    cRZString s(text);
    vec.PushBackAny(s);
}

// ---- Fakes for SetShowSource (0x1ee690) ----

struct FakeSelector {
    const void *vt;
    uint32_t group;
    std::string displayName;
};

struct FakeFolder {
    const void *vt;
    std::vector<FakeSelector *> portals;
    std::vector<FakeSelector *> objects;
};

struct FakeGlobals {
    const void *vt;
    FakeFolder *folder;
};

struct FakeSeg {
    const void *vt;
    std::string path;
    uint32_t releases = 0;
};

struct FakeMgr {
    const void *vt;
    bool findResult = false;
    FakeSeg *seg = nullptr;
    uint32_t findCalls = 0;
    cGZPersistResourceKey lastKey{};
};

struct FakePersistSys {
    const void *vt;
    FakeMgr *mgr = nullptr;
};

uint32_t __fastcall FakeSelGetGroup(FakeSelector *self, void *) { return self->group; }
void __fastcall FakeSelGetDisplayName(FakeSelector *self, void *, cIGZString *out)
{
    out->FromChar(self->displayName.c_str());
}

int32_t __fastcall FakeFolderGetAllObjectCount(FakeFolder *self, void *)
{
    return static_cast<int32_t>(self->objects.size());
}
int32_t __fastcall FakeFolderGetPortalCount(FakeFolder *self, void *)
{
    return static_cast<int32_t>(self->portals.size());
}
void *__fastcall FakeFolderGetObjectAt(FakeFolder *self, void *, int32_t index)
{
    return (index >= 0 && static_cast<size_t>(index) < self->objects.size()) ? self->objects[index] : nullptr;
}
void *__fastcall FakeFolderGetPortalAt(FakeFolder *self, void *, uint32_t index)
{
    return (index < self->portals.size()) ? self->portals[index] : nullptr;
}

void *__fastcall FakeGlobalsGetObjectDefTable(FakeGlobals *self, void *) { return self->folder; }

uint32_t __fastcall FakeSegRelease(FakeSeg *self, void *)
{
    ++self->releases;
    return 0;
}
void __fastcall FakeSegGetPath(FakeSeg *self, void *, cIGZString &out)
{
    out.FromChar(self->path.c_str());
}

uint8_t __fastcall FakeMgrFindSegmentWithKey(FakeMgr *self, void *, const cGZPersistResourceKey &key,
                                             cIGZPersistDBSegment **out)
{
    ++self->findCalls;
    self->lastKey = key;
    if (!self->findResult) return 0;
    *out = reinterpret_cast<cIGZPersistDBSegment *>(self->seg);
    return 1;
}

void *__fastcall FakePersistGetMgr(FakePersistSys *self, void *) { return self->mgr; }

} // namespace

// 0x1eaca0: cTSStringSetStringList::ConstructEmpty
DIFF_TEST(StringSet_ConstructEmpty, 0x1eaca0)
{
    using Fn = cRZString *(__cdecl *)(cRZString *, uint32_t);
    struct GuardedBuf {
        uint8_t before[8];
        alignas(4) uint8_t storage[6 * sizeof(cRZString)];
        uint8_t after[8];
    };
    for (uint32_t count : {0u, 1u, 2u, 5u}) {
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            GuardedBuf buf;
            std::memset(&buf, 0xa5, sizeof buf);
            auto *dest = reinterpret_cast<cRZString *>(buf.storage);
            cRZString *end = side ? cTSStringSetStringList::ConstructEmpty(dest, count)
                                  : ctx.Original<Fn>(0x1eaca0)(dest, count);
            const ptrdiff_t elems = end - dest;
            std::string r = "n=" + std::to_string(elems);
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t vtWord = *reinterpret_cast<const uint32_t *>(dest + i);
                const bool vtOk = vtpair::IsTableOf(vtWord, side ? vtpair::Side::Ours : vtpair::Side::Original, cRZString::kVTable);
                r += "|" + std::to_string(vtOk) + ":" + std::to_string(dest[i].mString.size()) + ":" +
                     std::to_string(dest[i].mRefCount);
            }
            // Guard bytes before and after the constructed range must be untouched.
            bool guardsOk = true;
            for (uint8_t b : buf.before)
                if (b != 0xa5) guardsOk = false;
            for (size_t i = count * sizeof(cRZString); i < sizeof buf.storage; ++i)
                if (buf.storage[i] != 0xa5) guardsOk = false;
            for (uint8_t b : buf.after)
                if (b != 0xa5) guardsOk = false;
            r += "|g" + std::to_string(guardsOk);
            for (uint32_t i = 0; i < count; ++i) dest[i].cRZString::~cRZString();
            results[side] = std::move(r);
        }
        if (results[0] != results[1])
            ctx.Fail("ConstructEmpty(%u) differs: %s vs %s", count, results[0].c_str(), results[1].c_str());
        ++ctx.cases;
    }
}

// 0x1ef460: cTSStringSetStringList::Resize
DIFF_TEST(StringSet_VectorResize, 0x1ef460)
{
    using Fn = void(__thiscall *)(cTSStringSetStringList *, uint32_t);
    struct Case {
        std::vector<std::string> initial;
        uint32_t reserve;
        uint32_t target;
    };
    const std::vector<Case> cases = {
        {{}, 0, 0},
        {{}, 0, 1},
        {{}, 0, 5},
        {{"a", "a very long heap-allocated string over 15 bytes"}, 2, 2},
        {{"a", "a very long heap-allocated string over 15 bytes", "c", "another long heap string here"}, 4, 2},
        {{"a", "a very long heap-allocated string over 15 bytes", "c"}, 3, 0},
        {{"x", "y"}, 6, 4}, // grow within spare capacity
        {{"x", "a very long heap-allocated string over 15 bytes"}, 2, 3}, // grow triggering reallocation
        {{"x", "y"}, 2, 9}, // grow past 1.5x geometric growth
    };
    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &c = cases[ci];
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            cTSStringSetStringList vec;
            if (c.reserve > 0) {
                vec.Resize(c.reserve);
                vec.Resize(0);
            }
            for (const auto &s : c.initial) PushText(vec, s.c_str());
            difftest::FreeRecorder frees;
            if (side) vec.Resize(c.target);
            else ctx.Original<Fn>(0x1ef460)(&vec, c.target);
            frees.Stop();
            std::string r = "sz=" + std::to_string(vec.Count()) + "/cap=" + std::to_string(vec.mEnd - vec.mFirst) +
                            "/frees=" + std::to_string(frees.Count());
            for (int32_t i = 0; i < vec.Count(); ++i) r += "[" + vec.mFirst[i].mString + "]";
            results[side] = std::move(r);
        }
        if (results[0] != results[1])
            ctx.Fail("Resize case %zu differs:\n  orig: %s\n  ours: %s", ci, results[0].c_str(), results[1].c_str());
        ++ctx.cases;
    }
}

// 0x1eb250: cTSStringSet::MarkNeedsText
DIFF_TEST(StringSet_MarkNeedsText, 0x1eb250)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, uint32_t, int32_t);
    int scenario = 0;
    const uint32_t types[] = {cTSStringSet::kTypeTTAs, cTSStringSet::kTypeCTSS, cTSStringSet::kTypeSTR, 0x12345678u};
    const uint32_t instances[] = {0x00u, 0x7fu, 0x80u, 0x81u, 0x82u, 0x92u, 0x93u, 0x94u,
                                  0x97u, 0x98u, 0x99u, 0x12cu, 0x12du, 0x12eu, 0x12fu, 0x10080u};
    for (uint32_t type : types) {
        for (uint32_t inst : instances) {
            if (type != cTSStringSet::kTypeSTR && inst != 0x20u && inst != 0x80u) continue;
            Key key{{type, 0, inst, 0}};
            CompareEdit(ctx, fixture, "MarkNeedsText", scenario++, Config(), key, [&](cTSStringSet *set, bool ours) {
                if (ours) set->MarkNeedsText(2, 0);
                else ctx.Original<Fn>(0x1eb250)(set, 2, 0);
                return std::string("ok");
            });
        }
    }
}

// 0x1eeca0: cTSStringSet::CopyStringFrom (slot 9)
DIFF_TEST(StringSet_CopyStringFrom, 0x1eeca0)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, cITSStringSet *, uint32_t, uint32_t);
    int scenario = 0;
    for (uint32_t sourceIndex : {0u, 1u, 2u, 5u}) {
        for (uint32_t destIndex : {0u, 0xffffffffu, 1u, 3u}) {
            Key key{{cTSStringSet::kTypeSTR, 0, 0x20, 0}};
            CompareEdit(ctx, fixture, "CopyStringFrom", scenario++, Config(), key, [&](cTSStringSet *set, bool ours) {
                alignas(4) uint8_t srcMem[sizeof(cTSStringSet)];
                cTSStringSet *src = BuildSet(ctx, srcMem, ours, key);
                PushText(src->mStrings[0], "en1");
                PushText(src->mStrings[0], "en2-long-string-past-sso-limit");
                PushText(src->mStrings[2], "fr1");
                PushText(src->mStrings[2], "fr2");
                PushText(src->mStrings[43], "last-lang-1");
                PushText(set->mStrings[0], "existing");
                if (ours) static_cast<cITSStringSet *>(set)->CopyStringFrom(src, sourceIndex, destIndex);
                else ctx.Original<Fn>(0x1eeca0)(set, src, sourceIndex, destIndex);
                DestroySet(ctx, src, ours);
                return std::string("ok");
            });
        }
    }
}

// 0x1eed90: cTSStringSet::SetString (slot 10)
DIFF_TEST(StringSet_SetString, 0x1eed90)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, const cIGZString *, uint32_t, int32_t);
    int scenario = 0;
    for (uint32_t type : {cTSStringSet::kTypeSTR, cTSStringSet::kTypeTTAs}) {
        for (int32_t language : {0, 2, -1}) {
            for (uint32_t index : {0u, 0xffffffffu, 1u, 2u, 4u}) {
                for (bool prePopulate : {false, true}) {
                    Config cfg;
                    cfg.languageId = 3; // resolves -1 to language 2
                    Key key{{type, 0, 0x20, 0}};
                    CompareEdit(ctx, fixture, "SetString", scenario++, cfg, key, [&](cTSStringSet *set, bool ours) {
                        if (prePopulate) {
                            PushText(set->mStrings[0], "base1");
                            PushText(set->mStrings[0], "base2");
                            if (language == 2) set->mStrings.emplace(static_cast<signed char>(2), cTSStringSetStringList{}); // empty entry: exercises seeding from language 0
                        }
                        cRZString text(index == 4 ? "long-replacement-string-over-15-chars" : "val");
                        if (ours) static_cast<cITSStringSet *>(set)->SetString(&text, index, language);
                        else ctx.Original<Fn>(0x1eed90)(set, &text, index, language);
                        return std::string("ok");
                    });
                }
            }
        }
    }
}

// 0x1ec360: cTSStringSet::InsertString (slot 11)
DIFF_TEST(StringSet_InsertString, 0x1ec360)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, const cIGZString *, uint32_t, int32_t);
    int scenario = 0;
    for (bool emptyBase : {false, true}) {
        for (uint32_t index : {1u, 2u, 4u}) {
            for (uint32_t type : {cTSStringSet::kTypeSTR, cTSStringSet::kTypeCTSS}) {
                Config cfg;
                cfg.languageId = 2;
                Key key{{type, 0, 0x20, 0}};
                CompareEdit(ctx, fixture, "InsertString", scenario++, cfg, key, [&](cTSStringSet *set, bool ours) {
                    if (!emptyBase) {
                        PushText(set->mStrings[0], "b1");
                        PushText(set->mStrings[0], "b2");
                        PushText(set->mStrings[0], "b3");
                        PushText(set->mStrings[2], "f1"); // shorter than index=4: padded from lang 0
                        PushText(set->mStrings[5], "g1");
                        PushText(set->mStrings[5], "g2");
                        PushText(set->mStrings[5], "g3");
                        PushText(set->mStrings[5], "g4");
                        PushText(set->mComments[0], "c1");
                    }
                    cRZString text(index == 4 ? "inserted-long-string-over-15-chars" : "ins");
                    if (ours) static_cast<cITSStringSet *>(set)->InsertString(&text, index, 7);
                    else ctx.Original<Fn>(0x1ec360)(set, &text, index, 7);
                    return std::string("ok");
                });
            }
        }
    }
}

// 0x1ee3b0: cTSStringSet::RemoveString (slot 14)
DIFF_TEST(StringSet_RemoveString, 0x1ee3b0)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, uint32_t, int32_t);
    int scenario = 0;
    for (uint32_t index : {0u, 1u, 2u, 3u, 9u}) {
        for (bool hasComments : {false, true}) {
            Key key{{cTSStringSet::kTypeSTR, 0, 0x20, 0}};
            CompareEdit(ctx, fixture, "RemoveString", scenario++, Config(), key, [&](cTSStringSet *set, bool ours) {
                PushText(set->mStrings[0], "first-long-string-past-sso");
                PushText(set->mStrings[0], "second");
                PushText(set->mStrings[0], "third-long-string-past-sso");
                PushText(set->mStrings[3], "only-one");
                if (hasComments) {
                    PushText(set->mComments[0], "cm1");
                    PushText(set->mComments[0], "cm2");
                }
                if (ours) static_cast<cITSStringSet *>(set)->RemoveString(index, 99);
                else ctx.Original<Fn>(0x1ee3b0)(set, index, 99);
                return std::string("ok");
            });
        }
    }
}

// 0x1ee930: cTSStringSet::SetComment (slot 16)
DIFF_TEST(StringSet_SetComment, 0x1ee930)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *, const cIGZString *, uint32_t, int32_t);
    int scenario = 0;
    for (bool prePopulate : {false, true}) {
        for (uint32_t index : {0u, 0xffffffffu, 1u, 2u, 4u}) {
            Config cfg;
            cfg.languageId = 4;
            Key key{{cTSStringSet::kTypeSTR, 0, 0x20, 0}};
            CompareEdit(ctx, fixture, "SetComment", scenario++, cfg, key, [&](cTSStringSet *set, bool ours) {
                if (prePopulate) {
                    PushText(set->mComments[0], "old1");
                    PushText(set->mComments[0], "old2");
                }
                cRZString text(index == 4 ? "long-comment-exceeding-15-byte-sso" : "cm");
                if (ours) static_cast<cITSStringSet *>(set)->SetComment(&text, index, 12);
                else ctx.Original<Fn>(0x1ee930)(set, &text, index, 12);
                return std::string("ok");
            });
        }
    }
}

// 0x1eefd0: cTSStringSet::SortByText (slot 29)
DIFF_TEST(StringSet_SortByText, 0x1eefd0)
{
    Fixture fixture(ctx);
    using Fn = void(__thiscall *)(cTSStringSet *);
    const std::vector<std::vector<std::string>> lists = {
        {},
        {"only"},
        {"b", "a"},
        {"a", "b"},
        {"delta", "alpha", "charlie", "bravo", "alpha"},
        {"ab", "a", "aa", "abc", "a"},
        {"\x80hi", "Z", "\xff", "a", "0"}, // unsigned byte order: '0' < 'Z' < 'a' < 0x80 < 0xff
        {"long-string-beta-over-15", "long-string-alpha-over-15", "short"},
    };
    int scenario = 0;
    for (const auto &items : lists) {
        for (bool staleOrder : {false, true}) {
            Config cfg;
            cfg.languageId = 1;
            Key key{{cTSStringSet::kTypeSTR, 0, 0x20, 0}};
            CompareEdit(ctx, fixture, "SortByText", scenario++, cfg, key, [&](cTSStringSet *set, bool ours) {
                for (const auto &s : items) PushText(set->mStrings[0], s.c_str());
                if (staleOrder) set->mSortOrder = {9, 8, 7, 6};
                if (ours) static_cast<cITSStringSet *>(set)->SortByText();
                else ctx.Original<Fn>(0x1eefd0)(set);
                return std::string("ok");
            });
        }
    }
}

// 0x1ee690: cTSStringSet::SetShowSource (slot 33)
DIFF_TEST(StringSet_SetShowSource, 0x1ee690)
{
    using Fn = void(__thiscall *)(cTSStringSet *, uint8_t);

    static void *selVT[81]{};
    selVT[24] = reinterpret_cast<void *>(&FakeSelGetDisplayName);
    selVT[66] = reinterpret_cast<void *>(&FakeSelGetGroup);

    static void *folderVT[58]{};
    folderVT[11] = reinterpret_cast<void *>(&FakeFolderGetAllObjectCount);
    folderVT[12] = reinterpret_cast<void *>(&FakeFolderGetPortalCount);
    folderVT[13] = reinterpret_cast<void *>(&FakeFolderGetObjectAt);
    folderVT[19] = reinterpret_cast<void *>(&FakeFolderGetPortalAt);

    static void *globalsVT[59]{};
    globalsVT[24] = reinterpret_cast<void *>(&FakeGlobalsGetObjectDefTable);

    static void *segVT[33]{};
    segVT[2] = reinterpret_cast<void *>(&FakeSegRelease);
    segVT[11] = reinterpret_cast<void *>(&FakeSegGetPath);

    static void *mgrVT[54]{};
    mgrVT[34] = reinterpret_cast<void *>(&FakeMgrFindSegmentWithKey);

    static void *persistVT[16]{};
    persistVT[3] = reinterpret_cast<void *>(&FakePersistGetMgr);

    struct Case {
        uint8_t show;
        bool findSegment;
        const char *path;
        uint32_t group;
        bool portalMatch;
        bool objectMatch;
    };
    const std::vector<Case> cases = {
        {0, true, "C:\\dir\\objects.package", 0x1111, true, true},
        {1, false, "C:\\dir\\objects.package", 0x1111, false, false},
        {1, true, "C:\\dir\\custom", 0x1111, false, false},
        {1, true, "C:\\dir\\my.pack.package", 0x1111, false, false},
        {1, true, "C:\\dir\\objects.package", 0x1111, false, false},
        {1, true, "C:\\dir\\OBJECTS.package", 0x2222, true, false},
        {1, true, "C:\\dir\\objects.package", 0x3333, false, true},
        {1, true, "C:\\dir\\objects.package", 0x4444, true, true}, // object loop overwrites portal match
    };

    void *savedPersist = *ctx.image.At<void *>(0x10faf6c);
    void *savedGlobals = *ctx.image.At<void *>(0x10cc288);

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &c = cases[ci];
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = (side != 0);
            FakeSelector pOther{selVT, 0x9999, "wrong-portal"};
            FakeSelector pHit{selVT, c.group, "portal-name"};
            FakeSelector oOther{selVT, 0x8888, "wrong-object"};
            FakeSelector oHit{selVT, c.group, "object-display-name"};

            FakeFolder folder{folderVT, {}, {}};
            folder.portals.push_back(nullptr);
            folder.portals.push_back(&pOther);
            if (c.portalMatch) folder.portals.push_back(&pHit);
            folder.objects.push_back(nullptr);
            folder.objects.push_back(&oOther);
            if (c.objectMatch) folder.objects.push_back(&oHit);

            FakeGlobals globals{globalsVT, &folder};
            FakeSeg seg{segVT, c.path, 0};
            FakeMgr mgr{mgrVT, c.findSegment, &seg, 0, {}};
            FakePersistSys persist{persistVT, &mgr};

            *ctx.image.At<void *>(0x10faf6c) = &persist;
            *ctx.image.At<void *>(0x10cc288) = &globals;

            alignas(4) uint8_t memory[sizeof(cTSStringSet)];
            Key key{{cTSStringSet::kTypeSTR, c.group, 0x55, 0x77}};
            cTSStringSet *set = BuildSet(ctx, memory, ours, key);
            set->mSourceName.mString = "initial";

            if (ours) static_cast<cITSStringSet *>(set)->SetShowSource(c.show);
            else ctx.Original<Fn>(0x1ee690)(set, c.show);

            results[side] = "show=" + std::to_string(set->mShowSource) + "|src=[" + set->mSourceName.mString +
                            "]|finds=" + std::to_string(mgr.findCalls) + "|key=" + std::to_string(mgr.lastKey.type) +
                            "," + std::to_string(mgr.lastKey.group) + "," + std::to_string(mgr.lastKey.instance) +
                            "," + std::to_string(mgr.lastKey.resource) + "|rel=" + std::to_string(seg.releases);
            DestroySet(ctx, set, ours);
        }
        *ctx.image.At<void *>(0x10faf6c) = savedPersist;
        *ctx.image.At<void *>(0x10cc288) = savedGlobals;
        if (results[0] != results[1])
            ctx.Fail("SetShowSource case %zu differs:\n  orig: %s\n  ours: %s", ci, results[0].c_str(), results[1].c_str());
        ++ctx.cases;
    }
}

// Exercises all 7 cross-family shared_vf_* slots, the 4-byte leaf GetShowSource (0x1ebb10 — no db/status row per
// docs/verification.md, overridden in our vtable and tested/mutated), and the +4 persist face (including
// compiler-emitted adjustor thunks 0x1ee2d2 / 0x1ee34a) through real virtual dispatch on both sides.
// RVAs: 0x1ebbc0, 0x1ebb10 (no status row), 0x1eeb80, 0x1ebbd0, 0x1eec50, 0x1eefc0, 0x1eeb70, 0x1eec40, 0x1ee2d2, 0x1ee34a.
DIFF_TEST(StringSet_SmallAndPersistSlots, 0x1ebbc0)
{
    for (uint32_t seed = 0; seed < 4; ++seed) {
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = (side != 0);
            cTSStringSet *set = ours ? cTSStringSet::Create() : ctx.Original<cTSStringSet *(__cdecl *)()>(0x1eba70)();
            auto *primary = static_cast<cITSStringSet *>(set);
            cIGZPersistResource *persist = primary->GetPersistResource();

            const ptrdiff_t persistDelta = reinterpret_cast<uint8_t *>(persist) - reinterpret_cast<uint8_t *>(set);
            const uint32_t loadRet = primary->Load();

            // +0 SetKey (0x1eeba0): zero type defaults to kTypeSTR, non-zero type is preserved
            const uint32_t zeroTypeKey[4] = {0u, 0x10100000u + seed, 0x20200000u + seed, 0x30300000u + seed};
            primary->SetKey(zeroTypeKey);
            const uint32_t defaultedType = persist->GetType();

            // +4 SetKey (0x1eec50) and GetKey (0x1ebbd0)
            const cGZPersistResourceKey k1{0x11110000u + seed, 0x22220000u + seed, 0x33338000u + seed, 0x44440000u + seed};
            const bool sk = persist->SetKey(k1);
            const cGZPersistResourceKey gk = persist->GetKey();

            // +0 GetInstanceId (0x1ebbc0, 16-bit), GetGroup (slot 36), SetGroupId (0x1eeb80)
            const uint16_t inst16 = primary->GetInstanceId();
            const uint32_t grpBefore = primary->GetGroup();
            primary->SetGroupId(0x55550000u + seed);
            const uint32_t grpAfter = persist->GetGroup();

            // +4 SetType (0x1eefc0), SetGroup (0x1eeb70), SetInstance (0x1eec40), GetType/GetInstance/GetRefCount
            const bool st = persist->SetType(0x66660000u + seed);
            const bool sg = persist->SetGroup(0x77770000u + seed);
            const bool si = persist->SetInstance(0x88881234u + seed);
            const uint32_t tAfter = persist->GetType();
            const uint32_t gAfter = primary->GetGroup();
            const uint32_t iAfter = persist->GetInstance();
            const uint16_t i16After = primary->GetInstanceId();

            // +0 GetShowSource (0x1ebb10, 4 B unhooked)
            set->mShowSource = static_cast<uint8_t>(seed * 0x55);
            const uint8_t showVal = primary->GetShowSource();

            // +4 QueryInterface (0x1ee2d2 thunk), AddRef (0x1448e9 thunk), GetRefCount, Release (0x1ee34a thunk)
            const uint32_t rc1 = persist->AddRef();
            void *qiOut = nullptr;
            const bool qiOk = persist->QueryInterface(cTSStringSet::kIid, &qiOut);
            const ptrdiff_t qiDelta = reinterpret_cast<uint8_t *>(qiOut) - reinterpret_cast<uint8_t *>(set);
            const uint32_t rc2 = persist->GetRefCount();
            void *qiBadOut = reinterpret_cast<void *>(uintptr_t(0xdeadbeef));
            const bool qiBad = persist->QueryInterface(0x12345678u, &qiBadOut);

            difftest::FreeRecorder frees;
            const uint32_t rel1 = persist->Release();
            const uint32_t freesAfter1 = frees.Count();
            const uint32_t rel2 = persist->Release();
            frees.Stop();

            results[side] = "d=" + std::to_string(persistDelta) + "|ld=" + std::to_string(loadRet) +
                            "|dt=" + std::to_string(defaultedType) +
                            "|sk=" + std::to_string(sk) + "|gk=" + std::to_string(gk.type) + "," +
                            std::to_string(gk.group) + "," + std::to_string(gk.instance) + "," +
                            std::to_string(gk.resource) + "|i16=" + std::to_string(inst16) +
                            "|g0=" + std::to_string(grpBefore) + "|g1=" + std::to_string(grpAfter) +
                            "|s=" + std::to_string(st) + std::to_string(sg) + std::to_string(si) +
                            "|tgi=" + std::to_string(tAfter) + "," + std::to_string(gAfter) + "," +
                            std::to_string(iAfter) + "," + std::to_string(i16After) +
                            "|sh=" + std::to_string(showVal) + "|rc=" + std::to_string(rc1) + "," +
                            std::to_string(rc2) + "|qi=" + std::to_string(qiOk) + "," + std::to_string(qiDelta) +
                            "," + std::to_string(qiBad) + "|rel=" + std::to_string(rel1) + "," +
                            std::to_string(freesAfter1) + "," + std::to_string(rel2) + "," + std::to_string(frees.Count());
        }
        if (results[0] != results[1])
            ctx.Fail("SmallAndPersistSlots seed %u differs:\n  orig: %s\n  ours: %s", seed, results[0].c_str(),
                     results[1].c_str());
        ++ctx.cases;
    }
}
