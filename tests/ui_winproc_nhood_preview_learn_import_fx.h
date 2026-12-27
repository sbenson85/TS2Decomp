#pragma once
// The fixture of the tests for the neighbourhood chooser's smaller dialogs (lane 261223zk): the preview, the tutorials and
// the import of a terrain with its name and description dialog (tests/ui_winproc_nhood_preview_learn_import*.cpp). It adds to
// tests/ui_sim_dialog_fx.h, which says how a case runs: windows whose flags live, the controls, the lists, the thumbnail
// and tutorial services, the neighbourhoods and the terrains' folder.
//
// Every stand-in replaces a function of another class that is ours and tested elsewhere, on both sides.

#include "ui_sim_dialog_fx.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportBlockers.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "rz/DirectoryScan.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSProductInfo.h"
#include "ts/cTSString.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcPlaceLotDialog.h"

namespace nhooddlg {

using namespace simdlg;

// ---- Our side's functions, as code the fixture calls like the original's (this in ecx) --------------------------------

template <class T> void *__fastcall ConstructOurs(void *memory) { return new (memory) T; }
template <class T> void __fastcall DestroyOurs(T *object) { object->T::~T(); }
template <class T> void *__fastcall DeleteOurs(void *object, void *, uint32_t flags)
{
    constexpr int kDeletingDestructor = 5;
    const auto destroy = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(
        static_cast<void *const *>(T::OwnVTable())[kDeletingDestructor]);
    return destroy(object, flags);
}
template <class Fn> const uint8_t &CodeRef(Fn fn) { return *reinterpret_cast<const uint8_t *>(fn); }
// A virtual member: a call through the slot of the object it is made on.
template <class M> const void *Slot(M member) { return shape::MemberCodeWord(member); }
template <class M> const void *Body(M member) { return shape::MemberCode(member); }

// ---- Fakes ------------------------------------------------------------------------------------------------------------

// Gives the class's string at `address` a text. For handlers set with On, not Do: what the string allocates is the class's.
inline uint32_t Give(uint32_t address, const std::string &text)
{
    reinterpret_cast<cIGZString *>(address)->FromChar(text.c_str());
    return 1u;
}

// fakes: ifaces::cIGZWin, with flags that live: what is asked (slots 82, 88) is what was set (slots 83 to 85).
struct FlagWindow : WindowThing {
    uint32_t flags = 3;
    FlagWindow(const std::string &name, uint32_t windowId) : WindowThing(name, windowId)
    {
        Say(21, "DestroyWindow", "p");
        Do(82, 1, [this](const uint32_t *a) { return Al((flags & a[0]) != 0); });
        Do(83, 2, [this](const uint32_t *a) { return Set("SetFlag", a[0], (a[1] & 0xff) != 0); });
        Do(84, 1, [this](const uint32_t *a) { return Set("SetVisible", 1, (a[0] & 0xff) != 0); });
        Do(85, 0, [this](const uint32_t *) { return Set("Hide", 1, false); });
        Answer(88, [this] { return Al((flags & 2) != 0); });
        Say(129, "AddMessageHook", "p");
        Say(130, "RemoveMessageHook", "p");
    }
    uint32_t Set(const char *how, uint32_t mask, bool on)
    {
        flags = on ? flags | mask : flags & ~mask;
        Log(obj.label + "." + how + "(" + Hex(mask) + (on ? ",on)" : ",off)"));
        return 1u;
    }
};

// A control: its own interface and its window.
struct ControlThing : Thing {
    FlagWindow window;
    ControlThing(const std::string &name, uint32_t id, int windowSlot) : Thing(name), window(name + ".win", id)
    {
        Answer(windowSlot, [this] { return U(window.get()); });
    }
};

// fakes: cIGZWinBtn
struct PushButton : ControlThing {
    std::string tooltip;
    PushButton(const std::string &name, uint32_t id) : ControlThing(name, id, 3), tooltip(name + " for %s")
    {
        Say(35, "SetTooltip", "s");
        On(36, 1, [this](void *, const uint32_t *a) { return Give(a[0], tooltip); });
    }
};

// fakes: cIGZWinText
struct LabelThing : ControlThing {
    LabelThing(const std::string &name, uint32_t id) : ControlThing(name, id, 3)
    {
        Say(4, "SetCaption", "s");
        Do(20, 1, [](const uint32_t *a) {
            Out(a[0], reinterpret_cast<const void *>(0x5f5fu));
            return Al(true);
        });
    }
};

// fakes: cIGZWinTextEdit, with a text that lives.
struct EditThing : ControlThing {
    std::string text;
    EditThing(const std::string &name, uint32_t id) : ControlThing(name, id, 5)
    {
        Say(28, "ScrollToTop");
        Say(29, "ScrollToBottom");
        On(47, 1, [this](void *, const uint32_t *a) { return Give(a[0], text); });
        Do(50, 2, [this](const uint32_t *a) {
            text = Text(a[0]);
            Log(obj.label + ".SetText('" + text + "'," + N((a[1] & 0xff) != 0) + ")");
            return 1u;
        });
        Say(57, "DeleteRange", "ddp");
        Say(72, "SetInsertIndex", "d");
        Say(81, "SetSelection", "dd");
        Say(82, "SetFlagBits", "x");
    }
};

// fakes: cIGZWinBitmap
struct PictureThing : ControlThing {
    PictureThing(const std::string &name, uint32_t id) : ControlThing(name, id, 3)
    {
        window.area = {5, 6, 105, 86};
        Say(4, "SetImage", "p");
    }
};

// fakes: cITSWinListBox, with rows that live.
struct ListThing : ControlThing {
    std::vector<std::string> rows; // the text of the second column
    int32_t selected = -1;
    uint32_t rowHeight = 21;

