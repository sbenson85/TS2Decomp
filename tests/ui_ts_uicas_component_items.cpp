// Differential tests for the items of nTSUICAS::cTSUICASComponent (src/ui/cTSUICASComponent.h): its collections and custom
// content, thumbnails and pages. The rest of the class is tests/ui_ts_uicas_component.cpp's, with what is stood in.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x756f75 (OnScrollbarMoved) compares the page unsigned with the page shown; ours compares signed. A scroll bar's value
//     is not negative (0x758e51 sets its least value to 0); negative pages are not run.
//   - 0x758e51 (UpdatePager), 0x7593d6 (Scroll) and 0x756f75 take the counts as they are; only counts of 0 and up are run.
//   - 0x758281 (RemoveFromCollection) and 0x7580a7 (DeleteCustomContent) read through a null toolbar once they ask their
//     question; not run without the toolbar there.
//   - 0x757f12 (AddToCollection, once its dialog is there), 0x7580a7 and 0x7588f7 (Update, with a picture just drawn) read
//     through a null editor; not run without one.
//   - 0x757420 (TakeThumbnailWindows) keeps the area of a script without a window as the stack had it; ours keeps zeros. It
//     is not compared then, and nothing reads it (such a set is never used again).
//   - 0x757836 (DescribeContext) reads through a null context; not run with one.
#include "ui_ts_uicas_component_panel_fx.h"

#include <functional>

using namespace uipanelfx;

// ---- collections and custom content ----------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_GetCollectionTypes, 0x757dfc)
{
    for (bool catalog : {false, true})
        Compare<Component>(ctx, "collection types", catalog ? "types 0x40" : "types 0x0",
                           [&](PanelSubject &panel, PanelWorld &world) {
                               Place(panel, world, {true, catalog});
                               Log("types " + X(panel.Call<uint32_t>(173)));
                           });
}
DIFF_TEST(cTSUICASComponent_IsCollectionTabSelected, 0x756ac3)
{
    for (bool catalog : {false, true})
        Compare<Component>(ctx, "collection tab", catalog ? "0x6cfd0001: 1" : "0x6cfd0001: 0",
                           [&](PanelSubject &panel, PanelWorld &world) {
                               Place(panel, world, {true, catalog});
                               for (uint32_t tab : {0u, Component::kAllItemsTab, Component::kCollectionTab}) {
                                   panel->mTabs.mSelected = tab;
                                   Log(X(tab) + ": " + N(panel.Call<bool>(174)));
                               }
                           });
}
DIFF_TEST(cTSUICASComponent_IsDeletable, 0x756a88)
{
    for (int i = 0; i < 3; ++i)
        Compare<Component>(ctx, "deletable", "deletable " + N(i == 2), [&](PanelSubject &panel, PanelWorld &world) {
            Place(panel, world);
            if (i == 0) panel->mCASSystem = nullptr;
            world.deletable = i != 1;
            Log("deletable " + N(panel.Fn<bool>(0x756a88, &kItem)));
        });
}

DIFF_TEST(cTSUICASComponent_UpdateButtons, 0x7590e3)
{
    for (int mask = 0; mask < 256; ++mask) {
        const auto has = [mask](int bit) { return (mask >> bit & 1) != 0; };
        const bool buttons = mask % 11 != 0; // the buttons are not there in a few runs
        Compare<Component>(ctx, "buttons " + N(mask), "updated", [&](PanelSubject &panel, PanelWorld &world) {
            auto deleteButton = Quiet<TabButton>("delete", Component::kDeleteButton);
            auto removeButton = Quiet<TabButton>("remove", Component::kRemoveFromCollectionButton);
            auto addButton = Quiet<TabButton>("add", Component::kAddToCollectionButton);
            if (buttons) {
                difftest::NotCounted quiet;
                world.root.children = {deleteButton.get(), removeButton.get(), addButton.get()};
            }
            Place(panel, world, {true, has(0)});
            SelectItem(panel, has(1) ? &kItem : nullptr);
            panel->mTabs.mSelected = has(2) ? Component::kCollectionTab : Component::kAllItemsTab;
            world.collectionCount = has(3) ? 2 : 0;
            if (has(4)) AddNames(panel->mItemNames, 1);
            if (has(5)) AddNames(panel->mPageNames, 1);
            world.deletable = has(6);
            if (mask == 0xf3) panel->mPanels.emplace_back(nullptr);
            panel.Call<void>(has(7) ? 176 : 175);
            Log("updated");
            QuietReset(deleteButton);
            QuietReset(removeButton);
            QuietReset(addButton);
            difftest::NotCounted quiet;
            world.root.children.clear();
        });
    }
}

