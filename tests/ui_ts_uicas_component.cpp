// Differential tests for the base of the sim editors' panels, nTSUICAS::cTSUICASComponent (0x290 bytes, vtables 0xdf7b30,
// +0xf8 0xdf7e10, +0x168 0xdf7e28, +0x16c 0xdf7e84; src/ui/cTSUICASComponent.h) and the free helpers it alone uses.
// Its base cTSUIWinHandler and the tab groups are tests/ui_ts_uicas_component_handler.cpp's, its collections, thumbnails
// and pages tests/ui_ts_uicas_component_items.cpp's.
//
// Every scenario runs on a panel the original built, on ours through our tables, and on ours through the image's tables with
// the hook rows in them (tests/ui_ts_uicas_component_fx.h). Stood in on both sides: LoadUIScript (0xb41b50),
// ui_image::LoadUIImageResource (0x743877), FitBuffer (0x74206a), CopyBuffer (0x7422fc), ApplyAlphaMask (0x741d03),
// cTSUIPropertyTable::LoadFromChild (0x744e87) and cRZKeyboard::AsyncKeyDown (0x9d0006).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x7576d8 (GetListedPartFlags), 0x7573fc, 0x757407, 0x75782b (what is edited) and 0x756fd2 (DoMessage, a shift click)
//     read through a null editor; not run without one.
//   - 0x7594a3 (NotifyPanels) and 0x7568f2 (Open) read through a null window of a panel inside; not run with one.
//   - 0x74ca54 (CategoryNameToText) hands a null text to the string for a value that is no category; not run.
#include "ui_ts_uicas_component_panel_fx.h"

using namespace uipanelfx;

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_Constructor, 0x756444)
{
    Compare<Component>(ctx, "constructor", "panel: items []", [](PanelSubject &panel, PanelWorld &) {
        LogPanel(*panel.get());
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        Log("window: +" + X(static_cast<uint32_t>(panel.CallFace<uint8_t *>(kFace, 10) - start)) + " +" +
            X(static_cast<uint32_t>(panel.CallFace<uint8_t *>(0xf8, 3) - start)));
        // The faces ask through the tables' adjustor thunks: QueryInterface 0x7590cd (+0xf8), 0x7590b7 (+0x168), 0x7590c2
        // (+0x16c), AddRef 0x756a64 and Release 0x7590d8 (+0x16c); the other two faces' AddRef and Release are folded.
        for (uint32_t riid : {nTSUICAS::cITSUICASComponent::kIid, cITSUIWinHandler::kIid, cIGZWin::kIid, 0x1234u})
            for (uint32_t face : {0u, 0xf8u, kFace, 0x16cu}) {
                uint8_t *out = nullptr;
                const bool found = panel.CallFace<bool>(face, 0, riid, &out);
                Log(X(riid) + " from +" + X(face) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0));
                if (found) panel.CallFace<uint32_t>(face, 2);
                Log("counted " + N(static_cast<int32_t>(panel.CallFace<uint32_t>(face, 1))) + "," +
                    N(static_cast<int32_t>(panel.CallFace<uint32_t>(face, 2))));
            }
        Key key{};
        Log("answers " + N(panel.CallFace<bool>(kFace, 9)) + N(panel.CallFace<bool>(kFace, 13, &key)) +
            N(panel.CallFace<bool>(kFace, 14, 5u)));
    });
}

DIFF_TEST(cTSUICASComponent_Destructor, 0x756765)
{
    Compare<Component>(ctx, "destructor", "context released", [](PanelSubject &panel, PanelWorld &world) {
        auto context = Quiet<ThumbnailContext>("context");
        auto controls = Quiet<Obj>("windows");
        auto inner = Quiet<InnerPanel>("inner");
        Fill(panel, world, *context);
        panel->mPanels.emplace_back(inner->get());
        panel->mThumbnailWindows[9].emplace_back();
        panel->mThumbnailWindows[9].back().mControls.Assign(controls->As<cIGZScriptableControlSet>());
        gLogReleases = true;
        panel.Fn<void>(0x756765);
        gLogReleases = false;
        QuietReset(context);
        QuietReset(controls);
        QuietReset(inner);
        panel.Rebuild(); // for the subject's own end
    });
}

