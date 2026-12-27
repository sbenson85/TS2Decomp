// Self-test of the drawn-word registry (tests/norm_words.h, normwords::Drawn; lane 261119g): a laid filler word that
// equals a live address on one side only is the flake of 2026-11-19 (a record on that side, the raw word on the other);
// registered with Drawn it is the same raw word on both sides, while everything a body stores is still a record.
#include "anim_channels_fixture.h" // anfx::Scope: a Permissive fixture's operator new
#include "difftest.h"
#include "norm_words.h"
#include "ts_services_fixture.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using svcfx::Blob;
using svcfx::P;

alignas(16) uint8_t gObject[0x20]; // the laid object (registered on both sides)
// A block live on the colliding side only: outside every image, heap and stack (so unregistered on the other side).
uint8_t *const gLive = static_cast<uint8_t *>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
constexpr size_t kLiveBytes = 0x40;
constexpr uint32_t kObjectTag = 0x7c000000, kLiveTag = 0x7d000000;

uint32_t WordAt(unsigned i)
{
    uint32_t w;
    std::memcpy(&w, gObject + 4 * i, 4);
    return w;
}
void PutAt(unsigned i, uint32_t w) { std::memcpy(gObject + 4 * i, &w, 4); }

// One side: the object laid from `filler` (registered with Drawn when `drawn`), gLive registered when `collide`; then the
// "body" stores a pointer into the object at word 2 (and at word 3 unless `lazy`: it leaves word 3's filler), and the
// object is dumped through the permissive normaliser.
Blob Side(const uint32_t (&filler)[4], bool drawn, bool collide, bool lazy)
{
    svcfx::ResetAll();
    svcfx::AddRange(gObject, sizeof(gObject), kObjectTag);
    if (collide) svcfx::AddRange(gLive, kLiveBytes, kLiveTag);
    for (unsigned i = 0; i < 4; ++i) PutAt(i, drawn ? normwords::Drawn(filler[i]) : filler[i]);
    PutAt(2, P(gObject) + 0x10);
    if (!lazy) PutAt(3, P(gObject) + 4);
    Blob b;
    for (unsigned i = 0; i < 4; ++i) b.push_back(normwords::Permissive(WordAt(i), svcfx::gRanges, std::source_location::current()));
    return b;
}

} // namespace