DIFF_TEST(cTSUICASComponent_OnTabEntered, 0x758472)
{
    for (int i = 0; i < 6; ++i) {
        const char *const expected = i == 0   ? "catalog.Deselect(false)"
                                     : i == 1 ? "catalog.SelectFirstWithoutItem(false)"
                                              : "panel:";
        Compare<Component>(ctx, "tab entered " + N(i), expected, [&](PanelSubject &panel, PanelWorld &world) {
            const uint32_t tab = i == 1 ? Component::kCollectionTab : i == 2 ? 0x6cfd0002u : Component::kAllItemsTab;
            Place(panel, world, {true, i != 3});
            StandInItems(panel);
            panel->mTabs.mSelected = i == 4 ? Component::kCollectionTab : tab;
            panel->mTabs.mIsSwitching = i != 5;
            panel->mFirstItem = 5;
            panel.Call<void>(177, tab);
            LogPanel(*panel.get());
        });
    }
}
DIFF_TEST(cTSUICASComponent_OnCollectionSelected, 0x75843e)
{
    for (bool selected : {false, true})
        Compare<Component>(ctx, "collection selected", selected ? "RefreshItems" : "catalog.SelectFirstWithoutItem(false)",
                           [&](PanelSubject &panel, PanelWorld &world) {
                               Place(panel, world);
                               StandInItems(panel);
                               if (!selected) world.selectedCollection = nullptr;
                               panel.Call<void>(178, 0x99u);
                               LogPanel(*panel.get());
                           });
}

DIFF_TEST(cTSUICASComponent_AddToCollection, 0x757f12)
{
    const char *const kExpected[] = {"add item 0x11/0x22/0x33/0x44 of collection",
                                     "toolbar.ShowDialog(text 14,text 4,0,0,null)",
                                     "toolbar.ShowDialog(text 14,text 4,0,0,null)",
                                     "end",
                                     "end",
                                     "end",
                                     "selectDialog.SetTypeMask(0x100)",
                                     "selectDialog.SetTypeMask(0x100)",
                                     "selectDialog.SetTypeMask(0x100)",
                                     "end"};
    for (int i = 0; i < 10; ++i)
        Compare<Component>(ctx, "add to collection " + N(i), kExpected[i], [&](PanelSubject &panel, PanelWorld &world) {
            Place(panel, world, {true, i != 1 && i != 9});
            SelectItem(panel, i != 2 ? &kItem : nullptr);
            world.showsHidden = i == 0;
            if (i == 3) {
                world.haveServices = false;
                world.cells.Set(0x10cc2a0, nullptr);
            }
            if (i == 4) world.dialogsObj = nullptr;
            if (i == 5) world.selectDialogObj = nullptr;
            if (i == 6) world.dialogRuns = false;
            if (i == 7) world.dialogCollection = nullptr;
            if (i == 8) world.collectionsObj = nullptr;
            if (i == 9) world.cells.Set(0x10cc28c, nullptr);
            panel.Call<void>(179, 0x99u);
            Log("end");
        });
}

DIFF_TEST(cTSUICASComponent_RemoveFromCollection, 0x758281)
{
    const char *const kExpected[] = {"remove item 0x11/0x22/0x33/0x44 of collection",
                                     "toolbar.ShowDialog(text 15,text 4,0,0,null)",
                                     "end",
                                     "end",
                                     "toolbar.ShowDialog(text 22,text 21,",
                                     "end",
                                     "end",
                                     "remove item",
                                     "end"};
    for (int i = 0; i < 9; ++i)
        Compare<Component>(ctx, "remove from collection " + N(i), kExpected[i], [&](PanelSubject &panel, PanelWorld &world) {
            Place(panel, world, {true, i != 2});
            StandInItems(panel);
            SelectItem(panel, i != 1 ? &kItem : nullptr);
            panel->mTabs.mSelected = i != 3 ? Component::kCollectionTab : Component::kAllItemsTab;
            world.dialogAnswer = i == 4 ? 0x53018149u : 0x53018148u;
            if (i == 5) world.selectedCollection = nullptr;
            if (i == 6) world.collectionsObj = nullptr;
            world.itemRemoved = i != 7;
            if (i == 8) {
                world.haveServices = false;
                world.cells.Set(0x10cc2a0, nullptr);
            }
            panel.Call<void>(180, 0x99u);
            Log("end");
            LogPanel(*panel.get());
        });
}

