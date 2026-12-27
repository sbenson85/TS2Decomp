// Differential test for cAnimResourceConst::ReadImage (0xa16630, lane 261120a, row AN-5a): the ANIM key image read
// into one block and laid out in place. Fixture: tests/anim_res_fixture.h (the image builder, the walker that says how
// far the body reads and writes and which words it writes, the services it reaches).
//   Each case builds an image of a layout version (every section present, absent or at its limit), reads it with a
//   type-record version that is usually the layout's and sometimes not (up to 0xffffffff), with a size exact,
//   truncated, oversized, 0, at the half-KB edges, over 2^24 or over the allocator's limit, under every x87 precision
//   and rounding mode (the SSE rounding set apart in some cases), with a service throwing or the allocation failing.
//   The block is given zero slack past its size to cover how far the walker says the body goes; cases whose walk
//   would leave the walker's limit (or reach the null cursor below version 3) are not run.
#include "anim_res_fixture.h"

namespace {

using namespace arfx;
using Obj = cAnimResourceConst;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using ReadFn = void(__fastcall *)(void *, void *, void *);

const char *const kNames[] = {"", "a", "anim", "longkeylongkey16", "x y z", "\xe9t\xe9"};

enum PathId : unsigned {
    pV012, pV3, pV4, pV5, pV6, pVHuge, pRemapAA, pRemap59, pRemapNone, pByteFilled, pRecords, pEvents, pElements,
    pChains, pTargets, pKeys, pDecline, pTruncated, pOversized, pZero, pTooBig, pAllocFails, pServiceThrows, pHalfKB,
    pOver2p24, pSseApart, pV3High, pLongText, pCount
};
const char *const kPathNames[] = {
    "version 0-2",          "version 3",           "version 4",          "version 5",
    "version 6-8",          "version 9 and up",    "id moved by 0xaa",   "id moved by 0x59",
    "id kept (below 7)",    "version byte filled", "0x8000 records",     "0x8000 event keys",
    "0x8000 elements",      "200 chains",          "0x8000 targets",     "0x8000 keys",
    "director declines",    "size truncated",      "size oversized",     "size 0",
    "size over the limit",  "allocation fails",    "a service throws",   "half-KB edge",
    "size over 2^24",       "SSE rounding apart",  "v3 count word high", "event text 0x8000 up"};
static_assert(std::size(kPathNames) == pCount);

struct Case {
    Shape shape;
    uint32_t version = 0;
    uint32_t size = 0;
    unsigned sizeKind = 0; // 0 exact, 1 oversized, 2 truncated, 3 zero, 4 half-KB edge, 5 over the limit
    std::vector<uint8_t> source;
    Walk walk;
    uint32_t slack = 0;
    int throwAt = 0, failAt = 0;
    unsigned built = 0; // gBuilt after the build
};

// A case drawn from `rng`; false when the walk says the body would leave the block's reach.
bool DrawCase(std::mt19937 &rng, Case &c)
{
    const unsigned kind = rng() % 12;
    c.shape.vb = rng() % 9;
    c.shape.big = Big::none;
    if (kind == 0 || kind == 2) c.shape.big = static_cast<Big>(1 + rng() % 6);
    if (c.shape.big == Big::chains || c.shape.big == Big::targets || c.shape.big == Big::keys ||
        c.shape.big == Big::elements || c.shape.big == Big::events)
        c.shape.vb = 3 + rng() % 6;
    c.version = c.shape.vb;
    if (kind == 1) { // a version other than the layout's
        static const uint32_t kOdd[] = {9, 0x7f, 0x100, 0x7fffffff, 0x80000000u, 0xffffffffu};
        c.version = rng() % 2 ? rng() % 10 : kOdd[rng() % std::size(kOdd)];
        if (c.version >= 6) c.shape.vb = 6 + rng() % 3;
    }
    if (c.shape.big == Big::none) {
        c.shape.v3High = c.shape.vb == 3 && rng() % 4 != 0;
        c.shape.longText = rng() % 8 == 0;
    }
    c.source = Build(rng, c.shape);
    c.built = gBuilt;
    const uint32_t length = uint32_t(c.source.size());
    c.sizeKind = c.shape.big != Big::none ? (rng() % 4 ? 0 : 1) : rng() % 4 ? 0 : 1 + rng() % 5;
    if (c.shape.big == Big::none && rng() % 16 == 0) c.sizeKind = 5;
    switch (c.sizeKind) {
    case 0: c.size = length; break;
    case 1: c.size = length + 1 + rng() % 64; break;
    case 2: c.size = length ? rng() % length : 0; break;
    case 3: c.size = 0; break;
    case 4: c.size = ((length >> 10) + rng() % 3) * 1024 + 512 + uint32_t(int(rng() % 3) - 1); break;
    default: {
        static const uint32_t kHuge[] = {0x800001, 0x1000001, 0x1000003, 0x7fffffff, 0x80000000u, 0x80000201u,
                                         0xfffffdffu, 0xffffffffu};
        c.size = rng() % 3 ? kHuge[rng() % std::size(kHuge)] : 0x800001 + rng() % 0x7f7fffffu;
        if (rng() % 2) c.size |= 0x1ff; // between KB steps of a float that has no units left
        break;
    }
    }
    c.throwAt = rng() % 10 == 0 ? 1 + int(rng() % 24) : 0;
    c.failAt = rng() % 24 == 0 ? 1 : 0;
    if (c.shape.big != Big::none) c.throwAt = c.failAt = 0;
    if (c.sizeKind == 5) return true; // the allocation throws before anything is laid
    if (!WalkImage(BlockBytes(c.source, c.size), c.version, c.walk) || !c.walk.ok) return false;
    c.slack = uint32_t((std::max)(int64_t(0), int64_t(c.walk.reach) - int64_t(c.size))) + rng() % 8;
    return true;
}

void FillDirector(std::mt19937 &rng)
{
    for (uint32_t &a : gDirectorAnswers) {
        switch (rng() % 8) {
        case 0:
        case 1: a = kDecline; break;
        case 2:
        case 3: a = P(gCounted[rng() % 4]); break;
        case 4: a = 0; break;
        default: a = Drawn(rng()); break;
        }
    }
}

uint32_t FlagsAfterMove(const std::vector<uint8_t> &block)
{
    uint32_t old = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (8 + i < block.size()) old |= uint32_t(block[8 + i]) << 8 * i;
    return ((old >> 4) & 0xff000) | (old & 0xff000fff);
}

} // namespace

