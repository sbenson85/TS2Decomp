// Differential tests for cAnimResourceConst's binary Write (lane 261120e, rows AN-5e/f): 0xa178a0, the secondary's slot 5
// (this = the object + 0x58; the image's vtordisp thunk 0xa17890 in front), and WriteNamedBytes 0xa17880 inside it.
// Fixture: tests/anim_res_write_fx.h (the arena, the recording writer, the counted objects' type records, the changes).
//   Each case builds a key image (arfx::Build, layouts 6-8: Write assumes the 0x18-byte elements), loads it with our
//   verified ReadImage on both sides, changes it (long names and texts, special floats), and writes it through a copy of
//   the secondary's vtable (the body; the thunk in its own test) to a writer that logs every call's arguments in order,
//   answers the label query (labelled or not, an answer held or not), may throw at any call, and changes what Write
//   re-reads after its calls (counts lowered, pointers moved one entry on, data and names changed, the header moved).
//   The object's words, the header's bytes, the allocations (the arena's log: every block made and deleted), the fakes'
//   counts and the result are compared; the read-back test loads what the original and ours wrote back with ReadImage.
// Narrowed (lane 261208k): the counted objects' GetTypeInfo always answers its hidden return buffer. It used to answer
// a "decoy" record in some cases, but GetTypeInfo returns the record by value (cIIKStrategy::GetTypeInfo, called as a
// method): no body of such a method can return another pointer, so reading a decoy is not a reachable state.
#include "anim_res_write_fx.h"