DIFF_TEST(cTSUICASComponent_DeleteCustomContent, 0x7580a7)
{
    const char *const kExpected[] = {"editor.OnContentDeleted(0x11/",
                                     "toolbar.ShowDialog(text 15,text 4,0,0,null)",
                                     "end",
                                     "end",
                                     "toolbar.ShowDialog(text 24,text 23,",
                                     "editor.MarkChanged(-1)",
                                     "thumbnails.Remove(0xc7e9a76/0x7000001/0x3/0xb0858c5f)",
                                     "toolbar.ShowDialog(ask,name,"};
    for (int i = 0; i < 8; ++i)
        Compare<Component>(ctx, "delete " + N(i), kExpected[i], [&](PanelSubject &panel, PanelWorld &world) {
            Place(panel, world, {true, i != 5});
            const Key key = i == 6 ? MakeKey(0xac598eac, world.lotGroup, 3, 0xb0858c5f) : kItem;
            SelectItem(panel, i != 1 ? &key : nullptr);
            world.deletable = i != 2;
            panel->mTabs.mSelected = i == 3 || i == 5 ? Component::kCollectionTab : Component::kAllItemsTab;
            world.dialogAnswer = i == 4 ? 0x53018149u : 0x53018148u;
            if (i == 7) {
                panel->mTexts[Component::kDeleteTitleText].mString = "name";
                panel->mTexts[Component::kDeleteQuestionText].mString = "ask";
            }
            panel.Call<void>(181, 0x99u);
            Log("end");
            LogPanel(*panel.get());
        });
}

DIFF_TEST(cTSUICASComponent_GetConfirmationText, 0x757e0e)
{
    Compare<Component>(ctx, "confirmation text", "0x50b279da 'text 23'", [](PanelSubject &panel, PanelWorld &world) {
        const auto ask = [&](uint32_t id) {
            alignas(cRZString) uint8_t memory[sizeof(cRZString)];
            auto *const text = panel.Fn<cRZString *>(0x757e0e, memory, id);
            Log(X(id) + " '" + text->ToChar() + "'");
            text->~cRZString();
        };
        panel->mTexts[4].mString = "own";
        for (uint32_t id : {4u, 5u, Component::kDeleteTitleText, Component::kDeleteQuestionText, Component::kDeleteTitleText})
            ask(id);
        LogPanel(*panel.get());
        panel->mTexts.clear();
        {
            difftest::NotCounted quiet;
            world.Text_(0x7f549c7f, 0x8c, 0x17, ""); // an empty text is not kept
        }
        ask(Component::kDeleteTitleText);
        LogPanel(*panel.get());
    });
}

// ---- thumbnails ------------------------------------------------------------------------------------------------------

namespace {
// The control set of the script goes with the scenario: what the world watches is counted before that.
void EndScript(PanelWorld &world, std::unique_ptr<ThumbnailScript> &script)
{
    world.LogReferences();
    difftest::NotCounted quiet;
    world.watched.clear();
    world.script = nullptr;
    script.reset();
}
} // namespace

DIFF_TEST(cTSUICASComponent_TakeThumbnailWindows, 0x757420)
{
    for (int i = 0; i < 7; ++i)
        Compare<Component>(ctx, "thumbnail windows " + N(i), i == 1 ? "taken 0" : "taken 1",
                           [&](PanelSubject &panel, PanelWorld &world) {
            auto script = Quiet<ThumbnailScript>();
            const auto take = [&](uint32_t iid) {
                Obj *out = nullptr;
                const bool taken = panel.Fn<bool>(0x757420, 0x123u, iid, &out);
                Log("taken " + N(taken) + " " + NameOf(U(out)) + ", " +
                    N(static_cast<int32_t>(panel->mThumbnailWindows[0x123].size())) + " kept");
                for (const auto &windows : panel->mThumbnailWindows[0x123])
                    Log("windows " + NameOf(U(windows.mControls.Get())) + ", " + NameOf(U(windows.mFrame.Get())) + ", " +
                        (script->first ? N(windows.mArea.left) + "," + N(windows.mArea.top) + "," + N(windows.mArea.right) + "," +
                                             N(windows.mArea.bottom)
                                       : "no window"));
                if (out) --out->refs;
            };
            {
                difftest::NotCounted quiet;
                if (i == 1) world.script = nullptr;
                if (i == 2) script->byId.clear();
                if (i == 3) script->picture.window.faces.erase(kIidBitmap);
            }
            if (i == 4) script->picture.image = nullptr;
            if (i == 5) script->first = nullptr;
            take(cIGZScriptableControlSet::kIID);
            script->frame.window.left = 100; // moved since; its place is the script's again
            if (i == 6) script->frame.window.parent = &world.root;
            take(cIGZScriptableControlSet::kIID);
            take(0x1234);
            panel->mThumbnailWindows.clear();
            EndScript(world, script);
        });
}