DIFF_TEST(AnimResourceConst_ReadImage, 0xa16630)
{
    const ReadFn fns[2] = {ctx.Original<ReadFn>(kRead),
                           reinterpret_cast<ReadFn>(anfx::Addr(&RA::Read))};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCtor);
    arfx::Scope scope;
    // side blocks (the same addresses on both sides): DumpBlock's "unchanged" test compares the block's words with the
    // image's bytes, and a written pointer equal to them on one side only read as unchanged there (seed 1781, lane 261120h)
    anfx::gSideBlocks = true;
    Paths<std::size(kPathNames)> paths{kPathNames};
    // a big image's event log grows past any earlier test's reservation; its growth frees the old buffer inside the
    // recorded window of whichever side logs first, so reserve room for the biggest case up front
    svcfx::gEv.reserve(1 << 21);
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 330; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            Case c;
            if (!DrawCase(rng, c)) continue; // the walk leaves the block's reach (the paths below count what ran)
            const bool apart = rng() % 3 == 0;
            const unsigned sseRc = apart ? (mode.rc + 0x100 * (1 + rng() % 3)) & _MCW_RC : mode.rc;
            Rounding rounding(mode.rc, sseRc);
            const uint32_t typeWord4 = Drawn(rng());
            const unsigned typeNames = rng() % 4, segmentAnswer = rng() % 3;
            const bool oldSegment = rng() % 4 == 0;
            const std::string name = kNames[rng() % std::size(kNames)];
            const unsigned layout = rng(), answers = rng();
            const std::vector<uint8_t> block = BlockBytes(c.source, c.size);
            Blob out[2];
            unsigned declines = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                Start(), SetServices();
                std::mt19937 fill(layout);
                for (uint32_t off = 0; off < Obj::kSize; off += 4) Put(gObj + off, Drawn(fill()));
                imageCtor(gObj, nullptr, 1);
                for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(gObj + off, Drawn(fill()));
                Put(gObj + 4, fill() % 8);
                if (oldSegment) PutP(gObj + 0x24, &gFakes[2]);
                std::mt19937 director(answers);
                FillDirector(director);
                gSource = c.source, gSize = c.size, gVersion = c.version, gTypeWord4 = typeWord4;
                gTypeNames = typeNames, gName = name, gSegmentAnswer = segmentAnswer;
                gSlack = c.slack, gThrowAt = c.throwAt;
                Blob &b = out[side];
                Ended(b, [&] {
                    gFailAt = c.failAt;
                    fns[side](gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]);
                });
                const uint8_t *const at = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x50)));
                DumpObject(b, gObj, false, c.sizeKind != 5 ? at : nullptr, size_t(c.size) + c.slack);
                if (at && c.sizeKind != 5) DumpBlock(b, at, size_t(c.size) + c.slack, block, c.walk.marks);
                DumpCounts(b);
                Events(b);
                EndSide(b);
                if (!side) {
                    for (unsigned i = 0; i < gDirectorCalls && i < 64; ++i) declines += gDirectorAnswers[i] == kDecline;
                }
            }
            const bool clean = !c.throwAt && !c.failAt && c.sizeKind != 5;
            if (c.version < 3) paths.Hit(pV012);
            else if (c.version <= 5) paths.Hit(pV3 + (c.version - 3));
            else if (c.version <= 8) paths.Hit(pV6);
            else paths.Hit(pVHuge);
            if (c.sizeKind != 5 && c.version < 7) {
                const uint32_t id = FlagsAfterMove(block) & 0xfff000;
                paths.Hit(id >= 0x1e000 ? pRemapAA : id >= 0xb000 ? pRemap59 : pRemapNone);
            }
            if (c.sizeKind != 5 && (block.size() < 8 || block[7] == 0)) paths.Hit(pByteFilled);
            if (clean && c.shape.big != Big::none) paths.Hit(pRecords + unsigned(c.shape.big) - 1);
            if (declines) paths.Hit(pDecline);
            static const PathId kSizes[] = {pCount, pOversized, pTruncated, pZero, pHalfKB, pTooBig};
            if (c.sizeKind) paths.Hit(kSizes[c.sizeKind]);
            if (c.failAt) paths.Hit(pAllocFails);
            if (c.throwAt) paths.Hit(pServiceThrows);
            if (c.size > 0x1000000) paths.Hit(pOver2p24);
            if (apart) paths.Hit(pSseApart);
            const bool whole = clean && c.sizeKind <= 1 && c.shape.vb == c.version;
            if (whole && (c.built & 1)) paths.Hit(pV3High);
            if (whole && (c.built & 2)) paths.Hit(pLongText);
            if (!svcfx::Same(ctx, out[0], out[1], "read image", seed * 8 + uint32_t(&mode - kModes))) return;
        }
    }
    paths.Check(ctx, "read image");
}