namespace {

using namespace awfx;

constexpr uint32_t kWrite = 0xa178a0, kThunk = 0xa17890;

// ---- the cases ----
struct Case {
    Shape shape;
    uint32_t version = 6;
    std::vector<uint8_t> source;
    uint32_t slack = 0;
    unsigned layout = 0;
    std::string name;
    uint32_t answers[32] = {};
    unsigned qi = 0; // 0 unlabelled, 1 labelled with the answer held, 2 held but answered false, 3 labelled, none held
    uint32_t qiWord = 0, releaseWord = 0;
    unsigned longWhat = 0, longLength = 0, longPick = 0;
    bool floatsHeader = false, floatsKeys = false;
    uint32_t floatSeed = 0;
    uint32_t typeNameBits = 0, countedSeed = 0;
    unsigned mutFirst = 0, mutEvery = 1, mutKinds = 0;
    uint32_t mutSeed = 0;
    bool probe = false;
    uint32_t throwAt = 0;
    int failAt = 0;
    unsigned toggle = 0; // a re-read toggle (fixture's Toggle), instead of mutKinds
    uint32_t toggleSeed = 0;
};
bool gToggled = false; // the toggle found something to change (side 0)

const char *const kNames[] = {"", "a", "anim", "longkeylongkey16", "a rather longer resource name here", "\xe9t\xe9"};
constexpr uint32_t kBigCounts[] = {0x7fff, 0x8000, 0xffff};
constexpr unsigned kElementLengths[] = {0, 1, 15, 16, 0x7fff, 0x8000, 0xffff, 0x10000};

void DrawQuery(std::mt19937 &rng, Case &c, bool big)
{
    c.qi = big ? 0 : rng() % 4;
    const uint32_t high = rng() & 0xffffff00u;
    c.qiWord = c.qi == 1 || c.qi == 3 ? high | (1 + rng() % 0xff) : rng() % 2 ? high : 0;
    c.releaseWord = rng() % 2 ? rng() : rng() % 4;
}

// A case of layout 6-8; false when the walk says ReadImage would leave the block's reach.
bool DrawCase(std::mt19937 &rng, Case &c, Big big = Big::none, uint32_t bigCount = 0)
{
    c.shape.vb = 6 + rng() % 3;
    c.shape.big = big;
    c.shape.longText = big == Big::none && rng() % 10 == 0;
    c.version = c.shape.vb;
    gBigCount = bigCount;
    c.source = Build(rng, c.shape);
    gBigCount = 0;
    Walk walk;
    const uint32_t size = uint32_t(c.source.size());
    if (!WalkImage(BlockBytes(c.source, size), c.version, walk) || !walk.ok) return false;
    // Write reads count * (2..10) bytes from each component's keys, whatever the type's own key size (none for some):
    // zero slack covers the farthest.
    const uint32_t over = big == Big::keys ? 10 * bigCount + 0x40 : 0x400;
    c.slack = uint32_t((std::max)(int64_t(0), int64_t(walk.reach) - int64_t(size))) + over + rng() % 8;
    c.layout = rng();
    c.name = kNames[rng() % std::size(kNames)];
    wrfx::DrawAnswers(rng, c.answers);
    DrawQuery(rng, c, big != Big::none);
    if (big == Big::none && rng() % 5 == 0) {
        c.longWhat = 1 + rng() % 3;
        c.longLength = c.longWhat == 2 ? kElementLengths[rng() % std::size(kElementLengths)] : kBigCounts[rng() % 3];
        c.longPick = rng();
    }
    c.floatsHeader = rng() % 4 == 0, c.floatsKeys = rng() % 4 == 0, c.floatSeed = rng();
    c.typeNameBits = rng() % 3 ? rng() : 0, c.countedSeed = rng();
    if (big == Big::none && rng() % 2 == 0) {
        c.mutKinds = rng() % 2 ? (1u << kMutKinds) - 1 : 1u << rng() % kMutKinds;
        c.mutFirst = 1 + rng() % 60, c.mutEvery = rng() % 3 ? 1 + rng() % 40 : 1000000, c.mutSeed = rng();
    }
    c.probe = big == Big::none && rng() % 4 == 0;
    return true;
}

// ---- what a case holds (side 0, before the call) ----
struct Look {
    unsigned records = 0, events = 0, elements = 0, chains = 0, targets = 0;
    bool comps[8] = {};
    bool keys[3][3] = {}; // per format: a component with 0, 1, many keys
    bool wide[3] = {}, format3 = false;
    bool keyType[8] = {}; // desc bits 18-20 of components with keys
    bool nameEmpty = false, nameShort = false, nameLong = false, pad = false, version7 = false;
};
Look Survey()
{
    Look l;
    const uint8_t *const h = Header();
    l.records = RecordCount(), l.events = U16(h + 4), l.version7 = h[7] == 7;
    l.pad = ((h[0xb] - 2 + h[6]) & 3) != 0;
    auto name = [&](size_t n) { (n == 0 ? l.nameEmpty : n < 16 ? l.nameShort : l.nameLong) = true; };
    uint32_t recordSum = 0, elementSum = 0;
    for (unsigned r = 0; r < l.records; ++r) {
        const uint8_t *const record = RecordAt(r);
        name(U16(record + 0xe)), recordSum += U16(record + 0xe) + 1;
        l.chains += record[0xc];
        for (unsigned c = 0; c < record[0xc]; ++c) l.targets += U16(ChainAt(r, c) + 0xa);
        for (unsigned e = 0; e < U16(record + 0xa); ++e) {
            ++l.elements;
            const uint8_t *const element = ElementAt(r, e);
            const size_t length = std::strlen(static_cast<const char *>(Ptr(Word(element + 0xc))));
            name(length), elementSum += uint32_t(length) + 1;
            const unsigned n = ComponentCount(element);
            l.comps[n] = true;
            for (unsigned k = 0; k < n; ++k) {
                const uint32_t desc = Word(ComponentAt(element, k)), format = (desc >> 16) & 3, count = desc & 0xffff;
                if (format == 3) {
                    l.format3 = true;
                    continue;
                }
                l.keys[format][(std::min)(count, 2u)] = true;
                if (!count) continue;
                if ((desc & 0x1c0000) == 0x100000) l.wide[format] = true;
                l.keyType[(desc >> 18) & 7] = true;
            }
        }
    }
    if (recordSum % 4 || elementSum % 4) l.pad = true;
    return l;
}

// ---- a side ----
void ScrubStack()
{
    // the original's decoded-float locals start as whatever the stack held (the ORIGINAL-BUG in WriteKeys): zero
    volatile uint8_t pad[0x4000];
    for (size_t i = 0; i < sizeof(pad); ++i) pad[i] = 0;
}
using ScrubFn = void (*)();
ScrubFn volatile gScrub = &ScrubStack; // called through a pointer: never inlined into the call's frame

// The object laid by the image's constructor and loaded by our ReadImage from `source`, into `obj`.
void LayObject(uint8_t *obj, const CtorFn imageCtor, const ReadFn read, const std::vector<uint8_t> &source,
               uint32_t version, uint32_t slack, std::mt19937 &fill)
{
    for (uint32_t off = 0; off < Obj::kSize; off += 4) Put(obj + off, Drawn(fill()));
    imageCtor(obj, nullptr, 1);
    for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(obj + off, Drawn(fill()));
    Put(obj + 4, fill() % 8);
    for (uint32_t &a : gDirectorAnswers) a = P(gCounted[fill() % 4]);
    gDirectorCalls = 0, gTypeCalls = 0;
    gSource = source, gSize = uint32_t(source.size()), gVersion = version, gTypeWord4 = Drawn(fill());
    gTypeNames = 0, gSegmentAnswer = 0, gSlack = slack;
    gLaidOn = true;
    Building([&] { read(obj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]); });
    gLaidOn = false;
}

