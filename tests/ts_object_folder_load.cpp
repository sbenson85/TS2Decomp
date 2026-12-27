// Differential tests for cTSObjectFolder's loaders (src/ts/cTSObjectFolderLoad.cpp). Lane 261219c.
//
// The world is tests/ts_object_folder_world.h's, with the loaders' answers switched on (BuildLoaderWorld(seed, true)): GLOB
// and FERN records with their bytes, OBJD definitions with fields, tiles and GUIDs, the selectors the director makes (a pool
// of four), the file references' paths, the custom packages' key lists and the tree / constants / tree table resources they
// name. The folder comes from the original factory 0x4d3280 (original side) or cTSObjectFolder::Create (ours) as in
// tests/ts_object_folder.cpp, and is seeded through the shared layout (filed objects, a current neighbourhood, portals, the
// framework). Nothing stands in for the loaders: the original side calls 0x4d76a0 / 0x4d5d00 / 0x4cfc20 / 0x4d8850 on the
// original folder (which call the original finders, RemoveObject and one another), ours calls our members.
//
// A run applies a random sequence of loader calls and compares after each: the result, what came out (the object handed out,
// the name read), the call log of every fake, the folder's whole state with the package descriptions in full, and every
// reference count. LoadCustom's once-guard (the image's 0x10dab90, our sCustomObjectsLoaded) is cleared before each run, so
// the second call in a sequence shows the guard. The option mask (0x10faf94) is set by the fixture (both sides read it).
//
// Preconditions the original does not test: RemoveObject (reached from LoadObject and ImportPackages) reads the current
// neighbourhood without a null test, so every run has one; LoadObject's duplicate path asks the definition's segment for its
// path without a null test, so the world's FindSegmentWithKey always answers a segment; DetachObjectFully (0x4d2210, from
// RemoveObject) indexes the portal list by the object's portal index unchecked, so the folder starts with two portals.

#include "ts_object_folder_world.h"

#include <windows.h>