DIFF_TEST(cTSUICASComponent_AddThumbnail, 0x756ae6)
{
    struct Case {
        const char *name;
        bool toggles, on;
        uint16_t product;
        bool custom;
        int missing;
    };
    const Case kCases[] = {
        {"plain", false, false, 0, false, 0},           {"pushed", true, true, 1, false, 0},
        {"up", true, false, 4, false, 0},               {"custom", false, true, 4, true, 0},
        {"custom base", false, true, 0, true, 0},       {"unknown pack", false, false, 0xffff, false, 0},
        {"first pack", false, false, 2, false, 0},      {"no script", false, false, 0, false, 1},
        {"no window", false, false, 0, false, 2},       {"no rectangle", false, false, 0, false, 3},
        {"no button", true, true, 3, false, 4},         {"no button face", false, false, 3, false, 5},
        {"no badges", false, false, 3, false, 6},       {"no badge bitmap", false, false, 3, false, 7},
        {"no badge image", false, false, 3, false, 8},  {"no picture", false, false, 3, false, 9},
        {"no bitmap", false, false, 3, false, 10},      {"button id 9", true, false, 3, false, 11},
        {"nothing to draw", false, false, 3, false, 12},
    };
    for (const Case &c : kCases)
        Compare<Component>(ctx, std::string("add thumbnail, ") + c.name, "added", [&](PanelSubject &panel, PanelWorld &world) {
            auto script = Quiet<ThumbnailScript>();
            auto context = Quiet<ThumbnailContext>("context");
            auto image = Quiet<Buffer>("image", 8u, 8u);
            Place(panel, world);
            {
                difftest::NotCounted quiet;
                script->frame.window.id = 0;
                switch (c.missing) {
                case 1: world.script = nullptr; break;
                case 2: script->first = nullptr; break;
                case 3: script->frame.window.faces.erase(kIidFlatRect); break;
                case 4: script->frame.window.children.clear(); break;
                case 5: script->button.window.faces.erase(kIidButton); break;
                case 6: script->byId = {{6, &script->picture.window}}; break;
                case 7: script->packBadge.window.faces.erase(kIidBitmap); break;
                case 8: world.missingImages = {0xabbb0002u}; break;
                case 9: script->byId.erase(6); break;
                case 10: script->picture.window.faces.erase(kIidBitmap); break;
                case 11: script->frame.window.id = script->button.window.id = 9; break;
                default: break;
                }
            }
            const cRZString name("name"), tooltip("tip");
            Obj *out = nullptr;
            const bool nothing = c.missing == 12;
            panel.Call<void>(182, &name, 0x88u, Junk(c.toggles), Junk(c.on), 0x123u, &out, nothing ? nullptr : context->get(),
                             &tooltip, 0xabcd0000u | c.product, nothing ? nullptr : image.get(), Junk(c.custom));
            Log("added " + NameOf(U(out)));
            if (out) --out->refs;
            LogPanel(*panel.get());
            for (const Pending &pending : panel->mPendingThumbnails) LogPending(pending);
            for (const auto &kept : panel->mContexts) Log("context " + X(kept.first) + " " + NameOf(U(kept.second.Get())));
            panel->mPendingThumbnails.clear();
            panel->mContexts.clear();
            panel->mThumbnailWindows.clear();
            QuietReset(context);
            QuietReset(image);
            EndScript(world, script);
        });
}

namespace {
struct UpdateParts {
    ThumbnailContext context{"context"}, other{"other"};
    TabButton button{"button", 2};
    Picture picture{"picture", 3}, picture2{"picture2", 4}, picture3{"picture3", 5};
    Buffer image{"image", 100, 50}, large{"large", 128, 128}, wide{"wide", 100, 51}, narrow{"narrow", 99, 50},
        mask{"mask", 4, 4};
    Outfit outfit;
    InnerPanel panelA{"panelA"}, panelB{"panelB"};