void SetNameText(const std::string &name)
{
    std::memcpy(gText + 0x300, name.c_str(), name.size() + 1);
    svcfx::gObjs[4].Set(8, "d", P(gText + 0x300));
}

struct Sides {
    void *slot5[2];
    CtorFn imageCtor;
    ReadFn read; // ours (verified), both sides
};

// Lays the case on this side and points the secondary's slot 5 at `fn`; false (and the test failed) when the load did
// not lay a header.
bool LaySide(difftest::Context &ctx, const Case &c, const Sides &s, void *fn)
{
    Start(), SetServices();
    LayLong(), ArenaReset();
    gName = c.name;
    std::mt19937 fill(c.layout);
    LayObject(gObj, s.imageCtor, s.read, c.source, c.version, c.slack, fill);
    if (!Header()) {
        ctx.Fail("the load laid no header (layout %u)", c.shape.vb);
        return false;
    }
    if (c.longWhat) PlaceLong(c.longWhat, c.longLength, c.longPick);
    std::mt19937 floats(c.floatSeed);
    PlaceFloats(floats, c.floatsHeader, c.floatsKeys);
    std::mt19937 counted(c.countedSeed);
    SetCounted(counted);
    gTypeNameBits = c.typeNameBits;
    SetNameText(c.name);
    wrfx::SetWriter(gFakes[kWriter], c.answers);
    SetWriter(c.answers);
    gQiHold = c.qi == 1 || c.qi == 2, gQiAnswer = c.qiWord, gReleaseWord = c.releaseWord;
    void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + Obj::kSecondaryOffset)));
    for (unsigned i = 0; i < 25; ++i) gVt[1][i] = vt[i];
    gVt[1][5] = fn;
    PutP(gObj + Obj::kSecondaryOffset, gVt[1]);
    return true;
}

// The call, an access violation caught: with the records moved one on mid-pass, the element loop keeps its running
// index but re-reads the next record's element list, so it can read past that list's end and follow a word there as a
// name (the original's own behaviour; both sides must fault at the same call, or read the same bytes: the word can
// point into the fixture's own buffers, which start each side cleared, ArenaReset). No C++ objects here.
bool gFaulted = false;
uint32_t GuardedWrite(void *self, void *writer)
{
    __try {
        return Slot(self, 5, writer);
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                  : EXCEPTION_CONTINUE_SEARCH) {
        gFaulted = true;
        return 0;
    }
}