namespace {
namespace ik {

constexpr uint32_t kLoadGroups[6] = {0x7fd46cd0, 1, 2, 3, 0x51, 0};
const char *const kLoadNames[4] = {nullptr, "N001", "", "Downtown"};

enum LoadCode { kOpLoadObject, kOpReadName, kOpImport, kOpCustom, kOpLayout, kOpCodes };

struct LoadOp {
    int code;
    uint32_t a, b, c, d;
};

std::vector<LoadOp> MakeLoadOps(uint32_t seed, unsigned count, const unsigned (&weights)[kOpCodes])
{
    std::mt19937 r(seed * 2654435761u + 7);
    unsigned total = 0;
    for (unsigned w : weights) total += w;
    std::vector<LoadOp> ops;
    for (unsigned n = 0; n < count; ++n) {
        unsigned pick = r() % total, code = 0;
        while (pick >= weights[code]) pick -= weights[code++];
        ops.push_back({int(code), r(), r(), r(), r()});
    }
    return ops;
}

uint32_t PickGroup(uint32_t v) { return v % 7 == 6 ? v >> 8 : kLoadGroups[v % 6]; }

// The folder before the run: from the seed, the same on both sides.
void SeedFolder(cTSObjectFolder *f, uint32_t seed)
{
    std::mt19937 r(seed * 69069u + 3);
    f->mLoaded = r() % 2;
    FolderName current(*gNames[r() % 2 ? 0 : 3].s.AsInterface());
    f->mGlobals = &f->mGroupObjects[current];
    f->mGlobalIds = &f->mGroupIds[current];
    for (unsigned i = 0; i < kLoadable; ++i) {
        const uint32_t place = r() % 5;
        Fake *o = &gW.obj[i];
        const uint32_t id = o->ret[28];
        if (place == 1 && !f->mObjectsById.count(id)) {
            f->mObjects.push_back(FolderRef(o));
            f->mObjectsById[id].Assign(o);
        } else if (place == 2 && !f->mGlobalIds->count(id)) {
            f->mGlobals->push_back(FolderRef(o));
            (*f->mGlobalIds)[id].Assign(o);
        }
    }
    // Two portals at least: an object's portal index (0 or 1, slot 73) indexes the list unchecked when it leaves (0x4d2210).
    for (unsigned i = 0, n = 2 + r() % 2; i < n; ++i) f->mPortals.push_back(FolderRef(&gW.obj[26 + i % 2]));
    if (r() % 3) f->mFramework.Assign(&gW.fw[0]);
}

void PushText(Blob &b, const FolderString &s) { b.push_back(TextHash(s.c_str())); }

void DumpPackages(Blob &b, const cTSObjectFolder *f)
{
    b.push_back(0xFAC0u);
    for (const auto &info : f->mPackageInfos) {
        PushText(b, info.mName);
        for (const auto &list : info.mLists) {
            b.push_back(uint32_t(list.size()));
            for (const auto &s : list) PushText(b, s);
        }
        for (const auto &e : info.mEntries) {
            b.insert(b.end(), {e.mA, e.mB});
            for (const auto &s : e.mText) PushText(b, s);
        }
    }
}

using LoadObjectFn = bool(__thiscall *)(void *, uint32_t, uint16_t, void **, bool, const char *);
using ReadNameFn = bool(__thiscall *)(void *, uint32_t, uint32_t, cRZString *);
using ImportFn = uint32_t(__thiscall *)(void *);
using LoadCustomFn = void(__thiscall *)(void *, bool, const FolderNameMap *);

uint32_t RunLoadOp(difftest::Context &ctx, int side, cTSObjectFolder *f, const LoadOp &op, Blob &step)
{
    void *face0 = static_cast<cITSBehaviorFinder *>(f);
    switch (op.code) {
    case kOpLoadObject: {
        const uint32_t group = PickGroup(op.a);
        const uint16_t instance = op.b % 11 == 10 ? uint16_t(0xffff) : uint16_t(op.b % 9);
        const bool wantOut = op.c % 3 != 0, load = op.c % 4 == 1;
        const char *name = kLoadNames[op.d % 4];
        void *out = nullptr;
        void **outArg = wantOut ? &out : nullptr;
        const bool result = side == 0 ? ctx.Original<LoadObjectFn>(0x4d76a0)(face0, group, instance, outArg, load, name)
                                      : f->LoadObject(group, instance, outArg, load, name);
        step.insert(step.end(), {uint32_t(uint8_t(result)), Map(P(out))});
        if (out) static_cast<cIGZUnknown *>(out)->Release();
        return uint32_t(uint8_t(result));
    }
    case kOpReadName: {
        const uint32_t group = PickGroup(op.a), instance = op.b % 5;
        cRZString text;
        text.mString = op.c % 2 ? "before" : "";
        const bool result = side == 0 ? ctx.Original<ReadNameFn>(0x4d8850)(face0, group, instance, &text)
                                      : f->ReadGlobalName(group, instance, &text);
        step.insert(step.end(), {uint32_t(uint8_t(result)), TextHash(text.mString), uint32_t(text.mString.size())});
        return uint32_t(uint8_t(result));
    }
    case kOpImport: {
        gW.dirCount = op.a % 4;
        return side == 0 ? ctx.Original<ImportFn>(0x4d5d00)(face0) : f->ImportPackages();
    }
    case kOpCustom: {
        FolderNameMap names;
        static const uint32_t kNameGroups[4] = {1, 2, 0x51, 0x7fd46cd0};
        for (unsigned i = 0; i < 4; ++i)
            if ((op.b >> i) & 1) names.emplace(kNameGroups[i], FolderName(*gNames[(op.c + i) % 4].s.AsInterface()));
        const bool remove = op.a % 2;
        if (side == 0)
            ctx.Original<LoadCustomFn>(0x4cfc20)(face0, remove, &names);
        else
            f->LoadCustom(remove, &names);
        return uint32_t(names.size());
    }
    case kOpLayout:
    default: {
        // Between calls: the flags and portals change as the folder's other slots would change them.
        if (op.a % 3 == 0) f->mLoaded = !f->mLoaded;
        if (op.a % 3 == 1 && f->mPortals.size() < 4) f->mPortals.push_back(FolderRef(&gW.obj[26 + op.b % 2]));
        if (op.a % 3 == 2) f->mFramework.Assign(op.b % 2 ? &gW.fw[op.c % 2] : nullptr);
        return 0;
    }
    }
}

struct LoadRun {
    std::vector<Blob> steps;
};

LoadRun RunLoad(difftest::Context &ctx, int side, uint32_t seed, const std::vector<LoadOp> &ops)
{
    BuildWorld(seed);
    BuildLoaderWorld(seed, true);
    cTSObjectFolder::sCustomObjectsLoaded = false;
    *ctx.image.At<uint8_t>(0x10dab90) = 0;
    gLog.clear();
    gFailedSlot = false;
    LoadRun out;
    void *face4 = side == 0 ? ctx.Original<void *(__cdecl *)()>(0x4d3280)() : static_cast<void *>(cTSObjectFolder::Create());
    auto *folder = static_cast<cTSObjectFolder *>(static_cast<cITSObjectFolder *>(face4));
    gFolder = folder;
    CallSlot(face4, 1);
    SeedFolder(folder, seed);
    {
        Blob first;
        first.insert(first.end(), gLog.begin(), gLog.end());
        Dump(first, folder);
        DumpCounts(first);
        out.steps.push_back(std::move(first));
    }
    for (const LoadOp &op : ops) {
        char mark[96];
        std::snprintf(mark, sizeof mark, "%s seed %u step %u op %d", side ? "ours" : "original", seed,
                      unsigned(out.steps.size()), op.code);
        ctx.Mark(mark);
        gLog.clear();
        Blob step;
        step.insert(step.end(), {0x0Fu, uint32_t(op.code), op.a, op.b, op.c, op.d});
        const uint32_t result = RunLoadOp(ctx, side, folder, op, step);
        step.push_back(result);
        step.insert(step.end(), gLog.begin(), gLog.end());
        Dump(step, folder);
        DumpPackages(step, folder);
        DumpCounts(step);
        out.steps.push_back(std::move(step));
        if (gFailedSlot) break;
    }
    gLog.clear();
    Blob last;
    last.push_back(CallSlot(face4, 2));
    last.insert(last.end(), gLog.begin(), gLog.end());
    DumpCounts(last);
    out.steps.push_back(std::move(last));
    gFolder = nullptr;
    return out;
}

void CompareLoad(difftest::Context &ctx, const LoadRun &a, const LoadRun &b, uint32_t seed, const std::vector<LoadOp> &ops)
{
    ++ctx.cases;
    for (size_t i = 0; i < a.steps.size() && i < b.steps.size(); ++i) {
        if (a.steps[i] == b.steps[i]) continue;
        size_t at = 0;
        while (at < a.steps[i].size() && at < b.steps[i].size() && a.steps[i][at] == b.steps[i][at]) ++at;
        if (GetEnvironmentVariableA("FOLDER_DIFF", nullptr, 0)) {
            for (int s = 0; s < 2; ++s) {
                const Blob &x = s ? b.steps[i] : a.steps[i];
                std::fprintf(stderr, "seed %u step %u %s:", seed, unsigned(i), s ? "ours" : "orig");
                for (size_t k = at > 30 ? at - 30 : 0; k < at + 30 && k < x.size(); ++k)
                    std::fprintf(stderr, k == at ? " [%08x]" : " %08x", x[k]);
                std::fprintf(stderr, "\n");
            }
        }
        const int code = i >= 1 && i - 1 < ops.size() ? ops[i - 1].code : -1;
        ctx.Fail("seed %u step %u (op %d): differ at word %u (sizes %u/%u): %08x vs %08x", seed, unsigned(i), code,
                 unsigned(at), unsigned(a.steps[i].size()), unsigned(b.steps[i].size()),
                 at < a.steps[i].size() ? a.steps[i][at] : 0, at < b.steps[i].size() ? b.steps[i][at] : 0);
        return;
    }
    if (a.steps.size() != b.steps.size()) ctx.Fail("seed %u: step counts differ", seed);
}

void RunLoadSeeds(difftest::Context &ctx, uint32_t first, uint32_t count, unsigned ops, const unsigned (&weights)[kOpCodes])
{
    Fixture fixture(ctx, true);
    for (uint32_t seed = first; seed < first + count; ++seed) {
        const std::vector<LoadOp> list = MakeLoadOps(seed, ops, weights);
        const LoadRun original = RunLoad(ctx, 0, seed, list);
        const LoadRun ours = RunLoad(ctx, 1, seed, list);
        CompareLoad(ctx, original, ours, seed, list);
        if (gFailedSlot) ctx.Fail("seed %u: a fake was called on a slot it does not have", seed);
        if (ctx.failures.size() > 8) return;
    }
}

} // namespace ik
} // namespace

