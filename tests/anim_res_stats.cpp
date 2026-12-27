// Differential tests for cAnimResourceConst's detail-channel test (primary slot 13, 0xa15ec0) and the image's size
// counts (face slots 64 ImageSize 0xa10e70 and 65 SectionSizes 0xa11240). Lane 261120b (row AN-5b). Fixture:
// tests/anim_res_fixture.h.
//   The object is gObj: its primary vtable a copy of the image's with slot 13 a logging stand-in (SectionSizes asks it
//   per element), the vbptr at +0x1c to a vbtable whose word 1 places the virtual base at a fake (slot 4 the type
//   record, slot 17 the name), the header / records / event keys at +0x44 / +0x48 / +0x4c laid in one registered pool.
//   The elements' vtables are a stand-in table (slot 16 the channel type). Calls may throw at each call in turn and may
//   change the image, the pointers, the vbtable or the vtable (each a smaller walk than laid: slack is laid after every
//   section); the out words may alias each other and the image's words the walk reads (never its pointers).
//   No floating point: the x87 / MXCSR modes do not apply.
#include "anim_res_fixture.h"

#include <cctype>
#include <string>

namespace {

using namespace arfx;
using Sub = RA;
using Obj = nGZSceneDBAnim::cAnimResourceConst;
namespace img = nGZSceneDBAnim::image;

constexpr size_t kPool = 0x800000;
alignas(16) uint8_t gPool[kPool]; // the image's sections (one registered block)
size_t gUsed = 0;
uint8_t *Take(size_t n)
{
    gUsed = (gUsed + 3) & ~size_t(3);
    if (gUsed + n > kPool) {
        std::fprintf(stderr, "anim_res_stats: pool full\n");
        std::abort();
    }
    uint8_t *const p = gPool + gUsed;
    gUsed += n;
    return p;
}

// ---- logging: per call, or folded into a hash when a case makes tens of thousands of calls ----
bool gQuiet = false;
uint32_t gHash = 0;
void Log(uint32_t w)
{
    if (gQuiet) gHash = (gHash ^ w) * 0x01000193u;
    else Ev(w);
}
void Call()
{
    if (!gQuiet) // the probes (MayThrow logs them)
        return MayThrow();
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}

// ---- the stand-ins ----
uint32_t gDetail[64];  // slot 13's answers in turn (bools with random upper bytes)
uint32_t gTypes[64];   // the elements' slot 16 answers in turn
unsigned gDetailCalls = 0, gTypeCalls = 0;
void Mutate();
uint32_t __fastcall Detail13(void *object, void *, void *channel)
{
    Log(0x713), Log(Rec(P(object))), Log(Rec(P(channel)));
    Call();
    Mutate();
    return gDetail[gDetailCalls++ % 64];
}
uint32_t __fastcall Detail13b(void *object, void *, void *channel) // the slot after a vtable change
{
    Log(0x7a3), Log(Rec(P(object))), Log(Rec(P(channel)));
    Call();
    Mutate();
    return ~gDetail[gDetailCalls++ % 64];
}
uint32_t __fastcall Type16(void *element, void *)
{
    Log(0x716), Log(Rec(P(element)));
    Call();
    Mutate();
    return gTypes[gTypeCalls++ % 64];
}
void __fastcall Unexpected(void *self, void *)
{
    std::fprintf(stderr, "anim_res_stats: unexpected slot call (%p)\n", self);
    std::abort();
}
void *gElemVt[32];

// The virtual base (gFakes[0], or gFakes[3] after a vbtable change): slot 4 the type record into the hidden pointer,
// slot 17 the name (unused by the code). The record's name is gFakes[1] or null.
uint32_t gVersion = 0, gWord4 = 0;
bool gNamed = false;
uint32_t TypeInfo(Fake *, unsigned, const uint32_t *a)
{
    auto *record = static_cast<cPersistTypeInfo *>(Ptr(a[0]));
    record->mName = gNamed ? reinterpret_cast<cIGZUnknown *>(&gFakes[1]) : nullptr;
    record->mTypeId = gWord4;
    record->mVersion = gVersion;
    return a[0];
}

// ---- the mutations: at the chosen call, one change ----
struct Laid {
    uint8_t *header, *header2, *records, *keys;
    uint32_t R, E, roomR, roomE;
    std::vector<uint8_t *> elements; // per record (its first element)
    std::vector<uint32_t> K, C;
};
Laid gLaid;
unsigned gMutAt = 0, gMutKind = 0, gMutCount = 0;
uint32_t gMutDraw = 0;
bool gMutated = false;
// An aliased out's image word set again at the first call (after the outs are zeroed, before the walk reads it), so the
// out's later stores change what the walk reads next (SectionSizes' element flags and record chain counts).
uint8_t *gArmAt = nullptr;
uint32_t gArmTo = 0;
void Mutate()
{
    if (gArmAt) {
        Log(0x7ef), Put(gArmAt, gArmTo);
        gArmAt = nullptr;
    }
    if (!gMutAt || ++gMutCount != gMutAt) return;
    Laid &l = gLaid;
    const uint32_t d = gMutDraw;
    gMutated = true;
    Log(0x7e0 + gMutKind);
    auto *header = reinterpret_cast<img::Header *>(Word(gObj + 0x44));
    switch (gMutKind) {
    case 0: header->channelCount = uint16_t(d % (l.roomR + 1)); break;
    case 1: header->eventKeyCount = uint16_t(d % (l.roomE + 1)); break;
    case 2: header->nameLength = uint8_t(d), reinterpret_cast<uint8_t *>(header)[0xb] = uint8_t(d >> 8); break;
    case 3: PutP(gObj + 0x44, l.header2); break;
    case 4: PutP(gObj + 0x48, l.records + 0x1c); break;
    case 5:
        if (l.R) {
            const uint32_t i = d % l.R;
            auto *r = reinterpret_cast<img::ChannelRecord *>(l.records + 0x1c * i);
            r->keyChannelCount = uint16_t((d >> 8) % (l.K[i] + 2));
            r->chainCount = uint8_t((d >> 16) % (l.C[i] + 2));
        }
        break;
    case 6:
        if (l.R) {
            const uint32_t i = d % l.R;
            auto *e = reinterpret_cast<img::ElementV6 *>(l.elements[i] + 0x18 * ((d >> 8) % (l.K[i] + 2)));
            e->flags ^= d & 0xe0000000u;
        }
        break;
    case 7:
        if (l.R) {
            const uint32_t i = d % l.R;
            auto *e = reinterpret_cast<img::ElementV6 *>(l.elements[i] + 0x18 * ((d >> 8) % (l.K[i] + 2)));
            e->components = e->components + 1;
        }
        break;
    case 8:
        if (l.R) {
            auto *r = reinterpret_cast<img::ChannelRecord *>(l.records + 0x1c * (d % l.R));
            r->keyChannels = static_cast<uint8_t *>(r->keyChannels) + 0x18;
            r->chains += 0x46;
        }
        break;
    case 9: PutP(gObj + 0x4c, l.keys + 0xe); break;
    case 10: Put(l.keys + 0xe * (d % (l.E + 1)) + 8, d >> 8); break;
    case 11: gVbt[0][1] = int32_t(P(&gFakes[3]) - P(gObj + 0x1c)); break;
    default: gVt[0][13] = reinterpret_cast<void *>(&Detail13b); break;
    }
}
uint32_t FakeMutate(Fake *, unsigned, const uint32_t *) { return 0; }

// ---- the layout ----
enum class Big { none, records, elements, events, names };
struct Draw {
    Big big = Big::none;
    bool nullHeader = false;
    uint32_t version = 7;
    bool named = false;
};

// Names: empty, one byte, short, long; bytes 1-255.
uint8_t *PutName(std::mt19937 &rng)
{
    unsigned n;
    switch (rng() % 6) {
    case 0: n = 0; break;
    case 1: n = 1; break;
    case 2: n = 300 + rng() % 40; break;
    default: n = 2 + rng() % 14; break;
    }
    uint8_t *const p = Take(n + 1);
    for (unsigned i = 0; i < n; ++i) p[i] = uint8_t(1 + rng() % 255);
    p[n] = 0;
    return p;
}
uint32_t DrawDesc(std::mt19937 &rng)
{
    const uint32_t count = rng() % 4 == 0 ? 0x8000 + rng() % 0x8000 : rng() % 3 == 0 ? 0 : rng() % 40;
    static const uint32_t kTypes[] = {0, 1, 2, 4, 5, 6, 0xc, 0xd, 0xe, 0x10, 0x11, 0x12, 3, 0x13};
    const uint32_t type = rng() % 4 == 0 ? rng() % 32 : kTypes[rng() % std::size(kTypes)];
    return count | type << 16 | (rng() % 3 == 0 ? rng() & 0xffe00000u : 0);
}
void LayHeader(std::mt19937 &rng, uint8_t *h, uint32_t R, uint32_t E)
{
    for (unsigned off = 0; off < 0x40; off += 4) Put(h + off, rng());
    auto *header = reinterpret_cast<img::Header *>(h);
    header->channelCount = uint16_t(R);
    header->eventKeyCount = uint16_t(E);
    header->nameLength = uint8_t(rng() % 3 ? rng() % 16 : rng());
    h[0xb] = uint8_t(rng() % 3 ? rng() % 16 : rng());
}

void Lay(std::mt19937 &rng, const Draw &d)
{
    Start();
    std::memset(gPool, 0, gUsed); // the side before's bytes (the pad between texts is hashed), not only its count
    gUsed = 0;
    svcfx::AddRange(gPool, kPool, 0x30000000);
    svcfx::AddRange(gElemVt, sizeof(gElemVt), 0x31000000);
    Laid &l = gLaid;
    l = Laid{};
    std::memset(gObj, 0, sizeof(gObj));
    for (uint32_t off = 0; off < 0x5c; off += 4) Put(gObj + off, Drawn(rng()));
    void *const *const primary = GameAddress<void *>(0xe66434);
    for (unsigned i = 0; i < 14; ++i) gVt[0][i] = primary[i];
    gVt[0][13] = reinterpret_cast<void *>(&Detail13);
    PutP(gObj, gVt[0]);
    PutP(gObj + 0x1c, gVbt[0]);
    gVbt[0][0] = -0x1c;
    gVbt[0][1] = int32_t(P(&gFakes[0]) - P(gObj + 0x1c));
    PutP(gObj + 0x2c, GameAddress<void>(0xe66470));
    for (unsigned i = 0; i < 32; ++i) gElemVt[i] = reinterpret_cast<void *>(&Unexpected);
    gElemVt[16] = reinterpret_cast<void *>(&Type16);
    for (Fake *f : {&gFakes[0], &gFakes[3]}) {
        f->Set(4, "p", 0, &TypeInfo);
        f->Set(17, "", P(gText));
    }

    // counts
    const unsigned bigN = 0x8000 + rng() % 0x8000;
    l.R = d.big == Big::records || d.big == Big::names ? bigN : rng() % 5 == 0 ? 0 : 1 + rng() % 4;
    l.E = d.big == Big::events ? bigN : rng() % 3 == 0 ? 0 : rng() % 6;
    l.roomR = l.R + 2, l.roomE = l.E + 2;
    l.header = Take(0x40);
    LayHeader(rng, l.header, l.R, l.E);
    l.header2 = Take(0x40);
    LayHeader(rng, l.header2, rng() % (l.roomR + 1), rng() % (l.roomE + 1));
    l.records = Take(0x1c * l.roomR);
    l.K.resize(l.roomR), l.C.resize(l.roomR), l.elements.resize(l.roomR);
    const bool many = l.R > 0x100;
    const uint32_t bigRecord = rng() % (l.R ? l.R : 1);
    uint8_t *sharedName = PutName(rng);
    uint8_t *sharedComponents = nullptr, *sharedElements = nullptr, *sharedChains = nullptr;
    for (uint32_t i = 0; i < l.roomR; ++i) {
        auto *r = reinterpret_cast<img::ChannelRecord *>(l.records + 0x1c * i);
        for (unsigned off = 0; off < 0x1c; off += 4) Put(l.records + 0x1c * i + off, rng());
        const bool bigK = d.big == Big::elements && i == bigRecord;
        l.K[i] = bigK ? bigN : many ? (rng() % 128 == 0) : rng() % 4 == 0 ? 0 : rng() % 4;
        l.C[i] = many ? (rng() % 128 == 0) : rng() % 4 == 0 ? 0 : rng() % 6 == 0 ? 200 + rng() % 56 : rng() % 4;
        r->keyChannelCount = uint16_t(l.K[i]);
        r->chainCount = uint8_t(l.C[i]);
        r->nameLength = uint16_t(d.big == Big::names ? 0x8000 + rng() % 0x8000 : rng() % 6 == 0 ? rng() : rng() % 20);
        // With tens of thousands of records (K and C at most 1 each), they share one elements block and one chains
        // block of room 3, laid once.
        const uint32_t roomK = many ? 3 : l.K[i] + 2;
        const bool layElements = !many || !sharedElements;
        uint8_t *const elements = layElements ? Take(0x18 * roomK) : sharedElements;
        if (many) sharedElements = elements;
        l.elements[i] = elements;
        r->keyChannels = elements;
        for (uint32_t j = 0; layElements && j < roomK; ++j) {
            auto *e = reinterpret_cast<img::ElementV6 *>(elements + 0x18 * j);
            PutP(&e->vtable, gElemVt);
            Put(&e->owner, rng()), Put(&e->unknown8, rng());
            const bool share = bigK || many;
            e->name = reinterpret_cast<const char *>(share ? sharedName : PutName(rng));
            e->flags = rng() % 3 == 0 ? rng() & 0x1fffffffu : rng();
            if (share && !sharedComponents) {
                sharedComponents = Take(9 * 8);
                for (unsigned k = 0; k < 9; ++k) Put(sharedComponents + 8 * k, DrawDesc(rng)), Put(sharedComponents + 8 * k + 4, rng());
            }
            uint8_t *components = share ? sharedComponents : Take(9 * 8);
            if (!share)
                for (unsigned k = 0; k < 9; ++k) Put(components + 8 * k, DrawDesc(rng)), Put(components + 8 * k + 4, rng());
            e->components = reinterpret_cast<img::Component *>(components);
        }
        const uint32_t roomC = many ? 3 : l.C[i] + 2;
        const bool layChains = !many || !sharedChains;
        uint8_t *const chains = layChains ? Take(0x46 * roomC) : sharedChains;
        if (many) sharedChains = chains;
        for (uint32_t m = 0; layChains && m < 0x46 * roomC; m += 2) {
            const uint32_t w = rng();
            chains[m] = uint8_t(w), chains[m + 1] = uint8_t(w >> 8 | (w >> 16 & 0x80));
        }
        r->chains = chains;
    }
    l.keys = Take(0xe * l.roomE);
    for (uint32_t m = 0; m < 0xe * l.roomE; m += 2) {
        const uint32_t w = rng();
        const uint16_t v = rng() % 8 == 0 ? uint16_t(0xffff - rng() % 3) : uint16_t(w);
        std::memcpy(l.keys + m, &v, 2);
    }
    Put(Take(4), 0); // a terminator after the last name
    PutP(gObj + 0x44, d.nullHeader ? nullptr : l.header);
    PutP(gObj + 0x48, l.records);
    PutP(gObj + 0x4c, l.keys);
    gVersion = d.version, gNamed = d.named, gWord4 = rng();
    gDetailCalls = gTypeCalls = 0;
    for (uint32_t &a : gDetail)
        a = (rng() % 3 == 0 ? rng() & 0xffffff00u : 0) | (rng() % 2 ? 0 : rng() % 4 == 0 ? 1 + rng() % 0xff : 1);
    for (uint32_t &t : gTypes) t = rng();
    gMutAt = 0, gMutCount = 0, gMutated = false;
    gArmAt = nullptr;
}

// The pool's laid bytes, the object's words and the vbtable: what the call left (an FNV hash of the pool).
void Dump(Blob &b)
{
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < gUsed; i += 4) {
        uint32_t w;
        std::memcpy(&w, gPool + i, 4);
        h = (h ^ w) * 0x01000193u;
    }
    b.push_back(h);
    for (uint32_t off = 0; off < 0x5c; off += 4) b.push_back(Rec(Word(gObj + off)));
    b.push_back(uint32_t(gVbt[0][1] - (P(&gFakes[0]) - P(gObj + 0x1c))));
    b.push_back(gDetailCalls), b.push_back(gTypeCalls), b.push_back(gMutCount), b.push_back(gHash);
}

