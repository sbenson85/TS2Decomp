// Differential tests of the scene-graph system's animation track records (src/sg/AnimTrackRecords.cpp, lane 261126z):
// TraceNameMatches 0x271b50, CleanTrackObjectName 0x26fc20 and RecordAnimationTrack 0x26cbe0.
//
// fakes: the trace-name entries (slot 5), cTSObject (slots 28, 47, 61), TokenObjectInfo (slot 8), the framework (slot 5),
// the statistics service (slots 2, 19, 20), a cIGZString output (slot 4).
//
// The world is the image's own globals: the record pool (0x10cca58, 401 records, their strings built here as the game's
// static initialiser builds them), the ring counter (0x10cca40), the ready byte (0xff8ba8), the trace names' vector
// (0x10d8ca0, fake entries of 0x20 bytes) and the framework cell (0x10c9378); all saved and restored. Each case is set up
// from one seed on each side: every record's words filled with random bytes and its strings given random texts.
// Compared: the call log of the fakes (with the texts and string words the service is handed), the result, every
// record (texts and the bytes past the strings, the padding the original leaves included), the counter, and the
// allocated-minus-freed block count. The texts the original compares against (the name prefix, separator and suffix,
// the track types) are read from the image at run time.
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimTrackRecords.h"

#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using nTSSG::AnimTrackRecord;
using nTSSG::AnimTrackRecords;

constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kPoolRecords = 401;
constexpr uint32_t kGameStringVTable = 0xd9b470;

// ---- the call log (a fixed buffer: the fakes must not allocate while the allocation count runs) ----
char gLog[1 << 14];
size_t gLen = 0;
bool gOverflow = false;
void Logf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(gLog + gLen, sizeof(gLog) - gLen, fmt, args);
    va_end(args);
    if (n < 0 || gLen + size_t(n) >= sizeof(gLog)) gOverflow = true;
    else gLen += size_t(n);
}
void ClearLog() { gLen = 0, gLog[0] = 0, gOverflow = false; }

const void *GameStringVTable() { return GameAddress<const void>(kGameStringVTable); }

// The text of a cRZString handed to a fake, with its vtable (the game's or not) and reference count.
void LogString(const char *label, const cRZString *s)
{
    Logf("%s[%s vt%d rc%u] ", label, s->mString.c_str(), int(vtpair::IsTable(s->mVTable, kGameStringVTable)), s->mRefCount);
}

// ---- trace-name entries: 0x20 bytes each, text through slot 5 ----
struct FakeName {
    void **vt;
    const char *text;
    int32_t index;
    uint8_t pad[0x14];
};
static_assert(sizeof(FakeName) == 0x20);
void *gNameVT[8];
const char *__fastcall NameText(FakeName *self, void *)
{
    Logf("name%d ", self->index);
    return self->text;
}
FakeName gNames[4];

// ---- the sim object and its info ----
struct FakeInfo {
    void **vt;
    const char *name;
};
void *gInfoVT[16];
const char *__fastcall InfoName(FakeInfo *self, void *)
{
    Logf("infoName ");
    return self->name;
}
FakeInfo gInfo;

struct FakeObject {
    void **vt;
    uint32_t flags;
    uint32_t idWord; // slot 47 answers the low word; the high one is garbage the caller must not read
};
void *gObjectVT[64];
uint32_t __fastcall ObjectFlags(FakeObject *self, void *)
{
    Logf("flags ");
    return self->flags;
}
uint32_t __fastcall ObjectId(FakeObject *self, void *)
{
    Logf("id ");
    return self->idWord;
}
FakeInfo *__fastcall ObjectInfo(FakeObject *, void *)
{
    Logf("info ");
    return &gInfo;
}
FakeObject gObject;

// ---- the framework and the statistics service ----
struct FakeService {
    void **vt;
    int32_t refs;
};
void *gServiceVT[24];
uint32_t __fastcall ServiceRelease(FakeService *self, void *)
{
    Logf("release ");
    return uint32_t(--self->refs);
}
void __fastcall ServiceMissing(FakeService *, void *, cRZString *name, cRZString *type)
{
    Logf("missing ");
    LogString("name", name);
    LogString("type", type);
}
void __fastcall ServicePlayed(FakeService *, void *, cRZString *name, cRZString *anim)
{
    Logf("played ");
    LogString("name", name);
    LogString("anim", anim);
}
FakeService gService;

struct FakeFramework {
    void **vt;
    FakeService *answer;
};
void *gFrameworkVT[8];
bool __fastcall FrameworkService(FakeFramework *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Logf("service %08x %08x out%d ", id, iid, out && *out == nullptr);
    if (self->answer) *out = self->answer;
    return self->answer != nullptr;
}
FakeFramework gFramework;

