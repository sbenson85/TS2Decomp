// Differential tests for cAnimResource's persistence (lane 261120b, row AN-5b), each through the secondary's vtable copy
// at +0xc4: Read (slot 3, 0xa0f880), GetTypeInfo (slot 4, 0xa105f0), Write (slot 5, 0xa106c0), and a Read followed by a
// Write of the same object. The reader is gFakes[10] (its answers scripted below), the writer gFakes[10] too
// (tests/anim_res_writer_fx.h); cSGResource's part reaches the services of tests/anim_res_fixture.h. Fixture:
// tests/anim_res_edit_fx.h.
#include "anim_res_edit_fx.h"

namespace {

using namespace erfx;

constexpr uint32_t kListIid = 0xfb426c63, kTargetIid = 0xa9de45ae;
constexpr unsigned kReader = 10, kWriter = 10;
constexpr uint32_t kBackstop = 140; // the call that throws when nothing else stops a long loop

// ---- the reader's script ----
uint32_t gStream[64];        // GetUint32 / GetFloat32 answers in turn
unsigned gStreamAt = 0;
std::string gStrs[3];        // GetGZStr answers in turn: cSGResource's name, the name, the event text
unsigned gStrAt = 0;
uint32_t gListAnswer = 0;    // GetObjectRef(kListIid): the object (0: none)
uint32_t gTargetOrder = 0;   // GetObjectRef(kTargetIid): gT[(order + i) % 8]
unsigned gTargetReads = 0;

uint32_t ReadType(Fake *, unsigned, const uint32_t *a)
{
    auto *record = static_cast<cPersistTypeInfo *>(Ptr(a[0]));
    const unsigned call = gTypeCalls++;
    if (call == 0) {
        record->mName = (gTypeNames & 1) ? reinterpret_cast<cIGZUnknown *>(&gFakes[0]) : nullptr;
        record->mTypeId = gTypeWord4;
        record->mVersion = gVersion;
    } else {
        record->mName = (gTypeNames & 2) ? reinterpret_cast<cIGZUnknown *>(&gFakes[1]) : nullptr;
        record->mTypeId = 0;
        record->mVersion = 2;
    }
    if (record->mName) ++reinterpret_cast<Fake *>(record->mName)->refs;
    return 1;
}
uint32_t ReadString(Fake *, unsigned, const uint32_t *a)
{
    const unsigned k = gStrAt++ % 3;
    char *const text = gText + 0x80 * k;
    std::memcpy(text, gStrs[k].c_str(), gStrs[k].size() + 1);
    Slot(Ptr(a[0]), 3, P(text), uint32_t(gStrs[k].size()));
    return 1;
}
uint32_t ReadWord(Fake *, unsigned, const uint32_t *) { return gStream[gStreamAt++ % 64]; }
uint32_t ReadObject(Fake *, unsigned, const uint32_t *a)
{
    uint32_t object = 0;
    if (a[0] == kListIid) object = gListAnswer;
    else if (a[0] == kTargetIid) object = P(&gT[(gTargetOrder + gTargetReads++) % kTargets]);
    if (object) ++static_cast<Fake *>(Ptr(object))->refs;
    Put(Ptr(a[1]), object);
    return 1;
}
void SetReader()
{
    Fake &r = gFakes[kReader];
    r.Set(26, "p", 0, &ReadType);
    r.Set(22, "p", 0, &ReadString);
    r.Set(10, "", 0, &ReadWord);
    r.Set(11, "", 0, &ReadWord);
    r.table[11] = evfx::detail::gGen[11][4]; // GetFloat32: the word as a float (x87)
    r.Set(25, "dp", 0, &ReadObject);
    gStreamAt = gStrAt = gTargetReads = 0;
}

// ---- Read's drawn input ----
struct ReadInput {
    uint32_t version, typeNames, typeWord4, list, order;
    uint32_t stream[64];
    std::string strs[3];
    unsigned countAt;
};
uint32_t DrawVersion(std::mt19937 &rng)
{
    static const uint32_t kVersions[] = {0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0, 0x80000000u, 0xffffffffu, 2};
    return rng() % 8 ? kVersions[rng() % std::size(kVersions)] : rng();
}
uint32_t DrawMode(std::mt19937 &rng)
{
    static const uint32_t kModeWords[] = {0, 1, 2, 3, 10, 11, 12, 28, 29, 30, 31, 99, 100, 0x7fffffffu, 0x80000000u,
                                          0xffffffffu, 0xffffffa0u};
    const unsigned pick = rng() % 6;
    return pick == 0 ? rng() : pick == 1 ? 2 : kModeWords[rng() % std::size(kModeWords)];
}
uint32_t DrawFlagWord(std::mt19937 &rng)
{
    static const uint32_t kWords[] = {0, 1, 0x100, 0x80000000u, 0xff, 0x10000};
    return rng() % 4 ? kWords[rng() % std::size(kWords)] : rng();
}
ReadInput DrawRead(std::mt19937 &rng)
{
    ReadInput in;
    in.version = DrawVersion(rng);
    in.typeNames = rng() % 4;
    in.typeWord4 = rng() % 2 ? 0xfb00791du : rng();
    const unsigned which = rng() % 4;
    in.list = which == 0 ? 0 : which == 1 ? P(&gFakes[3]) : P(&gFakes[2]);
    in.order = rng() % kTargets;
    for (uint32_t &w : in.stream) w = blfx::EdgeBits(rng);
    in.stream[2] = DrawMode(rng);
    const unsigned floats = (in.version >= 0x1b) + (in.version >= 0x1c);
    in.stream[10 + floats] = rng();                 // +0xa8
    in.stream[11 + floats] = DrawFlagWord(rng);     // +0xac
    in.stream[12 + floats] = DrawFlagWord(rng);     // +0xad
    in.countAt = 13 + floats;
    in.stream[in.countAt] = rng() % 5 ? rng() % 7 : rng() % 2 ? 0x80000000u + rng() % 3 : rng();
    for (std::string &s : in.strs) s = DrawText(rng);
    return in;
}
void ApplyRead(const ReadInput &in)
{
    SetReader();
    gVersion = in.version, gTypeNames = in.typeNames, gTypeWord4 = in.typeWord4, gTypeCalls = 0;
    gListAnswer = in.list, gTargetOrder = in.order;
    std::memcpy(gStream, in.stream, sizeof(gStream));
    for (int i = 0; i < 3; ++i) gStrs[i] = in.strs[i];
}

// The name pool's slot 8 (GetName's text, for cSGResource's part of Write).
void SetNameText(const std::string &name)
{
    std::memcpy(gText + 0x300, name.c_str(), name.size() + 1);
    svcfx::gObjs[4].Set(8, "d", P(gText + 0x300));
}

// Write's case change: at one fake call, a new +0x38 object (or none).
unsigned gMutateAt = 0, gMutateCalls = 0;
uint32_t gMutateTo = 0;
void Change38()
{
    if (++gMutateCalls != gMutateAt) return;
    Ev(evMutate);
    Put(gRes + 0x38, gMutateTo);
}

// Write's field getters (face slots 36-42, 44-48, 53, 54): logging stand-ins answering drawn words, not the fields, in
// the event log the writer's slots log to, so a body that reads a field instead of asking, or asks out of turn, shows.
// The byte getters answer a whole drawn word (upper bytes set).
uint32_t gGetterAnswers[64];
template <unsigned N> float __fastcall GetFloatField(void *face, void *)
{
    Ev(0x7a000000u + N), Ev(Rec(P(face)));
    float f;
    std::memcpy(&f, &gGetterAnswers[N], 4);
    return f;
}
template <unsigned N> uint32_t __fastcall GetWordField(void *face, void *)
{
    Ev(0x7a000000u + N), Ev(Rec(P(face)));
    return gGetterAnswers[N];
}
void StandInGetters()
{
    gFaceVt[36] = reinterpret_cast<void *>(&GetFloatField<36>);
    gFaceVt[37] = reinterpret_cast<void *>(&GetFloatField<37>);
    gFaceVt[38] = reinterpret_cast<void *>(&GetWordField<38>);
    gFaceVt[39] = reinterpret_cast<void *>(&GetFloatField<39>);
    gFaceVt[40] = reinterpret_cast<void *>(&GetFloatField<40>);
    gFaceVt[41] = reinterpret_cast<void *>(&GetFloatField<41>);
    gFaceVt[42] = reinterpret_cast<void *>(&GetFloatField<42>);
    gFaceVt[44] = reinterpret_cast<void *>(&GetFloatField<44>);
    gFaceVt[45] = reinterpret_cast<void *>(&GetFloatField<45>);
    gFaceVt[46] = reinterpret_cast<void *>(&GetFloatField<46>);
    gFaceVt[47] = reinterpret_cast<void *>(&GetFloatField<47>);
    gFaceVt[48] = reinterpret_cast<void *>(&GetWordField<48>);
    gFaceVt[53] = reinterpret_cast<void *>(&GetWordField<53>);
    gFaceVt[54] = reinterpret_cast<void *>(&GetWordField<54>);
}

void FpFor(uint32_t seed, std::mt19937 &rng, std::optional<difftest::X87Precision> &precision,
           std::optional<Rounding> &rounding, bool &otherSse)
{
    const FpMode &mode = kModes[seed % std::size(kModes)];
    otherSse = rng() % 2;
    precision.emplace(mode.pc);
    rounding.emplace(mode.rc, otherSse ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
}

} // namespace

// ---- 0xa0f880: Read (secondary slot 3) ----
DIFF_TEST(AnimResource_Read, 0xa0f880)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdRead), Our(&EA::Read)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    static const char *const names[] = {"below 0x1a",       "0x1a to 0x1c",      "0x1d and up",        "mode 2 to 100",
                                        "mode 11-29 moved", "mode 30 up moved",  "count 0",            "targets read",
                                        "count 2^31 and up", "no list",          "list already held",  "new list",
                                        "reader throws",    "allocation fails",  "flag word upper bits", "type names",
                                        "at capacity",      "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        std::optional<difftest::X87Precision> precision;
        std::optional<Rounding> rounding;
        bool otherSse = false;
        FpFor(seed, rng, precision, rounding, otherSse);
        State s = DrawState(rng);
        if (rng() % 2) s.object38 = true;
        const ReadInput in = DrawRead(rng);
        const unsigned how = rng() % 5;
        const uint32_t throwAt = how == 0 ? 1 + (seed / 5) % 48 : 0;
        const int failAt = how == 1 ? int(1 + rng() % 6) : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            FaceTable();
            SecondaryTable();
            gSecVt[3] = const_cast<void *>(fns[side]);
            ApplyRead(in);
            gProbe[0] = gRes + 0x38, gProbe[1] = gRes + 0xb4;
            Blob &b = out[side];
            uint32_t r = 0;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt ? throwAt : kBackstop;
                gFailAt = failAt;
                r = Slot(gRes + kSec, 3, &gFakes[kReader]);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) ended = e;
            b.push_back(e ? 0 : r);
            b.push_back(gStreamAt), b.push_back(gTargetReads);
            for (unsigned i = 0; i < 4; ++i) b.push_back(uint32_t(gFakes[i].refs));
            Dump(b);
            Events(b);
            EndSide(b);
        }
        const uint32_t v = in.version, mode = in.stream[2], count = in.stream[in.countAt];
        if (ended == 0 || throwAt > 40) {
            paths.Hit(v < 0x1a ? 0 : v < 0x1d ? 1 : 2);
            if (v < 0x1a && mode == 2) paths.Hit(3);
            if (v < 0x1d && mode >= 11 && mode < 30) paths.Hit(4);
            if (v < 0x1d && mode >= 30) paths.Hit(5);
        }
        if (ended == 0) {
            if (count == 0) paths.Hit(6);
            else paths.Hit(7);
            paths.Hit(in.list == 0 ? 9 : s.object38 && in.list == P(&gFakes[3]) ? 10 : 11);
            if ((in.stream[in.countAt - 1] | in.stream[in.countAt - 2]) & ~0xffu) paths.Hit(14);
            if (in.typeNames) paths.Hit(15);
            if (s.room == 0 && s.vector && count) paths.Hit(16);
        }
        if (count >= 0x80000000u && !throwAt && !failAt) paths.Hit(8);
        if (ended == 1 && throwAt) paths.Hit(12);
        if (ended == 2) paths.Hit(13);
        if (otherSse) paths.Hit(17);
        if (!svcfx::Same(ctx, out[0], out[1], "read", seed)) return;
    }
    paths.Check(ctx, "read");
}

