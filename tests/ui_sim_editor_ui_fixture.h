#pragma once
// The user interface around the full sim editor, for the tests of its messages, its handlers and how it is made
// (tests/ui_sim_editor_{handlers,messages,setup}.cpp; lane 261226zb): the window manager's cursors and dialogs, the UI's
// services, the scripts, the message server and the flash of the camera. The rest: tests/ui_sim_editor_full_fixture.h.

#include "ui_sim_editor_full_fixture.h"

#include "cas/PetLooks.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZCursor.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcFamilyTree.h"
#include "ui/cTSWinProcPopup.h"
#include "ui/cTSWinProcUCPSubPanel.h"

namespace simedit {

struct UIScene : FullScene {
    Thing cursors{"cursors"}, common{"common"}, effects{"effects"}, flash{"flash"}, tree{"tree"}, treeProc{"treeProc"},
        script{"script"}, uiServices{"uiServices"}, thumbnails{"thumbnails"}, notifications{"notifications"};
    std::map<uint32_t, std::unique_ptr<Thing>> cursorById;
    std::map<uint32_t, Thing *> classes; // what the class factory makes, by class id
    std::map<uint32_t, WinThing *> scripted; // the windows of the scripts that were loaded
    WinThing *loaded = nullptr;              // the window of the last one
    bool hasCommon = true, hasFlash = true, scriptLoads = true, hasServices = true, hasThumbnails = true, hasNotifications = true,
         hasServer = false; // the message server as a service, for the notifications
    uint32_t scriptCount = 1;

    UIScene(difftest::Context &context, int whichSide, bool directRoute);