Draw DrawCase(std::mt19937 &rng, bool sections)
{
    Draw d;
    switch (rng() % 16) {
    case 0: d.big = Big::records; break;
    case 1: d.big = Big::elements; break;
    case 2: d.big = Big::events; break;
    case 3: d.big = Big::names; break;
    default: break;
    }
    if (!sections && d.big == Big::elements && rng() % 2) d.big = Big::none;
    d.nullHeader = rng() % 14 == 0;
    switch (rng() % 12) {
    case 0: d.version = rng() % 7; break;
    case 1: d.version = 6; break;
    case 2: d.version = 0x80000000u | rng(); break;
    case 3: d.version = 0xffffffffu; break;
    case 4: d.version = 8 + rng() % 100; break;
    default: d.version = 7; break;
    }
    d.named = rng() % 2;
    return d;
}

// ---- face slot 64: ImageSize ----
DIFF_TEST(AnimResourceConst_ImageSize, 0xa10e70)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa10e70), reinterpret_cast<Fn>(anfx::Addr(&Sub::ImageSize))};
    arfx::Scope scope;
    static const char *const names[] = {"no header",       "old version",    "no records",     "elements",
                                        "components",      "chains",         "event keys",     "throws",
                                        "header changed",  "many records",   "many elements",  "many event keys",
                                        "negative names",  "named type",     "big key counts", "no event keys"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed * 7919 + 64);
        const Draw d = DrawCase(rng, false);
        const uint32_t throwAt = rng() % 8 == 0 ? 1 : 0;
        static const unsigned kKinds[] = {0, 1, 2, 3, 4, 9, 10}; // what ImageSize reads after its one call
        const unsigned mutKind = rng() % 4 == 0 ? kKinds[rng() % std::size(kKinds)] : 99;
        const uint32_t mutDraw = rng();
        const unsigned layout = rng();
        Blob out[2];
        bool elements = false, components = false, chains = false, bigKeys = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, d);
            if (side == 0 && !d.nullHeader)
                for (uint32_t i = 0; i < gLaid.R; ++i) {
                    elements |= gLaid.K[i] > 0, chains |= gLaid.C[i] > 0;
                    for (uint32_t j = 0; j < gLaid.K[i]; ++j) {
                        const auto *e = reinterpret_cast<const img::ElementV6 *>(gLaid.elements[i] + 0x18 * j);
                        components |= (e->flags >> 29) != 0;
                        for (uint32_t k = 0; k < (e->flags >> 29); ++k) bigKeys |= (e->components[k].desc & 0x8000) != 0;
                    }
                }
            gQuiet = false, gHash = 0;
            gProbe[0] = gObj + 0x44, gProbe[1] = gObj + 0x48;
            gThrowAt = throwAt;
            if (mutKind != 99) {
                gMutAt = 1, gMutKind = mutKind, gMutDraw = mutDraw;
                gMutate = &Mutate;
            }
            Blob &b = out[side];
            uint32_t r = 0x5e5e5e5e;
            Ended(b, [&] { r = fns[side](gObj + Obj::kFaceOffset, nullptr); });
            gMutate = nullptr;
            b.push_back(r);
            Dump(b);
            Events(b);
            EndSide(b);
        }
        if (d.nullHeader) paths.Hit(0);
        else if (throwAt) paths.Hit(7);
        else if (d.version < 7) paths.Hit(1);
        else {
            if (mutKind != 99) paths.Hit(8);
            if (gLaid.R == 0) paths.Hit(2);
            if (elements) paths.Hit(3);
            if (components) paths.Hit(4);
            if (chains) paths.Hit(5);
            if (gLaid.E) paths.Hit(6);
            else paths.Hit(15);
            if (d.big == Big::records) paths.Hit(9);
            if (d.big == Big::elements) paths.Hit(10);
            if (d.big == Big::events) paths.Hit(11);
            if (d.big == Big::names) paths.Hit(12);
            if (d.named) paths.Hit(13);
            if (bigKeys) paths.Hit(14);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "image size", seed)) return;
    }
    paths.Check(ctx, "image size");
}