    UpdateParts()
    {
        for (Picture *p : {&picture, &picture2, &picture3}) p->image = &mask;
    }
    void LogReferences() const
    {
        for (const Obj *object : std::initializer_list<const Obj *>{&context, &other, &button, &picture, &picture2, &picture3,
                                                                    &image, &large, &wide, &narrow, &mask, &outfit})
            if (object->refs != 0) Log(object->name + " has " + N(object->refs) + " references");
    }
};
void Add(PanelSubject &panel, ThumbnailContext *context, TabButton *button, Picture *picture, Buffer *image)
{
    panel->mPendingThumbnails.emplace_back(context ? context->get() : nullptr, nullptr,
                                           button ? button->As<cIGZWinBtn>() : nullptr,
                                           picture ? picture->As<cIGZWinBitmap>() : nullptr,
                                           image ? image->As<cIGZBuffer>() : nullptr);
}
} // namespace

DIFF_TEST(cTSUICASComponent_Update, 0x7588f7)
{
    using Build = std::function<void(PanelSubject &, PanelWorld &, UpdateParts &)>;
    const auto run = [&ctx](const std::string &what, const std::string &expected, const Build &build) {
        Compare<Component>(ctx, "update, " + what, expected, [&](PanelSubject &panel, PanelWorld &world) {
            auto parts = Quiet<UpdateParts>();
            Place(panel, world);
            StandInButtons(panel);
            world.drawn = &parts->image;
            build(panel, world, *parts);
            for (int i = 0; i < 2; ++i) {
                Log("updated: " + N(panel.CallFace<bool>(kFace, 5, 0x55u)));
                LogPanel(*panel.get());
            }
            panel->mPendingThumbnails.clear();
            panel->mImages.clear();
            panel->mPanels.clear();
            parts->LogReferences();
            difftest::NotCounted quiet;
            parts.reset();
        });
    };
    run("inactive", "updated: 1", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        panel->mIsActive = false;
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
    });
    run("hidden", "updated: 1", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        panel->mFlags &= ~1u;
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
    });
    for (int failing : {0, 1, 2})
        run("panels inside", "panelB.Update(85)", [failing](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
            parts.panelA.ok = failing != 1;
            parts.panelB.ok = failing != 2;
            panel->mPanels.emplace_back(parts.panelA.get());
            panel->mPanels.emplace_back(nullptr);
            panel->mPanels.emplace_back(parts.panelB.get());
        });
    for (bool have : {false, true})
        run("one drawn", have ? "draw context" : "editor.MarkChanged(1)",
            [have](PanelSubject &panel, PanelWorld &world, UpdateParts &parts) {
                parts.context.cacheKey = kItem;
                world.haveThumbnail = have;
                Add(panel, &parts.context, &parts.button, &parts.picture, nullptr);
            });
    run("not kept", "picture.SetImage(image)", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
    });
    run("nothing drawn", "picture.win.Hide", [](PanelSubject &panel, PanelWorld &world, UpdateParts &parts) {
        world.drawn = nullptr;
        parts.context.cacheKey = kItem;
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
    });
    run("no context", "picture.SetImage(fitted(large,100,50))", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        Add(panel, nullptr, &parts.button, &parts.picture, &parts.large);
        Add(panel, nullptr, nullptr, &parts.picture2, &parts.wide);
        Add(panel, nullptr, nullptr, &parts.picture2, &parts.narrow);
        Add(panel, nullptr, nullptr, &parts.picture3, nullptr);
        Add(panel, nullptr, nullptr, nullptr, &parts.image);
    });
    run("a picture of its own", "picture.SetImage(image)", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        parts.context.cacheKey = kItem;
        Add(panel, &parts.context, nullptr, &parts.picture, &parts.image);
    });
    run("the same picture twice", "picture2.SetImage(image)", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        parts.context.cacheKey = parts.other.cacheKey = kItem;
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
        Add(panel, &parts.other, nullptr, &parts.picture2, nullptr);
    });
    run("two pictures", "draw other", [](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
        parts.context.cacheKey = kItem;
        parts.other.cacheKey = MakeKey(0x11, 0x22, 0x33, 0x45);
        Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
        Add(panel, &parts.other, nullptr, &parts.picture2, nullptr);
    });
    for (uint32_t limit : {0u, 1u, 2u})
        run("at most " + N(static_cast<int32_t>(limit)), "updated: 1",
            [limit](PanelSubject &panel, PanelWorld &, UpdateParts &parts) {
                panel->mThumbnailsPerUpdate = limit;
                parts.context.cacheKey = kItem;
                panel->mImages[kItem].Assign(parts.image.As<cIGZBuffer>());
                Add(panel, &parts.context, nullptr, &parts.picture, nullptr);
                for (Picture *picture : {&parts.picture2, &parts.picture3, &parts.picture, &parts.picture2})
                    Add(panel, &parts.other, nullptr, picture, nullptr);
            });
    // The testers' tooltips.
    for (int i = 0; i < 7; ++i) {
        const char *const expected = i == 0   ? "button.SetTooltip(sims/file.package)"
                                     : i == 1 ? "button.SetTooltip(old\nsims/file.package)"
                                              : "updated: 1";
        run("tooltip " + N(i), expected, [i](PanelSubject &panel, PanelWorld &world, UpdateParts &parts) {
            parts.context.outfit = i != 6 ? &parts.outfit : nullptr;
            {
                difftest::NotCounted quiet;
                parts.button.tooltip = i == 1 ? "old" : i == 2 ? "x\nSims/file.package" : "";
            }
            world.testing = i != 3;
            world.showsHidden = i != 4;
            Add(panel, &parts.context, i != 5 ? &parts.button : nullptr, &parts.picture, nullptr);
        });
    }
}