// ---- a cIGZString output (slot 4, FromChar(const char *)) ----
struct FakeOut {
    void **vt;
};
void *gOutVT[8];
void __fastcall OutFromChar(FakeOut *, void *, const char *text)
{
    Logf("out[%s] ", text);
}

void BuildVTables()
{
    gNameVT[5] = reinterpret_cast<void *>(&NameText);
    gInfoVT[8] = reinterpret_cast<void *>(&InfoName);
    gObjectVT[28] = reinterpret_cast<void *>(&ObjectFlags);
    gObjectVT[47] = reinterpret_cast<void *>(&ObjectId);
    gObjectVT[61] = reinterpret_cast<void *>(&ObjectInfo);
    gServiceVT[2] = reinterpret_cast<void *>(&ServiceRelease);
    gServiceVT[19] = reinterpret_cast<void *>(&ServiceMissing);
    gServiceVT[20] = reinterpret_cast<void *>(&ServicePlayed);
    gFrameworkVT[5] = reinterpret_cast<void *>(&FrameworkService);
    gOutVT[4] = reinterpret_cast<void *>(&OutFromChar);
    gInfo.vt = gInfoVT;
    gObject.vt = gObjectVT;
    gService.vt = gServiceVT;
    gFramework.vt = gFrameworkVT;
}