// Fresh blocks filled with a drawn byte (the fixture's NewStub zeroes them), so a word or byte of the type record's
// string that the body leaves unwritten shows; the slack after the block stays zero.
uint8_t gPatternByte = 0;
void *__cdecl PatternNew(size_t n)
{
    void *const p = arfx::NewStub(n);
    if (p && evfx::Armed()) std::memset(p, gPatternByte, n);
    return p;
}

// ---- 0xa105f0: GetTypeInfo (secondary slot 4) ----
DIFF_TEST(AnimResource_GetTypeInfo, 0xa105f0)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdTypeInfo), Our(&EA::GetTypeInfo)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    shape::CodePatch patternImage{0x824632u, reinterpret_cast<const void *>(&PatternNew)};
    shape::CodePatch patternOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                                 reinterpret_cast<const void *>(&PatternNew)};
    static const char *const names[] = {"made", "allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const bool fail = seed % 3 == 0;
        gPatternByte = uint8_t(1 + rng() % 255);
        uint32_t sentinel[3];
        for (uint32_t &w : sentinel) w = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            SecondaryTable();
            gSecVt[4] = const_cast<void *>(fns[side]);
            gSlack = 4;
            std::memcpy(gArea + 0x100, sentinel, sizeof(sentinel));
            Blob &b = out[side];
            uint32_t r = 0;
            const int e = Ended(b, [&] {
                gFailAt = fail ? 1 : 0;
                r = Slot(gRes + kSec, 4, gArea + 0x100);
            });
            b.push_back(e ? 0 : Rec(r));
            const uint32_t name = Word(gArea + 0x100);
            b.push_back(Rec(name)), b.push_back(Word(gArea + 0x104)), b.push_back(Word(gArea + 0x108));
            if (!e && name) {
                const uint8_t *const string = static_cast<const uint8_t *>(Ptr(name));
                DumpString(b, string);
                for (uint32_t off = 4; off < 0x14; off += 4) b.push_back(Word(string + off)); // the whole small buffer
                b.push_back(Word(string + 0x20)); // the slack after the block (zero)
            }
            Dump(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}

// ---- 0xa106c0: Write (secondary slot 5), the targets through the stand-ins (slots 51 and 20) ----
DIFF_TEST(AnimResource_Write, 0xa106c0)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdWrite), Our(&EA::Write)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    static const char *const names[] = {"no targets",        "targets",          "count 2^31 and up", "count drops",
                                        "count grows",       "null target",      "+0x38 object",      "no +0x38 object",
                                        "+0x38 changed",     "writer throws",    "allocation fails",  "MXCSR differs",
                                        "long name",         "label allocates"};
    Paths<std::size(names)> paths{names};
    svcfx::gEv.reserve(1 << 17); // a long list logs some 20,000 words, all while the allocators are armed
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        std::optional<difftest::X87Precision> precision;
        std::optional<Rounding> rounding;
        bool otherSse = false;
        FpFor(seed, rng, precision, rounding, otherSse);
        const State s = DrawState(rng);
        uint32_t counts[64];
        const unsigned shape = rng() % 6;
        for (unsigned i = 0; i < 64; ++i)
            counts[i] = shape == 0 ? 0
                        : shape == 1 ? 3
                        : shape == 2 ? (i == 1 ? 0x80000000u + rng() % 3 : rng() % 4)
                        : shape == 3 ? (i < 2 ? 4 : 1)
                        : shape == 4 ? (i < 2 ? 1 : 3 + (i > 5 ? 0 : 1))
                                     : rng() % 6;
        // A long list (120 cases): from index 1000 on the unused label "AnimTarget(%d)" is longer than the string's
        // small buffer, so it allocates (and is freed) once per target.
        const bool longList = seed % 25 == 7;
        if (longList)
            for (uint32_t &c : counts) c = 1000 + rng() % 8;
        const bool getNull = rng() % 4 == 0;
        uint32_t answers[32];
        wrfx::DrawAnswers(rng, answers);
        const uint32_t slot15 = rng() % 3 == 0 ? 0 : rng() % 2 ? P(&gT[2]) : Drawn(rng());
        const bool mutate = rng() % 4 == 0;
        const unsigned mutateAt = 1 + rng() % 30;
        const uint32_t mutateTo = rng() % 2 ? 0 : P(&gFakes[2]);
        const unsigned how = rng() % 5;
        uint32_t throwAt = how == 0 ? 1 + (seed / 5) % 48 : 0;
        // The writer's second call is cSGResource's WriteTypeInfo: our cSGResource::WriteResource releases its record's
        // name on that unwind as the image's 0xa3ced0 does (fixed by lane 261120c), so that case is compared too.
        const int failAt = how == 1 ? int(1 + rng() % 3) : 0;
        const std::string name = DrawText(rng);
        uint32_t getters[64];
        for (uint32_t &g : getters) g = rng() % 2 ? blfx::EdgeBits(rng) : rng();
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            FaceTable();
            StandInTargets();
            StandInGetters();
            std::memcpy(gGetterAnswers, getters, sizeof(getters));
            std::memcpy(gCounts, counts, sizeof(counts));
            gGetNull = getNull;
            SecondaryTable();
            gSecVt[5] = const_cast<void *>(fns[side]);
            wrfx::SetWriter(gFakes[kWriter], answers);
            gFakes[3].Set(15, "", slot15);
            gFakes[2].Set(15, "", P(&gT[6]));
            SetNameText(name);
            gMutateAt = mutate ? mutateAt : 0, gMutateCalls = 0, gMutateTo = mutateTo;
            gMutate = &Change38;
            gProbe[0] = gRes + 0x38;
            Blob &b = out[side];
            uint32_t r = 0;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt ? throwAt : longList ? 10000 : kBackstop;
                gFailAt = failAt;
                r = Slot(gRes + kSec, 5, &gFakes[kWriter]);
            });
            gProbe[0] = nullptr, gMutate = nullptr;
            if (!side) ended = e;
            b.push_back(e ? 0 : r);
            b.push_back(gCountCalls), b.push_back(gGets);
            Dump(b);
            Events(b);
            EndSide(b);
        }
        if (ended == 0) {
            paths.Hit(counts[1] == 0 ? 0 : 1);
            if (counts[1] >= 0x80000000u) paths.Hit(2);
            if (counts[1] && counts[2] < counts[1]) paths.Hit(3);
            if (counts[1] && counts[2] > counts[1]) paths.Hit(4);
            if (getNull && counts[1] > 1) paths.Hit(5);
            paths.Hit(s.object38 ? 6 : 7);
            if (mutate && mutateAt < 20) paths.Hit(8);
            if (name.size() > 15) paths.Hit(12);
            if (longList) paths.Hit(13);
        }
        if (ended == 1 && throwAt) paths.Hit(9);
        if (ended == 2) paths.Hit(10);
        if (otherSse) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "write", seed)) return;
    }
    paths.Check(ctx, "write");
}