DIFF_TEST(cTSUICASComponent_DescribeContext, 0x757836)
{
    struct Describe {
        ThumbnailContext context{"context"};
        Outfit outfit;
        Tone overlay{"overlay", MakeKey(1, 2, 3, 4)}, second{"second", MakeKey(1, 2, 3, 5)};
        Tone red{"red", MakeKey(0, 0, 0, 1)}, unnamed{"", MakeKey(0, 0, 0, 2)}, other{"other", MakeKey(0, 0, 0, 3)};
        SkinEntry entry;
    };
    using Build = std::function<void(PanelWorld &, Describe &)>;
    const auto run = [&ctx](const std::string &what, const std::string &expected, const Build &build) {
        Compare<Component>(ctx, "describe, " + what, expected, [&](PanelSubject &panel, PanelWorld &world) {
            auto things = Quiet<Describe>();
            Place(panel, world);
            {
                difftest::NotCounted quiet;
                build(world, *things);
            }
            cRZString text("old");
            panel.Fn<void>(0x757836, things->context.get(), &text);
            Log("described '" + text.mString + "', entry " + N(things->entry.refs));
            difftest::NotCounted quiet;
            things.reset();
        });
    };
    run("no overlay", "find overlays", [](PanelWorld &, Describe &things) { things.context.kind = 0; });
    run("overlay", "described 'overlay'", [](PanelWorld &world, Describe &things) {
        things.context.kind = 0;
        world.overlays = {&things.overlay, &things.second};
    });
    run("sim", "described 'sims/file.package'",
        [](PanelWorld &, Describe &things) { things.context.outfit = &things.outfit; });
    run("sim without a file", "described 'old'", [](PanelWorld &world, Describe &things) {
        things.context.outfit = &things.outfit;
        world.haveSegment = false;
    });
    run("sim without an outfit", "described 'old'", [](PanelWorld &, Describe &) {});
    run("another kind", "described 'old'", [](PanelWorld &, Describe &things) { things.context.kind = 3; });
    run("no entry", "described 'old'", [](PanelWorld &, Describe &things) { things.context.kind = 2; });

    struct EntryCase {
        uint32_t category;
        Key hair, skin;
        const char *expected;
    };
    const Key red = MakeKey(0, 0, 0, 1), unnamed = MakeKey(0, 0, 0, 2), other = MakeKey(0, 0, 0, 3), none = MakeKey(7, 7, 7, 7);
    const EntryCase kEntries[] = {
        {0x1fff, {}, {}, "*All*"},
        {0x0fff, red, other, "Haircolor: red"},
        {0x1ffe, other, red, "Skintone: red"},
        {0xe021, unnamed, unnamed, "Casual1 Formal"},
        {0, none, none, "Categories: ()"},
    };
    for (const EntryCase &c : kEntries)
        run("entry " + X(c.category), c.expected, [&](PanelWorld &world, Describe &things) {
            things.context.kind = 2;
            things.entry.category = c.category;
            things.entry.hairTone = c.hair;
            things.entry.skinTone = c.skin;
            world.entry = &things.entry;
            world.hairTones = {&things.other, &things.red, &things.unnamed};
            world.skinTones = {&things.unnamed, &things.other, &things.red};
        });
}

