#pragma once
// The world of tests/ui_winproc_pick_neighborhood_location_dialog.cpp (lane 261224zm): neighbourhoods with lots, the
// families who own them, the windows of the dialog's two scripts with lists that keep their rows, and the services the
// dialog asks. It adds to tests/ui_sim_dialog_fx.h, which says how a case runs.
//
// The neighbourhoods and lots answer the questions about themselves from the same few facts (kind, category, flags), so
// that no case has one the game could not have.

#include "ui_sim_dialog_fx.h"

#include "app/AppInit.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cITSPerson.h"
#include "ts/PersonOnLot.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSString.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcPickNeighborhoodLocationDialog.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>

namespace pickdlg {

using namespace simdlg;
using Dialog = cTSWinProcPickNeighborhoodLocationDialog;
using A = cTSWinProcPickNeighborhoodLocationDialogAdapters;

constexpr uint32_t kPurposes[] = {Dialog::kMoveGraveTo, Dialog::kGoToLot,         Dialog::kBuyBusiness,
                                  Dialog::kTransferOwnLot,  Dialog::kPickOwnLot,     Dialog::kBuyVacationHome,
                                  Dialog::kPickAnyLot,  Dialog::kGoOnVacationTo};

// ---- Windows and controls ---------------------------------------------------------------------------------------------

// fakes: ifaces::cIGZWin, with flags that live: what slots 82 and 86 say is what 83 to 85 set.
struct FlagWindow : WindowThing {
    uint32_t flags = 3;
    FlagWindow(const std::string &name, uint32_t windowId) : WindowThing(name, windowId)
    {
        Do(82, 1, [this](const uint32_t *a) { return Al((flags & a[0]) != 0); });
        Do(83, 2, [this](const uint32_t *a) { return Set("SetFlag", a[0], (a[1] & 0xff) != 0); });
        Do(84, 1, [this](const uint32_t *a) { return Set("SetVisible", 1, (a[0] & 0xff) != 0); });
        Do(85, 0, [this](const uint32_t *) { return Set("Hide", 1, false); });
        Answer(86, [this] { return Al((flags & 1) != 0); });
    }
    uint32_t Set(const char *how, uint32_t mask, bool on)
    {
        flags = on ? flags | mask : flags & ~mask;
        Log(obj.label + "." + how + "(" + Hex(mask) + (on ? ",on)" : ",off)"));
        return 1u;
    }
};

// A control: its own interface, and its window in slot 3.
struct ControlThing : Thing {
    FlagWindow window;
    ControlThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
    }
};

// fakes: cIGZWinText
struct LabelThing : ControlThing {
    LabelThing(const std::string &name, uint32_t id) : ControlThing(name, id)
    {
        window.area = {4, 5, 94, 25};
        Do(20, 1, [id](const uint32_t *a) {
            Out(a[0], reinterpret_cast<const void *>(uintptr_t(0x5f000000 + id)));
            return Al(true);
        });
    }
};

// fakes: cIGZBuffer
struct ImageThing : Thing {
    uint32_t width, height;
    ImageThing(const std::string &name, uint32_t itsWidth, uint32_t itsHeight) : Thing(name), width(itsWidth), height(itsHeight)
    {
        Answer(9, [this] { return width; });
        Answer(10, [this] { return height; });
    }
};

// fakes: cIGZWinBitmap
struct PictureThing : ControlThing {
    ImageThing *image = nullptr;
    PictureThing(const std::string &name, uint32_t id) : ControlThing(name, id)
    {
        Say(4, "SetImage", "p");
        Do(5, 2, [this](const uint32_t *a) {
            Log(obj.label + ".GetImage(" + Hex(a[0]) + ")");
            if (image != nullptr) image->HandOut(a[1]);
            return Al(image != nullptr);
        });
    }
};

// fakes: cITSWinListBox, with rows that live and are not sorted (the box sorts them; the comparator has its own test).
struct ListThing : ControlThing {
    struct Row {
        uint32_t data, key;
    };
    std::vector<Row> rows;
    int32_t selected = -1;
    uint32_t top = 0, rowHeight = 0;
    const void *compare = nullptr;