// ---- Read then Write of the same object, each side its own bodies; the targets through the image's slots ----
DIFF_TEST(AnimResource_ReadThenWrite, 0xa106c0)
{
    const void *const reads[2] = {ctx.Original<const void *>(kEdRead), Our(&EA::Read)};
    const void *const writes[2] = {ctx.Original<const void *>(kEdWrite), Our(&EA::Write)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    static const char *const names[] = {"no targets", "targets", "old version", "current version", "list held"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        std::optional<difftest::X87Precision> precision;
        std::optional<Rounding> rounding;
        bool otherSse = false;
        FpFor(seed, rng, precision, rounding, otherSse);
        State s = DrawState(rng);
        if (s.targets > 6) s.targets = 6;
        ReadInput in = DrawRead(rng);
        if (in.stream[in.countAt] > 6) in.stream[in.countAt] = rng() % 7;
        if (seed % 8 == 0) s.targets = 0, in.stream[in.countAt] = 0;
        uint32_t answers[32];
        wrfx::DrawAnswers(rng, answers);
        const std::string name = DrawText(rng);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            FaceTable();
            SecondaryTable();
            gSecVt[3] = const_cast<void *>(reads[side]);
            gSecVt[5] = const_cast<void *>(writes[side]);
            ApplyRead(in);
            SetNameText(name);
            gFakes[2].Set(15, "", P(&gT[6]));
            gFakes[3].Set(15, "", P(&gT[1]));
            Blob &b = out[side];
            uint32_t r[2] = {0, 0};
            Blob mid; // what Read left, in room made before the allocators are armed
            mid.reserve(1024);
            Ended(b, [&] {
                gThrowAt = kBackstop;
                r[0] = Slot(gRes + kSec, 3, &gFakes[kReader]);
                Dump(mid); // no allocation: the strings' own slots
                wrfx::SetWriter(gFakes[kWriter], answers);
                gCalls = 0;
                r[1] = Slot(gRes + kSec, 5, &gFakes[kWriter]);
            });
            b.insert(b.end(), mid.begin(), mid.end());
            b.push_back(r[0]), b.push_back(r[1]);
            Dump(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(s.targets + in.stream[in.countAt] == 0 ? 0 : 1);
        paths.Hit(in.version < 0x1d ? 2 : 3);
        if (in.list) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "read then write", seed)) return;
    }
    paths.Check(ctx, "read then write");
}

