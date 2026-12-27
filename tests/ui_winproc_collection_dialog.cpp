// Differential tests for the dialog that makes or changes a collection:
//   - cTSWinProcCollectionDialog (0x190 bytes, vtable 0xdffea0, +8 0xdfff5c, +0xc 0xdfff70, +0x160 0xdfff84)
//   - cTSWinProcIconThumbnail    (0x24 bytes, vtable 0xdfffd4, +8 0xe0003c), one of the pictures in it
//
// The world is tests/ui_winproc_collection_dialogs_fx.h; the text field's window procedure is a fake there.
//
// Narrowings:
//   - 0x7b9b20: the count of the pictures and the selected one, which the original leaves unset, are set alike on both sides
//     before a scenario. The game writes them at 0x7ba26c before it reads them.
//   - 0x7ba77b: a button for a kind of lot is only pressed in a dialog that has both: the original reads through them at
//     0x7ba7bd and 0x7ba815. Only the script of the dialog for lots has the buttons, and it has both.
// testselect: src/ui/CollectionDialogParts.size.cpp
#include "ui_winproc_collection_dialogs_fx.h"
#include "vt_pairs.h"

#include "ui/cTSWinProcCollectionDialog.h"
#include "ui/cTSWinProcIconThumbnail.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>

using Dialog = cTSWinProcCollectionDialog;
using Icon = cTSWinProcIconThumbnail;

namespace invfx {

template <> const Facts &FactsFor<Dialog>()
{
    static const Facts facts{Dialog::kSize, 0x7b9b20, 0x7b9bf3, false, &cTSWinProcCollectionDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 46},
                              {8, Dialog::kOriginalGridVTable, 4},
                              {0xc, Dialog::kOriginalMsgTargetVTable, 4},
                              {0x160, Dialog::kOriginalFaceVTable, 10}}};
    return facts;
}
template <> const Facts &FactsFor<Icon>()
{
    static const Facts facts{Icon::kSize, 0x7b9ba6, 0x7b9c76, false, nullptr,
                             {{0, Icon::kOriginalVTable, 25}, {8, Icon::kOriginalFaceVTable, 8}}};
    return facts;
}

} // namespace invfx