    // The window of a script.
    WinThing &Script(uint32_t instance)
    {
        difftest::NotCounted notCounted;
        WinThing *&top = scripted[instance];
        if (!top) {
            auto fresh = std::make_unique<WinThing>("script" + Hex(instance));
            top = fresh.get();
            Know(*top);
            owned.push_back(std::move(fresh));
        }
        return *top;
    }
    void SetWindows();
    void SetServices();
};
inline UIScene &Ui() { return static_cast<UIScene &>(*gFull); }

inline UIScene::UIScene(difftest::Context &context, int whichSide, bool directRoute) : FullScene(context, whichSide, directRoute)
{
    for (Thing *thing : std::initializer_list<Thing *>{&cursors, &common, &effects, &flash, &tree, &treeProc, &script, &uiServices,
                                                       &thumbnails, &notifications})
        Know(*thing);
    hasWinMgr = true;
    SetWindows();
    SetServices();
}

inline void UIScene::SetWindows()
{
    winMgr.Answer(&ifaces::cIGZWinMgr::GetCursorManager, [this] { return U(cursors.get()); });
    winMgr.Says(&ifaces::cIGZWinMgr::DoModal, "DoModal", "p", 0);
    cursors.On(&cIGZCursorManager::GetCursor, [this](const uint32_t *a) {
        auto &cursor = cursorById[a[0]];
        if (!cursor) {
            cursor = std::make_unique<Thing>("cursor" + Hex(a[0]));
            Know(*cursor);
            cursor->Says(&cIGZCursor::SetCursor, "SetCursor", "b");
        }
        return U(cursor->get());
    });
    cursors.Says(&cIGZCursorManager::ShowCursor, "ShowCursor", "");
    cursors.Says(&cIGZCursorManager::HideCursor, "HideCursor", "");

    tree.Answer(&cITSWinProcFamilyTree::AsWinProc, [this] { return U(treeProc.get()); });
    tree.On(&cITSWinProcFamilyTree::Init, [this](const uint32_t *a) {
        std::string ids;
        for (const uint32_t id : *reinterpret_cast<const std::list<uint32_t> *>(uintptr_t(a[2]))) ids += Hex(id) + " ";
        Log("tree.Init(" + Tag(a[0]) + "," + Tag(a[1]) + "," + ids + "," + Low(a[3]) + "," + Low(a[4]) + ")");
        return 1u;
    });
    classes[0xcc337864] = &tree;

    script.Says(&cIGZScriptableControlSet::SetOwnsWindows, "SetOwnsWindows", "b");
    script.Answer(&cIGZScriptableControlSet::GetCount, [this] { return scriptCount; });
    script.On(&cIGZScriptableControlSet::GetWindowAt, [this](const uint32_t *a) {
        if (a[0] != 0) Log(script.Text("GetWindowAt", "x", a));
        return U(loaded->get());
    });
    script.On(&cIGZScriptableControlSet::FindWindowById, [this](const uint32_t *a) {
        WinThing *const child = Child(*loaded, a[0]);
        return child ? U(child->get()) : 0u;
    });
}

inline void UIScene::SetServices()
{
    framework.Do(5, 3, [this](const uint32_t *a) { // GetSystemService
        const auto give = [a](bool there, Thing &thing) { return there ? (thing.HandOut(a[2]), Al(true)) : Al(false); };
        if (a[0] == cGZTimerService::kServiceId && a[1] == cIGZTimerService::kIid) return give(true, timer);
        if (a[0] == uiworld::kWinMgrService && a[1] == uiworld::kWinMgrIid) return give(hasWinMgr, winMgr);
        if (a[0] == 0x8af76dc8 && a[1] == cITSCommonSystem::kIid) return give(hasCommon, common);
        if (a[0] == cTSUIServiceManager::kServiceId && a[1] == cITSUIServiceManager::kIid) return give(hasServices, uiServices);
        if (hasServer && a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) return give(true, server);
        Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        return Al(false);
    });
    com.Do(3, 3, [this](const uint32_t *a) { // GetClassObject
        const auto found = classes.find(a[0]);
        if (found == classes.end()) return MakeOutfit(a);
        Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        if (!found->second) return Al(false);
        found->second->HandOut(a[2]);
        return Al(true);
    });
    common.Answer(&cITSCommonSystem::GetEffectsManager, [this] { return U(effects.get()); });
    effects.On(static_cast<bool (cITSEffectsManager::*)(const char *, void **)>(&cITSEffectsManager::CreateVisualEffect),
               [this](const uint32_t *a) {
                   Log(std::string("effects.CreateVisualEffect(") + reinterpret_cast<const char *>(uintptr_t(a[0])) + ")");
                   if (!hasFlash) return Al(false);
                   flash.HandOut(a[1]);
                   return Al(true);
               });
    uiServices.Says(&cITSUIServiceManager::AddTickService, "AddTickService", "p", Al(true));
    uiServices.Says(&cITSUIServiceManager::RemoveTickService, "RemoveTickService", "p", Al(true));
    uiServices.Answer(&cITSUIServiceManager::GetService0, [this] { return hasNotifications ? U(notifications.get()) : 0u; });
    uiServices.Answer(&cITSUIServiceManager::GetService3, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
}

inline bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *winProc, cIGZScriptableControlSet **out,
                                    bool screenSized)
{
    UIScene &scene = Ui();
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(scriptArg) + "," + Tag(winProc) + "," + N(screenSized) + ")");
    if (!scene.scriptLoads || scene.missing.count(instance)) return false;
    scene.loaded = &scene.Script(instance);
    scene.script.HandOut(U(out));
    return true;
}
inline bool __cdecl StandSnap(ifaces::cIGZWin *window, ifaces::cIGZWin *root, uint32_t anchorId)
{
    Log("SnapWindowToAnchor(" + Tag(window) + "," + Tag(root) + "," + Hex(anchorId) + ")");
    return true;
}
inline bool __cdecl StandPickBreed(uint32_t ages, uint32_t genders, uint32_t species, Outfit **out)
{
    Log("PickRandomBreed(" + Hex(ages) + "," + Hex(genders) + "," + Hex(species) + ")");
    if (!gScene->storedLoads) return false;
    gScene->stored.HandOut(U(out));
    return true;
}
template <int Which>
void __cdecl StandOtherSize(nTSCASCore::DogSize from, const Names &names, Names *out)
{
    Log("other size " + N(Which) + "(" + N(from == nTSCASCore::DogSize::kLarge) + "," + NamesText(names) + ")");
    out->clear();
    for (const cRZString &name : names) out->push_back(name);
    out->emplace_back(cRZString("more"));
}

struct UIStands : FullStands {
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadScript};
    shape::StandIn snap{0x741b8f, &SnapWindowToAnchor, &StandSnap};
    shape::StandIn breed{0xb5e100, &nTSCASCore::PickRandomBreed, &StandPickBreed};
    shape::StandIn modifiers{0xb5c300, &nTSCASCore::ModifiersForOtherDogSize, &StandOtherSize<0>};
    shape::StandIn collars{0xb5b840, &nTSCASCore::CollarsForOtherDogSize, &StandOtherSize<1>};
    shape::StandIn furPieces{0xb5bda0, &nTSCASCore::FurPiecesForOtherDogSize, &StandOtherSize<2>};
};

inline void EachUI(difftest::Context &ctx, const std::string &what, const std::function<void(UIScene &)> &body)
{
    const auto whole = [&body](UIScene &s) {
        s.Counted([&] {
            body(s);
            s.Dump("end");
        });
    };
    Both<UIScene>(ctx, what, whole, true);
}

} // namespace simedit