// ---- the texts ----
std::string Upper(std::string s)
{
    for (char &c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string Image(uint32_t rva) { return GameAddress<const char>(rva); }

struct Texts {
    std::vector<std::string> objectNames, animNames, trackTypes, traceNames, infoNames, recordTexts;
    Texts()
    {
        const std::string prefix = Image(0xdb1254), sep = Image(0xdb125c), suffix = Image(0xdb1260);
        const std::string lat = Image(0xdb1240), loc = Image(0xdb123c), dflt = Image(0xdb1244);
        objectNames = {prefix + "12345" + sep,                   // exactly the prefix's length: kept
                       prefix + "12345" + sep + "c",             // one past it: stripped
                       prefix + "12345" + sep + "chair",
                       Upper(prefix) + "00000" + Upper(sep) + "Lamp",
                       prefix + "1234" + sep + "ab",             // the separator one early
                       prefix + "123456" + sep + "ab",           // and one late
                       "chair" + suffix,
                       "a" + suffix,                             // one past the suffix's length: stripped
                       suffix,                                   // the suffix alone: kept
                       "CHAIR" + Upper(suffix),
                       prefix + "12345" + sep + suffix,          // a suffix left of the suffix's length: kept
                       prefix + "12345" + sep + "lamp_x" + suffix,
                       "my" + suffix + "x",
                       "",
                       "plain",
                       "a_long_object_name_past_the_short_buffer_length",
                       prefix,
                       prefix + "12345" + sep + "a_long_object_name_past_the_buffer" + suffix};
        animNames = {"", "a", "Abc", "Zebra", "@at", "[br", "z", "MIXEDCase", "walk_loop_long_animation_name_x",
                     "\xc4high"};
        trackTypes = {lat, Upper(lat), loc, Upper(loc), dflt, "abc", "", lat + "x", lat.substr(0, 2), "QRS"};
        traceNames = {"chair", "CHA", "", "lamp", "zzz", "rx", "a_long_object_name_past_the_short_buffer_len",
                      prefix, "C", suffix};
        infoNames = {"", "info", "a longer catalog name with %d and %s in it", "x"};
        recordTexts = {"", "", "", "old", "an old text that is longer than fifteen"};
    }
};
Texts *gTexts;

template <class T> const T &Pick(const std::vector<T> &v, std::mt19937 &rng) { return v[rng() % v.size()]; }

// ---- the globals ----
AnimTrackRecord *Pool() { return GameAddress<AnimTrackRecord>(AnimTrackRecords::kRecords); }
uint32_t *TraceVector() { return GameAddress<uint32_t>(AnimTrackRecords::kTraceNames); }

struct SavedGlobals {
    std::vector<uint8_t> pool;
    uint32_t vec[3], next, framework;
    uint8_t ready;
    SavedGlobals()
    {
        pool.assign(reinterpret_cast<uint8_t *>(Pool()), reinterpret_cast<uint8_t *>(Pool() + kPoolRecords));
        std::memcpy(vec, TraceVector(), sizeof(vec));
        next = *GameAddress<uint32_t>(AnimTrackRecords::kNext);
        framework = *GameAddress<uint32_t>(kFrameworkCell);
        ready = *GameAddress<uint8_t>(AnimTrackRecords::kReady);
    }
    ~SavedGlobals()
    {
        std::memcpy(Pool(), pool.data(), pool.size());
        std::memcpy(TraceVector(), vec, sizeof(vec));
        *GameAddress<uint32_t>(AnimTrackRecords::kNext) = next;
        *GameAddress<uint32_t>(kFrameworkCell) = framework;
        *GameAddress<uint8_t>(AnimTrackRecords::kReady) = ready;
    }
};

void BuildString(cRZString &s, const std::string &text, uint32_t refs)
{
    s.mVTable = GameStringVTable();
    ::new (&s.mString) std::string(text);
    s.mRefCount = refs;
}

// The records as the game's static initialiser leaves them (strings built), then given random contents.
void SetUpRecords(std::mt19937 &rng)
{
    for (uint32_t i = 0; i < kPoolRecords; ++i) {
        AnimTrackRecord &r = Pool()[i];
        BuildString(r.objectName, Pick(gTexts->recordTexts, rng), rng() % 3);
        BuildString(r.animName, Pick(gTexts->recordTexts, rng), rng() % 3);
        auto *rest = reinterpret_cast<uint8_t *>(&r) + 0x40;
        for (unsigned k = 0; k < 0x3c; ++k) rest[k] = uint8_t(rng());
    }
}

void TearDownRecords()
{
    for (uint32_t i = 0; i < kPoolRecords; ++i) {
        Pool()[i].objectName.mString.~basic_string();
        Pool()[i].animName.mString.~basic_string();
    }
}

void DumpRecords(std::string &out)
{
    for (uint32_t i = 0; i < kPoolRecords; ++i) {
        const AnimTrackRecord &r = Pool()[i];
        for (const cRZString *s : {&r.objectName, &r.animName}) {
            out += s->mString;
            out += char(0);
            out += char(vtpair::IsTable(s->mVTable, kGameStringVTable));
            out.append(reinterpret_cast<const char *>(&s->mRefCount), 4);
        }
        out.append(reinterpret_cast<const char *>(&r) + 0x40, 0x3c);
    }
}

// The trace names: none (a zeroed vector), an empty one, or up to four entries.
void SetUpTraceNames(std::mt19937 &rng)
{
    uint32_t *v = TraceVector();
    const unsigned shape = rng() % 6;
    if (shape == 0) {
        v[0] = v[1] = v[2] = 0;
        return;
    }
    const unsigned count = shape == 1 ? 0 : 1 + rng() % 4;
    for (unsigned i = 0; i < 4; ++i) {
        gNames[i].vt = gNameVT;
        gNames[i].index = int32_t(i);
        gNames[i].text = Pick(gTexts->traceNames, rng).c_str();
    }
    v[0] = uint32_t(reinterpret_cast<uintptr_t>(&gNames[0]));
    v[1] = uint32_t(reinterpret_cast<uintptr_t>(&gNames[count]));
    v[2] = uint32_t(reinterpret_cast<uintptr_t>(&gNames[4]));
}

// The framework: none, one that answers nothing, or one that answers the service.
void SetUpFramework(std::mt19937 &rng)
{
    const unsigned shape = rng() % 3;
    gService.refs = 3 + int32_t(rng() % 3);
    gFramework.answer = shape == 2 ? &gService : nullptr;
    *GameAddress<uint32_t>(kFrameworkCell) = shape == 0 ? 0 : uint32_t(reinterpret_cast<uintptr_t>(&gFramework));
}

template <size_t> using WordT = uint32_t;
template <size_t... I> void CallWords(void *fn, const uint32_t *w, std::index_sequence<I...>)
{
    reinterpret_cast<void(__cdecl *)(WordT<I>...)>(fn)(w[I]...);
}

uint32_t Word(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// A byte argument: 0, 1 or a high byte, with garbage above it (the callee reads the low byte only).
uint32_t ByteWord(std::mt19937 &rng)
{
    static constexpr uint8_t kBytes[] = {0, 0, 1, 1, 0x80, 0xff};
    return (rng() & 0xffffff00u) | kBytes[rng() % 6];
}

struct Outcome {
    std::string log, records;
    uint32_t next = 0;
    long long blocks = 0;
    bool overflow = false;
    bool operator==(const Outcome &o) const
    {
        return log == o.log && records == o.records && next == o.next && blocks == o.blocks && overflow == o.overflow;
    }
};

void Report(difftest::Context &ctx, const char *what, uint32_t seed, const Outcome &a, const Outcome &b)
{
    if (a.log != b.log) {
        size_t at = 0;
        while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
        ctx.Fail("%s seed %u log differs at %u: orig '%.40s' ours '%.40s'", what, seed, unsigned(at),
                 a.log.c_str() + at, b.log.c_str() + at);
    }
    if (a.records != b.records) {
        size_t at = 0;
        while (at < a.records.size() && at < b.records.size() && a.records[at] == b.records[at]) ++at;
        ctx.Fail("%s seed %u records differ at dump byte %u", what, seed, unsigned(at));
    }
    if (a.next != b.next) ctx.Fail("%s seed %u next: orig %u ours %u", what, seed, a.next, b.next);
    if (a.blocks != b.blocks) ctx.Fail("%s seed %u blocks: orig %lld ours %lld", what, seed, a.blocks, b.blocks);
    if (a.overflow || b.overflow) ctx.Fail("%s seed %u: log overflow", what, seed);
}

struct World {
    SavedGlobals saved;
    Texts texts;
    World()
    {
        gTexts = &texts;
        BuildVTables();
    }
    ~World() { gTexts = nullptr; }
};

} // namespace

DIFF_TEST(SG_AnimTrack_TraceNameMatches, 0x271b50)
{
    World world;
    auto orig = ctx.Original<bool(__cdecl *)(const char *)>(0x271b50);
    std::vector<std::string> names = world.texts.objectNames;
    for (const std::string &t : world.texts.traceNames) names.push_back("x" + Upper(t) + "y");
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            SetUpTraceNames(rng);
            const std::string &name = Pick(names, rng);
            ClearLog();
            const bool r = side == 0 ? orig(name.c_str()) : nTSSG::TraceNameMatches(name.c_str());
            Logf("= %d", int(r));
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
        }
        if (!(out[0] == out[1])) Report(ctx, "trace", seed, out[0], out[1]);
        ++ctx.cases;
    }
}