DIFF_TEST(NormWords_DrawnCollision, 0)
{
    auto expect = [&](bool ok, const char *what) {
        ++ctx.cases;
        if (!ok) ctx.Fail("%s", what);
    };
    normwords::TakeErrors();
    // Word 1 is a drawn word equal to an address inside gLive: live on side B only. The others point into gLive's page
    // past the registered bytes: into nothing registered on either side.
    const uint32_t filler[4] = {P(gLive) + 0x800, P(gLive) + 0x24, P(gLive) + 0x900, P(gLive) + 0xa00};

    // 1. The mechanism: without the registry the colliding word is raw on A and gLive's record on B.
    {
        const Blob a = Side(filler, false, false, false), b = Side(filler, false, true, false);
        expect(a[1] == filler[1] && b[1] == (kLiveTag | 0x24), "without Drawn the collision does not show (the self-test is broken)");
        expect(a[0] == b[0] && a[2] == b[2] && a[3] == b[3], "without Drawn: a word other than the colliding one differs");
    }
    // 2. With the registry both sides log the drawn word raw.
    {
        const Blob a = Side(filler, true, false, false), b = Side(filler, true, true, false);
        expect(a == b, "with Drawn the sides still differ");
        expect(b[1] == filler[1], "a drawn word that points into a live block on this side was not logged as it is");
        // 3. What the body stores is still a record on both sides.
        expect(a[2] == (kObjectTag | 0x10) && b[2] == (kObjectTag | 0x10) && a[3] == (kObjectTag | 4),
               "a pointer the body stored over a drawn word is not its record");
    }
    // 4. A body that leaves a drawn word where the other stores a pointer still differs.
    {
        const Blob a = Side(filler, true, true, false), b = Side(filler, true, true, true);
        expect(a[3] == (kObjectTag | 4) && b[3] == filler[3] && a != b, "a filler left in place of a pointer compares equal");
    }
    // 5. A word drawn before a test's sides start stays registered through both sides (and a few more side starts), then
    // goes; a test's start forgets every drawn word.
    {
        normwords::ClearDrawn();
        normwords::Drawn(P(gLive));
        expect(normwords::IsDrawn(P(gLive)), "a drawn word is not registered");
        for (unsigned i = 1; i < normwords::kDrawnSides; ++i) svcfx::ResetAll();
        expect(normwords::IsDrawn(P(gLive)), "a word drawn before the sides started was forgotten at a side's start");
        svcfx::ResetAll();
        expect(!normwords::IsDrawn(P(gLive)), "a drawn word outlived its generations");
        normwords::Drawn(P(gLive));
        normwords::ClearDrawn();
        expect(!normwords::IsDrawn(P(gLive)), "a test's start kept a drawn word");
        expect(!normwords::IsDrawn(0) && normwords::Drawn(0x1234) == 0x1234 && !normwords::IsDrawn(0x1234) &&
                   normwords::Drawn(0xffff1234u) == 0xffff1234u && !normwords::IsDrawn(0xffff1234u),
               "a word that cannot be an address (below 0x10000, top 64 KB) was registered");
    }
    // 6. A drawn word equal to a live heap block's address neither becomes that block's record nor takes its number: the
    // block's first real pointer still gets number 0.
    {
        svcfx::ResetAll();
        void *const block = std::malloc(0x30);
        const uint32_t at = P(block) + 8;
        normwords::Drawn(at);
        expect(normwords::Permissive(at, svcfx::gRanges, std::source_location::current()) == at,
               "a drawn word inside a live heap block was rewritten");
        uint32_t record = 0;
        expect(normwords::Pointer(P(block), svcfx::gRanges, record) && record == normwords::kHeapTag,
               "a heap block's first pointer after a drawn word into it is not block 0 at offset 0");
        std::free(block);
    }
    // 7. A full table fails the test loudly (never a silent fall back to the flake).
    {
        svcfx::ResetAll();
        for (uint32_t i = 0; i <= normwords::kDrawnSize / 2; ++i) normwords::Drawn(0x10000000u + i * 4);
        const std::vector<std::string> errors = normwords::TakeErrors();
        expect(errors.size() == 1 && errors[0].find("drawn-word table") != std::string::npos, "a full drawn table did not fail");
        normwords::ClearDrawn();
        svcfx::ResetAll();
    }
    const std::vector<std::string> errors = normwords::TakeErrors();
    if (!errors.empty()) ctx.Fail("unexpected normalised-word error: %s", errors[0].c_str());
}