// ---- Read then Write through the object's own tables (lane 261122q, the class as real C++ inheritance) ----
// Each side builds the object with its own constructor (the image's 0xa0ee00; ours through the /alternatename alias),
// so the virtual base's slots 3 and 5, the face slots the bodies call and cSGResource's slots are each side's own
// tables' (the image's, or our compiler's with its vtordisp thunks). The slots return nothing (the interface declares
// them void): their eax is not compared here (AnimResource_ReadThenWrite compares the bodies' eax).
DIFF_TEST(AnimResource_ReadThenWriteOwnTables, 0xa0f880)
{
    const CtorFn ctors[2] = {ctx.Original<CtorFn>(kEdCtor), reinterpret_cast<CtorFn>(OurEdCtor())};
    arfx::Scope scope;
    static const char *const names[] = {"no targets", "targets", "old version", "current version", "list held"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed + 91000);
        std::optional<difftest::X87Precision> precision;
        std::optional<Rounding> rounding;
        bool otherSse = false;
        FpFor(seed, rng, precision, rounding, otherSse);
        State s = DrawState(rng);
        if (s.targets > 6) s.targets = 6;
        ReadInput in = DrawRead(rng);
        if (in.stream[in.countAt] > 6) in.stream[in.countAt] = rng() % 7;
        if (seed % 8 == 0) s.targets = 0, in.stream[in.countAt] = 0;
        uint32_t answers[32];
        wrfx::DrawAnswers(rng, answers);
        const std::string name = DrawText(rng);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(ctors[side], s, fill);
            ApplyRead(in);
            SetNameText(name);
            gFakes[2].Set(15, "", P(&gT[6]));
            gFakes[3].Set(15, "", P(&gT[1]));
            Blob &b = out[side];
            Blob mid; // what Read left, in room made before the allocators are armed
            mid.reserve(1024);
            Ended(b, [&] {
                gThrowAt = kBackstop;
                using SlotFn = void(__fastcall *)(void *, void *, void *);
                uint8_t *const vbase = gRes + kSec;
                reinterpret_cast<SlotFn>(vtfaces::SlotOf(vbase, 3))(vbase, nullptr, &gFakes[kReader]);
                Dump(mid); // no allocation: the strings' own slots
                wrfx::SetWriter(gFakes[kWriter], answers);
                gCalls = 0;
                reinterpret_cast<SlotFn>(vtfaces::SlotOf(vbase, 5))(vbase, nullptr, &gFakes[kWriter]);
            });
            b.insert(b.end(), mid.begin(), mid.end());
            Dump(b);
            EdEvents(b);
            EndSide(b);
        }
        paths.Hit(s.targets + in.stream[in.countAt] == 0 ? 0 : 1);
        paths.Hit(in.version < 0x1d ? 2 : 3);
        if (in.list) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "read then write, own tables", seed)) return;
    }
    paths.Check(ctx, "read then write, own tables");
}

// The status entries this test covers that the code above names only by slot (lane 261124q; guard.py looks for
// each RVA): the face bodies, their vtordisp thunks and the virtual base's thunks, called through our tables:
// 0xa0f870 0xa106b4