DIFF_TEST(cTSUICASComponent_Init, 0x75878d)
{
    for (int failing : {0, 1, 2}) {
        Compare<Component>(ctx, "init", "panelB.Init(editor)", [&](PanelSubject &panel, PanelWorld &world) {
            InnerPanels inner(panel);
            inner.panels->a.ok = failing != 1;
            inner.panels->b.ok = failing != 2;
            {
                difftest::NotCounted quiet;
                world.properties = {{"width", "12"}};
            }
            panel->mID = 0x4242;
            Log("init: " + N(panel.CallFace<bool>(kFace, 3, &world.editor)));
            LogPanel(*panel.get());
            Log("CAS system " + NameOf(U(panel->mCASSystem)) + ", editor " + NameOf(U(panel->mSimEditor)) + ", width " +
                N(panel->mProperties.GetInt("width")));
            panel.On<0, 181, 1>([](const uint32_t *a) { return Log("DeleteCustomContent(" + X(a[0]) + ")"), 0u; });
            panel.Fn<bool>(0x755c58, Component::kDeleteButton); // the button runs slot 181
        });
    }
}

DIFF_TEST(cTSUICASComponent_Shutdown, 0x75935c)
{
    for (int failing : {0, 1, 2}) {
        Compare<Component>(ctx, "shutdown", "panelB.Shutdown", [&](PanelSubject &panel, PanelWorld &world) {
            auto context = Quiet<ThumbnailContext>("context");
            InnerPanels inner(panel);
            inner.panels->a.ok = failing != 1;
            inner.panels->b.ok = failing != 2;
            Fill(panel, world, *context);
            LogPanel(*panel.get());
            Log("shut down: " + N(panel.CallFace<bool>(kFace, 4)));
            LogPanel(*panel.get());
            QuietReset(context);
        });
    }
}

DIFF_TEST(cTSUICASComponent_Teardown, 0x75931a)
{
    for (bool ok : {false, true})
        for (bool active : {false, true}) {
            Compare<Component>(ctx, "teardown", "Shutdown", [&](PanelSubject &panel, PanelWorld &world) {
                auto context = Quiet<ThumbnailContext>("context");
                Fill(panel, world, *context);
                panel->mButtonHandlers[3] = nullptr;
                if (active) panel->mFlags |= cGZWin::kFlagActivated;
                panel.On<0, 23, 0>([](const uint32_t *) { return Log("DestroyChildren"), 1u; });
                panel.On<0x168, 4, 0>([&](const uint32_t *) {
                    Log("Shutdown");
                    LogPanel(*panel.get());
                    return Al(ok);
                });
                Log("torn down: " + N(panel.Call<bool>(5)));
                LogPanel(*panel.get());
                panel->mContexts.clear();
                panel->mPendingThumbnails.clear();
                QuietReset(context);
            });
        }
}

// ---- opened and closed -----------------------------------------------------------------------------------------------