    ListThing(const std::string &name, uint32_t id) : ControlThing(name, id)
    {
        window.area = {4, 5, 204, 111};
        faces[cITSWinListBox::kIid] = this;
        Say(4, "SetVisibleRowCount", "d");
        Do(5, 1, [this](const uint32_t *a) {
            rowHeight = a[0];
            return Said("SetRowHeight", N(int32_t(a[0])));
        });
        Say(6, "SetFont", "p");
        Say(7, "SetTransparentBackground", "b");
        Answer(12, [this] { return rowHeight; });
        Say(13, "AddColumn", "d");
        Say(15, "ClearColumns");
        Say(18, "SetColumnAlignment", "dd");
        Answer(19, [this] { return static_cast<uint32_t>(rows.size()); });
        Do(20, 4, [this](const uint32_t *a) {
            rows.push_back({a[1], a[2]});
            return Said("AddImageRow", Tag(a[0]) + "," + Tag(a[1]) + "," + N(int32_t(a[2])) + "," + N((a[3] & 0xff) != 0));
        });
        Do(21, 5, [this](const uint32_t *a) {
            rows.push_back({a[3], a[4]});
            return Said("AddTextRowWithColors", std::string("'") + Text(a[0]) + "'," + Colors(a[1]) + "," + Tag(a[2]) + "," +
                                                    Tag(a[3]) + "," + N(int32_t(a[4])));
        });
        Do(22, 4, [this](const uint32_t *a) {
            rows.push_back({a[2], a[3]});
            return Said("AddTextRow",
                        std::string("'") + Text(a[0]) + "'," + Tag(a[1]) + "," + Tag(a[2]) + "," + N(int32_t(a[3])));
        });
        Do(24, 5, [this](const uint32_t *a) {
            return Said("AddTextCell", N(int32_t(a[0])) + ",'" + Text(a[1]) + "'," + Colors(a[2]) + "," + Tag(a[3]) + "," +
                                           Tag(a[4]));
        });
        Do(26, 1, [this](const uint32_t *a) {
            rows.clear();
            selected = -1;
            return Said("ClearRows", N((a[0] & 0xff) != 0));
        });
        Say(28, "SetRowEnabled", "db");
        Do(30, 2, [this](const uint32_t *a) {
            if (a[0] >= rows.size()) return Al(false);
            std::memcpy(reinterpret_cast<void *>(a[1]), &rows[a[0]].key, 4);
            return Al(true);
        });
        Do(34, 3, [this](const uint32_t *a) {
            if (a[0] == ~0u) Said("GetCellData", "no row"); // neither side should ask
            if (a[0] >= rows.size() || a[1] != 0) return Al(false);
            std::memcpy(reinterpret_cast<void *>(a[2]), &rows[a[0]].data, 4);
            return Al(true);
        });
        Say(39, "SetMaxSelections", "d");
        Do(41, 4, [this](const uint32_t *a) {
            selected = int32_t(a[0]);
            return Said("SelectRow", N(int32_t(a[0])) + "," + N((a[1] & 0xff) != 0) + "," + N((a[2] & 0xff) != 0) + "," +
                                         N((a[3] & 0xff) != 0));
        });
        Answer(43, [this] { return static_cast<uint32_t>(selected); });
        Do(45, 0, [this](const uint32_t *) {
            selected = -1;
            return Said("ClearSelection", "");
        });
        Say(48, "SetSelectedBgColor", "xb");
        Say(51, "SetDisabledBgColor", "xb");
        DoWide<52, 6>([this](const uint32_t *a) {
            return Said("SetScrollbar", N((a[0] & 0xff) != 0) + "," + N((a[1] & 0xff) != 0) + "," + Tag(a[2]) + "," + Tag(a[3]) +
                                            "," + Tag(a[4]) + "," + N(int32_t(a[5])));
        });
        Answer(59, [this] { return top; });
        Do(62, 3, [this](const uint32_t *a) {
            compare = reinterpret_cast<const void *>(a[2]);
            return Said("AddSortCriterion", N(int32_t(a[0])) + "," + N((a[1] & 0xff) != 0));
        });
    }
    static std::string Colors(uint32_t at)
    {
        const auto *colors = reinterpret_cast<const uint32_t *>(at);
        return Hex(colors[0]) + "/" + Hex(colors[1]) + "/" + Hex(colors[2]) + "/" + Hex(colors[3]);
    }
    uint32_t Said(const char *what, const std::string &args)
    {
        Log(obj.label + "." + what + "(" + args + ")");
        return 1u;
    }
};

// ---- Neighbourhoods and lots -------------------------------------------------------------------------------------------

// fakes: cITSLotInfo and its cITSBaseLotInfo
struct LotThing : Thing {
    Thing base;
    int32_t number, owner = 0;
    uint32_t type = 1, flags = 0, hobbies = 0;
    cRZString path, title, story;

    LotThing(const std::string &name, int32_t itsNumber)
        : Thing(name), base(name + ".base"), number(itsNumber), path((name + ".package").c_str()),
          title(("Lot " + name).c_str()), story(("Story of " + name).c_str())
    {
        Answer(4, [this] { return U(base.get()); });
        Answer(8, [this] { return U(static_cast<cIGZString *>(&path)); });
        Answer(18, [this] { return static_cast<uint32_t>(number); });
        Answer(19, [this] { return U(static_cast<cIGZString *>(&title)); });
        Answer(32, [this] { return type; });
        Answer(33, [this] { return static_cast<uint32_t>(owner); });
        base.Do(6, 2, [this](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = 10 + number;
            *reinterpret_cast<int32_t *>(a[1]) = 30 + number;
            return 1u;
        });
        base.Answer(8, [this] { return type; });
        base.Answer(21, [this] { return U(static_cast<cIGZString *>(&story)); });
        base.Do(24, 1, [this](const uint32_t *a) { return Al((flags & a[0]) == a[0]); });
        base.Answer(29, [this] { return hobbies; });
    }
};

// fakes: cITSNeighborhoodInfo, its cIGZPersistResource, and the cITSNeighborhood it stands for
struct HoodThing : Thing {
    int32_t number;
    uint32_t kind = 1, flags = 0;
    int32_t category = 0;
    cRZString title, story, prefix;
    Thing resource, place;
    std::vector<LotThing *> lots;
    int32_t at = -1; // the lot the walk through them is at
    Thing *inventory = nullptr;