    ListThing(const std::string &name, uint32_t id) : ControlThing(name, id, 3)
    {
        window.area = {4, 5, 204, 111};
        faces[cITSWinListBox::kIid] = this;
        Say(4, "SetVisibleRowCount", "d");
        Say(5, "SetRowHeight", "d");
        Say(6, "SetFont", "p");
        Say(7, "SetTransparentBackground", "b");
        Answer(12, [this] { return rowHeight; });
        Say(13, "AddColumn", "d");
        Answer(19, [this] { return static_cast<uint32_t>(rows.size()); });
        Do(22, 4, [this](const uint32_t *a) {
            rows.emplace_back();
            return Said("AddTextRow", std::string("'") + Text(a[0]) + "'," + Tag(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]));
        });
        Do(24, 5, [this](const uint32_t *a) {
            if (a[0] < rows.size()) rows[a[0]] = Text(a[1]);
            const auto *colors = reinterpret_cast<const uint32_t *>(a[2]);
            return Said("AddTextCell", N(int32_t(a[0])) + ",'" + Text(a[1]) + "'," + Hex(colors[0]) + "," + Hex(colors[1]) + "," +
                                           Hex(colors[2]) + "," + Hex(colors[3]) + "," + Tag(a[3]) + "," + Hex(a[4]));
        });
        Do(26, 1, [this](const uint32_t *a) {
            rows.clear();
            selected = -1;
            return Said("ClearRows", N((a[0] & 0xff) != 0));
        });
        On(32, 3, [this](void *, const uint32_t *a) {
            if (a[0] >= rows.size()) return Al(false);
            Said("GetCellText", N(int32_t(a[0])) + "," + N(int32_t(a[1])));
            Give(a[2], rows[a[0]]);
            return Al(true);
        });
        Do(41, 4, [this](const uint32_t *a) {
            selected = int32_t(a[0]);
            return Said("SelectRow", N(int32_t(a[0])) + "," + N((a[1] & 0xff) != 0) + "," + N((a[2] & 0xff) != 0) + "," +
                                         N((a[3] & 0xff) != 0));
        });
        Answer(43, [this] { return static_cast<uint32_t>(selected); });
        Say(48, "SetSelectedBgColor", "xb");
        Say(49, "SetHoverBgColor", "xb");
        Say(50, "SetNormalBgColor", "xb");
        Say(51, "SetDisabledBgColor", "xb");
        DoWide<52, 6>([this](const uint32_t *a) {
            return Said("SetScrollbar", N((a[0] & 0xff) != 0) + "," + N((a[1] & 0xff) != 0) + "," + Tag(a[2]) + "," + Tag(a[3]) +
                                            "," + Tag(a[4]) + "," + N(int32_t(a[5])));
        });
    }
    uint32_t Said(const char *what, const std::string &args)
    {
        Log(obj.label + "." + what + "(" + args + ")");
        return 1u;
    }
};

