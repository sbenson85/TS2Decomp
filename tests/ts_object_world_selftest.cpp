// tsworld self-checks: pointer cells normalize across two worlds at distinct base addresses. A cell World::Link stores,
// a cell World::PointerCell names that the call writes, and a cell named twice (normalized once) all compare equal
// between the copies when they point at the same offsets, and unequal when one copy points elsewhere or a registered
// cell that should be null is not.
#include "difftest.h"
#include "ts_object_world.h"

#include <cstdint>

namespace {

using tsworld::World;

constexpr size_t kLinked = 0x10, kPostWritten = 0x20, kNull = 0x30, kTwice = 0x40;
constexpr size_t kTarget = 0x800, kOther = 0x900;

void Prepare(World &w, uint32_t seed)
{
    tsworld::Randomize(w, seed);
    w.Link(kLinked, kTarget);
    w.Put<void *>(kNull, nullptr);
    w.PointerCell(kNull);
    w.PointerCell(kPostWritten);
    w.Link(kTwice, kTarget + 8);
    w.PointerCell(kTwice);
}

// The call under test: points the post-written cell at `target` and, if asked, fills the null cell.
auto Writer(size_t target, bool fillNull)
{
    return [target, fillNull](World &w) {
        w.Put<void *>(kPostWritten, w.At(target));
        if (fillNull) w.Put<void *>(kNull, w.At(kOther));
        return 0u;
    };
}

} // namespace

DIFF_TEST(TSWorld_PointerNormalization, 0)
{
    static World a, b;
    auto check = [&](bool ok, const char *what) {
        ++ctx.cases;
        if (!ok) ctx.Fail("TSWorld_PointerNormalization: %s", what);
    };
    check(a.data != b.data, "the two worlds share a base");
    for (uint32_t seed = 0; seed < 50; ++seed) {
        auto same = Writer(kTarget, false);
        auto moved = Writer(kOther, false);
        auto filled = Writer(kTarget, true);
        const auto sa = tsworld::Run(a, seed, Prepare, same);
        const auto sb = tsworld::Run(b, seed, Prepare, same);
        check(sa == sb, "equal offsets compare unequal across bases");
        check(!sa.changes.empty(), "the post-written cell's offset is not among the changes");
        check(tsworld::gCaseCells.size() == 4, "a cell named twice is not registered once");
        const auto mb = tsworld::Run(b, seed, Prepare, moved);
        check(!(sa == mb), "a different target compares equal");
        const auto fb = tsworld::Run(b, seed, Prepare, filled);
        check(!(sa == fb), "a filled null cell compares equal");
    }

    // Regression: an output-only PointerCell whose pre-call random bytes happen to match an address inside one copy's
    // buffer (as in TSPerson_UnidentifiedSlot345Grows seed 36) must compare equal across both copies.
    const uint32_t collidingWord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.At(0x1234)));
    auto prepareColliding = [collidingWord](World &w, uint32_t seed) {
        tsworld::Randomize(w, seed);
        w.Put<uint32_t>(kPostWritten, collidingWord);
        std::memcpy(tsworld::gRandomBytes + kPostWritten, &collidingWord, sizeof(collidingWord));
        w.PointerCell(kPostWritten);
    };
    auto writer = Writer(kTarget, false);
    auto noop = [](World &) { return 0u; };
    const auto ca = tsworld::Run(a, 0, prepareColliding, writer);
    const auto cb = tsworld::Run(b, 0, prepareColliding, writer);
    check(ca == cb, "random bytes colliding with world b's base differed when written");
    const auto na = tsworld::Run(a, 0, prepareColliding, noop);
    const auto nb = tsworld::Run(b, 0, prepareColliding, noop);
    check(na == nb, "random bytes colliding with world b's base differed when untouched");
    check(!(ca == nb), "written vs untouched colliding cell compared equal");
}