    HoodThing(const std::string &name, int32_t itsNumber)
        : Thing(name), number(itsNumber), title(("The " + name).c_str()), story(("About " + name).c_str()),
          prefix((name + "_prefix").c_str()), resource(name + ".resource"), place(name + ".place")
    {
        Answer(4, [this] { return U(static_cast<cIGZString *>(&title)); });
        Answer(6, [this] { return U(static_cast<cIGZString *>(&story)); });
        Answer(8, [this] { return U(static_cast<cIGZString *>(&prefix)); });
        Answer(12, [this] { return static_cast<uint32_t>(number); });
        Do(14, 1, [this](const uint32_t *a) { return Al((flags & a[0]) == a[0]); });
        Answer(18, [this] { return kind; });
        Answer(22, [this] { return static_cast<uint32_t>(category); });
        Answer(24, [this] { return U(resource.get()); });
        Answer(31, [this] { return Al(IsVacationPlace()); });
        Answer(32, [this] { return Al(category == 13 && (flags & 4) != 0); });
        Answer(33, [this] { return Al(category == 16 && (flags & 4) != 0); });
        resource.Answer(6, [this] { return Group(); });
        place.DoWide<23, 5>([this](const uint32_t *a) {
            Log(obj.label + ".GetLotValue(" + N(int32_t(a[0])) + "," + Hex(a[4] & 0xff) + ")");
            *reinterpret_cast<int32_t *>(a[1]) = 1000 * number + int32_t(a[0]);
            *reinterpret_cast<uint8_t *>(a[2]) = *reinterpret_cast<uint8_t *>(a[3]) = 1;
            return Al(true);
        });
        place.Do(39, 1, [this](const uint32_t *a) {
            Log(obj.label + ".GetSimInventory(" + N(int32_t(a[0])) + ")");
            return inventory == nullptr ? 0u : U(inventory->get());
        });
        place.Answer(54, [this] {
            at = 0;
            return Lot();
        });
        place.Answer(55, [this] {
            if (at < static_cast<int32_t>(lots.size())) ++at;
            return Lot();
        });
    }
    bool IsVacationPlace() const { return kind >= 5 && kind <= 7; }
    uint32_t Group() const { return 0x9000u + static_cast<uint32_t>(number); }
    uint32_t Lot() const { return at < static_cast<int32_t>(lots.size()) ? U(lots[static_cast<size_t>(at)]->get()) : 0u; }
};

// ---- The scene ---------------------------------------------------------------------------------------------------------

constexpr uint32_t kCellUIServices = 0x10cc2a0, kCellController = 0x10cc2a8, kCellPersist = 0x10faf6c;
constexpr std::pair<uint32_t, uint32_t> kFontService{0xc2c2eb0f, 0x22c2eb1f}, kWinMgrService{0xa417445e, 0x5a4};
constexpr uint32_t kUIServiceId = 0x0bd09b0b;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kPicture = 0x5000, kNoPicture = 0x500a, kDescription = 0x6000, kTitle = 0x9000, kName = 0xa000,
                   kNoLots = 0xb000, kPrompt = 0xc000, kPrice = 0xc001, kSize = 0xd000, kProperties = 0xcccc;
constexpr int32_t kTraveller = 77; // a neighbour id
constexpr uint32_t kSupernatural = 0x54, kWitchBit = 0x400;
constexpr uint32_t kUniversities = 2, kHobbyLots = 0x2000; // options of the command line
constexpr uint32_t kSecret = 4, kHidden = 8;               // flags of a neighbourhood
constexpr uint32_t kApartment = 0x40;                      // of a base lot
constexpr uint32_t kMembership = 0x53f9df4e;

extern const Entry kDeletingDestructor;

