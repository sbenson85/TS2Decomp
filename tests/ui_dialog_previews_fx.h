#pragma once
// What the tests of lane 261223zb (tests/ui_winproc_set_price_dialog.cpp, tests/ui_winproc_sub_neighborhood_preview.cpp,
// tests/ui_winproc_manage_groups.cpp) add to tests/ui_sim_dialog_fx.h: windows that keep their flags, fakes of the controls
// and of the thumbnail service, and the scene of a dialog with list boxes.

#include "ui_sim_dialog_fx.h"

#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ts/cTSString.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinListBox.h"

namespace simdlg {

// Gives `window` flags that live: what is asked (slot 82) is what was set (slots 83 to 85).
inline void KeepFlags(WindowThing &window, uint32_t flags)
{
    const auto kept = std::make_shared<uint32_t>(flags);
    const auto set = [&window, kept](uint32_t mask, bool on, const char *how) {
        *kept = on ? *kept | mask : *kept & ~mask;
        Log(window.obj.label + how + Hex(mask) + (on ? " on" : " off"));
        return 1u;
    };
    window.Do(82, 1, [kept](const uint32_t *a) { return Al((*kept & a[0]) != 0); });
    window.Do(83, 2, [set](const uint32_t *a) { return set(a[0], (a[1] & 0xff) != 0, ".SetFlag "); });
    window.Do(84, 1, [set](const uint32_t *a) { return set(1, (a[0] & 0xff) != 0, ".SetVisible "); });
    window.Do(85, 0, [set](const uint32_t *) { return set(1, false, ".Hide "); });
}

// fakes: cIGZWinText
struct LabelThing : Thing {
    WindowThing window;
    LabelThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetCaption", "s");
    }
};

// fakes: cIGZWinTextEdit, with a text that lives.
struct EditThing : Thing {
    WindowThing window;
    std::string text;
    EditThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(5, [this] { return U(window.get()); });
        Say(28, "ScrollToTop");
        Do(47, 1, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(text.c_str());
            return 1u;
        });
        Answer(48, [this] { return U(text.c_str()); });
        Answer(49, [this] { return static_cast<uint32_t>(text.size()); });
        Do(50, 2, [this](const uint32_t *a) {
            text = Text(a[0]);
            Log(obj.label + ".SetText('" + text + "'," + N((a[1] & 0xff) != 0) + ")");
            return 1u;
        });
        Say(81, "SetSelection", "dd");
        Say(82, "SetFlagBits", "x");
    }
};

// fakes: cIGZWinBitmap
struct PictureThing : Thing {
    WindowThing window;
    PictureThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetImage", "p");
    }
};

// A button that answers its image type (slot 11).
inline void KeepType(ButtonThing &button, uint32_t type)
{
    button.Answer(11, [type] { return type; });
    button.Say(13, "SetType", "d");
}

// fakes: cITSUIServiceManager and its thumbnail service (cITSUIThumbnailService), which gives `picture` or nothing.
struct ThumbnailServices {
    Thing manager{"uiServices"}, thumbnails{"thumbnails"}, picture{"picture"};
    bool found = true, hasThumbnails = true;

    explicit ThumbnailServices(Scene &scene)
    {
        for (Thing *t : {&manager, &thumbnails, &picture}) scene.Know(*t);
        scene.services[{0x0bd09b0b, cITSUIServiceManager::kIid}] = &manager;
        manager.Answer(4, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
        thumbnails.DoWide<11, 7>([this](const uint32_t *a) {
            return Give("GetSimPortrait(" + Hex(a[0]) + "," + Size(a + 1) + Hex(a[5] & 0xff) + "," + Hex(a[6] & 0xff), a[4]);
        });
        thumbnails.DoWide<17, 7>([this](const uint32_t *a) {
            return Give("GetRealtimeSimThumbnail(" + Hex(a[0]) + "," + Size(a + 1) + Hex(a[5] & 0xff) + "," + Hex(a[6]),
                        a[4]);
        });
        thumbnails.DoWide<34, 7>([this](const uint32_t *a) {
            return Give("RenderScaledObjectThumbnail(" + Tag(a[0]) + "," + Size(a + 1) + Hex(a[5] & 0xff) + "," + Hex(a[6]),
                        a[4]);
        });
        thumbnails.Do(37, 5, [this](const uint32_t *a) {
            return Give("GetScaledSceneThumbnail(" + Tag(a[0]) + "," + Size(a + 1), a[4]);
        });
        thumbnails.Do(51, 5, [this](const uint32_t *a) {
            return Give("GetScaledNeighborhoodThumbnail(" + Tag(a[0]) + "," + Size(a + 1), a[4]);
        });
    }
    static std::string Size(const uint32_t *a) { return N(int32_t(a[0])) + "x" + N(int32_t(a[1])) + "," + Hex(a[2]) + ","; }
    uint32_t Give(const std::string &call, uint32_t out)
    {
        Log("thumbnails." + call + ")");
        if (found) picture.HandOut(out);
        return Al(found);
    }
};

// ---- Dialogs with list boxes ----------------------------------------------------------------------------------------

// fakes: cITSWinListBox, with rows that live. Sort tells what the orders it was given say of every two rows.
struct ListThing : Thing {
    struct Row {
        uint32_t key, cellData;
    };
    struct Order {
        uint32_t column;
        cITSWinListBox::SortCompareFn compare;
    };
    WindowThing window;
    std::vector<Row> rows;
    std::vector<Order> orders;
    int32_t selected = -1;
    uint32_t rowHeight = 21;
    bool keyThere = true;
    std::function<void()> onSelect; // the message a selection sends; a list with one also keeps what is selected

    ListThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        window.area = {4, 5, 204, 111};
        faces[cITSWinListBox::kIid] = this;
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetVisibleRowCount", "d");
        Say(5, "SetRowHeight", "d");
        Say(6, "SetFont", "p");
        Say(7, "SetTransparentBackground", "b");
        Answer(12, [this] { return rowHeight; });
        Say(13, "AddColumn", "d");
        Answer(19, [this] { return static_cast<uint32_t>(rows.size()); });
        Do(20, 4, [this](const uint32_t *a) {
            return Add("AddImageRow(" + Tag(a[0]) + "," + Cell(a[1]) + "," + Hex(a[2]) + "," + N((a[3] & 0xff) != 0), a[2], a[1]);
        });
        Do(21, 5, [this](const uint32_t *a) {
            return Add("AddTextRowWithColors('" + std::string(Text(a[0])) + "'," + Colors(a[1]) + "," + Tag(a[2]) + "," +
                           Cell(a[3]) + "," + Hex(a[4]),
                       a[4], a[3]);
        });
        Do(22, 4, [this](const uint32_t *a) {
            return Add("AddTextRow('" + std::string(Text(a[0])) + "'," + Tag(a[1]) + "," + Cell(a[2]) + "," + Hex(a[3]), a[3],
                       a[2]);
        });
        Do(24, 5, [this](const uint32_t *a) {
            Log(obj.label + ".AddTextCell(" + N(int32_t(a[0])) + ",'" + Text(a[1]) + "'," + Colors(a[2]) + "," + Tag(a[3]) +
                "," + Cell(a[4]) + ")");
            return 1u;
        });
        Do(26, 1, [this](const uint32_t *a) {
            Log(obj.label + ".ClearRows(" + N((a[0] & 0xff) != 0) + ")");
            rows.clear();
            selected = -1;
            return 1u;
        });
        Do(30, 2, [this](const uint32_t *a) {
            if (!keyThere || a[0] >= rows.size()) return Al(false);
            std::memcpy(reinterpret_cast<void *>(a[1]), &rows[a[0]].key, 4);
            return Al(true);
        });
        Do(31, 2, [this](const uint32_t *a) {
            for (uint32_t row = 0; row < rows.size(); ++row) {
                if (rows[row].key != a[0]) continue;
                std::memcpy(reinterpret_cast<void *>(a[1]), &row, 4);
                return Al(true);
            }
            return Al(false);
        });
        On(41, 4, [this](void *, const uint32_t *a) {
            Log(obj.label + ".SelectRow(" + N(int32_t(a[0])) + "," + N((a[1] & 0xff) != 0) + "," + N((a[2] & 0xff) != 0) + "," +
                N((a[3] & 0xff) != 0) + ")");
            if (onSelect) {
                selected = int32_t(a[0]);
                onSelect();
            }
            return 1u;
        });
        Answer(43, [this] { return static_cast<uint32_t>(selected); });
        Do(45, 0, [this](const uint32_t *) {
            Log(obj.label + ".ClearSelection");
            if (onSelect) selected = -1;
            return 1u;
        });
        Say(48, "SetSelectedBgColor", "xb");
        Say(49, "SetHoverBgColor", "xb");
        Say(50, "SetNormalBgColor", "xb");
        Say(51, "SetDisabledBgColor", "xb");
        DoWide<52, 6>([this](const uint32_t *a) {
            Log(obj.label + ".SetScrollbar(" + N((a[0] & 0xff) != 0) + "," + N((a[1] & 0xff) != 0) + "," + Tag(a[2]) + "," +
                Tag(a[3]) + "," + Tag(a[4]) + "," + N(int32_t(a[5])) + ")");
            return 1u;
        });
        On(61, 0, [this](void *, const uint32_t *) {
            Log(obj.label + ".Sort");
            for (const Order &order : orders) {
                for (const Row &a : rows) {
                    for (const Row &b : rows) {
                        if (a.key == b.key) continue;
                        Log("column " + N(int32_t(order.column)) + ": " + Hex(a.key) + " to " + Hex(b.key) + " is " +
                            N(order.compare(a.cellData, b.cellData, a.key, b.key, true)));
                    }
                }
            }
            return 1u;
        });
        Do(62, 3, [this](const uint32_t *a) {
            Log(obj.label + ".AddSortCriterion(" + N(int32_t(a[0])) + "," + N((a[1] & 0xff) != 0) + ")");
            orders.push_back({a[0], reinterpret_cast<cITSWinListBox::SortCompareFn>(a[2])});
            return 1u;
        });
    }
    void SetKeys(std::initializer_list<uint32_t> keys)
    {
        rows.clear();
        for (const uint32_t key : keys) rows.push_back({key, 0});
    }
    uint32_t Add(const std::string &call, uint32_t key, uint32_t cellData)
    {
        Log(obj.label + "." + call + ")");
        rows.push_back({key, cellData});
        return 1u;
    }
    // A cell's data is a number or an object.
    static std::string Cell(uint32_t data)
    {
        const std::string tag = Tag(data);
        return tag == "<unknown>" ? Hex(data) : tag;
    }
    static std::string Colors(uint32_t at)
    {
        const auto *colors = reinterpret_cast<const uint32_t *>(at);
        return Hex(colors[0]) + "," + Hex(colors[1]) + "," + Hex(colors[2]) + "," + Hex(colors[3]);
    }
};