// LoadObject 0x4d76a0: cached selectors, missing file references and definitions, GUID 0, the download replacement (FindObject,
// RemoveObject), the model group, the FERN display name, the group name (GLOB key list and ReadName, or the given name) and
// the portal it finds or adds, the language and behaviour, the attributes, the neighbourhood portal path, the duplicate GUID.
DIFF_TEST(ObjectFolder_LoadObject, 0x4d76a0)
{
    static const unsigned kWeights[ik::kOpCodes] = {8, 1, 0, 0, 2};
    ik::RunLoadSeeds(ctx, 1, 300, 10, kWeights);
}

// ReadName 0x4d8850: missing records, short records, the zero-terminated and the length-prefixed name, a failed read.
DIFF_TEST(ObjectFolder_ReadName, 0x4d8850)
{
    static const unsigned kWeights[ik::kOpCodes] = {0, 1, 0, 0, 0};
    ik::RunLoadSeeds(ctx, 500, 150, 8, kWeights);
}

// ReadName 0x4d8850 with a length byte longer than the record (ours only). The original takes the length on trust and reads
// past its buffer, so this case cannot be compared; ours keeps to the record (narrowed beyond the original: docs/verification.md).
// Both GLOB records are 0x48 bytes with a length byte of 0xff and no terminating zero: every name read must be the 7 bytes the
// record holds after its length byte. A call may find no name (the fakes fail some opens and reads), but most must, so a
// lost result cannot pass unseen.
DIFF_TEST(ObjectFolder_ReadNameLongLength, 0x4d8850)
{
    using namespace ik;
    Fixture fixture(ctx, true);
    uint32_t named = 0, calls = 0;
    for (uint32_t seed = 700; seed < 740; ++seed) {
        BuildWorld(seed);
        BuildLoaderWorld(seed, true);
        for (unsigned k = 0; k < 2; ++k) {
            gW.recSize[k] = 0x48;
            gW.recBytes[k][0x40] = 0xff;
            for (unsigned j = 0x41; j < 0x48; ++j) gW.recBytes[k][j] = uint8_t('A' + j - 0x41);
        }
        gLog.clear();
        gFailedSlot = false;
        cITSObjectFolder *face = cTSObjectFolder::Create();
        auto *folder = static_cast<cTSObjectFolder *>(face);
        gFolder = folder;
        CallSlot(face, 1);
        for (uint32_t i = 0; i < 12; ++i) {
            cRZString text;
            ++ctx.cases;
            ++calls;
            if (!folder->ReadGlobalName(PickGroup(seed + i), i % 5, &text)) continue;
            ++named;
            if (text.mString != "ABCDEFG")
                ctx.Fail("seed %u call %u: name of %u bytes, want the record's 7", seed, i, unsigned(text.mString.size()));
        }
        CallSlot(face, 2);
        gFolder = nullptr;
        if (ctx.failures.size() > 8) return;
    }
    if (named * 4 < calls) ctx.Fail("only %u of %u calls found a name", named, calls);
}