namespace {
struct OpenCase {
    const char *name;
    bool wasActive, catalog, parent, handler;
    int failing;
};
constexpr OpenCase kOpenCases[] = {
    {"first", false, true, true, true, 0},        {"again", true, true, true, true, 0},
    {"no catalog", false, false, true, true, 1},  {"no parent", true, true, false, true, 2},
    {"no parent", false, true, false, true, 2},   {"no handler", false, true, true, false, 0},
    {"no handler", true, true, true, false, 0},   {"again, no catalog", true, false, true, true, 2},
};
void CheckOpenClose(difftest::Context &ctx, unsigned slot, const std::string &expected)
{
    for (const OpenCase &c : kOpenCases)
        for (bool shown : {false, true}) {
            Compare<Component>(ctx, std::string(c.name), expected, [&](PanelSubject &panel, PanelWorld &world) {
                auto context = Quiet<ThumbnailContext>("context");
                auto tab = Quiet<TabButton>("tab", Component::kAllItemsTab);
                auto otherTab = Quiet<TabButton>("otherTab", Component::kCollectionTab);
                {
                    InnerPanels inner(panel);
                    inner.panels->a.ok = c.failing != 1;
                    inner.panels->b.ok = c.failing != 2;
                    inner.panels->a.window.flags = shown ? 1 : 0;
                    Fill(panel, world, *context);
                    StandInButtons(panel);
                    if (!c.catalog) panel->mCatalog.Assign(nullptr);
                    panel->mIsActive = c.wasActive;
                    {
                        difftest::NotCounted quiet;
                        world.root.children = {tab.get(), otherTab.get()};
                    }
                    panel.Run<void>(0x745cdc, &panel->mTabs, &world.root, panel.get(), Component::kAllItemsTab, 2u,
                                    Component::kCollectionTab);
                    if (!c.handler) world.parentHandler = nullptr;
                    if (c.parent) panel->mParent = world.parent.As<ifaces::cIGZWin>();
                    Log(std::string(c.name) + ": " + N(panel.CallFace<bool>(kFace, slot)));
                    LogPanel(*panel.get());
                    panel->mParent = nullptr;
                    panel.Run<void>(0x745f39, &panel->mTabs);
                    panel->mContexts.clear();
                    panel->mPendingThumbnails.clear();
                }
                QuietReset(context);
                QuietReset(tab);
                QuietReset(otherTab);
                difftest::NotCounted quiet;
                world.root.children.clear();
            });
        }
}
} // namespace

DIFF_TEST(cTSUICASComponent_Open, 0x7568f2) { CheckOpenClose(ctx, 6, "UpdateButtons"); }
DIFF_TEST(cTSUICASComponent_Close, 0x756ed0) { CheckOpenClose(ctx, 7, "panelB.Close"); }

DIFF_TEST(cTSUICASComponent_NotifyPanels, 0x7594a3)
{
    for (int mask = 0; mask < 32; ++mask) {
        const bool active = mask & 1, visible = mask & 2, innerActive = mask & 4, innerVisible = mask & 8;
        Compare<Component>(ctx, "notify " + N(mask), "told", [&](PanelSubject &panel, PanelWorld &world) {
            InnerPanels inner(panel);
            inner.panels->a.active = innerActive;
            inner.panels->a.window.flags = innerVisible ? 1 : 0;
            inner.panels->b.ok = (mask & 16) != 0;
            Place(panel, world, {true, true, active, visible});
            panel.CallFace<void>(kFace, 8, 0x77u);
            Log("told");
        });
    }
}

