// Differential tests for the text helpers of the job panel (docs/subsystems/ui-game.md, "Job panel"): GetWeekdayLetter
// (0x74311f), FormatMajorName (0x722428) and SetElidedCaption (0x7446ac), in the world of tests/ui_winproc_panel_job_fx.h.
#include "ui_winproc_panel_job_fx.h"

#include <cstdint>
#include <string>

using namespace jobfx;

namespace {

// Runs a function that is no member on each side; the panel under test is only there to say which side it is.
template <class Scenario>
void RunFree(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    Run<Panel>(ctx, what, expected, tweak, [&](PanelCalls &call, JobWorld &world) {
        scenario(call.subject.route == Route::kOriginal ? Route::kOriginal : Route::kHooked, world);
    });
}

} // namespace

DIFF_TEST(PanelJobTexts_GetWeekdayLetter, 0x74311f)
{
    JobStands stands;
    for (const bool there : {true, false}) {
        for (uint32_t day = 0; day <= 8; ++day) {
            RunFree(ctx, "letter of day " + S(day), there ? "true day" : "false as it was",
                    [there](JobWorld &world) { world.dayNamesThere = there; }, [&](Route route, JobWorld &) {
                        cRZString text("as it was");
                        const uint32_t found =
                            CallFree<uint32_t>(ctx, route, 0x74311f, 0xabcdef00u | day, static_cast<cIGZString *>(&text));
                        Log(B(found) + " " + text.ToChar());
                    });
        }
    }
}

DIFF_TEST(PanelJobTexts_FormatMajorName, 0x722428)
{
    JobStands stands;
    for (const char *name : {"", "Art", "100%", "%s", "a name that is too long to be kept in the string itself"}) {
        const std::string expected = std::string("'of ") + name + "'";
        RunFree(ctx, std::string("major '") + name + "'", expected, kAsItIs, [&](Route route, JobWorld &) {
            difftest::NotCounted quiet; // the answer is the function's own and stays
            const cRZString text(name);
            const auto *const answer = CallFree<const cRZString *>(ctx, route, 0x722428, static_cast<const cIGZString *>(&text));
            const auto *const again = CallFree<const cRZString *>(ctx, route, 0x722428, static_cast<const cIGZString *>(&text));
            Log(std::string("'") + answer->ToChar() + "' " + (again == answer ? "the same" : "another"));
        });
    }
}

DIFF_TEST(PanelJobTexts_SetElidedCaption, 0x7446ac)
{
    JobStands stands;
    const auto set = [&](std::initializer_list<uint32_t> path, int32_t margin) {
        const std::vector<uint32_t> ids(path);
        return [&ctx, ids, margin](Route route, JobWorld &world) {
            Obj *at = &world.window;
            for (const uint32_t id : ids) at = at->win->Find(id, false);
            const cRZString text("a caption");
            CallFree<void>(ctx, route, 0x7446ac, static_cast<void *>(at->win), static_cast<const cIGZString *>(&text), margin);
            Log(text.ToChar());
        };
    };
    const auto label = [](JobWorld &world) -> PanelText & { return static_cast<PanelText &>(world.At({0xa4, 0xec2cfcfd})); };
    const auto button = [](JobWorld &world) -> PanelButton & { return static_cast<PanelButton &>(world.At({0xa4, 0x77e74b47})); };
    for (const int32_t margin : {0, 7, 200, -5}) {
        RunFree(ctx, "a text", "ElideText('a caption',0x5006," + N(100 - margin) + ",50,0)", kAsItIs, set({0xa4, 0xec2cfcfd}, margin));
        RunFree(ctx, "a text that wraps", ",50,1)", [&](JobWorld &world) { label(world).wraps = true; }, set({0xa4, 0xec2cfcfd}, margin));
        RunFree(ctx, "a button", "ElideText('a caption',0x5005," + N(100 - margin) + ",50,0)", kAsItIs, set({0xa4, 0x77e74b47}, margin));
        RunFree(ctx, "a button that wraps", ",50,1)", [&](JobWorld &world) { button(world).wraps = true; }, set({0xa4, 0x77e74b47}, margin));
    }
    RunFree(ctx, "a text without a font", "SetCaption(a caption)", [&](JobWorld &world) { label(world).font = 0; }, set({0xa4, 0xec2cfcfd}, 0));
    RunFree(ctx, "a button without a font", "SetCaption(a caption)", [&](JobWorld &world) { button(world).font = 0; }, set({0xa4, 0x77e74b47}, 0));
    RunFree(ctx, "neither", "SetCaption(a caption)", kAsItIs, set({0xa4}, 0));
    // Both at once: a text without a font of its own takes the button's.
    for (const bool textWraps : {false, true}) {
        for (const bool buttonWraps : {false, true}) {
            for (const uint32_t font : {0u, 0x5006u}) {
                RunFree(ctx, "both", textWraps || buttonWraps ? "ElideText(" : ",50,0)", [&](JobWorld &world) {
                    PanelText &text = label(world);
                    PanelButton &other = button(world);
                    text.font = font, text.wraps = textWraps, other.wraps = buttonWraps;
                    text.window.faces[0x8810] = &other;
                }, set({0xa4, 0xec2cfcfd}, 0));
            }
        }
    }
}