// ---- pages -----------------------------------------------------------------------------------------------------------

namespace {
struct Pager {
    TabButton next{"next", 0x31}, previous{"previous", 0x32};
    Scrollbar bar{"bar", 0x33};
    void LogReferences() const
    {
        Log("references " + N(next.refs + next.window.refs) + "," + N(previous.refs + previous.window.refs) + "," +
            N(bar.refs + bar.window.refs));
    }
};
struct PageCase {
    int items, count, perStep, first;
};
std::vector<PageCase> PageCases()
{
    std::vector<PageCase> cases;
    for (int items : {0, 1, 5, 9})
        for (int perStep : {0, 1, 3, 4, 9, 10})
            for (int first : {0, 1, 3, 8}) cases.push_back({items, items, perStep, first});
    cases.push_back({4, 9, 3, 3});
    cases.push_back({9, 4, 3, 3});
    return cases;
}
std::string CaseName(const PageCase &c) { return N(c.items) + "/" + N(c.perStep) + " from " + N(c.first); }
template <class Scenario>
void ComparePages(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    Compare<Component>(ctx, what, expected, [&](PanelSubject &panel, PanelWorld &world) {
        auto pager = Quiet<Pager>();
        {
            difftest::NotCounted quiet;
            world.root.children = {&pager->next, &pager->previous, &pager->bar};
        }
        Place(panel, world);
        StandInItems(panel);
        scenario(panel, *pager);
        pager->LogReferences();
        difftest::NotCounted quiet;
        world.root.children.clear();
        pager.reset();
    });
}
} // namespace

DIFF_TEST(cTSUICASComponent_UpdatePager, 0x758e51)
{
    uint32_t i = 0;
    for (const PageCase &c : PageCases()) {
        ++i;
        ComparePages(ctx, "pager " + CaseName(c), "panel:", [&](PanelSubject &panel, Pager &pager) {
            AddNames(panel->mItemNames, c.items);
            AddNames(panel->mPageNames, 2);
            panel->mPendingThumbnails.emplace_back(nullptr, nullptr, nullptr, nullptr, nullptr);
            panel->mFirstItem = c.first;
            for (Win *window : {&pager.next.window, &pager.previous.window, &pager.bar.window}) window->flags = i % 2;
            // Some without one of the controls (none is 0, also with a window of that id), and one whose scroll bar is none.
            if (i % 9 == 0) pager.bar.window.id = 0;
            panel.Fn<void>(0x758e51, c.count, c.perStep, i % 7 ? 0x31u : 0u, i % 5 ? 0x32u : 0u,
                           i % 9 == 0 ? 0u : i % 9 == 1 ? 0x31u : 0x33u);
            LogPanel(*panel.get());
        });
    }
}
DIFF_TEST(cTSUICASComponent_Scroll, 0x7593d6)
{
    for (const PageCase &c : PageCases())
        for (bool forward : {false, true})
            ComparePages(ctx, "scroll " + CaseName(c) + (forward ? " on" : " back"), "RefreshItems",
                         [&](PanelSubject &panel, Pager &) {
                             AddNames(panel->mItemNames, c.items);
                             panel->mFirstItem = c.first;
                             panel.Fn<void>(0x7593d6, c.perStep, Junk(forward), 0x31u, 0x32u, 0x33u);
                             LogPanel(*panel.get());
                         });
}
DIFF_TEST(cTSUICASComponent_OnScrollbarMoved, 0x756f75)
{
    for (const PageCase &c : PageCases())
        for (int page : {0, 1, 2, 3, 9})
            ComparePages(ctx, "scroll bar " + CaseName(c) + " to " + N(page), "panel:", [&](PanelSubject &panel, Pager &) {
                AddNames(panel->mItemNames, c.items);
                panel->mFirstItem = c.first;
                panel->mItemsPerStep = c.perStep;
                panel->mItemCount = c.count;
                panel->mNextButtonId = 0x31;
                panel->mPreviousButtonId = 0x32;
                panel.Fn<void>(0x756f75, 0x33u, page);
                LogPanel(*panel.get());
            });
}