// ---- what a panel keeps ----------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_SetFlags, 0x75928c)
{
    Compare<Component>(ctx, "flags", "flags 0x5", [](PanelSubject &panel, PanelWorld &) {
        for (auto [mask, on] : {std::pair{0x7u, true}, {0x2u, false}, {0x10u, false}, {0x1u, true}, {0x18u, true}}) {
            panel.CallFace<void>(kFace, 11, mask, Junk(on));
            LogPanel(*panel.get());
        }
    });
}
DIFF_TEST(cTSUICASComponent_AreFlagsSet, 0x756a9c)
{
    Compare<Component>(ctx, "flags set", "0x5: 1", [](PanelSubject &panel, PanelWorld &) {
        panel->mPanelFlags = 0x15;
        for (uint32_t mask : {0x5u, 0x15u, 0x2u, 0x7u, 0u, 0x10u})
            Log(X(mask) + ": " + N(panel.CallFace<bool>(kFace, 12, mask)));
    });
}
DIFF_TEST(cTSUICASComponent_ChangeListedPartFlags, 0x7592cd)
{
    Compare<Component>(ctx, "listed flags", "listed 0xfffffffc", [](PanelSubject &panel, PanelWorld &) {
        for (auto [mask, on] : {std::pair{0x2u, false}, {0x1u, true}, {0x6u, true}, {0x1u, false}}) {
            panel.CallFace<void>(kFace, 20, mask, Junk(on));
            LogPanel(*panel.get());
        }
        panel.CallFace<void>(kFace, 19, 0x1234u);
        LogPanel(*panel.get());
    });
}
DIFF_TEST(cTSUICASComponent_GetListedPartFlags, 0x7576d8)
{
    Compare<Component>(ctx, "listed flags asked", "0xffffffff", [](PanelSubject &panel, PanelWorld &world) {
        Place(panel, world);
        for (bool hidden : {false, true}) {
            world.showsHidden = hidden;
            Log(X(panel.CallFace<uint32_t>(kFace, 21)));
        }
    });
}
DIFF_TEST(cTSUICASComponent_GetText, 0x757ee4)
{
    Compare<Component>(ctx, "get text", "second", [](PanelSubject &panel, PanelWorld &) {
        panel->mTexts[4].mString = "first";
        panel->mTexts[6].mString = "second";
        for (uint32_t id : {4u, 5u, 6u, 7u}) {
            cRZString text("unchanged");
            const bool found = panel.CallFace<bool>(kFace, 15, id, &text);
            Log(X(id) + ": " + N(found) + " " + text.ToChar());
        }
    });
}
DIFF_TEST(cTSUICASComponent_SetText, 0x7592f1)
{
    Compare<Component>(ctx, "set text", "text 0x4 'third'", [](PanelSubject &panel, PanelWorld &) {
        const cRZString first("first"), second("second"), third("third");
        panel.CallFace<void>(kFace, 16, 4u, &first);
        panel.CallFace<void>(kFace, 16, 3u, &second);
        LogPanel(*panel.get());
        panel.CallFace<void>(kFace, 16, 4u, &third);
        LogPanel(*panel.get());
    });
}
DIFF_TEST(cTSUICASComponent_SetHeldObject, 0x7592aa)
{
    Compare<Component>(ctx, "held object", "held collection, 1", [](PanelSubject &panel, PanelWorld &world) {
        for (Obj *object : {&world.collection, &world.collection, &world.owner.gen, static_cast<Obj *>(nullptr)}) {
            panel.CallFace<void>(kFace, 17, object);
            Log("held " + NameOf(panel.CallFace<uint32_t>(kFace, 18)) + ", " + N(world.collection.refs) + ", " +
                N(world.owner.gen.refs));
        }
        panel.CallFace<void>(kFace, 17, &world.collection);
    });
}
DIFF_TEST(cTSUICASComponent_SetItemsChanged, 0x7592b5)
{
    Compare<Component>(ctx, "items changed", "changed 1", [](PanelSubject &panel, PanelWorld &) {
        for (bool changed : {true, false}) {
            panel->mFirstItem = 7;
            panel.Fn<void>(0x7592b5, Junk(changed));
            LogPanel(*panel.get());
        }
    });
}
DIFF_TEST(cTSUICASComponent_SetContext, 0x75947a)
{
    Compare<Component>(ctx, "set context", "a 1, b 1", [](PanelSubject &panel, PanelWorld &) {
        auto a = Quiet<ThumbnailContext>("a"), b = Quiet<ThumbnailContext>("b");
        const auto set = [&](uint32_t id, ThumbnailContext *context) {
            panel.Fn<void>(0x75947a, id, context);
            Log("a " + N(a->refs) + ", b " + N(b->refs) + ", " + N(static_cast<int32_t>(panel->mContexts.size())) + " kept, " +
                X(id) + " is " + NameOf(U(panel->mContexts[id].Get())));
        };
        set(5, a.get());
        set(6, b.get());
        set(5, b.get());
        set(5, nullptr);
        panel->mContexts.clear();
        QuietReset(a);
        QuietReset(b);
    });
}
DIFF_TEST(cTSUICASComponent_GetEditedPartKind, 0x7573fc)
{
    Compare<Component>(ctx, "part kind", "kind 0x2", [](PanelSubject &panel, PanelWorld &world) {
        Place(panel, world);
        Log("kind " + X(panel.Fn<uint32_t>(0x7573fc)));
    });
}
DIFF_TEST(cTSUICASComponent_GetEditedPartSubKind, 0x757407)
{
    Compare<Component>(ctx, "part sub kind", "sub kind 0x1", [](PanelSubject &panel, PanelWorld &world) {
        Place(panel, world);
        Log("sub kind " + X(panel.Fn<uint32_t>(0x757407)));
    });
}
DIFF_TEST(cTSUICASComponent_GetEditedAgeIndex, 0x75782b)
{
    Compare<Component>(ctx, "age index", "age 0x4", [](PanelSubject &panel, PanelWorld &world) {
        Place(panel, world);
        Log("age " + X(panel.Fn<uint32_t>(0x75782b)));
    });
}