// The call and what it left. Returns how it ended.
int CallSide(Blob &b, const Case &c)
{
    gMut.seed(c.mutSeed);
    gMutCalls = 0, gMutFirst = c.mutFirst, gMutEvery = c.mutEvery, gMutKinds = c.mutKinds;
    std::memset(gMutDone, 0, sizeof(gMutDone));
    gMutate = c.mutKinds ? &Mutate : nullptr;
    if (c.toggle) gToggled = ToggleStart(c.toggle, c.toggleSeed), gMutate = &Toggle;
    if (c.probe) gProbe[0] = gObj + 0x44, gProbe[1] = Header();
    const uint8_t *const block = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x50)));
    const size_t blockLength = c.source.size() + c.slack;
    svcfx::gEv.clear();
    gCalls = 0, gThrowAt = c.throwAt, gArenaFailAt = c.failAt;
    uint32_t r = 0;
    gFaulted = false;
    int how = Run(b, [&] {
        gScrub();
        r = GuardedWrite(gObj + Obj::kSecondaryOffset, &gFakes[kWriter]);
    });
    if (gFaulted) how = 3;
    gMutate = nullptr, gProbe[0] = gProbe[1] = nullptr, gThrowAt = 0;
    b.push_back(uint32_t(how));
    b.push_back(how ? 0 : r);
    b.push_back(uint32_t(gCaptureLength)), b.push_back(gImageSizeWord), b.push_back(gCaptureOverflow);
    const uint8_t *const h = Header();
    b.push_back(Rec(P(h)));
    for (uint32_t off = 0; off < 0x40; off += 4)
        b.push_back(off == 0x14 || off == 0x18 ? BlockRec(Word(h + off), block, blockLength) : Word(h + off));
    DumpObject(b, gObj, false, block, blockLength);
    DumpCounts(b);
    b.push_back(uint32_t(gFakes[kAnswer].refs)), b.push_back(uint32_t(gFakes[kTypeName].refs));
    for (unsigned i = 0; i < 4; ++i) b.push_back(uint32_t(gFakes[kFirstCountedFake + i].refs));
    b.push_back(gTypeInfoCalls);
    return how;
}

// Both sides of a case; false when they differ (the test failed). `look` and `done` from side 0.
struct Ran {
    int how = 0;
    unsigned calls = 0;
    int news = 0;
    unsigned mutDone[kMutKinds] = {};
    Look look;
};
bool RunCase(difftest::Context &ctx, const Case &c, const Sides &s, uint32_t seed, const char *what, Ran &ran,
             void (*after)(Blob &, int side, int how) = nullptr)
{
    Blob out[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        if (!LaySide(ctx, c, s, s.slot5[side])) return false;
        ctx.Mark(side ? "ours survey" : "original survey");
        if (!side) ran.look = Survey();
        Blob &b = out[side];
        ctx.Mark(side ? "ours call" : "original call");
        const int how = CallSide(b, c);
        ctx.Mark(side ? "ours dump" : "original dump");
        if (!side) {
            ran.how = how, ran.calls = gCalls, ran.news = gArenaNews;
            std::memcpy(ran.mutDone, gMutDone, sizeof(gMutDone));
        }
        if (after) after(b, side, how);
        Events(b);
        EndSide(b);
    }
    return svcfx::Same(ctx, out[0], out[1], what, seed);
}