// fakes: cITSNeighborhoodInfo
struct HoodThing : Thing {
    cRZString title, story, prefix;
    uint32_t kind;
    HoodThing(const std::string &name, uint32_t itsKind)
        : Thing(name), title(("The " + name).c_str()), story(("Story of " + name).c_str()),
          prefix((name + "_prefix").c_str()), kind(itsKind)
    {
        Answer(4, [this] { return U(static_cast<cIGZString *>(&title)); });
        Say(5, "SetDescription", "z");
        Answer(6, [this] { return U(static_cast<cIGZString *>(&story)); });
        Answer(8, [this] { return U(static_cast<cIGZString *>(&prefix)); });
        Answer(18, [this] { return kind; });
    }
};

// fakes: cITSTutorialEpisodeInfo
struct EpisodeThing : Thing {
    cRZString title, description;
    EpisodeThing(const std::string &name, uint32_t group, Thing *picture)
        : Thing(name), title(("Title of " + name).c_str()), description(("What happens in " + name).c_str())
    {
        Answer(14, [this] { return U(static_cast<cIGZString *>(&title)); });
        Answer(15, [this] { return U(static_cast<cIGZString *>(&description)); });
        Answer(18, [picture] { return picture == nullptr ? 0u : U(picture->get()); });
        Answer(21, [group] { return group; });
    }
};

// ---- The scene --------------------------------------------------------------------------------------------------------

constexpr uint32_t kCellUIServices = 0x10cc2a0, kCellWinMgr = 0x10f51ac;
constexpr uint32_t kFontServiceId = 0xc2c2eb0f, kFontServiceIid = 0x22c2eb1f;
constexpr uint32_t kUIServiceId = 0x0bd09b0b;
constexpr std::pair<uint32_t, uint32_t> kWinMgrService{0xa417445e, 0x5a4};
constexpr uint32_t kTerrainsFolderOption = 0x6d9b87bc;

// The terrain types' names, which a start-up initialiser of the game builds.
class TerrainNames {
public:
    explicit TerrainNames(difftest::Context &ctx)
    {
        constexpr uint32_t kRvas[kCount] = {0x10df288, 0x10df2a8, 0x10df2c8, 0x10df2e8};
        const char *const names[kCount] = {"Desert", "Temperate", "Dirt", "Concrete"};
        for (int i = 0; i < kCount; ++i) {
            mAt[i] = ctx.image.At<uint8_t>(kRvas[i]);
            std::memcpy(mSaved[i], mAt[i], sizeof mSaved[i]);
            new (mAt[i]) cRZString(names[i]);
        }
    }
    ~TerrainNames()
    {
        for (int i = 0; i < kCount; ++i) {
            reinterpret_cast<cRZString *>(mAt[i])->~cRZString();
            std::memcpy(mAt[i], mSaved[i], sizeof mSaved[i]);
        }
    }
    TerrainNames(const TerrainNames &) = delete;
    TerrainNames &operator=(const TerrainNames &) = delete;

private:
    static constexpr int kCount = 4;
    uint8_t *mAt[kCount];
    uint8_t mSaved[kCount][sizeof(cRZString)];
};

// A UI script: its control set and the window it builds.
// fakes: cIGZScriptableControlSet, cIGZWinProcHost
struct Script {
    Thing host;
    FlagWindow window;
    bool loads = true, hasSet = true, hasWindow = true, accepts = true;
    ControlSet controls;
    Script(Scene &scene, const std::string &name, uint32_t windowId)
        : host(name + "Host"), window(name, windowId), controls(name + "Controls", window, hasWindow)
    {
        for (Thing *t : {static_cast<Thing *>(&controls), &host, static_cast<Thing *>(&window)}) scene.Know(*t);
        window.faces[cIGZWinProcHost::kIID] = &host;
        // The window tells its new procedure that it is there (counted: what the procedure allocates is the class's).
        host.On(7, 1, [this](void *, const uint32_t *a) {
            {
                difftest::NotCounted notCounted;
                Log(host.obj.label + ".SetWinProc(" + Tag(a[0]) + ")");
            }
            if (accepts) window.TakeWinProc(reinterpret_cast<void *>(a[0]));
            WindowMessage message{};
            cc_test::CallSlot<bool>(reinterpret_cast<void *>(a[0]), 6, window.get(), &message);
            return Al(accepts);
        });
    }
};