// ---- the parts of a panel --------------------------------------------------------------------------------------------

namespace {
struct Parts {
    ThumbnailContext context{"context"};
    Win window{"window", 1};
    TabButton button{"button", 2};
    Picture picture{"picture", 3};
    Buffer image{"image", 8, 8};
    void LogCounts() const
    {
        Log("references " + N(context.refs) + N(window.refs) + N(button.refs) + N(picture.refs) + N(image.refs));
    }
};
// Builds, copies and destroys, with the nulls a thumbnail may have.
void CheckPending(difftest::Context &ctx, const std::string &expected)
{
    Compare<Component>(ctx, "pending thumbnail", expected, [](PanelSubject &panel, PanelWorld &) {
        auto parts = Quiet<Parts>();
        alignas(Pending) uint8_t first[sizeof(Pending)], copy[sizeof(Pending)], empty[sizeof(Pending)];
        void *const made = panel.Run<void *>(0x5f43e0, first, parts->context.get(), &parts->window, &parts->button,
                                             &parts->picture, &parts->image);
        Log("made " + N(made == first));
        parts->LogCounts();
        LogPending(*reinterpret_cast<Pending *>(first));
        Log("copied " + N(panel.Run<void *>(0x7565bc, copy, &first) == copy));
        parts->LogCounts();
        LogPending(*reinterpret_cast<Pending *>(copy));
        panel.Run<void *>(0x5f43e0, empty, nullptr, nullptr, nullptr, nullptr, nullptr);
        LogPending(*reinterpret_cast<Pending *>(empty));
        gLogReleases = true;
        for (uint8_t *block : {first, empty, copy}) panel.Run<void>(0x5f45b0, block);
        gLogReleases = false;
        parts->LogCounts();
        difftest::NotCounted quiet;
        parts.reset();
    });
}
} // namespace
DIFF_TEST(cTSUICASComponent_PendingThumbnail_Constructor, 0x5f43e0) { CheckPending(ctx, "references 11111"); }
DIFF_TEST(cTSUICASComponent_PendingThumbnail_Copy, 0x7565bc) { CheckPending(ctx, "references 22222"); }
DIFF_TEST(cTSUICASComponent_PendingThumbnail_Destructor, 0x5f45b0) { CheckPending(ctx, "references 00000"); }

DIFF_TEST(cTSUICASComponent_ImageKeyHash, 0x75688d)
{
    Compare<Component>(ctx, "key hash", ": 0", [](PanelSubject &panel, PanelWorld &) {
        const uint32_t words[] = {0, 1, 0x80000000, 0xffffffff};
        for (uint32_t type : {0u, 5u})
            for (uint32_t group : words)
                for (uint32_t instance : words)
                    for (uint32_t resource : words) {
                        const Key key = MakeKey(type, group, instance, resource);
                        uint8_t hasher = 0;
                        Log(KeyText(key) + ": " + N(panel.Run<uint8_t>(0x75688d, &hasher, &key))); // al is the answer
                    }
    });
}

// ---- messages --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_FilterMessage, 0x75739a)
{
    Compare<Component>(ctx, "filter", "0xe grid: 1", [](PanelSubject &panel, PanelWorld &world) {
        auto grid = Quiet<Win>("grid", 1u);
        auto face = Quiet<Obj>("gridFace");
        {
            difftest::NotCounted quiet;
            grid->faces[kIidGrid] = face.get();
        }
        for (uint32_t id : {uint32_t{WindowMessage::kKeyDown}, uint32_t{WindowMessage::kKeyUp},
                            uint32_t{WindowMessage::kMouseWheel}, uint32_t{WindowMessage::kCommand},
                            uint32_t{WindowMessage::kKeyChar}}) {
            WindowMessage message = Message(id);
            for (Obj *window : {static_cast<Obj *>(grid.get()), static_cast<Obj *>(&world.root), static_cast<Obj *>(nullptr)})
                Log(X(id) + " " + NameOf(U(window)) + ": " + N(panel.CallFace<bool>(0x16c, 3, window, &message)));
        }
        QuietReset(face);
        QuietReset(grid);
    });
}