struct PickScene : Scene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSGameStateController, cITSNeighborhoodManager, cITSNeighborhoodGroupData, cITSFamilyManager, cITSFamily,
    // cITSNeighborManager, GscObjectTable, GscObjectDefTable, cTSSimulator, cITSPersistSystem, cITSUIServiceManager,
    // cITSUIThumbnailService, cIGZWinCtrlMgr (the fonts)
    Thing controller{"controller"}, hoodManager{"hoodManager"}, groups{"groups"}, families{"families"}, family{"family"},
        otherFamily{"otherFamily"}, neighbors{"neighbors"}, objects{"objects"}, definitions{"definitions"},
        simulator{"simulator"}, persist{"persist"}, uiServices{"uiServices"}, thumbnails{"thumbnails"}, fonts{"fonts"},
        font{"font"}, defaultFont{"defaultFont"}, inventory{"inventory"}, token{"token"}, otherToken{"otherToken"};
    // The dialog's target, a Sim, and what the script that opened it knows. fakes: cTSObject, cITSPerson, cITSObjectHandle and
    // cTSTreeStackElem (the frame), cTSBehavior, cITSObjectSelector, cITSObjectFileRef
    Thing target{"target"}, person{"person"}, travellerOnLot{"travellerOnLot"}, stackObject{"stackObject"}, frame{"frame"},
        behavior{"behavior"}, treeOwner{"treeOwner"}, record{"record"}, sourceFile{"sourceFile"}, objectFile{"objectFile"},
        globalsFile{"globalsFile"};
    ImageThing thumb{"thumb", 9, 9}, arrows{"arrows", 9, 9}, container{"container", 9, 9}, ownIcon{"ownIcon", 80, 20},
        vacationIcon{"vacationIcon", 128, 20}, occupiedIcon{"occupiedIcon", 96, 20}, secretIcon{"secretIcon", 60, 20},
        hobbyIcon{"hobbyIcon", 64, 20}, mask{"mask", 71, 53}, fitted{"fitted", 71, 53}, thumbnail{"thumbnail", 200, 100};

    std::vector<HoodThing *> hoods;                    // the first is the main one
    std::vector<LotThing *> lots;                      // of them all
    HoodThing *current = nullptr;                      // where the game is
    LotThing *currentLot = nullptr;
    int32_t transitionFrom = 1, transitionLot = 0;     // a family on its way
    bool lotFlagsLocked = false, hasFamily = true, hasHomeFamily = true;
    uint32_t vacationLot = 0, options = kUniversities | kHobbyLots;
    std::map<int32_t, Thing *> tenants;                // families in lots, by the lot's number
    std::map<int32_t, Thing *> neighborsById;
    std::vector<uint32_t> members;                     // of the family, by person data id
    std::map<std::string, bool> trees;                 // what the target's behaviours answer
    bool travellerIsHere = true, hasGlobals = true, hasObjects = true, hasDefinitions = true, hasRecord = true, hasFile = true,
         targetIsPerson = true;
    uint32_t supernatural = 0, simRow = 0x5555000c;    // 12
    int16_t arguments[2] = {3, 78};
    int32_t runningLot = -1;
    InventoryTokenList tokens;
    InventoryPropertyList hobbies{0x00, 0xcd, 0xd5}, otherProperties{0xce};
    std::vector<uint32_t> missingImages, missingFonts;
    int secretImages = 0;
    bool thumbnailLoads = true, hasStyle = true;
    std::map<std::string, std::string> style{
        {"kListBoxScrollbarThumb", "11"},       {"kListBoxScrollbarArrows", "12"},      {"kListBoxScrollbarContainer", "13"},
        {"kListBoxTextColorNormal", "1,2,3"},   {"kListBoxTextColorSelected", "4,5,6"}, {"kListBoxTextColorHighlited", "7,8,9"},
        {"kListBoxTextColorDisabled", "10,11,12"}, {"kListBoxSelectedRowColor", "13,14,15"},
        {"kListBoxDisabledRowColor", "22,23,24"}, {"kListBoxFont", "f0"}, {"kListBoxRowHeight", "17"}, {"kListBoxIconOCL", "14"}};

    // The windows of the scripts.
    ListThing hoodList{"hoodList", Dialog::kNeighborhoodListBox}, lotList{"lotList", Dialog::kLotListBox};
    PictureThing picture{"picture", kPicture}, noPicture{"noPicture", kNoPicture};
    LabelThing nameLabel{"nameLabel", kName}, titleText{"titleText", kTitle};
    Thing description{"description"}; // fakes: cIGZWinTextEdit
    FlagWindow *title = nullptr, *price = nullptr;

    PickScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&controller, &hoodManager, &groups, &families, &family, &otherFamily, &neighbors, &objects, &definitions,
                         &simulator, &persist, &uiServices, &thumbnails, &fonts, &font, &defaultFont, &inventory, &token,
                         &otherToken, &target, &person, &travellerOnLot, &stackObject, &frame, &behavior, &treeOwner, &record,
                         &sourceFile, &objectFile, &globalsFile, &description, static_cast<Thing *>(&thumb),
                         static_cast<Thing *>(&arrows), static_cast<Thing *>(&container), static_cast<Thing *>(&ownIcon),
                         static_cast<Thing *>(&vacationIcon), static_cast<Thing *>(&occupiedIcon),
                         static_cast<Thing *>(&secretIcon), static_cast<Thing *>(&hobbyIcon), static_cast<Thing *>(&mask),
                         static_cast<Thing *>(&fitted), static_cast<Thing *>(&thumbnail)})
            Know(*t);
        for (ControlThing *control : {static_cast<ControlThing *>(&hoodList), static_cast<ControlThing *>(&lotList),
                                      static_cast<ControlThing *>(&picture), static_cast<ControlThing *>(&noPicture),
                                      static_cast<ControlThing *>(&nameLabel), static_cast<ControlThing *>(&titleText)}) {
            Know(*control);
            Know(control->window);
        }
        SetServices();
        SetGame();
        SetHoods();
        SetTarget();
        Build(Dialog::kSize, 0x6e2e52, cTSWinProcPickNeighborhoodLocationDialog_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
        if (side == 0) { // what the original's constructor leaves unset
            d->mRowHeight = 0;
            d->mNeighborId = 0;
        }
    }

    // ---- the services

    void SetServices()
    {
        cells.Set(kCellUIServices, uiServices.get());
        cells.Set(kCellController, controller.get());
        cells.Set(kCellPersist, persist.get());
        services[{kUIServiceId, cITSUIServiceManager::kIid}] = &uiServices;
        services[kFontService] = &fonts;
        fonts.Do(5, 1, [this](const uint32_t *a) {
            Log("fonts.GetFont(" + Hex(a[0]) + ")");
            if (std::find(missingFonts.begin(), missingFonts.end(), a[0]) != missingFonts.end()) return 0u;
            return a[0] == 0xf0 ? U(font.get()) : U(defaultFont.get());
        });
        persist.Do(10, 1, [](const uint32_t *a) {
            Log(std::string("persist.GetGroupIdForPathChars(") + reinterpret_cast<const char *>(a[0]) + ")");
            return 0x7f000000u + static_cast<uint32_t>(std::strlen(reinterpret_cast<const char *>(a[0])));
        });
        uiServices.Answer(4, [this] { return U(thumbnails.get()); });
        thumbnails.Do(44, 4, [this](const uint32_t *a) {
            Log("thumbnails.GetLotThumbnail(" + Hex(a[0]) + "," + Tag(a[1]) + "," + Hex(a[2]) + ")");
            if (thumbnailLoads) thumbnail.HandOut(a[3]);
            return Al(thumbnailLoads);
        });
        thumbnails.Do(52, 3, [this](const uint32_t *a) {
            Log("thumbnails.GetNeighborhoodThumbnail(" + Tag(a[0]) + "," + Hex(a[1]) + ")");
            if (thumbnailLoads) thumbnail.HandOut(a[2]);
            return Al(thumbnailLoads);
        });
        static const cRZString gameTitle("the game");
        toolbar.Answer(45, [] { return U(static_cast<const cIGZString *>(&gameTitle)); });
        toolbar.Do(82, 5, [](const uint32_t *a) {
            Log(std::string("toolbar.ShowDialog('") + Text(a[0]) + "','" + Text(a[1]) + "'," + N(int32_t(a[2])) + "," +
                N(int32_t(a[3])) + "," + Tag(a[4]) + ")");
            return 1u;
        });
    }

    void SetGame()
    {
        globals.Answer(3, [this] { return U(simulator.get()); });
        globals.Answer(7, [this] { return U(groups.get()); });
        globals.Answer(8, [this] { return U(hoodManager.get()); });
        globals.Answer(9, [this] { return U(families.get()); });
        globals.Answer(10, [this] { return U(neighbors.get()); });
        globals.Answer(23, [this] { return U(controller.get()); });
        globals.Answer(24, [this] { return hasDefinitions ? U(definitions.get()) : 0u; });
        globals.Answer(26, [this] { return hasObjects ? U(objects.get()) : 0u; });
        simulator.Do(15, 1, [this](const uint32_t *a) {
            if (a[0] != 10) Log("simulator.GetGlobal(" + N(int32_t(a[0])) + ")");
            return 0x44440000u | (static_cast<uint32_t>(runningLot) & 0xffff);
        });
        simulator.Do(40, 1, [](const uint32_t *a) {
            Log("simulator.GetLotValue(" + N((a[0] & 0xff) != 0) + ")");
            return 4321u;
        });
        controller.Answer(6, [this] { return current == nullptr ? 0u : U(current->get()); });
        controller.Answer(9, [this] { return currentLot == nullptr ? 0u : U(currentLot->get()); });
        controller.Answer(14, [this] { return hasFamily ? U(family.get()) : 0u; });
        controller.Answer(26, [this] { return Al(lotFlagsLocked); });
        controller.Answer(27, [this] { return static_cast<uint32_t>(transitionLot); });
        controller.Do(28, 1, [this](const uint32_t *a) {
            LotTransitionInfo info{};
            info.mUnidentified04 = static_cast<uint32_t>(transitionFrom);
            std::memcpy(reinterpret_cast<void *>(a[0]), &info, sizeof info);
            return 1u;
        });
        families.Do(10, 1, [this](const uint32_t *a) {
            if (static_cast<int32_t>(a[0]) != transitionLot) Log("families.FindFamilyByLot(" + N(int32_t(a[0])) + ")");
            return hasHomeFamily ? U(otherFamily.get()) : 0u;
        });
        families.Do(12, 1, [this](const uint32_t *a) {
            const auto it = tenants.find(static_cast<int32_t>(a[0]));
            return it == tenants.end() ? 0u : U(it->second->get());
        });
        for (Thing *t : {&family, &otherFamily}) {
            const bool odd = t == &otherFamily; // the other family has the members of odd ids
            t->Do(29, 1, [this, odd](const uint32_t *a) {
                return Al(odd ? (a[0] & 1) != 0 : std::find(members.begin(), members.end(), a[0]) != members.end());
            });
        }
        family.Answer(46, [this] { return vacationLot; });
        // 0 stands for nobody where the dialog keeps an id: a neighbour and a member of the family has it, to be noticed.
        for (const int32_t id : {0, 5, 12, 13, 14, kTraveller, 78, 79}) {
            Thing &neighbor = New<Thing>("neighbor" + N(id));
            neighbor.Answer(15, [id] { return 0x1000u + static_cast<uint32_t>(id); });
            neighborsById[id] = &neighbor;
        }
        members = {0x1000, 0x1000 + 5, 0x1000 + 12, 0x1000 + 14};
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            if ((a[1] & 0xff) != 1) Log("neighbors.GetNeighbor flag " + Hex(a[1] & 0xff));
            const auto it = neighborsById.find(static_cast<int32_t>(a[0]));
            return it == neighborsById.end() ? 0u : U(it->second->get());
        });
        objects.Do(29, 1, [this](const uint32_t *a) {
            Log("objects.FindObject(" + N(int32_t(a[0])) + ")");
            return U(stackObject.get());
        });
        objects.Do(43, 1, [this](const uint32_t *a) {
            if (a[0] != 0x1000u + kTraveller) Log("objects.FindObjectByHandle(" + Hex(a[0]) + ")");
            return travellerIsHere ? U(travellerOnLot.get()) : 0u;
        });
        travellerOnLot.Do(10, 2, [this](const uint32_t *a) {
            if (a[0] != kSupernatural || a[1] != 1) Log("travellerOnLot.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0x33330000u | supernatural;
        });
        SetInventory();
    }

    void SetInventory()
    {
        inventory.Do(28, 1, [this](const uint32_t *a) {
            new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(tokens.begin());
            return a[0];
        });
        inventory.Do(29, 1, [this](const uint32_t *a) {
            new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(tokens.end());
            return a[0];
        });
        const auto properties = [](Thing &of, uint32_t guid, InventoryPropertyList &list) {
            of.Answer(6, [guid] { return guid; });
            of.Do(25, 1, [&list](const uint32_t *a) {
                new (reinterpret_cast<void *>(a[0])) InventoryPropertyList::iterator(list.begin());
                return a[0];
            });
            of.Do(26, 1, [&list](const uint32_t *a) {
                new (reinterpret_cast<void *>(a[0])) InventoryPropertyList::iterator(list.end());
                return a[0];
            });
        };
        properties(token, kMembership, hobbies);
        properties(otherToken, 0x1234, otherProperties);
        SetTokens({&otherToken, nullptr, &token});
    }
    void SetTokens(std::initializer_list<Thing *> held)
    {
        tokens.clear();
        for (Thing *one : held) {
            tokens.push_back(cRZAutoRefCount<cITSInventoryToken>(one == nullptr ? nullptr : one->As<cITSInventoryToken>()));
            if (one != nullptr) one->net = 0;
        }
    }

    // ---- the neighbourhoods: one of every sort

    LotThing &AddLot(HoodThing &hood, uint32_t type, int32_t owner = 0, uint32_t flags = 0, uint32_t lotHobbies = 0)
    {
        LotThing &lot = New<LotThing>(hood.obj.label + "." + N(int32_t(hood.lots.size() + 1)), int32_t(lots.size()) + 1);
        Know(lot.base);
        lot.type = type;
        lot.owner = owner;
        lot.flags = flags;
        lot.hobbies = lotHobbies;
        lots.push_back(&lot);
        hood.lots.push_back(&lot);
        return lot;
    }
    HoodThing &AddHood(const std::string &name, uint32_t kind, int32_t category = 0, uint32_t flags = 0)
    {
        HoodThing &hood = New<HoodThing>(name, int32_t(hoods.size()) + 1);
        Know(hood.resource);
        Know(hood.place);
        hood.kind = kind;
        hood.category = category;
        hood.flags = flags;
        hood.inventory = &inventory;
        hoods.push_back(&hood);
        return hood;
    }
    HoodThing &Hood(const std::string &name)
    {
        for (HoodThing *hood : hoods)
            if (hood->obj.label == name) return *hood;
        std::abort();
    }
    void SetHoods()
    {
        HoodThing &main = AddHood("main", 1);
        AddLot(main, 0, 12);             // the home of the Sim who asks
        AddLot(main, 0, 13);             // someone else's
        AddLot(main, 0);                 // for sale
        AddLot(main, 1);                 // a community lot, one with an owner, and the Sim's own
        AddLot(main, 1, 13);
        AddLot(main, 1, 12);
        AddLot(main, 1, 0, kApartment);  // an apartment
        AddLot(main, 5);                 // sorts of the other places
        AddLot(main, 7, 0, 0, 0x3ff);
        HoodThing &downtown = AddHood("downtown", 3);
        AddLot(downtown, 1);
        AddLot(downtown, 1, 14, kApartment);
        HoodThing &university = AddHood("university", 2);
        AddLot(university, 1);
        AddLot(university, 0, 14);
        HoodThing &island = AddHood("island", 5);
        AddLot(island, 1);               // a community lot, a hotel, a secret lot, a vacation home for sale and two sold
        AddLot(island, 5);
        AddLot(island, 6);
        AddLot(island, 0);
        AddLot(island, 0, 12);
        AddLot(island, 0, 13);
        AddLot(island, 7);
        AddLot(island, 5, 0, kApartment);
        HoodThing &hobby = AddHood("hobby", 3, 13, kSecret);
        AddLot(hobby, 7, 0, 0, 0x002);   // the hobbies of the membership, and one that it does not have
        AddLot(hobby, 7, 0, 0, 0x200);
        AddLot(hobby, 7, 0, 0, 0x004);
        AddLot(hobby, 1);
        AddLot(hobby, 0, 12);
        HoodThing &witches = AddHood("witches", 3, 16, kSecret);
        AddLot(witches, 10);
        AddLot(witches, 1);
        AddLot(witches, 7, 0, 0, 0x002);
        AddLot(AddHood("hidden", 3, 0, kHidden), 1);
        AddLot(AddHood("secret template", 4, 6, kSecret), 1);
        AddLot(AddHood("template", 4, 6), 1);
        HoodThing &unlisted = AddHood("unlisted", 3);
        unlisted.title.FromChar(("text 0xdf 0xf 0x7f3a262a " + Hex(cTSString::kStringTableType)).c_str());
        AddHood("empty", 3);
        current = &main;

        hoodManager.Do(9, 1, [this](const uint32_t *a) {
            return a[0] >= 1 && a[0] <= hoods.size() ? U(hoods[a[0] - 1]->get()) : 0u;
        });
        hoodManager.Do(10, 1, [this](const uint32_t *a) {
            Log(std::string("hoodManager.GetByName(") + reinterpret_cast<const char *>(a[0]) + ")");
            return U(hoods[0]->get());
        });
        hoodManager.Do(12, 2, [this](const uint32_t *a) {
            Log(std::string("hoodManager.GetNamedList(") + reinterpret_cast<const char *>(a[0]) + ")");
            auto &list = *reinterpret_cast<nhood_ui::NeighborhoodList *>(a[1]);
            for (size_t i = 1; i < hoods.size(); ++i) list.emplace_back(hoods[i]->As<cITSNeighborhoodInfo>());
            return Al(true);
        });
        groups.Do(15, 1, [this](const uint32_t *a) {
            for (HoodThing *hood : hoods)
                for (LotThing *lot : hood->lots)
                    if (lot->number == static_cast<int32_t>(a[0])) return U(hood->place.get());
            return 0u;
        });
        groups.Do(16, 1, [this](const uint32_t *a) {
            for (HoodThing *hood : hoods)
                if (hood->Group() == a[0]) return U(hood->place.get());
            Log("groups.GetById(" + Hex(a[0]) + ")");
            return 0u;
        });
    }

    // ---- the target and the script

    void SetTarget()
    {
        target.faces[kPersonIid] = &person;
        person.Answer(57, [this] { return simRow; });
        target.Do(19, 1, [this](const uint32_t *a) { return 0x66660000u | static_cast<uint16_t>(arguments[a[0] & 1]); });
        target.Say(20, "SetArgument", "dd");
        target.Answer(89, [this] { return U(treeOwner.get()); });
        // The second word of the arguments is only given by FillNeighborhoods (0x6e4819); a narrowing for FillLots.
        target.PutPastTheEnd(262, reinterpret_cast<void *>(&ExpandStringTokens));
        target.longTable[241] = reinterpret_cast<void *>(&RunTreeByName);
        frame.Answer(12, [] { return 0x5555fffeu; }); // -2
        frame.Answer(20, [this] { return U(behavior.get()); });
        behavior.Answer(38, [] { return 0x00c0ffeeu; });
        definitions.Answer(6, [this] { return U(globalsFile.get()); });
        definitions.Do(14, 1, [this](const uint32_t *a) {
            Log("definitions.FindRecord(" + Hex(a[0]) + ")");
            return hasRecord ? U(record.get()) : 0u;
        });
        record.Answer(67, [this] { return hasFile ? U(sourceFile.get()) : 0u; });
        record.Answer(70, [this] { return hasFile ? U(objectFile.get()) : 0u; });
        sourceFile.Answer(11, [] { return 0x111u; });
        objectFile.Answer(11, [] { return 0x222u; });
        globalsFile.Answer(11, [] { return 0x333u; });
    }
    static uint32_t __fastcall RunTreeByName(void *, void *, void *owner, uint32_t subject, const char *name, uint16_t *arguments,
                                             uint32_t result, uint32_t flag, uint32_t keepTemps)
    {
        difftest::NotCounted notCounted;
        const std::string second = std::strstr(name, "Secret Lot Map") != nullptr ? "" : "," + Hex(arguments[1]);
        Log("target.RunTreeByName(" + Tag(owner) + "," + Hex(subject) + "," + name + "," + Hex(arguments[0]) + second + "," +
            Hex(result) + "," + Hex(flag) + "," + Hex(keepTemps & 0xff) + ")");
        return fuzz::DirtyByte(static_cast<PickScene *>(gScene)->trees[name] ? 4 : 0);
    }
    static uint32_t __fastcall ExpandStringTokens(void *, void *, cIGZString *text, int32_t stackObject, void *frame,
                                                  void *outBlock, void *outExtra)
    {
        std::string expanded;
        {
            difftest::NotCounted notCounted;
            Log(std::string("target.ExpandStringTokens('") + text->ToChar() + "'," + N(stackObject) + "," + Tag(frame) + "," +
                Tag(outBlock) + "," + Tag(outExtra) + ")");
            expanded = std::string("(") + text->ToChar() + ")";
        }
        text->FromChar(expanded.c_str());
        difftest::NotCounted notCounted;
        std::string().swap(expanded);
        return 1;
    }

    // ---- the windows

    FlagWindow &AddFlagWindow(const std::string &name, uint32_t id, uint32_t flags)
    {
        FlagWindow &made = New<FlagWindow>(name, id);
        made.flags = flags;
        made.parent = &window;
        window.children[id] = &made;
        window.parts[{id, ::cIGZWin::kIid}] = &made;
        return made;
    }
    void AddWindows()
    {
        for (const uint32_t id : {0x7000u, 0x7001u, 0x7002u, 0x7003u, 0x8000u})
            AddFlagWindow("part " + Hex(id), id, (id & 1) != 0 ? 1 : 0);
        AddFlagWindow("noLots", kNoLots, 1);
        AddFlagWindow("prompt", kPrompt, 0);
        AddFlagWindow("size", kSize, 1);
        AddFlagWindow("accept", Dialog::kButtonAccept, 3);
        title = &AddFlagWindow("title", kTitle, 1);
        title->caption.FromChar("Go to %s");
        title->area = {3, 4, 123, 34};
        title->faces[cIGZWinText::kIID] = &titleText;
        price = &AddFlagWindow("price", kPrice, 0);
        price->caption.FromChar("Costs %s");
        window.parts[{Dialog::kNeighborhoodListBox, cITSWinListBox::kIid}] = &hoodList;
        window.parts[{Dialog::kLotListBox, cITSWinListBox::kIid}] = &lotList;
        lotList.window.area = {4, 5, 254, 91};
        picture.image = &mask;
        window.parts[{kPicture, cIGZWinBitmap::kIID}] = &picture;
        window.parts[{kNoPicture, cIGZWinBitmap::kIID}] = &noPicture;
        window.parts[{kName, cIGZWinText::kIID}] = &nameLabel;
        description.Say(28, "ScrollToTop");
        description.Say(50, "SetText", "sb");
        window.parts[{kDescription, cIGZWinTextEdit::kIID}] = &description;
    }
    void RemovePart(uint32_t id)
    {
        std::erase_if(window.parts, [=](const auto &part) { return part.first.first == id; });
        window.children.erase(id);
    }

    // As Bind and OnGenMessage5 leave the dialog.
    void Take(uint32_t purpose)
    {
        d->mPurpose = purpose;
        d->mTarget = target.As<ifaces::cTSObject>();
        d->mPerson = person.As<ifaces::cITSPerson>();
        d->mNeighborId = kTraveller;
    }
    void TakeWindows()
    {
        AddWindows();
        d->mWindow = window.As<ifaces::cIGZWin>();
        d->mTitle = title->As<ifaces::cIGZWin>();
        d->mPrice = price->As<ifaces::cIGZWin>();
        d->mTitleFormat.FromChar("To %s");
        d->mPriceFormat.FromChar("For %s");
        d->mNeighborhoodList = hoodList.As<cITSWinListBox>();
        d->mLotList = lotList.As<cITSWinListBox>();
        d->mPictureMask = mask.As<cIGZBuffer>();
        d->mFont = font.As<cIGZUnknown>();
        d->mScrollbarThumb = thumb.As<cIGZLegacyImage>();
        d->mScrollbarArrows = arrows.As<cIGZLegacyImage>();
        d->mScrollbarContainer = container.As<cIGZLegacyImage>();
        d->mOwnLotIcon = ownIcon.As<cIGZBuffer>();
        d->mOwnVacationLotIcon = vacationIcon.As<cIGZBuffer>();
        d->mOccupiedLotIcon = occupiedIcon.As<cIGZBuffer>();
        d->mSecretLotIcon = secretIcon.As<cIGZBuffer>();
        d->mHobbyLotIcon = hobbyIcon.As<cIGZBuffer>();
        d->mRowHeight = 19;
        for (uint32_t i = 0; i < 4; ++i) d->mColors.mText[i] = 0xff010101u * (i + 1);
    }

    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window=" + Tag(d->mWindow.Get()) + " busy=" + N(d->mBusy) + " purpose=" + Hex(d->mPurpose) + " hood=" +
            Tag(d->mNeighborhood.Get()) + " hobby=" + Tag(d->mHobbyNeighborhood.Get()) + " lot=" + Tag(d->mLot.Get()) +
            " kind=" + Hex(d->mKindFilter) + " lists=" + Tag(d->mNeighborhoodList.Get()) + "/" + Tag(d->mLotList.Get()));
        std::map<uint32_t, std::string> found;
        for (const auto &[number, list] : d->mLots) {
            std::string &text = found[number];
            for (const auto &lot : list) text += " " + Tag(lot.Get());
        }
        for (const auto &[number, text] : found) Log(at + "lots of " + N(int32_t(number)) + ":" + text);
        std::string texts;
        for (const cRZString &text : d->mTexts) texts += std::string(" '") + text.ToChar() + "'";
        Log(at + "title=" + Tag(d->mTitle.Get()) + " '" + d->mTitleFormat.ToChar() + "' price=" + Tag(d->mPrice.Get()) + " '" +
            d->mPriceFormat.ToChar() + "' texts" + texts);
        std::string look = "font=" + Tag(d->mFont.Get()) + " images";
        for (const void *image : {static_cast<const void *>(d->mScrollbarContainer.Get()),
                                  static_cast<const void *>(d->mScrollbarArrows.Get()),
                                  static_cast<const void *>(d->mScrollbarThumb.Get()),
                                  static_cast<const void *>(d->mPictureMask.Get()), static_cast<const void *>(d->mOwnLotIcon.Get()),
                                  static_cast<const void *>(d->mOwnVacationLotIcon.Get()),
                                  static_cast<const void *>(d->mOccupiedLotIcon.Get()),
                                  static_cast<const void *>(d->mSecretLotIcon.Get()),
                                  static_cast<const void *>(d->mHobbyLotIcon.Get()),
                                  static_cast<const void *>(d->mWitchLotIcon.Get())})
            look += " " + Tag(image);
        for (const uint32_t color : d->mColors.mText) look += " " + Hex(color);
        Log(at + look + " " + Hex(d->mColors.mSelectedRow) + " " + Hex(d->mDisabledRowColor) + " row=" +
            N(int32_t(d->mRowHeight)));
        Log(at + "state=" + Hex(d->mState) + " target=" + Tag(d->mTarget) + " stack=" + Tag(d->mStackObject) + " person=" +
            Tag(d->mPerson.Get()) + " neighbor=" + N(d->mNeighborId));
    }
};