// The flake of 2026-11-26 (lane 261126ah; BlendInterval_Slots seed 300, ActiveAnimSkeletal_Step seed 82,
// ChoreoRequestLoco_Slots seed 2628): the test's own output vector grew during the side, so its buffer was a watched heap
// block of that side; a laid data word that was not registered as drawn and happened to fall inside that buffer (its
// address differs from run to run) became the buffer's record on that side only, block 0 when nothing else was reached
// first (0x1846d7af logged 0x80000807: a buffer at 0x1846cfa8). The root fix: the Permissive fixtures' operator new
// stand-ins (anfx::NewStub, evfx::NewStub and StandMalloc) take the test's own (unarmed) allocations from
// difftest::UnwatchedMalloc, so such a buffer is never a heap block; a block the code under test allocates still is.
DIFF_TEST(NormWords_OutputBufferCollision, 0)
{
    auto expect = [&](bool ok, const char *what) {
        ++ctx.cases;
        if (!ok) ctx.Fail("%s", what);
    };
    // A heap block's record (any block number) at `offset` (plus an allocation header of up to 0x40 bytes: our operator new's big buffers
    // start 0x20 into the block).
    auto heapRecord = [](uint32_t record, uint32_t offset) {
        return record >= normwords::kHeapTag && record - normwords::kHeapTag < normwords::kHeapSpan && (record & 0xffff) >= offset &&
               (record & 0xffff) <= offset + 0x40;
    };
    normwords::TakeErrors();
    normwords::ClearDrawn();
    svcfx::ResetAll();
    {
        // 0. The mechanism, without a fixture's operator new: a buffer grown on the side is a heap block, and an
        // unregistered data word inside it is its record; registered with Drawn it is raw.
        Blob out;
        for (uint32_t i = 0; i < 0x1000; ++i) out.push_back(i);
        const uint32_t word = P(out.data()) + 0x807;
        const uint32_t record = normwords::Permissive(word, svcfx::gRanges, std::source_location::current());
        ++ctx.cases;
        if (!heapRecord(record, 0x807))
            ctx.Fail("a word inside a plain growing buffer (%08x) is %08x, not its record (the self-test is broken)", word,
                     record);
        normwords::Drawn(word);
        expect(normwords::Permissive(word, svcfx::gRanges, std::source_location::current()) == word,
               "a drawn word inside the output buffer was rewritten");
    }
    normwords::ClearDrawn();
    {
        anfx::Scope scope; // a Permissive fixture's operator new (evfx::Scope patches it the same way)
        svcfx::ResetAll(); // a side starts
        // 1. Under the fixture the output buffer is the test's own: a word inside it is raw without Drawn.
        Blob out;
        for (uint32_t i = 0; i < 0x1000; ++i) out.push_back(i);
        const uint32_t word = P(out.data()) + 0x807;
        const uint32_t record = normwords::Permissive(word, svcfx::gRanges, std::source_location::current());
        ++ctx.cases;
        if (record != word)
            ctx.Fail("a word inside the test's output buffer (%08x) is %08x under the fixture, not raw", word, record);
        // 2. A block the code under test allocates (our CRT's malloc, the image's HeapAlloc) is still watched.
        void *const ours = std::malloc(0x40);
        void *const image = HeapAlloc(GetProcessHeap(), 0, 0x40);
        expect(heapRecord(normwords::Permissive(P(ours) + 8, svcfx::gRanges, std::source_location::current()), 8),
               "a malloc block under the fixture is not a heap record");
        const uint32_t imageRecord = normwords::Permissive(P(image) + 8, svcfx::gRanges, std::source_location::current());
        ++ctx.cases;
        if (!heapRecord(imageRecord, 8))
            ctx.Fail("a HeapAlloc block under the fixture (%08x) is %08x, not a heap record", P(image), imageRecord);
        HeapFree(GetProcessHeap(), 0, image);
        std::free(ours);
    }
    normwords::ClearDrawn();
    svcfx::ResetAll();
    const std::vector<std::string> errors = normwords::TakeErrors();
    if (!errors.empty()) ctx.Fail("unexpected normalised-word error: %s", errors[0].c_str());
}

// The test-local normalisers of stored block pointers (normwords::StoredBlock; lane 261119j): a word the body left alone
// is raw whatever it equals, a word it changed to a block's address is that block's record, one it changed to something
// else is raw; and the strict pointer kind ignores the registry (a heap block equal to a drawn word is still a record).
DIFF_TEST(NormWords_StoredBlock, 0)
{
    auto expect = [&](bool ok, const char *what) {
        ++ctx.cases;
        if (!ok) ctx.Fail("%s", what);
    };
    normwords::TakeErrors();
    const uint32_t block = 0x0df9b7c0u;
    auto indexOf = [&](uint32_t w) { return w == block ? 1 : -1; };
    expect(normwords::StoredBlock(block, block, 0xb10c0000u, indexOf) == block, "an unchanged word that equals a block was mapped");
    expect(normwords::StoredBlock(block, 0x1234u, 0xb10c0000u, indexOf) == 0xb10c0001u, "a stored block pointer is not its record");
    expect(normwords::StoredBlock(0x5678u, 0x1234u, 0xb10c0000u, indexOf) == 0x5678u, "a changed non-pointer word was not raw");
    svcfx::ResetAll();
    void *const heap = std::malloc(0x30);
    normwords::Drawn(P(heap));
    expect(svcfx::Norm(P(heap)) == normwords::kHeapTag, "the strict pointer kind followed the registry of drawn words");
    std::free(heap);
    normwords::ClearDrawn();
    svcfx::ResetAll();
    const std::vector<std::string> errors = normwords::TakeErrors();
    if (!errors.empty()) ctx.Fail("unexpected normalised-word error: %s", errors[0].c_str());
}