struct HoodScene : Scene {
    TerrainNames terrainNames{ctx};
    std::map<uint32_t, Script *> scripts; // by their instance
    Script dialogScript{*this, "dialogWindow", 0x99};
    // The index script and its window, whose properties LoadFromWindow reads.
    WindowThing indexWindow{"indexWindow", 0};
    const bool indexHasWindow = true;
    ControlSet indexControls{"indexControls", indexWindow, indexHasWindow};
    bool indexLoads = true;
    std::map<std::string, std::string> index;

    // fakes: cIGZWinCtrlMgr (the fonts), cIGZFont, cIGZBuffer
    Thing fonts{"fonts"}, font{"font"}, defaultFont{"defaultFont"}, arrows{"arrows"}, container{"container"},
        thumb{"thumb"}, defaultImage{"defaultImage"}, scaled{"scaled"}, held{"held"};
    // fakes: cITSUIServiceManager, cITSUIThumbnailService, cITSTutorialEpisodes (the tutorial manager)
    Thing uiServices{"uiServices"}, thumbnails{"thumbnails"}, tutorials{"tutorials"}, picture{"picture"};
    // fakes: cITSNeighborhoodManager, cITSGameStateController
    Thing hoods{"hoods"}, gameState{"gameState"};
    std::map<std::string, std::string> style{{"kListBoxScrollbarThumb", "11"},
                                             {"kListBoxScrollbarArrows", "12"},
                                             {"kListBoxScrollbarContainer", "13"},
                                             {"kListBoxTextColorNormal", "1,2,3"},
                                             {"kListBoxTextColorSelected", "4,5,6"},
                                             {"kListBoxTextColorHighlited", "7,8,9"},
                                             {"kListBoxTextColorDisabled", "10,11,12"},
                                             {"kListBoxSelectedRowColor", "13,14,15"},
                                             {"kListBoxBgColorNormal", "16,17,18"},
                                             {"kListBoxBgColorHighlited", "19,20,21"},
                                             {"kListBoxBgColorDisabled", "22,23,24"},
                                             {"kListBoxFont", "f0"},
                                             {"kListBoxRowHeight", "17"}};
    bool hasStyle = true, imagesLoad = true, defaultImageLoads = true, fontFound = true;
    bool hasThumbnails = true, thumbnailFound = true, hasHoodManager = true, nameIsValid = true;
    uint32_t mode = 0x1234, optionMask = 0xffffffff, product = 1, dialogAnswer = 1, focus = 0, modalAnswer = 1;
    std::function<void()> modal = [] {};                    // what the player does
    std::map<std::pair<uint32_t, int32_t>, int32_t> counts; // sub-neighbourhoods by kind and category
    std::vector<HoodThing *> saved;                         // what the neighbourhood manager goes through
    size_t next = 0;
    std::vector<EpisodeThing *> episodes;

    // The terrains' folder. fakes: cIGZPersistDBSegmentDirectoryFiles, cIGZPersistRESIDtoExtensionMap,
    // cIGZPersistResourceManager, cIGZPersistBufferResource
    std::map<uint32_t, std::string> options{{kTerrainsFolderOption, "C:\\terrains\\"}};
    std::vector<std::string> files;
    bool folderExists = true, folderClassThere = true, folderInits = true, folderTakesPath = true, segmentAdded = true,
         keyFound = true, resourceFound = true, hasBuffer = true, hasExtensions = true;
    Thing segment{"segment"}, folder{"folder"}, extensions{"extensions"}, resources{"resources"}, resource{"resource"},
        terrainPicture{"terrainPicture"};

    HoodScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t :
             {static_cast<Thing *>(&indexControls), static_cast<Thing *>(&indexWindow), &fonts, &font, &defaultFont, &arrows, &container, &thumb,
              &defaultImage, &scaled, &held, &uiServices, &thumbnails, &tutorials, &picture, &hoods, &gameState, &segment,
              &folder, &extensions, &resources, &resource, &terrainPicture})
            Know(*t);
        SetServices();
        SetTerrains();
        indexControls.Do(7, 1, [this](const uint32_t *a) {
            Log("indexControls.FindWindowById(" + Hex(a[0]) + ")");
            return U(indexWindow.get());
        });
    }
    FlagWindow &Window() { return dialogScript.window; }
    void NoWindowManager()
    {
        services.erase(kWinMgrService);
        cells.Set(kCellWinMgr, 0u);
    }

    void SetServices()
    {
        cells.Set(kCellUIServices, uiServices.get());
        cells.Set(kCellWinMgr, winMgr.get());
        services[{kUIServiceId, cITSUIServiceManager::kIid}] = &uiServices;
        services[{kFontServiceId, kFontServiceIid}] = &fonts;
        fonts.Do(5, 1, [this](const uint32_t *a) {
            Log("fonts.GetFont(" + Hex(a[0]) + ")");
            return a[0] == 0x6c17c8f0 ? U(defaultFont.get()) : fontFound ? U(font.get()) : 0u;
        });
        winMgr.Answer(37, [this] { return focus; });
        winMgr.Do(38, 1, [this](const uint32_t *a) {
            Log("winMgr.SetFocus(" + Tag(a[0]) + ")");
            focus = a[0];
            return 1u;
        });
        winMgr.Do(42, 1, [this](const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ") " + Running());
            modal();
            return modalAnswer;
        });
        toolbar.Do(82, 5, [this](const uint32_t *a) {
            Log(std::string("toolbar.ShowDialog('") + Text(a[0]) + "','" + Text(a[1]) + "'," + N(int32_t(a[2])) + "," +
                N(int32_t(a[3])) + "," + Tag(a[4]) + ")");
            return dialogAnswer;
        });
        uiServices.Answer(4, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
        uiServices.Answer(12, [this] { return U(tutorials.get()); });
        thumbnails.Do(51, 5, [this](const uint32_t *a) {
            Log("thumbnails.GetScaledNeighborhoodThumbnail(" + Tag(a[0]) + "," + N(int32_t(a[1])) + "x" +
                N(int32_t(a[2])) + "," + Hex(a[3]) + ")");
            if (thumbnailFound) picture.HandOut(a[4]);
            return Al(thumbnailFound);
        });
        tutorials.Say(3, "Load");
        tutorials.Answer(4, [this] { return static_cast<uint32_t>(episodes.size()); });
        tutorials.Do(5, 1, [this](const uint32_t *a) { return episodes[a[0]] ? U(episodes[a[0]]->get()) : 0u; });
        globals.Answer(8, [this] { return hasHoodManager ? U(hoods.get()) : 0u; });
        globals.Answer(23, [this] { return U(gameState.get()); });
        gameState.Answer(5, [this] { return mode; });
        hoods.Answer(7, [this] {
            next = 0;
            return Hood();
        });
        hoods.Answer(8, [this] {
            ++next;
            return Hood();
        });
        hoods.Do(13, 3, [this](const uint32_t *a) {
            Log(std::string("hoods.CountNamed(") + reinterpret_cast<const char *>(a[0]) + "," + N(int32_t(a[1])) + "," +
                N(int32_t(a[2])) + ")");
            const auto it = counts.find({a[1], int32_t(a[2])});
            return it == counts.end() ? 0u : static_cast<uint32_t>(it->second);
        });
    }
    uint32_t Hood() const { return next < saved.size() ? U(saved[next]->get()) : 0u; }

    void SetTerrains()
    {
        services[{kPersistResourceManagerService, kPersistResourceManagerIid}] = &resources;
        com.Do(3, 3, [this](const uint32_t *a) {
            if (folderClassThere) folder.HandOut(a[2]);
            return Did("com.GetClassObject " + Hex(a[0]) + " " + Hex(a[1]), folderClassThere);
        });
        folder.Answer(3, [this] { return U(segment.get()); });
        folder.Do(4, 0, [this](const uint32_t *) { return Did("folder.Init", folderInits); });
        folder.Say(5, "Shutdown");
        folder.Do(9, 1, [this](const uint32_t *a) {
            return Did(std::string("folder.SetPath ") + Text(a[0]), folderTakesPath);
        });
        folder.Answer(12, [this] { return hasExtensions ? U(extensions.get()) : 0u; });
        folder.Say(16, "SetHashNameInstances", "b");
        folder.Do(19, 3, [this](const uint32_t *a) {
            auto *const key = reinterpret_cast<uint32_t *>(a[2]);
            Log("key before " + Key(key));
            for (uint32_t i = 0; i < 4; ++i) key[i] = 0x10 + i;
            return Did(std::string("folder.KeyFromFileName ") + Text(a[0]) + " " + Text(a[1]), keyFound);
        });
        extensions.Say(3, "AddExtension", "xs");
        resources.Do(27, 1, [this](const uint32_t *a) { return Did("resources.AddSegment " + Tag(a[0]), segmentAdded); });
        resources.Say(30, "RemoveSegment", "p");
        resources.Do(3, 5, [this](const uint32_t *a) {
            if (resourceFound) resource.HandOut(a[2]);
            return Did("resources.GetResource " + Key(reinterpret_cast<const uint32_t *>(a[0])) + " " + Hex(a[1]) + " " +
                           Hex(a[3]) + " " + Hex(a[4]),
                       resourceFound);
        });
        resource.Do(4, 2, [this](const uint32_t *a) {
            if (hasBuffer) terrainPicture.HandOut(a[1]);
            return Did("resource.QueryBuffer " + Hex(a[0]), hasBuffer);
        });
        terrainPicture.faces[cIGZBuffer::kIid] = &terrainPicture;
    }
    static std::string Key(const uint32_t *key)
    {
        return Hex(key[0]) + "/" + Hex(key[1]) + "/" + Hex(key[2]) + "/" + Hex(key[3]);
    }
    static uint32_t Did(const std::string &what, bool answer)
    {
        Log(what + (answer ? " true" : " false"));
        return Al(answer);
    }

    // The image resource with this instance; null when it does not load.
    Thing *Image(uint32_t instance)
    {
        if (instance == nhood_preview::kDefaultImage) return defaultImageLoads ? &defaultImage : nullptr;
        if (!imagesLoad) return nullptr;
        return instance == 0x11 ? &thumb : instance == 0x12 ? &arrows : instance == 0x13 ? &container : nullptr;
    }
    static void FillTable(cTSUIPropertyTable *table, const std::map<std::string, std::string> &with)
    {
        for (const auto &property : with)
            cc_test::CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    }
    // Puts the control into a window, which gives its interface `iid`.
    void Place(FlagWindow &in, ControlThing &control, uint32_t iid)
    {
        if (names.find(control.get()) == names.end()) {
            Know(control);
            Know(control.window);
        }
        in.parts[{control.window.id, iid}] = &control;
        in.directParts[{control.window.id, iid}] = &control;
        in.children[control.window.id] = &control.window;
        control.window.parent = &in;
    }
    static void Remove(FlagWindow &from, const ControlThing &control)
    {
        const auto isIt = [&](const auto &part) { return part.second == &control; };
        std::erase_if(from.parts, isIt);
        std::erase_if(from.directParts, isIt);
        from.children.erase(control.window.id);
    }

    // ---- the object's fields

    static std::string Fields(std::initializer_list<const void *> objects)
    {
        std::string line;
        for (const void *object : objects) line += " " + Tag(object);
        return line;
    }
    static std::string Fields(const nhood_preview::ListParts &parts, const nhood_preview::ListStyle &with)
    {
        std::string line = Fields({parts.mFont.Get(), parts.mScrollbarContainer.Get(), parts.mScrollbarArrows.Get(),
                                   parts.mScrollbarThumb.Get()});
        for (const uint32_t color : with.mColors.mText) line += " " + Hex(color);
        for (const uint32_t word :
             {with.mColors.mSelectedRow, with.mHighlightedRow, with.mNormalRow, with.mDisabledRow, with.mRowHeight})
            line += " " + Hex(word);
        return line;
    }
    void Fill(nhood_preview::ListParts &parts, nhood_preview::ListStyle &with)
    {
        parts.mFont = font.As<cIGZUnknown>();
        parts.mScrollbarContainer = container.As<cIGZLegacyImage>();
        parts.mScrollbarArrows = arrows.As<cIGZLegacyImage>();
        parts.mScrollbarThumb = thumb.As<cIGZLegacyImage>();
        for (uint32_t i = 0; i < 4; ++i) with.mColors.mText[i] = 0xff010101 * (i + 1) | 0xff000000;
        with.mColors.mSelectedRow = 0xff010203;
        with.mHighlightedRow = 0xff040506;
        with.mNormalRow = 0xff070809;
        with.mDisabledRow = 0xff0a0b0c;
        with.mRowHeight = 19;
    }
};