// ---- face slot 65: SectionSizes ----
using SectionsFn = void(__fastcall *)(void *, void *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *,
                                      uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *,
                                      uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *,
                                      uint32_t *, uint32_t *);

// Where an out word may point besides its own word: another out, or an image word the walk reads but never follows.
unsigned gAliasKinds = 0; // which of the targeted cases (9-12 below) the side's aliases took, a bit each
uint32_t *AliasTarget(std::mt19937 &rng, unsigned out, uint32_t **outs, bool &image)
{
    image = true;
    const Laid &l = gLaid;
    unsigned kind = rng() % 13;
    if (rng() % 2) // half the time the targeted case for this out, if it has one
        kind = out == 0                                                   ? 9
               : (out >= 3 && out <= 6) || (out >= 13 && out <= 16) ? 10
               : out == 9 || out == 10                              ? 11
               : out == 11 || out == 12                             ? 12
                                                                    : kind;
    switch (kind) {
    case 9: // +0xb (unaligned): the header out's first store sets byte 0xb, which the second store's sum reads
        if (out == 0) return gAliasKinds |= 1, reinterpret_cast<uint32_t *>(l.header + 0xb);
        break;
    case 10: // an element's flags, set again to just below a component count step: the stores between its reads carry
        if (l.R && l.K[0] && ((out >= 3 && out <= 6) || (out >= 13 && out <= 16))) {
            gArmAt = l.elements[0] + 0x18 * (rng() % l.K[0]) + 0x10;
            gArmTo = (rng() % 7) << 29 | (0x1fffffffu - rng() % 0x40);
            return gAliasKinds |= 2, reinterpret_cast<uint32_t *>(gArmAt);
        }
        break;
    case 11: // a record's chain count (+0xc, with +0xd and its name length), set again after the zeroing: the chains out
             // changes it before the chain loop reads it, the links out inside the loop (at most 255 chains of room read)
        if (l.R && (out == 9 || out == 10) && gUsed + 0x5000 < kPool) {
            const uint32_t i = rng() % l.R;
            gArmAt = l.records + 0x1c * i + 0xc;
            gArmTo = (rng() & 0xffffff00u) | rng() % (l.C[i] + 2);
            return gAliasKinds |= 4, reinterpret_cast<uint32_t *>(gArmAt);
        }
        break;
    case 12: // the event outs on each other
        if (out == 11 || out == 12) return image = false, gAliasKinds |= 8, outs[out == 11 ? 12 : 11];
        break;
    case 0: return reinterpret_cast<uint32_t *>(l.header + 0x1c + 4 * (rng() % 9));
    case 1: // the header's counts: only outs whose stores shrink them (see the case's comment)
        if (out == 0 || out == 1) return reinterpret_cast<uint32_t *>(l.header);
        if (out == 11 || out == 12) return reinterpret_cast<uint32_t *>(l.header + 4);
        break;
    case 2: // +6 (unaligned): the header's name length byte, which the header out's stores rewrite between its reads
        if (out == 0) return reinterpret_cast<uint32_t *>(l.header + (rng() % 2 ? 6 : 8));
        if (out == 11 || out == 12) return reinterpret_cast<uint32_t *>(l.header + 4);
        break;
    case 3:
        if (out == 0 && l.R) return reinterpret_cast<uint32_t *>(l.records + 0x1c * (rng() % l.R) + 8);
        break;
    case 4:
        if (l.R && l.K[0]) return reinterpret_cast<uint32_t *>(l.elements[0] + 0x18 * (rng() % l.K[0]) + 8);
        break;
    case 5:
        if (out == 3 && l.R && l.K[0] && l.K[0] < 0x100)
            return reinterpret_cast<uint32_t *>(l.elements[0] + 0x18 * (rng() % l.K[0]) + 0x10);
        break;
    case 6:
        if (l.R && l.K[0]) { // into a name's text (a terminator follows the last one)
            auto *e = reinterpret_cast<img::ElementV6 *>(l.elements[0]);
            const size_t n = std::strlen(e->name);
            if (n >= 4) return reinterpret_cast<uint32_t *>(const_cast<char *>(e->name) + rng() % (n - 3));
        }
        break;
    case 7: return reinterpret_cast<uint32_t *>(l.keys + 0xe * (rng() % (l.E + 1)) + 8);
    default: break;
    }
    image = false;
    return outs[rng() % 19];
}