using namespace colldlg;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCollectionDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcCollectionDialog+8", Dialog::kOriginalGridVTable, &Dialog::OwnGridVTable},
    {"cTSWinProcCollectionDialog+12", Dialog::kOriginalMsgTargetVTable, &Dialog::OwnMsgTargetVTable},
    {"cTSWinProcCollectionDialog+352", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcIconThumbnail+0", Icon::kOriginalVTable, &Icon::OwnVTable},
    {"cTSWinProcIconThumbnail+8", Icon::kOriginalFaceVTable, &Icon::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0x160, kIconFace = 8;
constexpr uint32_t kHousing = 0x100, kShops = 0x400;
constexpr uint32_t kIn = 0xa4, kElsewhere = 0xa5; // the two parts of the window
constexpr int32_t kCASPanelMode = 1;

// ---- the pictures ----------------------------------------------------------------------------------------------------

void LogIcon(Tested<Icon> &icon)
{
    const Icon &i = *icon.get();
    Log(Names({i.mWindow.Get(), i.mPicture.Get(), i.mPictureImage.Get(), i.mButton.Get(), i.mCollections.Get()}) + ", icon " +
        N(static_cast<int32_t>(i.mIndex)) + " " + N(icon.CallFace<int32_t>(kIconFace, 4)) + ", window " +
        NameOf(icon.CallFace<uint32_t>(kIconFace, 7)));
}
void UseIcon(Tested<Icon> &icon, DialogParts &parts)
{
    CellPanel &panel = parts.world.AddPanel();
    const auto uses = [&] {
        for (const uint32_t index : {3u, 1u, 77u}) {
            icon.CallFace<void>(kIconFace, 3, index);
            LogIcon(icon);
        }
        icon.CallFace<void>(kIconFace, 6);
        for (const bool selected : {true, false, true}) icon.CallFace<void>(kIconFace, 5, fuzz::DirtyBool(selected));
    };
    Log("not attached");
    Attach(icon, nullptr);
    uses();
    for (int i = 0; i < 2; ++i) {
        Attach(icon, &panel.window);
        LogIcon(icon);
        uses();
        for (const uint32_t button : {1u, 2u, 0u}) {
            Tell(icon, 13, &panel.window, WindowMessage::kCommand, kButtonClicked, button);
            Tell(icon, 13, &panel.window, WindowMessage::kCommand, kButtonClicked + 1, button);
        }
        if (i == 1) Detach(icon, &panel.window);
        LogIcon(icon);
    }
}

// 0x7b9ba6, 0x7b9c76, 0x7b9d35, 0x7ba179, 0x7ba33e, 0x7ba1be, 0x7ba963, 0x7ba9cd and the folded slots of the face
DIFF_TEST(cTSWinProcIconThumbnail_Use, 0x7ba61a)
{
    DialogStands stands;
    CheckInterfaces<Icon>(ctx, "icon", {cITSWinProcIconThumbnail::kIid});
    const std::function<void(Icon &, World &)> fill = [](Icon &icon, World &world) {
        Fill(world, icon.mWindow, "window"), Fill(world, icon.mPicture, "picture"), Fill(world, icon.mPictureImage, "image");
        Fill(world, icon.mButton, "button"), Fill(world, icon.mCollections, "collections");
    };
    CheckDeleting<Icon>(ctx, "icon", fill);
    CheckLifetime<Icon>(ctx, "icon", fill, [](const Icon &icon) {
        Log("new:" + Names({icon.mWindow.Get(), icon.mPicture.Get(), icon.mPictureImage.Get(), icon.mButton.Get(),
                            icon.mCollections.Get()}) +
            " " + N(static_cast<int32_t>(icon.mIndex)));
    });
    const auto without = [](uint32_t id) {
        return [id](DialogParts &parts) {
            parts.world.tweakPanel = [id, add = parts.world.tweakPanel](CellPanel &panel) {
                add(panel);
                if (Obj *const child = panel.window.Find(id, false)) panel.Remove(*child);
            };
        };
    };
    CompareDialogs<Icon>(ctx, "icon", "SetImage(blank)", kPlain, &UseIcon);
    CompareDialogs<Icon>(ctx, "icon without its picture", "attached 1", without(Icon::kPicture), &UseIcon);
    CompareDialogs<Icon>(ctx, "icon without its button", "ResampleBuffer(", without(Icon::kButton), &UseIcon);
    CompareDialogs<Icon>(ctx, "icon without an image", "attached 1", [](DialogParts &parts) { parts.hasBlank = false; }, &UseIcon);
    CompareDialogs<Icon>(ctx, "icon whose image fails", "blank.Init", [](DialogParts &parts) { parts.blankInits = false; },
                         &UseIcon);
    CompareDialogs<Icon>(ctx, "icon that isn't resampled", "ResampleBuffer(",
                         [](DialogParts &parts) { parts.resamples = false; }, &UseIcon);
    CompareDialogs<Icon>(ctx, "missing icon", "Hide", [](DialogParts &parts) { parts.missingIcons = {1, 3}; }, &UseIcon);
    CompareDialogs<Icon>(ctx, "icon without the service", "Hide", [](DialogParts &parts) { parts.supportObj = nullptr; },
                         &UseIcon);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

// The dialog for objects, and the one for lots.
void AddObjectControls(DialogParts &parts)
{
    parts.AddChild("name", Dialog::kNameField);
    parts.AddChild("accept", 0xa2);
    parts.AddChild("cas", kIn);
    parts.AddChild("elsewhere", kElsewhere).flags = 1;
    parts.AddBin("houses", kHousing);
    parts.AddBin("shops", kShops);
    parts.AddBin("both", kHousing | kShops).hasName = false;
    parts.world.scripts[Dialog::kObjectsScript] = &parts.window;
}
void AddLotControls(DialogParts &parts)
{
    AddObjectControls(parts);
    parts.AddButton("residential", Dialog::kResidentialButton);
    parts.AddButton("community", Dialog::kCommunityButton);
    parts.world.scripts.clear();
    parts.world.scripts[Dialog::kLotsScript] = &parts.window;
}

void LogDialog(Tested<Dialog> &dialog)
{
    const Dialog &d = *dialog.get();
    std::string line = "running " + N(d.mIsRunning) + ", changes " + N(d.mChangesCollection) + ", icon " +
        KeyText(&d.mCollectionIcon) + ", " + N(static_cast<int32_t>(d.mIconCount)) + " icons, selected " +
        N(static_cast<int32_t>(d.mSelectedIcon)) + ", types " + X(d.mTypeMask) + " " + X(dialog.CallFace<uint32_t>(kFace, 9)) +
        ", items " + N(dialog.Call<int32_t>(25)) + ", flags " + X(d.mFlags);
    for (int i = 0; i < 2; ++i)
        line += ", " + N(d.mThumbMarginX[i]) + " " + N(d.mThumbMarginY[i]) + " " + N(static_cast<int32_t>(d.mMaxCells[i])) + " " +
            N(static_cast<int32_t>(d.mRows[i]));
    Log(line + Names({d.mWindow.Get(), d.mNameText.Get(), d.mResidentialType.Get(), d.mCommunityType.Get()}));
}
void LogAnswers(Tested<Dialog> &dialog)
{
    cRZString name("as it was");
    const bool hasName = dialog.CallFace<bool>(kFace, 7, static_cast<cIGZString *>(&name));
    Log("name " + N(hasName) + " " + name.ToChar());
    KeyWords key{{1, 2, 3, 4}};
    const bool hasIcon = dialog.CallFace<bool>(kFace, 8, &key);
    Log("icon " + N(hasIcon) + " " + KeyText(&key));
}
void Settle(Tested<Dialog> &dialog) { dialog->mIconCount = 0, dialog->mSelectedIcon = Dialog::kNoIcon; }
bool Load(Tested<Dialog> &dialog, bool forLots, cIGZScriptableControlSet **controls)
{
    return dialog.CallFace<bool>(kFace, 3, controls, fuzz::DirtyBool(forLots));
}
void LetGo(cIGZScriptableControlSet *controls)
{
    if (controls) --reinterpret_cast<Obj *>(controls)->refs;
}
void Close(Tested<Dialog> &dialog, DialogParts &parts)
{
    Detach(dialog, &parts.window);
    LogDialog(dialog);
}
void Pick(Tested<Dialog> &dialog, DialogParts &parts, uint32_t index)
{
    Tell(dialog, 13, &parts.window, WindowMessage::kCommand, Icon::kCommandPicked, index);
    LogDialog(dialog), LogAnswers(dialog);
}

DIFF_TEST(cTSWinProcCollectionDialog_Object, 0x7b9b20) // and 0x7b9bf3, 0x7b9d13, 0x7ba11e
{
    DialogStands stands;
    CheckInterfaces<Dialog>(ctx, "collection dialog", {cITSWinProcCollectionDialog::kIid, cITSWinProcGrid::kIID});
    const std::function<void(Dialog &, World &)> fill = [](Dialog &dialog, World &world) {
        Fill(world, dialog.mWindow, "window"), Fill(world, dialog.mNameText, "name");
        Fill(world, dialog.mResidentialType, "residential"), Fill(world, dialog.mCommunityType, "community");
    };
    CheckDeleting<Dialog>(ctx, "collection dialog", fill);
    CheckLifetime<Dialog>(ctx, "collection dialog", fill, [](const Dialog &dialog) {
        Log("new: " + N(dialog.mIsRunning) + N(dialog.mChangesCollection) + " " + KeyText(&dialog.mCollectionIcon) + " " +
            X(dialog.mTypeMask) + " " + X(dialog.mFlags) +
            Names({dialog.mNameText.Get(), dialog.mResidentialType.Get(), dialog.mCommunityType.Get()}));
    });
}

DIFF_TEST(cTSWinProcCollectionDialog_LoadWindow, 0x7ba048) // and 0x7ba4d8, 0x7ba9aa
{
    DialogStands stands;
    for (const bool forLots : {false, true}) {
        const auto load = [forLots](Tested<Dialog> &dialog, DialogParts &parts) {
            Settle(dialog);
            Log("load without controls " + N(Load(dialog, forLots, nullptr)));
            cIGZScriptableControlSet *controls = nullptr;
            Log("load " + N(Load(dialog, forLots, &controls)));
            LogDialog(dialog);
            Close(dialog, parts);
            LetGo(controls);
        };
        const Build build = forLots ? &AddLotControls : &AddObjectControls;
        const auto with = [&](const std::string &what, const std::string &expected, const Build &change) {
            CompareDialogs<Dialog>(ctx, what + (forLots ? ", lots" : ", objects"), expected,
                                   [&](DialogParts &parts) { build(parts), change(parts); }, load);
        };
        with("load", "owner.RemoveChild(window)", kPlain);
        with("load without an owner", "load 1", [](DialogParts &parts) { parts.window.parent = nullptr; });
        with("no script", "load 0", [](DialogParts &parts) { parts.world.scriptsLoad = false; });
        with("a script that fails", "load 0", [](DialogParts &parts) { parts.world.scriptsReport = false; });
        with("a script without a window", "load 0", [forLots](DialogParts &parts) {
            parts.world.scripts.clear();
            parts.world.makePanel = [] { return nullptr; };
        });
        with("a window that takes no procedure", "load 0",
             [](DialogParts &parts) { parts.window.faces.erase(kIidWinGen); });
        with("no name field", "load 1", [](DialogParts &parts) { parts.RemoveChild(Dialog::kNameField); });
        with("no text class", "load 1", [](DialogParts &parts) { parts.hasTextClass = false; });
        with("a text that isn't attached", "load 1", [](DialogParts &parts) {
            parts.textProc.On<6, 2>([](const uint32_t *) { return Log("not attached"), false; });
        });
    }
    CompareDialogs<Dialog>(ctx, "attached to nothing", "attached 0", &AddLotControls, [](Tested<Dialog> &dialog, DialogParts &) {
        Settle(dialog);
        Attach(dialog, nullptr);
        LogDialog(dialog);
    });
}

DIFF_TEST(cTSWinProcCollectionDialog_Run, 0x7ba3e3) // and 0x7ba256, 0x7ba34d, 0x7b9d54, 0x7b9fad, 0x7b9e62
{
    DialogStands stands;
    const auto run = [](Tested<Dialog> &dialog, DialogParts &parts) {
        Settle(dialog);
        Log("not attached " + N(dialog.CallFace<bool>(kFace, 6)));
        Attach(dialog, &parts.window);
        parts.world.modal = [&] {
            Pick(dialog, parts, 1);
            Log("again " + N(dialog.CallFace<bool>(kFace, 6)));
            LogDialog(dialog);
        };
        for (int i = 0; i < 2; ++i) {
            Log("ran " + N(dialog.CallFace<bool>(kFace, 6)));
            LogDialog(dialog), LogAnswers(dialog);
        }
        Close(dialog, parts);
    };
    const auto with = [&](const std::string &what, const std::string &expected, const Build &change) {
        CompareDialogs<Dialog>(ctx, what, expected, [&](DialogParts &parts) { AddLotControls(parts), change(parts); }, run);
    };
    with("run", "window.PlaceRelativeTo(main,0x100,0,0)", kPlain);
    for (const uint32_t answer : {0u, 0x100u, 0xffffffffu})
        with("run, answer " + X(answer), "ran ", [answer](DialogParts &parts) { parts.answer = answer; });
    with("run in CAS", "cas.SetFlag(0x1,1)", [](DialogParts &parts) { parts.panelMode = kCASPanelMode; });
    with("run in another mode", "runs window", [](DialogParts &parts) { parts.panelMode = 2; });
    with("run without the toolbar", "runs window", [](DialogParts &parts) { parts.world.cells.Set(0x10cc28c, nullptr); });
    with("run without the window manager", "ran 0", [](DialogParts &parts) {
        parts.world.cells.Set(0x10f51ac, nullptr);
        parts.world.services.erase({0xa417445e, 0x5a4});
    });
    with("run without a text", "text.TakeFocus", [](DialogParts &parts) { parts.hasText = false; });
    with("run without a text field", "runs window", [](DialogParts &parts) { parts.hasTextClass = false; });
    with("run without the service", "runs window", [](DialogParts &parts) { parts.supportObj = nullptr; });
    with("run with nothing to show", "runs window", [](DialogParts &parts) { parts.initsCollections = false; });
    with("run with two pictures", "runs window", [](DialogParts &parts) { parts.iconCount = 2; });
}

DIFF_TEST(cTSWinProcCollectionDialog_Collection, 0x7b9fb4) // and 0x7ba301, 0x7b9f5d, 0x7b9ef7, 0x7b9f86
{
    DialogStands stands;
    for (const Build &build : {Build(&AddObjectControls), Build(&AddLotControls)}) {
        for (const bool attached : {true, false}) {
            CompareDialogs<Dialog>(ctx, "collection", "changes 1", build, [&](Tested<Dialog> &dialog, DialogParts &parts) {
                Settle(dialog);
                if (attached) Attach(dialog, &parts.window);
                dialog.CallFace<void>(kFace, 4, static_cast<void *>(nullptr));
                LogDialog(dialog), LogAnswers(dialog);
                for (Bin *bin : parts.bins) {
                    dialog.CallFace<void>(kFace, 4, bin);
                    LogDialog(dialog), LogAnswers(dialog);
                }
                for (const uint32_t types : {0u, kHousing, kShops, kHousing | kShops, 0xffffffffu, 0x80u}) {
                    dialog.CallFace<void>(kFace, 5, types);
                    LogDialog(dialog);
                }
                if (attached) Close(dialog, parts);
            });
        }
    }
    CompareDialogs<Dialog>(ctx, "its answers", "icon 1 ", &AddObjectControls, [](Tested<Dialog> &dialog, DialogParts &parts) {
        Attach(dialog, &parts.window);
        for (const bool hasText : {false, true}) {
            parts.hasText = hasText;
            for (const uint32_t selected : {0u, 4u, 5u, 0xffffffffu}) {
                dialog->mIconCount = 5, dialog->mSelectedIcon = selected;
                LogAnswers(dialog);
            }
        }
        parts.supportObj = nullptr;
        dialog->mSelectedIcon = 1;
        LogAnswers(dialog);
        Close(dialog, parts);
    });
}

DIFF_TEST(cTSWinProcCollectionDialog_Accept, 0x7b9e62) // and 0x7ba88f, 0x7ba77b
{
    DialogStands stands;
    for (const char *text : {"", "a", "  \t ", " a ", "a long name for a collection of chairs"}) {
        for (const bool changes : {false, true}) {
            CompareDialogs<Dialog>(
                ctx, std::string("accept '") + text + "'", "answer 1", &AddLotControls,
                [&](Tested<Dialog> &dialog, DialogParts &parts) {
                    Settle(dialog);
                    Attach(dialog, &parts.window);
                    parts.fieldText = text;
                    dialog->mChangesCollection = changes;
                    dialog->mIconCount = 5;
                    dialog->UpdateLayout();
                    const auto press = [&] {
                        for (const uint32_t button : {0xa2u, 0xa1u})
                            Tell(dialog, 39, &parts.window, WindowMessage::kCommand, kButtonClicked, button);
                    };
                    for (const bool hasText : {true, false, true}) {
                        parts.hasText = hasText;
                        Tell(dialog, 13, &parts.window, WindowMessage::kCommand, cITSWinProcRequiredText::kCommandTextChanged);
                        press();
                    }
                    for (const uint32_t index : {2u, 0u, 5u, 4u, 0xffffffffu}) Pick(dialog, parts, index), press();
                    Close(dialog, parts);
                });
        }
    }
    CompareDialogs<Dialog>(ctx, "other commands", "answer ", &AddLotControls, [](Tested<Dialog> &dialog, DialogParts &parts) {
        Settle(dialog);
        Attach(dialog, &parts.window);
        for (const uint32_t button : {0u, 0xa3u, 0xb3u, 0xa1u, 0xa2u, 0xb1u, 0xb2u}) {
            Tell(dialog, 13, &parts.window, WindowMessage::kCommand, 0x77, button);
            Tell(dialog, 13, &parts.window, WindowMessage::kCommand, kButtonClicked, button);
            Tell(dialog, 39, nullptr, WindowMessage::kCommand, kButtonClicked, button);
            LogDialog(dialog);
        }
        Close(dialog, parts);
    });
}

DIFF_TEST(cTSWinProcCollectionDialog_LotTypes, 0x7ba77b)
{
    DialogStands stands;
    for (int state = 0; state < 4; ++state) {
        for (const uint32_t types : {0u, kHousing | kShops, kHousing, kShops, 0xffffffffu}) {
            CompareDialogs<Dialog>(ctx, "lot types", "types ", &AddLotControls, [&](Tested<Dialog> &dialog, DialogParts &parts) {
                Settle(dialog);
                Attach(dialog, &parts.window);
                for (const uint32_t button : {Dialog::kResidentialButton, Dialog::kCommunityButton}) {
                    static_cast<Button *>(parts.window.Find(Dialog::kResidentialButton, false))->isOn = (state & 1) != 0;
                    static_cast<Button *>(parts.window.Find(Dialog::kCommunityButton, false))->isOn = (state & 2) != 0;
                    dialog->mTypeMask = types;
                    Tell(dialog, 39, &parts.window, WindowMessage::kCommand, kButtonClicked, button);
                    LogDialog(dialog);
                }
                Close(dialog, parts);
            });
        }
    }
}

// A picture's cell, and what is no picture.
DIFF_TEST(cTSWinProcCollectionDialog_Cells, 0x7ba34d) // and 0x7b9d54
{
    DialogStands stands;
    CompareDialogs<Dialog>(ctx, "cells", "in a cell 1", &AddObjectControls, [](Tested<Dialog> &dialog, DialogParts &parts) {
        Settle(dialog);
        Attach(dialog, &parts.window);
        dialog->mIconCount = 4, dialog->mSelectedIcon = 2;
        dialog->UpdateLayout();
        cTSWinProcGrid::GridCell empty, other;
        other.mWinProc = parts.world.Make<Obj>("no picture").As<cIGZWinProc>();
        for (const uint32_t index : {0u, 2u, 3u, 4u, 0xffffffffu}) {
            Log("in no cell " + N(dialog.Call<bool>(27, &empty, index)));
            Log("in another's " + N(dialog.Call<bool>(27, &other, index)));
            Log("in a cell " + N(dialog.Call<bool>(27, &dialog->mCells[0], index)));
        }
        std::swap(dialog->mCells[1], other); // a cell with something else is passed over
        Pick(dialog, parts, 0);
        std::swap(dialog->mCells[1], other);
        Close(dialog, parts);
    });
    for (const bool loads : {true, false}) {
        for (const bool reports : {true, false}) {
            CompareDialogs<Dialog>(
                ctx, "a new cell", "cell ",
                [&](DialogParts &parts) { parts.world.scriptsLoad = loads, parts.world.scriptsReport = reports; },
                [](Tested<Dialog> &dialog, DialogParts &parts) {
                    cTSWinProcGrid::GridCell cell;
                    const bool made = dialog.Call<bool>(28, &parts.world.grid, &cell);
                    Log("cell " + N(made) + " " + NameOf(U(cell.mWindow.Get())) + " " + N(static_cast<bool>(cell.mWinProc)));
                });
        }
    }
}

} // namespace