inline HoodScene &Now() { return *static_cast<HoodScene *>(gScene); }

// ---- Stand-ins --------------------------------------------------------------------------------------------------------

inline bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *proc,
                                    cIGZScriptableControlSet **out, bool screenSized)
{
    difftest::NotCounted notCounted;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + (proc == nullptr ? "null" : "proc") + "," +
        N(screenSized) + ")");
    if (instance == nhood_preview::kIndexScript) {
        if (Now().indexLoads) Now().indexControls.HandOut(U(out));
        return Now().indexLoads;
    }
    const auto it = Now().scripts.find(instance);
    if (it == Now().scripts.end()) return false;
    if (it->second->hasSet) it->second->controls.HandOut(U(out));
    return it->second->loads;
}
inline bool __fastcall StandLoadFromWindow(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    Log("LoadFromWindow(" + Tag(window) + ")");
    HoodScene::FillTable(table, Now().index);
    return true;
}
inline bool __fastcall StandLoadFromChild(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    if (Now().hasStyle) HoodScene::FillTable(table, Now().style);
    return Now().hasStyle;
}
inline bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    difftest::NotCounted notCounted;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    Thing *const image = Now().Image(instance);
    if (image != nullptr) image->HandOut(U(out));
    return image != nullptr;
}
inline bool __cdecl StandScaleBuffer(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out,
                                     uint8_t zeroTransparent)
{
    difftest::NotCounted notCounted;
    Log("ScaleBuffer(" + Tag(source) + "," + N(width) + "x" + N(height) + "," + Hex(iid) + "," + N(zeroTransparent) + ")");
    Now().scaled.HandOut(U(out));
    return true;
}
// A table text says which one it is, with a place for the text that some of them take.
inline std::string TableTextOf(uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    return "text " + Hex(table & 0xffff) + " " + Hex(entry & 0xffff) + " " + Hex(group) + " " + Hex(type) + " of %s";
}
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    std::string text;
    {
        difftest::NotCounted notCounted;
        text = TableTextOf(table, entry, group, type);
    }
    self->ConstructEmpty();
    self->mString.FromChar(text.c_str());
    difftest::NotCounted notCounted;
    std::string().swap(text);
    return self;
}
inline bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionText(" + Hex(id) + "," + Hex(a) + "," + Hex(b) + "," + N(mask) + ")");
    const auto it = Now().options.find(id);
    if (it == Now().options.end()) return false;
    out->FromChar(it->second.c_str());
    return true;
}
inline uint32_t __cdecl StandOptionMask() { return Now().optionMask; }
inline uint32_t __cdecl StandRunningProduct() { return Now().product; }
inline void __cdecl StandElideText(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    Log(std::string("ElideText('") + text->ToChar() + "'," + Hex(fontId) + "," + N(width) + "x" + N(height) + "," +
        N(wrap) + ")");
    text->FromChar("Short...");
}
inline bool __cdecl StandIsValidLotName(const cIGZString *name)
{
    Log(std::string("IsValidLotName('") + name->ToChar() + "')");
    return Now().nameIsValid;
}
inline bool __cdecl StandDirectoryExists(cRZString *path)
{
    Log(std::string("DirectoryExists(") + path->ToChar() + ")");
    return Now().folderExists;
}
inline uint32_t __cdecl StandCreateDirectories(cRZString *path)
{
    Log(std::string("CreateDirectories(") + path->ToChar() + ")");
    return 1;
}
inline bool __fastcall StandListFiles(DirectoryScan *scan, void *, dscan::PathList *out)
{
    Log(std::string("ListFiles(") + scan->mDirectory.ToChar() + "," + scan->mPattern.ToChar() + "," +
        N(scan->mKeepDotDot) + "," + N(scan->mKeepDot) + "," + N(int32_t(scan->mCount)) + ")");
    for (const std::string &file : Now().files) out->emplace_back(cRZString(file.c_str()));
    return true;
}