inline PickScene &Now() { return *static_cast<PickScene *>(gScene); }

// ---- Stand-ins ---------------------------------------------------------------------------------------------------------

inline bool __fastcall StandLoadFromChild(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    if (!Now().hasStyle) return false;
    for (const auto &property : Now().style)
        cc_test::CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}
inline bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    difftest::NotCounted notCounted;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    PickScene &s = Now();
    if (std::find(s.missingImages.begin(), s.missingImages.end(), instance) != s.missingImages.end()) return false;
    Thing *image = nullptr;
    switch (instance) {
    case 0x11: image = &s.thumb; break;
    case 0x12: image = &s.arrows; break;
    case 0x13: image = &s.container; break;
    case 0x14: image = &s.ownIcon; break;
    case 0xacdc0024: image = &s.vacationIcon; break;
    case 0xacdc0026: image = &s.occupiedIcon; break;
    case 0xacdc0028: image = s.secretImages++ == 0 ? &s.secretIcon : &s.hobbyIcon; break; // both have this one
    default: return false;
    }
    image->HandOut(U(out));
    return true;
}
inline bool __cdecl StandFitBuffer(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    difftest::NotCounted notCounted;
    Log("FitBuffer(" + Tag(source) + "," + N(int32_t(width)) + "x" + N(int32_t(height)) + "," + Hex(iid) + ")");
    Now().fitted.HandOut(U(out));
    return true;
}
inline bool __cdecl StandApplyMask(cIGZBuffer *mask, cIGZBuffer *image)
{
    difftest::NotCounted notCounted;
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(image) + ")");
    return true;
}
inline void __cdecl StandElideText(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    Log(std::string("ElideText('") + text->ToChar() + "'," + Hex(fontId) + "," + N(width) + "x" + N(height) + "," + N(wrap) + ")");
    text->FromChar("Short...");
}
inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString money;
    money.FromChar(("$" + N(amount)).c_str());
    return &money;
}
inline uint32_t __cdecl StandHasOptionBits(uint32_t bits) { return Al((Now().options & bits) == bits); }
// A table text says which one it is; the lot size's takes two numbers.
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    std::string text;
    {
        difftest::NotCounted notCounted;
        text = "text " + Hex(table & 0xffff) + " " + Hex(entry & 0xffff) + " " + Hex(group) + " " + Hex(type);
        if ((table & 0xffff) == 0x81) text += " %d by %d";
    }
    self->ConstructEmpty();
    self->mString.FromChar(text.c_str());
    difftest::NotCounted notCounted;
    std::string().swap(text);
    return self;
}

// The functions of other classes the dialog calls; ours and tested elsewhere.
struct PickStands : Stands {
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn fitBuffer{0x74206a, &ui_image::FitBuffer, &StandFitBuffer};
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyMask};
    shape::StandIn elideText{0x74190e, &ui_text::ElideText, &StandElideText};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn optionBits{0xb39490, &appinit::HasOptionBits, &StandHasOptionBits};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
};

} // namespace pickdlg
