// Differential tests for what Create-a-Sim's panels of pets share with panels that are still the game's
// (src/ui/CASPetPanelParts.h): a panel taken into a panel, and a slider's handler. On the base's panel
// (tests/ui_ts_uicas_component_panel_fx.h).
#include "ui_ts_uicas_panels_b_fx.h"

using namespace panelsbfx;

DIFF_TEST(cTSUICASComponent_AddPanel, 0x7569dd)
{
    // Two panels, each added twice, with an editor (which they are initialized for) and without one.
    for (bool hasEditor : {true, false})
        Compare<Component>(ctx, "add " + N(hasEditor), "held 2", [&](PanelSubject &panel, PanelWorld &world) {
            std::unique_ptr<InnerPanel> first = Quiet<InnerPanel>("first"), second = Quiet<InnerPanel>("second");
            Place(panel, world, {.editor = hasEditor});
            for (InnerPanel *inner : {first.get(), first.get(), second.get(), first.get(), second.get()}) {
                panel.Run<void>(0x7569dd, panel.get(), inner);
                std::string names;
                for (const auto &held : panel->mPanels) names += " " + NameOf(U(held.Get()));
                Log("held " + N(static_cast<int32_t>(panel->mPanels.size())) + ":" + names + ", references " + N(first->refs) + " " + N(second->refs));
            }
            panel->mPanels.clear();
            Log("then " + N(first->refs) + " " + N(second->refs));
            QuietReset(first);
            QuietReset(second);
        });
}

namespace {
struct SliderPanel : Component {
    void OnFirst(uint32_t id, bool released) { Log("first " + X(id) + "," + N(released)); }
    void OnSecond(uint32_t id, bool released) { Log("second " + X(id) + "," + N(released)); }
};
} // namespace

DIFF_TEST(cTSUIWinHandler_SetSliderHandler, 0x755d7f)
{
    // Handlers for sliders at random, some given a second time; then what the panel has for each.
    const cTSUISliderHandler handlers[] = {static_cast<cTSUISliderHandler>(&SliderPanel::OnFirst),
                                           static_cast<cTSUISliderHandler>(&SliderPanel::OnSecond)};
    for (uint32_t seed : fuzz::Seeds(40))
        Compare<Component>(ctx, "sliders " + N(static_cast<int32_t>(seed)), "handler", [&](PanelSubject &panel, PanelWorld &) {
            Random random(seed);
            for (int i = 0; i < 20; ++i) {
                const uint32_t id = 0x1000u + random.Below(12);
                panel.Run<void>(0x755d7f, static_cast<cTSUIWinHandler *>(panel.get()), id, handlers[random.Below(2)]);
            }
            difftest::NotCounted quiet;
            std::map<uint32_t, cTSUISliderHandler> sorted;
            for (const auto &slider : panel->mSliderHandlers) sorted[slider.first] = slider.second;
            for (const auto &slider : sorted) Log("handler of " + X(slider.first) + ": " + N(slider.second == handlers[1]));
        });
}