// Import 0x4d5d00: the downloads scan, segments that fail to open, packages without OBJD keys, replacements, the segments kept
// (mCachedResources) and closed.
DIFF_TEST(ObjectFolder_Import, 0x4d5d00)
{
    static const unsigned kWeights[ik::kOpCodes] = {2, 0, 4, 0, 1};
    ik::RunLoadSeeds(ctx, 1000, 200, 6, kWeights);
}

// LoadCustom 0x4cfc20: the once-guard, packages by kind and key list, the neighbourhood names, tree, constants and tree table
// names, placeable objects, the segments closed when asked.
DIFF_TEST(ObjectFolder_LoadCustom, 0x4cfc20)
{
    static const unsigned kWeights[ik::kOpCodes] = {1, 0, 0, 3, 1};
    ik::RunLoadSeeds(ctx, 2000, 200, 5, kWeights);
}

// skipEvery 0x4d3980: 0 on every path; its one guarded call runs only when 0x10135fc is 0, and xrefs.py finds that word
// read (0x4cd2f2, 0x4cd312, 0x4d39af) and never written, holding 6 in the image.
DIFF_TEST(ObjectFolder_SkipInterval, 0x4d3980)
{
    const uint32_t original = ctx.Original<uint32_t(__cdecl *)()>(0x4d3980)();
    ++ctx.cases;
    if (original != cTSObjectFolder::SkipInterval()) ctx.Fail("skip interval %u vs %u", original, cTSObjectFolder::SkipInterval());
}