DIFF_TEST(SG_AnimTrack_CleanObjectName, 0x26fc20)
{
    World world;
    auto orig = ctx.Original<void(__cdecl *)(const char *, void *)>(0x26fc20);
    FakeOut fake{gOutVT};
    std::vector<std::string> names = world.texts.objectNames;
    for (const std::string &n : world.texts.objectNames) names.push_back(Upper(n));
    for (uint32_t seed = 1; seed <= 2000; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            const std::string &name = Pick(names, rng);
            ClearLog();
            {
                difftest::AllocationCounter count;
                if (side == 0) orig(name.c_str(), &fake);
                else nTSSG::CleanTrackObjectName(name.c_str(), reinterpret_cast<cIGZString *>(&fake));
                count.Stop();
                out[side].blocks = count.Blocks();
            }
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
        }
        if (!(out[0] == out[1])) Report(ctx, "clean", seed, out[0], out[1]);
        ++ctx.cases;
    }
}

DIFF_TEST(SG_AnimTrack_Record, 0x26cbe0)
{
    World world;
    void *orig = ctx.Original<void *>(0x26cbe0);
    void *ours = reinterpret_cast<void *>(&nTSSG::RecordAnimationTrack);
    static constexpr int32_t kNexts[] = {0, 1, 398, 399};
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            SetUpRecords(rng);
            SetUpTraceNames(rng);
            SetUpFramework(rng);
            *GameAddress<int32_t>(AnimTrackRecords::kNext) = rng() % 2 ? kNexts[rng() % 4] : int32_t(rng() % 400);
            *GameAddress<uint8_t>(AnimTrackRecords::kReady) = uint8_t(rng() % 2);
            const std::string &animName = Pick(world.texts.animNames, rng);
            const std::string &objectName = Pick(world.texts.objectNames, rng);
            const std::string &trackType = Pick(world.texts.trackTypes, rng);
            gInfo.name = Pick(world.texts.infoNames, rng).c_str();
            gObject.flags = rng() | (rng() % 2 ? 0x4000u : 0u);
            if (rng() % 3 == 0) gObject.flags &= ~0x4000u;
            gObject.idWord = rng();
            uint32_t w[30];
            for (uint32_t &x : w) x = rng();
            w[0] = Word(animName.c_str());
            w[1] = Word(objectName.c_str());
            w[3] = rng() % 4 ? Word(&gObject) : 0;
            if (rng() % 3 == 0) w[5] = 0;
            for (int b : {6, 7, 8, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 25}) w[b] = ByteWord(rng);
            w[9] = Word(trackType.c_str());
            const unsigned indexShape = rng() % 4;
            w[26] = indexShape < 2 ? (indexShape == 0 ? 0xffffffffu : (rng() | 0x80000000u))
                                   : (indexShape == 2 ? rng() % kPoolRecords : (rng() % 2 ? 0 : kPoolRecords - 1));
            ClearLog();
            {
                difftest::AllocationCounter count;
                CallWords(side == 0 ? orig : ours, w, std::make_index_sequence<30>());
                count.Stop();
                out[side].blocks = count.Blocks();
            }
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
            out[side].next = *GameAddress<uint32_t>(AnimTrackRecords::kNext);
            DumpRecords(out[side].records);
            TearDownRecords();
        }
        if (!(out[0] == out[1])) Report(ctx, "record", seed, out[0], out[1]);
        ++ctx.cases;
    }
}