namespace {
// What the panel does not handle itself reaches cGZWin's OnCommand.
void MakeActive(PanelSubject &panel)
{
    panel->mFlags |= cGZWin::kFlagActivated;
    panel.On<0, 165, 2>([](const uint32_t *a) { return Log("OnCommand(" + X(a[0]) + "," + X(a[1]) + ")"), Al(a[1] == 0x77); });
}
void Send(PanelSubject &panel, WindowMessage message)
{
    Log("message " + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + "," +
        X(static_cast<uint32_t>(message.param2)));
    Log("handled: " + N(panel.Call<bool>(3, &message)));
}
constexpr auto kClick = static_cast<uint32_t>(Component::kThumbnailClicked);
} // namespace

DIFF_TEST(cTSUICASComponent_DoMessage, 0x756fd2)
{
    for (bool catalog : {false, true})
        Compare<Component>(ctx, "messages", "OnCommand(", [&](PanelSubject &panel, PanelWorld &world) {
            Place(panel, world, {true, catalog});
            MakeActive(panel);
            StandInItems(panel);
            panel.On<0, 178, 1>([](const uint32_t *a) { return Log("OnCollectionSelected(" + X(a[0]) + ")"), 0u; });
            AddNames(panel->mItemNames, 9);
            panel->mItemsPerStep = 3;
            panel->mItemCount = 9;
            Send(panel, Message(Component::kScrollbarMoved, 0, 0x88, 1));
            LogPanel(*panel.get());
            for (uint32_t what : {static_cast<uint32_t>(Component::kCollectionSelected), kClick, 0x5u})
                for (uint32_t control : {0x77u, 0x78u}) Send(panel, Message(WindowMessage::kCommand, what, control));
            for (uint32_t what : {static_cast<uint32_t>(Component::kCollectionSelected), kClick})
                Send(panel, Message(0x1234, what, 0x77));
            panel->mFlags &= ~cGZWin::kFlagActivated;
        });
    // A click on a thumbnail with shift, each time without one of what it needs; 6 with all.
    for (int missing = 0; missing <= 6; ++missing)
        Compare<Component>(ctx, "shift click " + N(missing), missing == 6 ? "notify 1 'Sim Bin Sim Info:" : "OnCommand(",
                           [&](PanelSubject &panel, PanelWorld &world) {
            auto context = Quiet<ThumbnailContext>("context");
            auto outfit = Quiet<Outfit>();
            {
                difftest::NotCounted quiet;
                world.keysDown = {cRZKeyboard::kShift, cRZKeyboard::kControl};
            }
            world.showsHidden = missing != 0;
            world.testing = missing != 1;
            context->outfit = missing != 2 ? outfit.get() : nullptr;
            world.haveSegment = missing != 5;
            Place(panel, world);
            MakeActive(panel);
            if (missing != 3) panel->mContexts[0x77].Assign(missing != 4 ? context->get() : nullptr);
            Send(panel, Message(WindowMessage::kCommand, kClick, 0x77));
            panel->mContexts.clear();
            panel->mFlags &= ~cGZWin::kFlagActivated;
            QuietReset(context);
            QuietReset(outfit);
        });
    // With control; 3 with all it needs.
    for (int missing = 0; missing <= 3; ++missing)
        Compare<Component>(ctx, "control click " + N(missing), missing == 3 ? "thumbnails.Remove(0x11" : "OnCommand(",
                           [&](PanelSubject &panel, PanelWorld &world) {
            auto context = Quiet<ThumbnailContext>("context");
            {
                difftest::NotCounted quiet;
                world.keysDown = {cRZKeyboard::kControl};
            }
            if (missing != 0) context->cacheKey = kItem;
            Place(panel, world);
            MakeActive(panel);
            StandInItems(panel);
            panel->mImages[kItem].Assign(world.collection.As<cIGZBuffer>());
            panel->mImages[MakeKey(9, 9, 9, 9)].Assign(world.collection.As<cIGZBuffer>());
            if (missing != 1) panel->mContexts[0x77].Assign(missing != 2 ? context->get() : nullptr);
            Send(panel, Message(WindowMessage::kCommand, kClick, 0x77));
            LogPanel(*panel.get());
            panel->mContexts.clear();
            panel->mFlags &= ~cGZWin::kFlagActivated;
            QuietReset(context);
        });
}