// ---- the paths of the main test ----
enum PathId : unsigned {
    pRec0, pRec1, pRecMany, pEv0, pEv1, pEvMany, pEl0, pEl1, pElMany, pCh0, pCh1, pChMany, pTg0, pTg1, pTgMany,
    pF0K0, pF0K1, pF0KMany, pF1K0, pF1K1, pF1KMany, pF2K0, pF2K1, pF2KMany, pWide0, pWide1, pWide2, pFormat3,
    pComp0, pComp1, pComp2, pComp3, pComp4, pComp5, pComp6, pComp7,
    pLabel0, pLabel1, pLabel3, pLabel4, pLabelUnknown,
    pNameEmpty, pNameShort, pNameLong, pPad, pLayout6, pLayout7, pLayout8, pVersion7, pVersionOther,
    pUnlabelled, pHeld, pHeldFalse, pNoHold, pThrows, pFails, pProbe, pFloats, pPrec24, pPrec53,
    pCountedNamed, pCountedNull, pLongRecord, pLongElement, pLongEvent, pMut0,
    pCount = pMut0 + kMutKinds
};
const char *const kPathNames[] = {
    "no records",      "1 record",        "records",          "no event keys",    "1 event key",
    "event keys",      "no elements",     "1 element",        "elements",         "no chains",
    "1 chain",         "chains",          "no targets",       "1 target",         "targets",
    "format 0, 0 keys", "format 0, 1 key", "format 0, keys",  "format 1, 0 keys", "format 1, 1 key",
    "format 1, keys",  "format 2, 0 keys", "format 2, 1 key", "format 2, keys",   "format 0 wide",
    "format 1 wide",   "format 2 wide",   "format 3",         "0 components",     "1 component",
    "2 components",    "3 components",    "4 components",     "5 components",     "6 components",
    "7 components",    "labelled type 0", "labelled type 1",  "labelled type 3",  "labelled type 4",
    "labelled unknown type", "a name empty", "a name short",  "a name 16 up",     "a pad",
    "layout 6",        "layout 7",        "layout 8",         "version byte 7",   "version byte other",
    "unlabelled",      "labelled, held",  "held, answered false", "labelled, none held", "writer throws",
    "allocation fails", "probe",          "special floats",   "precision 24",     "precision 53",
    "counted name",  "counted no name",  "long record name", "long element name",
    "long event text", "mutate header",   "mutate channel count", "mutate event count", "mutate records moved",
    "mutate events moved", "mutate record", "mutate element count", "mutate chain count", "mutate elements moved",
    "mutate element",  "mutate components", "mutate keys",    "mutate chain",     "mutate chain object",
    "mutate target",   "mutate event key", "mutate header names", "mutate header moved"};
static_assert(std::size(kPathNames) == pCount);

void HitLook(Paths<pCount> &paths, const Case &c, const Ran &ran, bool clean)
{
    const Look &l = ran.look;
    auto three = [&](unsigned n, unsigned p0) { paths.Hit(p0 + (std::min)(n, 2u)); };
    if (clean) {
        three(l.records, pRec0), three(l.events, pEv0), three(l.elements, pEl0), three(l.chains, pCh0);
        three(l.targets, pTg0);
        for (unsigned f = 0; f < 3; ++f)
            for (unsigned n = 0; n < 3; ++n)
                if (l.keys[f][n]) paths.Hit(pF0K0 + 3 * f + n);
        for (unsigned f = 0; f < 3; ++f)
            if (l.wide[f]) paths.Hit(pWide0 + f);
        if (l.format3) paths.Hit(pFormat3);
        for (unsigned n = 0; n < 8; ++n)
            if (l.comps[n]) paths.Hit(pComp0 + n);
        if (c.qi == 1 || c.qi == 3) {
            static const unsigned kTypePath[8] = {pLabel0, pLabel1, pLabelUnknown, pLabel3,
                                                  pLabel4, pLabelUnknown, pLabelUnknown, pLabelUnknown};
            for (unsigned t = 0; t < 8; ++t)
                if (l.keyType[t]) paths.Hit(kTypePath[t]);
        }
        if (l.nameEmpty) paths.Hit(pNameEmpty);
        if (l.nameShort) paths.Hit(pNameShort);
        if (l.nameLong) paths.Hit(pNameLong);
        if (l.pad) paths.Hit(pPad);
        paths.Hit(pLayout6 + c.shape.vb - 6);
        paths.Hit(l.version7 ? pVersion7 : pVersionOther);
        paths.Hit(pUnlabelled + c.qi);
        if (c.floatsHeader || c.floatsKeys) paths.Hit(pFloats);
        if (l.chains) paths.Hit(c.typeNameBits ? pCountedNamed : pCountedNull);
        if (c.longWhat) paths.Hit(pLongRecord + c.longWhat - 1);
    }
    if (ran.how == 1) paths.Hit(pThrows);
    if (ran.how == 2) paths.Hit(pFails);
    if (c.probe) paths.Hit(pProbe);
    for (unsigned k = 0; k < kMutKinds; ++k)
        if (ran.mutDone[k]) paths.Hit(pMut0 + k);
}