constexpr uint32_t kCellUIServices = 0x10cc2a0, kCellWinMgr = 0x10f51ac;
constexpr uint32_t kFontServiceId = 0xc2c2eb0f, kFontServiceIid = 0x22c2eb1f;

// The scene of a dialog whose lists take their looks from a property table. fakes: cIGZWinCtrlMgr (the fonts), cIGZFont,
// cIGZBuffer
struct ListScene : Scene {
    ThumbnailServices ui{*this};
    Thing fonts{"fonts"}, font{"font"}, defaultFont{"defaultFont"}, arrows{"arrows"}, container{"container"}, thumb{"thumb"};
    std::map<std::string, std::string> style{{"kListBoxScrollbarThumb", "11"},
                                             {"kListBoxScrollbarArrows", "12"},
                                             {"kListBoxScrollbarContainer", "13"},
                                             {"kListBoxTextColorNormal", "1,2,3"},
                                             {"kListBoxTextColorSelected", "4,5,6"},
                                             {"kListBoxTextColorHighlited", "7,8,9"},
                                             {"kListBoxTextColorDisabled", "10,11,12"},
                                             {"kListBoxSelectedRowColor", "13,14,15"},
                                             {"kListBoxFont", "f0"},
                                             {"kListBoxRowHeight", "17"}};
    bool hasStyle = true, imagesLoad = true, fontFound = true;

    ListScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&fonts, &font, &defaultFont, &arrows, &container, &thumb}) Know(*t);
        cells.Set(kCellUIServices, ui.manager.get());
        cells.Set(kCellWinMgr, winMgr.get());
        services[{kFontServiceId, kFontServiceIid}] = &fonts;
        fonts.Do(5, 1, [this](const uint32_t *a) {
            Log("fonts.GetFont(" + Hex(a[0]) + ")");
            return a[0] == 0x6c17c8f0 ? U(defaultFont.get()) : fontFound ? U(font.get()) : 0u;
        });
        winMgr.Say(38, "SetFocus", "p");
    }
    // The image resource with this instance; null when it does not load.
    virtual Thing *Image(uint32_t instance)
    {
        if (!imagesLoad) return nullptr;
        return instance == 0x11 ? &thumb : instance == 0x12 ? &arrows : instance == 0x13 ? &container : nullptr;
    }
    virtual std::string TableText(uint32_t table, uint32_t entry) = 0;

    static void FillTable(cTSUIPropertyTable *table, const std::map<std::string, std::string> &with)
    {
        for (const auto &property : with) cc_test::CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    }
};

inline ListScene &NowList() { return *static_cast<ListScene *>(gScene); }

inline bool __fastcall StandLoadFromChild(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    if (NowList().hasStyle) ListScene::FillTable(table, NowList().style);
    return NowList().hasStyle;
}
inline bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    difftest::NotCounted notCounted;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    Thing *const image = NowList().Image(instance);
    if (image != nullptr) image->HandOut(U(out));
    return image != nullptr;
}
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    table &= 0xffff;
    entry &= 0xffff;
    Log("text " + Hex(table) + " " + Hex(entry) + " " + Hex(group) + " " + Hex(type));
    self->ConstructEmpty();
    self->mString.FromChar(NowList().TableText(table, entry).c_str());
    return self;
}

// The functions of other classes that such a dialog calls as well; ours and tested elsewhere.
struct ListStands : Stands {
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
};

} // namespace simdlg