// ---- the free helpers ------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_CurrentLotGroup, 0x54a380)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)()>(0x54a380);
    PanelWorld world(ctx);
    const auto check = [&](uint32_t expected) {
        const uint32_t a = original(), b = nTSUICAS::CurrentLotGroup();
        ++ctx.cases;
        if (a != b || a != expected) ctx.Fail("lot group: original %x, ours %x, expected %x", a, b, expected);
    };
    check(world.lotGroup);
    // With an empty cell the globals are asked for the controller; there is none.
    static Obj *nothing = nullptr;
    world.globals.GetObj<23>(nothing);
    world.cells.Set(0x10cc2a8, nullptr);
    check(0);
}
DIFF_TEST(cTSUICASComponent_IsLotOutfitKey, 0x54d600)
{
    const auto original = ctx.Original<bool(__cdecl *)(const Key *)>(0x54d600);
    PanelWorld world(ctx);
    int found = 0;
    for (uint32_t type : {0xac598eacu, 0xac598eadu})
        for (uint32_t group : {world.lotGroup, 1u})
            for (uint32_t instance : {0u, 7u})
                for (uint32_t resource : {0xb0858c5fu, 0u}) {
                    const Key key = MakeKey(type, group, instance, resource);
                    const bool a = original(&key), b = nTSUICAS::IsLotOutfitKey(&key);
                    found += a;
                    ++ctx.cases;
                    if (a != b) ctx.Fail("lot outfit key %s: original %d, ours %d", KeyText(key).c_str(), a, b);
                }
    if (found != 2) ctx.Fail("%d lot outfits", found);
}
DIFF_TEST(cTSUICASComponent_ProductBadgeImage, 0x74e919)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x74e919);
    for (uint32_t version = 0; version < 0x10000; version += version < 40 ? 1 : 251) {
        const uint32_t a = original(0xabcd0000u | version), b = nTSUICAS::ProductBadgeImage(static_cast<uint16_t>(version));
        ++ctx.cases;
        if (a != b) ctx.Fail("badge of %u: original %x, ours %x", version, a, b);
    }
}
DIFF_TEST(cTSUICASComponent_CategoryName, 0x74e78f)
{
    const auto original = ctx.Original<const char *(__cdecl *)(uint32_t)>(0x74e78f);
    std::vector<uint32_t> values = {0, 3, 5, 0xffffffff};
    for (int i = 0; i < 32; ++i) values.push_back(1u << i);
    for (uint32_t value : values) {
        const char *const a = original(value), *const b = nTSUICAS::CategoryName(value);
        ++ctx.cases;
        if (std::string(a ? a : "(null)") != (b ? b : "(null)"))
            ctx.Fail("category %x: original %s, ours %s", value, a ? a : "(null)", b ? b : "(null)");
    }
}
DIFF_TEST(cTSUICASComponent_CategoryNameToText, 0x74ca54)
{
    const PanelStands stands;
    const auto original = ctx.Original<void(__cdecl *)(uint32_t, cRZString *)>(0x74ca54);
    for (int i = 0; i < 13; ++i) {
        cRZString a("old"), b("old");
        original(1u << i, &a);
        nTSUICAS::CategoryNameToText(1u << i, &b);
        ++ctx.cases;
        if (a.mString != b.mString || a.mString.empty())
            ctx.Fail("category %d: original '%s', ours '%s'", i, a.mString.c_str(), b.mString.c_str());
    }
}