Sides MakeSides(difftest::Context &ctx)
{
    Sides s;
    s.slot5[0] = ctx.Original<void *>(kWrite);
    s.slot5[1] = reinterpret_cast<void *>(anfx::Addr(&RA::Write));
    s.imageCtor = ctx.Original<CtorFn>(kCtor);
    s.read = reinterpret_cast<ReadFn>(anfx::Addr(&RA::Read));
    return s;
}

// Gives the event log's reservation back when a test ends (declared before arfx::Scope, so it runs after the scope's
// new/delete patches are removed): kept in the static, WriteBig's 64 MB stayed reserved for the rest of the run.
struct ReleaseEvents {
    ~ReleaseEvents() { decltype(svcfx::gEv)().swap(svcfx::gEv); }
};

} // namespace

// ---- 0xa178a0 through the secondary's vtable copy (the body), every precision and rounding ----
DIFF_TEST(AnimResourceConst_Write, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    Paths<pCount> paths{kPathNames};
    svcfx::gEv.reserve(1 << 22);
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc);
        for (uint32_t seed = 0; seed < 360; ++seed) {
            const uint32_t id = seed * 8 + uint32_t(&mode - kModes);
            std::mt19937 rng(id);
            Case c;
            if (!DrawCase(rng, c)) continue;
            if (rng() % 8 == 0) c.throwAt = 1 + rng() % 400;
            if (c.qi && rng() % 10 == 0) c.failAt = 1 + int(rng() % 30);
            Ran ran;
            if (!RunCase(ctx, c, s, id, "write", ran)) return;
            HitLook(paths, c, ran, ran.how == 0 && !c.mutKinds);
            paths.Hit(mode.pc == difftest::X87Pc::Bits24 ? pPrec24 : pPrec53);
        }
    }
    paths.Check(ctx, "write");
}

// ---- the 16-bit counts at 0x7fff, 0x8000 and 0xffff: records, event keys, elements, keys, targets ----
DIFF_TEST(AnimResourceConst_WriteBig, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"0x7fff", "0x8000", "0xffff", "records", "event keys", "elements", "keys",
                                        "targets"};
    Paths<std::size(names)> paths{names};
    static const Big kKinds[] = {Big::records, Big::events, Big::elements, Big::keys, Big::targets};
    svcfx::gEv.reserve(1 << 24);
    for (uint32_t seed = 0; seed < 150; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = seed % 3, kind = (seed / 3) % 5;
        Case c;
        if (!DrawCase(rng, c, kKinds[kind], kBigCounts[count])) continue;
        Ran ran;
        if (!RunCase(ctx, c, s, seed, "write big", ran)) return;
        if (ran.how) continue;
        paths.Hit(count);
        paths.Hit(3 + kind);
    }
    paths.Check(ctx, "write big", 30);
}