DIFF_TEST(AnimResourceConst_SectionSizes, 0xa11240)
{
    const SectionsFn fns[2] = {ctx.Original<SectionsFn>(0xa11240),
                               reinterpret_cast<SectionsFn>(anfx::Addr(&Sub::SectionSizes))};
    arfx::Scope scope;
    static const char *const names[] = {"no header",        "old version",      "no records",      "detail element",
                                        "plain element",    "components",       "chains",          "event keys",
                                        "throws",           "mutated walk",     "outs alias outs", "outs alias image",
                                        "many records",     "many elements",    "many event keys", "negative names",
                                        "named type",       "vtable changed",   "vbtable changed", "throws mid walk",
                                        "out on byte 0xb",  "out on flags",     "out on a chain count",
                                        "event outs alias"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed * 104729 + 65);
        const Draw d = DrawCase(rng, true);
        const bool big = d.big != Big::none;
        const unsigned mutKind = rng() % 2 == 0 ? rng() % 13 : 99;
        const uint32_t mutDraw = rng(), mutAt = rng() % 2 ? 1 + rng() % 3 : 1 + rng() % 12;
        const uint32_t throwDraw = rng() % 5 == 0 ? (rng() % 2 ? 1 + rng() % 3 : 1 + rng() % 40) : 0;
        const bool alias = rng() % 4 == 0;
        const unsigned aliasSeed = rng();
        const unsigned layout = rng();
        Blob out[2];
        bool detail = false, plain = false, aliasedImage = false, aliasedOuts = false;
        uint32_t calls = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, d);
            gQuiet = big, gHash = 0;
            gProbe[0] = gQuiet ? nullptr : gObj + 0x44;
            gProbe[1] = gQuiet ? nullptr : gObj + 0x48;
            uint32_t *outs[19];
            for (unsigned i = 0; i < 19; ++i) {
                outs[i] = reinterpret_cast<uint32_t *>(gArea + 0x100 + 4 * i);
                *outs[i] = Drawn(fill());
            }
            gAliasKinds = 0;
            if (alias) {
                std::mt19937 a(aliasSeed);
                const unsigned n = 1 + a() % 4;
                static const unsigned kFocus[] = {0, 0, 3, 4, 5, 6, 9, 10, 11, 12, 14, 15};
                for (unsigned k = 0; k < n; ++k) {
                    const unsigned which = a() % 3 == 0 ? kFocus[a() % std::size(kFocus)] : a() % 19;
                    bool image;
                    outs[which] = AliasTarget(a, which, outs, image);
                    (image ? aliasedImage : aliasedOuts) = true;
                }
            }
            gThrowAt = throwDraw;
            if (mutKind != 99) {
                gMutAt = mutAt, gMutKind = mutKind, gMutDraw = mutDraw;
                gMutate = &Mutate;
            }
            if (gArmAt) gMutate = &Mutate;
            Blob &b = out[side];
            Ended(b, [&] {
                fns[side](gObj + Obj::kFaceOffset, nullptr, outs[0], outs[1], outs[2], outs[3], outs[4], outs[5],
                          outs[6], outs[7], outs[8], outs[9], outs[10], outs[11], outs[12], outs[13], outs[14],
                          outs[15], outs[16], outs[17], outs[18]);
            });
            gMutate = nullptr;
            // The outs hold sizes and counts, copies of laid words, never addresses: compared as they are (a record
            // here turned a computed size into a heap block on one side only when it fell inside a live block).
            for (unsigned i = 0; i < 19; ++i) b.push_back(*outs[i]);
            for (unsigned i = 0; i < 19; ++i) b.push_back(*reinterpret_cast<uint32_t *>(gArea + 0x100 + 4 * i));
            Dump(b);
            Events(b);
            EndSide(b);
            if (side == 0) {
                calls = gCalls;
                for (unsigned i = 0; i < 64 && i < gDetailCalls; ++i)
                    ((gDetail[i] & 0xff) ? detail : plain) = true;
            }
        }
        const bool threw = throwDraw && throwDraw <= calls;
        if (d.nullHeader) paths.Hit(0);
        else if (threw) paths.Hit(gTypeCalls ? 19 : 8);
        else if (d.version < 7) paths.Hit(1);
        else {
            if (gLaid.R == 0) paths.Hit(2);
            if (detail) paths.Hit(3);
            if (plain) paths.Hit(4);
            for (uint32_t i = 0; i < gLaid.R && i < 8; ++i) {
                if (gLaid.C[i]) paths.Hit(6);
                for (uint32_t j = 0; j < gLaid.K[i] && j < 4; ++j)
                    if (reinterpret_cast<img::ElementV6 *>(gLaid.elements[i] + 0x18 * j)->flags >> 29) {
                        paths.Hit(5);
                        i = 8;
                        break;
                    }
            }
            if (gLaid.E) paths.Hit(7);
            if (gMutated) paths.Hit(9);
            if (aliasedOuts) paths.Hit(10);
            if (aliasedImage) paths.Hit(11);
            if (d.big == Big::records) paths.Hit(12);
            if (d.big == Big::elements) paths.Hit(13);
            if (d.big == Big::events) paths.Hit(14);
            if (d.big == Big::names) paths.Hit(15);
            if (d.named) paths.Hit(16);
            if (gMutated && mutKind == 12) paths.Hit(17);
            if (gMutated && mutKind == 11) paths.Hit(18);
            for (unsigned k = 0; k < 4; ++k)
                if (gAliasKinds >> k & 1) paths.Hit(20 + k);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "section sizes", seed)) return;
    }
    paths.Check(ctx, "section sizes");
}

