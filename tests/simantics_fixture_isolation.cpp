// The guards the simantics harnesses use to leave the image and gBeforeRun as a test found them: scribble over what each
// guard covers, set a hook, leave by exception, and check that everything came back. (No original function is run.)
#include "simantics_autonomy_world.h"
#include "scoped_restore.h"

#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

struct Span {
    uint32_t rva;
    uint32_t size;
};

std::vector<uint8_t> Bytes(const std::vector<Span> &spans)
{
    std::vector<uint8_t> out;
    for (const Span &span : spans) {
        const uint8_t *p = GameAddress<uint8_t>(span.rva);
        out.insert(out.end(), p, p + span.size);
    }
    return out;
}

// Runs `body` with a guard made by `guarded`, scribbles the spans, sets a hook and throws; twice over, so the second pass
// starts from what the first one left.
template <typename Guarded> void CheckRestores(difftest::Context &ctx, const char *name, const std::vector<Span> &spans, Guarded guarded)
{
    for (int pass = 0; pass < 2; ++pass) {
        const std::vector<uint8_t> before = Bytes(spans);
        bool thrown = false;
        try {
            guarded([&] {
                for (const Span &span : spans) {
                    uint8_t *p = GameAddress<uint8_t>(span.rva);
                    for (uint32_t i = 0; i < span.size; ++i) p[i] = static_cast<uint8_t>(~p[i]);
                }
                gBeforeRun = [](WorldP &) {};
                throw std::runtime_error("leave the test early");
            });
        } catch (const std::runtime_error &) {
            thrown = true;
        }
        ++ctx.cases;
        if (!thrown) ctx.Fail("%s, pass %d: the body did not throw", name, pass);
        if (Bytes(spans) != before) ctx.Fail("%s, pass %d: the globals were not put back", name, pass);
        if (gBeforeRun) ctx.Fail("%s, pass %d: gBeforeRun was left set", name, pass);
        gBeforeRun = nullptr;
    }
}

} // namespace

DIFF_TEST(Autonomy_FixtureIsolation_SelfTest, 0)
{
    std::vector<Span> autonomy;
    {
        const AutonomyGlobals globals;
        for (const AutonomyGlobals::Range &range : globals.ranges) autonomy.push_back({range.rva, range.size});
    }
    CheckRestores(ctx, "AutonomyGlobals", autonomy, [](auto body) {
        const AutonomyGlobals globals;
        body();
    });
    CheckRestores(ctx, "SavedGlobals", {{0x10cc288, 4}, {0x10149e8, 0x30}}, [&](auto body) {
        const SavedGlobals saved(ctx);
        body();
    });
    CheckRestores(ctx, "ScopedRestore", {{0x10da96c, 1}, {0x10cc288, 4}}, [&](auto body) {
        const ScopedRestore flag(GameAddress<uint8_t>(0x10da96c), 1);
        const ScopedRestore settings(*ctx.image.At<void *>(0x10cc288));
        const ScopedBeforeRun beforeRun(gBeforeRun, {}); // drops CheckRestores' hook: ScopedRestore holds bytes only
        body();
    });
    CheckRestores(ctx, "ScopedBeforeRun", {}, [](auto body) {
        const ScopedBeforeRun beforeRun(gBeforeRun, [](WorldP &) {});
        body();
    });
}