// ---- through the image's vtordisp thunk 0xa17890 on both sides (ours patched in at 0xa178a0) ----
DIFF_TEST(AnimResourceConst_WriteThunk, 0xa178a0)
{
    Sides s = MakeSides(ctx);
    void *const ours = s.slot5[1];
    s.slot5[0] = s.slot5[1] = ctx.Original<void *>(kThunk);
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"returned", "labelled", "chains", "event keys"};
    Paths<std::size(names)> paths{names};
    svcfx::gEv.reserve(1 << 22);
    for (uint32_t seed = 0; seed < 240; ++seed) {
        std::mt19937 rng(seed + 0x7400);
        Case c;
        if (!DrawCase(rng, c)) continue;
        Blob out[2];
        Ran ran;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::optional<shape::CodePatch> patch;
            if (side) patch.emplace(kWrite, ours);
            if (!LaySide(ctx, c, s, s.slot5[side])) return;
            if (!side) ran.look = Survey();
            Blob &b = out[side];
            const int how = CallSide(b, c);
            if (!side) ran.how = how;
            Events(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "write thunk", seed)) return;
        if (ran.how) continue;
        paths.Hit(0);
        if (c.qi == 1 || c.qi == 3) paths.Hit(1);
        if (ran.look.chains) paths.Hit(2);
        if (ran.look.events) paths.Hit(3);
    }
    paths.Check(ctx, "write thunk");
}

// ---- the writer throwing at each call in turn, each allocation failing in turn ----
DIFF_TEST(AnimResourceConst_WriteThrows, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"thrown", "failed", "labelled thrown", "labelled failed", "held thrown",
                                        "chain's type record thrown"};
    Paths<std::size(names)> paths{names};
    svcfx::gEv.reserve(1 << 22);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        std::mt19937 rng(seed + 0x9100);
        Case c;
        if (!DrawCase(rng, c)) continue;
        c.mutKinds = 0, c.probe = rng() % 2 == 0;
        if (c.longWhat && c.longLength > 0x100) c.longWhat = 0;
        if (seed % 2) c.qi = 1 + rng() % 3, c.qiWord = c.qi == 2 ? 0x100 : 0x101;
        // the original's calls and allocations, run once
        Ran first;
        {
            ctx.Mark("count");
            if (!LaySide(ctx, c, s, s.slot5[0])) return;
            Blob scratch;
            first.how = CallSide(scratch, c);
            first.calls = gCalls, first.news = gArenaNews;
            EndSide(scratch);
        }
        if (first.how) continue;
        const unsigned callStep = first.calls / 120 + 1;
        for (unsigned t = 1; t <= first.calls; t += callStep) {
            Case k = c;
            k.throwAt = t;
            Ran ran;
            if (!RunCase(ctx, k, s, seed << 16 | t, "write throws", ran)) return;
            if (ran.how == 1) {
                paths.Hit(0);
                if (c.qi == 1 || c.qi == 3) paths.Hit(2);
                if (c.qi == 1 || c.qi == 2) paths.Hit(4);
                if (ran.look.chains && gTypeInfoCalls) paths.Hit(5);
            }
        }
        const int newStep = first.news / 60 + 1;
        for (int f = 1; f <= first.news; f += newStep) {
            Case k = c;
            k.failAt = f;
            Ran ran;
            if (!RunCase(ctx, k, s, seed << 16 | 0x8000 | f, "write fails", ran)) return;
            if (ran.how == 2) {
                paths.Hit(1);
                if (c.qi == 1 || c.qi == 3) paths.Hit(3);
            }
        }
    }
    paths.Check(ctx, "write throws");
}

// ---- what each side wrote, read back by our ReadImage (version 7) into a second object ----
namespace {
Sides gReadBack;
void ReadBack(Blob &b, int, int how)
{
    b.push_back(0x7ead0000u | uint32_t(how));
    if (how || gCaptureOverflow) return;
    const std::vector<uint8_t> image(gCapture, gCapture + gCaptureLength);
    Walk walk;
    const bool ok = WalkImage(BlockBytes(image, uint32_t(image.size())), 7, walk) && walk.ok;
    b.push_back(ok);
    if (!ok) return;
    const uint32_t slack = uint32_t((std::max)(int64_t(0), int64_t(walk.reach) - int64_t(image.size()))) + 4;
    std::mt19937 fill(0x5eed);
    LayObject(gSrc, gReadBack.imageCtor, gReadBack.read, image, 7, slack, fill);
    const uint8_t *const block = static_cast<const uint8_t *>(Ptr(Word(gSrc + 0x50)));
    DumpObject(b, gSrc, false, block, image.size() + slack);
    if (block) DumpBlock(b, block, image.size() + slack, image, walk.marks);
}
} // namespace