// The functions of other classes the dialogs call.
struct HoodStands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch newPatch{0x824632u, Code(&GameNew)}, deletePatch{0x824624u, Code(&GameDelete)},
        atexitPatch{0x824cbeu, Code(&GameAtexit)};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadScript};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld};
    shape::StandIn onlyInRange{0x9350d2, &GZWinEnableOnlyInRange, &StandEnableOnlyInRange};
    shape::StandIn loadFromWindow{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadFromWindow};
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn scaleBuffer{0x7444d5, &ui_image::ScaleBuffer, &StandScaleBuffer};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn optionMask{0xb39380, &appinit::GetOptionMask, &StandOptionMask};
    shape::StandIn runningProduct{0xb39350, &cTSProductInfo::RunningProduct, &StandRunningProduct};
    shape::StandIn elideText{0x74190e, &ui_text::ElideText, &StandElideText};
    shape::StandIn validName{0x744884, &IsValidLotName, &StandIsValidLotName};
    shape::StandIn directoryExists{0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists};
    shape::StandIn createDirectories{0x1c4caf, &appbase::CreateDirectories, &StandCreateDirectories};
    shape::StandIn listFiles{0x1c5bbd, static_cast<bool (DirectoryScan::*)(dscan::PathList *)>(&DirectoryScan::ListFiles),
                             &StandListFiles};
};