// ---- primary slot 13: IsDetailChannel ----
const char *const kBody[] = {
    "r_longsleeve", "r_shortsleeve", "l_longsleeve", "l_shortsleeve", "r_pantsleg", "r_shorts", "l_pantsleg",
    "l_shorts",     "dress",         "ponytail",     "breathe_trans", "r_thumb0",   "r_thumb1", "r_thumb2",
    "r_index0",     "r_index1",      "r_pinky0",     "r_pinky1",      "l_thumb0",   "l_thumb1", "l_thumb2",
    "l_index0",     "l_index1",      "l_pinky0",     "l_pinky1",      "r_toe",      "l_toe",
};
const char *const kFace[] = {
    "r_eye",     "l_eye",     "r_brow",    "l_brow",    "r_scrunch", "l_scrunch", "pinch",   "r_zcorner", "l_zcorner",
    "r_ycorner", "l_ycorner", "r_xcorner", "l_xcorner", "zt_mouth",  "zb_mouth",  "y_mouth", "x_mouth",   "r_growl",
    "l_growl",   "x_nose",    "z_nose",    "y_nose",    "r_cheekpuff", "l_cheekpuff", "t_topgrow",
};
constexpr uint32_t kIds[] = {0xfb5b3383, 0x9b5b3506, 0x69c7eb40};