DIFF_TEST(AnimResourceConst_WriteReadBack, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    gReadBack = s;
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"read back", "records", "elements", "chains", "event keys"};
    Paths<std::size(names)> paths{names};
    svcfx::gEv.reserve(1 << 22);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + 0xa500);
        Case c;
        if (!DrawCase(rng, c)) continue;
        c.mutKinds = 0, c.qi = 0, c.qiWord &= 0xffffff00u, c.longWhat = 0;
        Ran ran;
        if (!RunCase(ctx, c, s, seed, "write read back", ran, &ReadBack)) return;
        if (ran.how) continue;
        paths.Hit(0);
        if (ran.look.records) paths.Hit(1);
        if (ran.look.elements) paths.Hit(2);
        if (ran.look.chains) paths.Hit(3);
        if (ran.look.events) paths.Hit(4);
    }
    paths.Check(ctx, "write read back");
}

// ---- the values Write reads again after a writer call, flipped after every call (the fixture's Toggle): the header's
// version byte and pointer, the element flags (labelled), an element name's length, the chains' targets pointers; and
// the face's slot 64 answered by a stand-in (its answer is the image size word) ----
DIFF_TEST(AnimResourceConst_WriteRereads, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    ReleaseEvents releaseEvents;
    arfx::Scope scope;
    ArenaScope arena;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"header byte 7", "header pointer", "element flags", "element name length",
                                        "targets pointer", "face image size"};
    Paths<std::size(names)> paths{names};
    svcfx::gEv.reserve(1 << 22);
    for (uint32_t seed = 0; seed < 480; ++seed) {
        std::mt19937 rng(seed + 0xc700);
        Case c;
        if (!DrawCase(rng, c)) continue;
        c.mutKinds = 0, c.throwAt = 0, c.failAt = 0;
        c.toggle = 1 + seed % 6, c.toggleSeed = rng();
        if (c.toggle == 3) c.qi = rng() % 2 ? 1 : 3, c.qiWord = (rng() & 0xffffff00u) | (1 + rng() % 0xff);
        Ran ran;
        if (!RunCase(ctx, c, s, seed, "write rereads", ran)) return;
        if (ran.how == 0 && gToggled) paths.Hit(c.toggle - 1);
    }
    paths.Check(ctx, "write rereads", 10);
}

// ---- no image (mHeader null): both fault on the version byte, after the label query ----
namespace {
int CallGuarded(void *fn, void *self, void *writer)
{
    __try {
        reinterpret_cast<WriteFn>(fn)(self, nullptr, writer);
        return 0;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                                  : EXCEPTION_CONTINUE_SEARCH) {
        return 3;
    }
}
} // namespace

DIFF_TEST(AnimResourceConst_WriteNull, 0xa178a0)
{
    const Sides s = MakeSides(ctx);
    arfx::Scope scope;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        std::mt19937 rng(seed + 0xb600);
        uint32_t answers[32];
        wrfx::DrawAnswers(rng, answers);
        const uint32_t qiWord = rng() % 2 ? rng() & 0xffffff00u : rng();
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < Obj::kSize; off += 4) Put(gObj + off, Drawn(fill()));
            s.imageCtor(gObj, nullptr, 1);
            Put(gObj + 0x44, 0);
            wrfx::SetWriter(gFakes[kWriter], answers);
            SetWriter(answers);
            gQiHold = false, gQiAnswer = qiWord;
            void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + Obj::kSecondaryOffset)));
            for (unsigned i = 0; i < 25; ++i) gVt[1][i] = vt[i];
            PutP(gObj + Obj::kSecondaryOffset, gVt[1]);
            svcfx::gEv.clear();
            Blob &b = out[side];
            b.push_back(uint32_t(CallGuarded(s.slot5[side], gObj + Obj::kSecondaryOffset, &gFakes[kWriter])));
            DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "write null", seed)) return;
    }
}