// ---- What every one of the dialogs is asked ----------------------------------------------------------------------------

// What a getter that fills a string gives, for a string that has one already. The string's memory is the class's.
template <class S> void AskText(S &s, const char *what, const Entry &getter)
{
    alignas(cRZString) uint8_t memory[sizeof(cRZString)];
    auto *const text = new (memory) cRZString("before");
    s.CallVoid(what, getter, text->AsInterface());
    Log(std::string("'") + text->ToChar() + "'");
    difftest::AllocationCounter counter;
    text->~cRZString();
    s.blocks += long(counter.Blocks());
}

// The interfaces the object answers, on each of its faces, with the counts AddRef and Release give.
template <class S> void SameInterfaces(difftest::Context &ctx, std::initializer_list<int> faces, uint32_t own)
{
    HoodStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, own, own + 1}) {
        Both<S>(ctx, "iid " + Hex(iid), [&](S &s) {
            for (const int face : faces) {
                void *out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
                Log("no out " + N(cc_test::CallSlot<bool>(s.Face(face), 0, iid, static_cast<void **>(nullptr))));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("refs " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
            const uint32_t one = 1;
            std::memcpy(static_cast<uint8_t *>(s.object) + 4, &one, 4); // back, for the destructor
        });
    }
}

// The dialog's window loads or not, in every way.
template <class S> void SameInit(difftest::Context &ctx, const std::function<bool(S &, void **)> &init)
{
    HoodStands stands;
    const auto load = [&](const std::string &what, std::function<void(S &)> prepare, bool withOut = true) {
        Both<S>(ctx, what, [&](S &s) {
            prepare(s);
            void *controls = nullptr;
            Log("Init = " + N(init(s, withOut ? &controls : nullptr)));
            Log("controls " + Tag(controls));
        });
    };
    load("loads", [](S &) {});
    load("nowhere to put it", [](S &) {}, false);
    load("from its parent", [](S &s) { s.dialogScript.window.parent = &s.oldParent; });
    load("no such script", [](S &s) { s.scripts.clear(); });
    load("a script that fails", [](S &s) { s.dialogScript.loads = false; });
    load("no control set", [](S &s) { s.dialogScript.hasSet = false; });
    load("no window", [](S &s) { s.dialogScript.hasWindow = false; });
    load("no host", [](S &s) { s.dialogScript.window.faces.clear(); });
    load("the host refuses", [](S &s) { s.dialogScript.accepts = false; });
}

// Center, while the dialog runs and not; `center` is the entry and `running` the scene's flag.
template <class S>
void SameCenter(difftest::Context &ctx, const Entry &center, const std::function<void(S &, bool)> &setRunning,
                bool alsoWithoutManager = true)
{
    HoodStands stands;
    for (const bool running : {true, false}) {
        for (const int missing : {0, 1, 2}) {
            if (missing == 2 && !alsoWithoutManager) continue;
            Both<S>(ctx, "centre " + N(running) + " without " + N(missing), [&](S &s) {
                s.TakeAll();
                setRunning(s, running);
                if (missing == 1) s.hasMainWindow = false;
                if (missing == 2) s.NoWindowManager();
                s.CallVoid("Center", center);
                setRunning(s, false);
            });
        }
    }
}

} // namespace nhooddlg