std::string DrawChannelName(std::mt19937 &rng, unsigned &kind)
{
    const bool body = rng() % 2;
    std::string s = body ? kBody[rng() % std::size(kBody)] : kFace[rng() % std::size(kFace)];
    kind = body ? 0 : 1;
    switch (rng() % 10) {
    case 0: // case flips
    case 1:
        for (char &c : s)
            if (rng() % 2) c = char(std::toupper(uint8_t(c)));
        break;
    case 2: s.pop_back(); break;
    case 3: s += char(rng() % 2 ? 'x' : 0xe9); break;
    case 4: s[rng() % s.size()] = char(0x80 + rng() % 0x80); break;
    case 5: s = rng() % 2 ? "" : std::string(1, char(1 + rng() % 255)); break;
    case 6: s = std::string(300 + rng() % 100, 'a'); break;
    case 7: s[rng() % s.size()] ^= 0x20; break; // '_' <-> DEL, digits <-> controls, letters case
    default: break;
    }
    return s;
}

uint32_t gChannelType = 0;
uint32_t ChannelType(Fake *, unsigned, const uint32_t *) { return gChannelType; }

DIFF_TEST(AnimResourceConst_IsDetailChannel, 0xa15ec0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa15ec0), reinterpret_cast<Fn>(anfx::Addr(&RA::IsDetailChannel))};
    arfx::Scope scope;
    static const char *const names[] = {"body id 1 match", "body id 2 match", "face match", "body miss",
                                        "face miss",       "other id",        "near-miss id", "case flipped match",
                                        "throws at type",  "throws at name",  "list of the other kind"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed * 31337 + 13);
        unsigned kind;
        const std::string name = DrawChannelName(rng, kind);
        unsigned idKind = rng() % 5;
        uint32_t id;
        switch (idKind) {
        case 0: id = kIds[0]; break;
        case 1: id = kIds[1]; break;
        case 2: id = kIds[2]; break;
        case 3: id = kIds[rng() % 3] ^ 1u << (rng() % 32); break;
        default: id = rng(); break;
        }
        if (idKind < 3 && rng() % 3) id = kind == 0 ? kIds[rng() % 2] : kIds[2], idKind = id == kIds[2] ? 2 : id == kIds[0] ? 0 : 1;
        const uint32_t throwAt = rng() % 8 == 0 ? 1 + rng() % 2 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start();
            gQuiet = false;
            gProbe[0] = gProbe[1] = nullptr;
            std::memcpy(gText, name.c_str(), name.size() + 1);
            Fake &channel = gFakes[2];
            channel.Set(16, "", 0, &ChannelType);
            channel.Set(19, "", P(gText));
            gChannelType = id;
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t r = 0x5e5e5e5e;
            Ended(b, [&] { r = fns[side](gObj, nullptr, &channel); });
            b.push_back(r & 0xff);
            Events(b);
            EndSide(b);
        }
        auto in = [&](const char *const *list, size_t n) {
            for (size_t i = 0; i < n; ++i)
                if (_stricmp(name.c_str(), list[i]) == 0) return true;
            return false;
        };
        const bool known = idKind < 3;
        const bool body = idKind < 2;
        if (throwAt == 1) paths.Hit(8);
        else if (throwAt == 2 && known) paths.Hit(9);
        else if (!known) paths.Hit(idKind == 3 ? 6 : 5);
        else {
            const bool match = body ? in(kBody, std::size(kBody)) : in(kFace, std::size(kFace));
            if (match) {
                paths.Hit(idKind);
                bool exact = false;
                for (size_t i = 0; i < (body ? std::size(kBody) : std::size(kFace)); ++i)
                    exact |= std::strcmp(name.c_str(), (body ? kBody : kFace)[i]) == 0;
                if (!exact) paths.Hit(7);
            } else {
                paths.Hit(body ? 3 : 4);
                if (body ? in(kFace, std::size(kFace)) : in(kBody, std::size(kBody))) paths.Hit(10);
            }
        }
        if (!svcfx::Same(ctx, out[0], out[1], "detail channel", seed)) return;
    }
    paths.Check(ctx, "detail channel");
}

} // namespace
