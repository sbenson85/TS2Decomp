#pragma once
// The world of the panel of breeds and coats (tests/ui_ts_uicas_panels_b_petbin.cpp): the bins, outfits, packages and string
// sets behind the COM director and the services, the thumbnails of the grid, and the dialog that asks for a breed's name.
//
// fakes: cITSSimOutfitData, cITSUIThumbnailFactoryCASContext, cITSBinInfo, cITSSimFragment, cITSStringSet, cITSArchiveDesc,
// cITSArchiver, cIGZWinTextEdit, cIGZWinGrid, cITSPersistDBSegment, cITSBinCatalog, cITSTradeableRewardsService
#include "ui_ts_uicas_panels_b_fx.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASSystem.h"
#include "gz/cIGZCOM.h"
#include "ts/cTSArchiver.h"
#include "ts/cTSCustomContentSupport.h" // BreedNamesKey
#include "ui/UIQueries.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICASComponentPetBin.h"
#include "ui/cTSWinProcNameArchiveDialog.h"

namespace petbinfx {

using namespace panelsbfx;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using PetBin = nTSUICAS::cTSUICASComponentPetBin;
using NameDialog = cTSWinProcNameArchiveDialog;

constexpr uint32_t kOutfitClass = 0xac598eac, kOutfitIid = 0xac598ea8, kContextClass = 0x4c7eada6, kContextIid = 0x4c7eadaa,
                   kNamesClass = 0xdb4cb0f9, kBinClass = 0x6c4f359d, kFragmentClass = 0x0c560f39, kFragmentIid = 0x0c560f33,
                   kDescClass = 0x71a37d3c, kDescIid = 0x71a37d33, kStringSetType = 0x53545223;

// ---- what the panel lists and saves ----------------------------------------------------------------------------------

inline std::string NamesText(uint32_t list)
{
    std::string text;
    for (const cRZString &name : *reinterpret_cast<const nTSCASCore::OutfitNameVector *>(list)) text += std::string(" '") + name.ToChar() + "'";
    return text;
}
inline uint32_t PutKey(uint32_t out, const Key &key) { return std::memcpy(reinterpret_cast<void *>(out), &key, sizeof key), out; }

// An outfit that says what is done to it.
struct PetOutfit : Outfit {
    uint32_t product = 0;
    PetOutfit(const std::string &label, const Key &itsKey)
    {
        name = label;
        key = itsKey;
        category = 1;
        faces[kOutfitIid] = this;
        On<4, 1>([this](const uint32_t *a) { return key = ReadKey(a[0]), Note("SetKey(" + KeyText(key) + ")"), true; });
        On<5, 0>([this](const uint32_t *) { return key.type; });
        On<6, 0>([this](const uint32_t *) { return key.group; });
        On<7, 0>([this](const uint32_t *) { return key.instance; });
        On<12, 2>([this](const uint32_t *a) { return Note("CopyFrom(" + NameOf(a[0]) + "," + X(a[1]) + ")"); });
        On<13, 1>([this](const uint32_t *a) { return Note("CopyAllFrom(" + NameOf(a[0]) + ")"); });
        On<16, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; }); // only ax is the answer
        On<48, 1>([this](const uint32_t *a) { return Note("SetCreator(" + KeyText(a[0]) + ")"); });
        On<50, 1>([this](const uint32_t *a) { return Note("SetAges(" + X(a[0]) + ")"); });
        On<51, 1>([this](const uint32_t *a) { return Note("SetGenders(" + X(a[0]) + ")"); });
        On<60, 1>([this](const uint32_t *a) { return Note("SetCoatFlags(" + X(a[0]) + ")"); });
        On<62, 1>([this](const uint32_t *a) { return Note("SetPsdNames(" + NamesText(a[0]) + ")"); });
        On<63, 1>([this](const uint32_t *a) { return Note("SetPbdNames(" + NamesText(a[0]) + ")"); });
        On<64, 1>([this](const uint32_t *a) { return Note("SetPaccNames(" + NamesText(a[0]) + ")"); });
        On<65, 1>([this](const uint32_t *a) {
            const auto &shape = *reinterpret_cast<const nTSCASCore::CoatShapeMod *>(a[0]);
            return Note(std::string("SetCoatShapeMod('") + shape.mName.ToChar() + "'," + F(shape.mAmount) + ")");
        });
        On<68, 1>([this](const uint32_t *a) { return Note("SetValidParts(" + X(a[0]) + ")"); });
        On<84, 0>([this](const uint32_t *) { return Note("ClearAllPartKeys"); });
        On<85, 0>([this](const uint32_t *) { return Note("ResetPetBodyOptions"); });
    }
    uint32_t Note(const std::string &what) { return Log(name + "." + what), 0u; }
};

// The description of a thumbnail's picture.
struct PictureContext : ThumbnailContext {
    PictureContext() : ThumbnailContext("context")
    {
        faces[kContextIid] = this;
        On<4, 1>([this](const uint32_t *a) { return Note("SetFraming(" + N(a[0]) + ")"); });
        On<6, 1>([this](const uint32_t *a) { return Note("SetSubject(" + N(a[0]) + ")"); });
        On<18, 1>([this](const uint32_t *a) { return outfit = reinterpret_cast<Obj *>(a[0]), Note("SetOutfit(" + NameOf(a[0]) + ")"); });
        On<20, 1>([this](const uint32_t *a) { return Note("SetFragment(" + NameOf(a[0]) + ")"); });
        On<34, 2>([this](const uint32_t *a) { return Note("SetThumbnailId(" + X(a[0]) + "," + X(a[1]) + ")"); });
        On<36, 1>([this](const uint32_t *a) { return cacheKey = ReadKey(a[0]), Note("SetCacheKey(" + KeyText(cacheKey) + ")"); });
        On<38, 2>([this](const uint32_t *a) { return Note("SetDefaultParts(" + Numbers(a, 2) + ")"); });
        On<39, 1>([this](const uint32_t *a) { return Note("SetKeepBody(" + B(a[0]) + ")"); });
    }
    uint32_t Note(const std::string &what) { return Log(name + "." + what), 0u; }
};

struct PetBinInfo : Obj {
    Key key{}, strings = MakeKey(kStringSetType, 0xd2, 0xd3, 0xd4);
    uint32_t typeMask = 0x2000, product = 7, index = 3;
    int32_t sortIndex = -5;
    explicit PetBinInfo(const std::string &label) : Obj(label)
    {
        faces[nTSCASCore::cITSBinInfo::kInterfaceId] = this;
        On<3, 1>([this](const uint32_t *a) { return PutKey(a[0], key); });
        On<4, 1>([this](const uint32_t *a) { return key = ReadKey(a[0]), Log(name + ".SetKey(" + KeyText(key) + ")"), true; });
        Get<12>(typeMask);
        On<13, 1>([this](const uint32_t *a) { return typeMask = a[0], Log(name + ".SetTypeMask(" + X(a[0]) + ")"), 0u; });
        On<16, 0>([this](const uint32_t *) { return U(&strings); });
        On<20, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; });
        Get<22>(sortIndex);
        On<26, 1>([this](const uint32_t *a) { return Log(name + ".SetFlags(" + X(a[0]) + ")"), 0u; });
        On<29, 0>([this](const uint32_t *) { return 0x5a5a0000u | index; });
    }
};

struct PetFragment : Fragment {
    Key key, bin{};
    uint32_t product = 4;
    int32_t sortIndex = 12;
    PetFragment(const std::string &label, const Key &itsKey) : Fragment(label, 9, MakeKey(kOutfitClass, 0xa2, 0xa3, 0xa4)), key(itsKey)
    {
        faces[kFragmentIid] = this;
        On<3, 1>([this](const uint32_t *a) { return PutKey(a[0], key); });
        On<4, 1>([this](const uint32_t *a) { return key = ReadKey(a[0]), Log(name + ".SetKey(" + KeyText(key) + ")"), true; });
        On<18, 1>([this](const uint32_t *a) { return bin = ReadKey(a[0]), Log(name + ".SetBinKey(" + KeyText(bin) + ")"), 0u; });
        On<19, 0>([this](const uint32_t *) { return U(&bin); });
        On<20, 1>([this](const uint32_t *a) { return object = ReadKey(a[0]), Log(name + ".SetObjectKey(" + KeyText(object) + ")"), 0u; });
        Get<25>(sortIndex);
        On<27, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; });
    }
};

// A string set with a breed's name, by the set's key in `stored`.
struct BreedNames : Obj {
    Key key{};
    std::map<std::string, std::string> &stored;
    explicit BreedNames(std::map<std::string, std::string> &names) : Obj("names"), stored(names)
    {
        faces[cITSStringSet::kIid] = this;
        On<8, 3>([this](const uint32_t *a) {
            Log("names.GetStringExact(" + Numbers(a + 1, 2) + ") of " + KeyText(key));
            const auto found = stored.find(KeyText(key));
            if (found == stored.end()) return false;
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(found->second));
            return true;
        });
        On<10, 3>([this](const uint32_t *a) {
            Log(std::string("names.SetString(") + Text(a[0]) + "," + Numbers(a + 1, 2) + ") of " + KeyText(key));
            difftest::NotCounted quiet;
            stored[KeyText(key)] = Text(a[0]);
            return 0u;
        });
        On<17, 1>([this](const uint32_t *a) { return key = ReadKey(a[0]), Log("names.SetKey(" + KeyText(key) + ")"), 0u; });
        On<19, 0>([](const uint32_t *) { return Log("names.Load"), 1u; });
        On<21, 0>([](const uint32_t *) { return Log("names.Commit"), 1u; });
    }
};

struct ArchiveDesc : Obj {
    ArchiveDesc() : Obj("archive")
    {
        faces[kDescIid] = this;
        On<3, 2>([](const uint32_t *a) {
            Log("archive.GetString(" + X(a[0]) + ")");
            reinterpret_cast<cIGZString *>(a[1])->Copy(cRZString("C:\\Archives\\Pets\\a breed.Sims2Pack"));
            return true;
        });
        On<4, 2>([](const uint32_t *a) { return Log("archive.SetString(" + X(a[0]) + "," + Text(a[1]) + ")"), 0u; });
    }
};

// ---- windows ---------------------------------------------------------------------------------------------------------

struct Edit : Control {
    std::string text = "typed", prompt = "prompt";
    Edit(const std::string &label, uint32_t id) : Control(label, id, cIGZWinTextEdit::kIID)
    {
        Extend(window);
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<48, 0>([this](const uint32_t *) { return U(text.c_str()); });
        On<50, 2>([this](const uint32_t *a) {
            Log(name + ".SetText(" + Text(a[0]) + "," + B(a[1]) + ")");
            difftest::NotCounted quiet;
            text = Text(a[0]);
            return true;
        });
        On<62, 0>([this](const uint32_t *) {
            Log(name + ".ShowPrompt");
            difftest::NotCounted quiet;
            text = prompt;
            return 0u;
        });
        On<82, 1>([this](const uint32_t *a) { return Log(name + ".SetFlagBits(" + X(a[0]) + ")"), 0u; });
    }
};

inline void LetVisit(Win &window)
{
    window.On<37, 3>([&window](const uint32_t *a) {
        using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
        Log(window.name + ".VisitChildren(" + X(a[0]) + ")");
        for (Obj *child : window.children) reinterpret_cast<Visitor>(a[1])(&window, child->win->id, child->win, a[2]);
        return true;
    });
}

// The control set of a thumbnail: a frame with a button and the name of its breed to edit.
struct PetThumbnail : Obj {
    enum Parts { kNoEdit, kEditIsNone, kAll };
    Frame frame;
    TabButton button;
    Edit edit;
    PetThumbnail(const std::string &label, uint32_t parts)
        : Obj(label), frame(label + ".frame", 5), button(label + ".button", 5), edit(label + ".edit", PetBin::kNameEdit)
    {
        faces[cIGZScriptableControlSet::kIID] = this;
        On<7, 1>([](const uint32_t *) { return 0u; });
        On<8, 1>([this](const uint32_t *a) { return a[0] == 0 ? U(&frame.window) : 0u; });
        On<9, 1>([this](const uint32_t *a) { return Log(name + ".SetOwnsWindows(" + B(a[0]) + ")"), 0u; });
        frame.window.children = {&button};
        if (parts != kNoEdit) frame.window.children.push_back(&edit);
        if (parts == kEditIsNone) edit.window.faces.erase(cIGZWinTextEdit::kIID);
        edit.window.parent = static_cast<Win *>(&frame.window);
        for (Win *window : {&frame.window, &button.window, &edit.window}) LetVisit(*window);
    }
};

struct PetGrid : Control {
    wingrid::CellStyle style{};
    explicit PetGrid(const std::string &label = "grid", uint32_t id = PetBin::kGridWindow) : Control(label, id, kIidGrid)
    {
        Extend(window);
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<71, 3>([this](const uint32_t *a) { return Log(name + ".SetColumnWidth(" + Numbers(a, 3) + ")"), true; });
        On<73, 3>([this](const uint32_t *a) { return Log(name + ".SetRowHeight(" + Numbers(a, 3) + ")"), true; });
        On<90, 3>([this](const uint32_t *a) { return std::memcpy(reinterpret_cast<void *>(a[2]), &style, sizeof style), true; });
        On<91, 3>([this](const uint32_t *a) { return Log(name + ".SetCellStyle(" + Numbers(a, 2) + ")"), true; });
        On<104, 0>([this](const uint32_t *) {
            Log(name + ".ClearAllCells");
            window.children.clear();
            return true;
        });
        On<122, 6>([this](const uint32_t *a) {
            Log(name + ".SetCellWindow(" + N(a[0]) + "," + N(a[1]) + "," + NameOf(a[2]) + "," + B(a[3]) + "," + B(a[4]) + "," + N(a[5]) + ")");
            difftest::NotCounted quiet;
            if (a[2]) window.children.push_back(reinterpret_cast<Obj *>(a[2]));
            return true;
        });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct PetBinWorld;
inline PetBinWorld *gPetBin = nullptr;

struct PetBinWorld {
    PetWorld pets;
    PanelWorld &world;
    PetGrid grid;
    std::vector<std::unique_ptr<TabButton>> buttons;
    std::vector<std::unique_ptr<PetOutfit>> outfits;
    std::vector<std::unique_ptr<PetFragment>> fragments;
    std::vector<PetThumbnail *> thumbnails; // every one made, the last page's at the end
    PetOutfit pet{"pet", MakeKey(kOutfitClass, 0x91, 0x92, 0x93)};
    Obj *petOutfit = &pet;
    PetBinInfo storedBin{"storedBin"}, collectionBin{"collectionBin"};
    Obj package{"package"}, packageSegment{"packageSegment"}, binCatalog{"binCatalog"}, common{"common"}, rewards{"rewards"},
        archiver{"archiver"};
    std::map<std::string, std::string> names; // of the breeds, by the string set's key
    uint32_t packageGroup = 0x7a7b7c7d, thumbnailParts = PetThumbnail::kAll, archiveResult = 0;
    bool ofCoats = false, binIsStored = true, packageOpens = true, failureLeavesPackage = false, saves = true, binIsMade = true, outfitsAreMade = true,
         rewardIsMapped = true, namesAreStored = false, dialogAccepts = true;
    // The name dialog's window.
    Win dialogWindow{"dialog", 0x8000};
    Win firstCaption{"firstCaption", NameDialog::kFirstCaption}, secondCaption{"secondCaption", NameDialog::kSecondCaption};
    Edit firstName{"firstName", NameDialog::kFirstNameEdit}, secondName{"secondName", NameDialog::kSecondNameEdit},
        description{"description", NameDialog::kDescriptionEdit};

    explicit PetBinWorld(PanelWorld &itsWorld) : pets(itsWorld), world(itsWorld)
    {
        gPetBin = this;
        world.root.children = {&grid};
        for (uint32_t id : {PetBin::kExportButton, PetBin::kUploadBreedButton, PetBin::kSaveBreedButton,
            PetBin::kDeleteBreedButton,
                            PetBin::kSaveCoatButton, PetBin::kDeleteCoatButton, PetBin::kSaveRewardButton, PetBin::kAllBreedsButton,
                            PetBin::kNextPageButton, PetBin::kPreviousPageButton, PetBin::kAcceptButton, PetBin::kCancelButton}) {
            buttons.push_back(std::make_unique<TabButton>("button " + X(id), id));
            world.root.children.push_back(buttons.back().get());
            Watch({buttons.back().get(), &buttons.back()->window});
        }
        dialogWindow.children = {&firstCaption, &firstName, &secondCaption, &secondName, &description};
        Watch({&grid, &grid.window, &pet, &storedBin, &collectionBin, &package, &packageSegment, &binCatalog, &common, &rewards, &archiver,
               &dialogWindow, &firstName, &firstName.window, &secondName, &secondName.window, &description, &description.window});
        SetUpEditor();
        SetUpStorage();
        SetUpPackages();
        for (uint16_t text : {0xc, 0x10, 0x1c, 0x1d, 0x1e, 0x1f}) world.Text_(0x7f549c7f, 0x96, text, "text " + X(text));
        world.Text_(0x7f549c7f, 0x96, 0xd, "saved '%s' in '%s'");
        world.Text_(0x7f549c7f, 0x97, 0x2b, "no name");
        world.script = [this]() -> Obj * {
            difftest::NotCounted quiet;
            thumbnails.push_back(&world.Make<PetThumbnail>("thumbnail" + N(static_cast<int32_t>(thumbnails.size())), thumbnailParts));
            PetThumbnail &made = *thumbnails.back();
            Watch({&made.frame, &made.frame.window, &made.button, &made.button.window, &made.edit, &made.edit.window});
            return &made;
        };
    }
    ~PetBinWorld() { gPetBin = nullptr; }
    void Watch(std::initializer_list<const Obj *> objects) { world.watched.insert(world.watched.end(), objects); }

    void SetUpEditor()
    {
        world.editor.On<22, 2>([](const uint32_t *a) { return Log("editor.CopyLookFrom(" + NameOf(a[0]) + "," + X(a[1]) + ")"), 0u; });
        world.editor.GetObj<31>(petOutfit);
        static Key skinTone = MakeKey(0x51, 0x52, 0x53, 0x54);
        world.editor.On<36, 0>([](const uint32_t *) { return U(&skinTone); });
        world.casSystem.On<25, 8>([this](const uint32_t *a) {
            Log("FilterFragments(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + "," + (a[5] ? KeyText(a[5]) : "null") +
                "," + (a[6] ? KeyText(a[6]) : "null") + "," + X(a[7]) + ")");
            for (size_t i = 0; i < outfits.size(); ++i) {
                CASItem item;
                item.refs[CASItem::kRefFragment].Assign(fragments[i]->As<cIGZUnknown>());
                item.refs[CASItem::kRefOutfit].Assign(outfits[i]->As<cIGZUnknown>());
                item.flag = i % 2 != 0;
                reinterpret_cast<CASItemVector *>(a[1])->push_back(item);
            }
            return true;
        });
        world.catalog.On<6, 1>([](const uint32_t *a) { return Log("catalog.SetTypeMask(" + X(a[0]) + ")"), 0u; });
        pets.body.On<42, 1>([](const uint32_t *a) { return GiveNames("modifier", a[0]); });
        pets.body.On<44, 1>([](const uint32_t *a) { return GiveNames("morph", a[0]); });
    }
    static uint32_t GiveNames(const char *label, uint32_t out)
    {
        for (int i = 0; i < 2; ++i)
            reinterpret_cast<nTSCASCore::OutfitNameVector *>(out)->push_back(cRZString(std::string(label) + " " + N(i)));
        return 0;
    }
    void SetUpStorage()
    {
        world.findResource = [this](const Key &key) { return FindResource(key); };
        world.persist.On<16, 2>([this](const uint32_t *a) {
            return Log("persist.SaveResource(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")"), saves;
        });
        world.persist.On<21, 7>([this](const uint32_t *a) {
            Log("persist.OpenSegment(" + X(a[0]) + "," + N(a[2]) + "," + Chars(a[3]) + "," + Chars(a[4]) + "," + Numbers(a + 5, 2) + ")");
            if (packageOpens) return package.Query(a[0], a[1]);
            if (failureLeavesPackage) return package.Query(a[0], a[1]), false;
            return Put(a[1], nullptr), false;
        });
        binCatalog.On<4, 2>([](const uint32_t *a) { return Log("binCatalog.AddSource(" + NameOf(a[0]) + "," + B(a[1]) + ")"), true; });
        binCatalog.On<8, 2>([](const uint32_t *a) { return Log("binCatalog.AddBin(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")"), true; });
        binCatalog.On<20, 3>([](const uint32_t *a) {
            return Log("binCatalog.AddFragment(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + B(a[2]) + ")"), true;
        });
        world.cells.Set(0x10faf78, &binCatalog);
    }
    void SetUpPackages()
    {
        package.faces[0x3b2271bb] = &package;
        package.On<3, 0>([this](const uint32_t *) { return U(&packageSegment); });
        package.Get<4>(packageGroup);
        packageSegment.On<10, 0>([](const uint32_t *) { return Log("packageSegment.Flush"), true; });
        common.On<21, 1>([](const uint32_t *a) { return PutKey(a[0], MakeKey(0xc1, 0xc2, 0xc3, 0xc4)), true; });
        rewards.On<11, 2>([this](const uint32_t *a) {
            Log("rewards.GetMappedKey(" + KeyText(a[0]) + ")");
            if (rewardIsMapped) PutKey(a[1], MakeKey(0xd1, 0xd2, 0xd3, 0xd4));
            return rewardIsMapped;
        });
        archiver.faces[cITSArchiver::kIID] = &archiver;
        archiver.On<3, 2>([this](const uint32_t *a) {
            return Log("archiver.Archive(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")"), archiveResult;
        });
        world.cells.Set(0x10faf64, &common);
        world.cells.Set(0x10faf90, &rewards);
    }
    Obj *FindResource(const Key &key)
    {
        if (key.type == kBinClass) return binIsStored ? &storedBin : nullptr;
        for (const auto &outfit : outfits)
            if (std::memcmp(&outfit->key, &key, sizeof key) == 0) return outfit.get();
        if (key.type != kStringSetType) return nullptr;
        if (key.instance != custom_content::BreedNamesKey(0).instance) return &pets.strings;
        return namesAreStored ? &world.Make<BreedNames>(names) : nullptr;
    }
    void AddItem(const Key &key, uint32_t product, uint32_t group)
    {
        difftest::NotCounted quiet;
        const std::string label = "item" + N(static_cast<int32_t>(outfits.size()));
        outfits.push_back(std::make_unique<PetOutfit>(label, key));
        outfits.back()->product = product;
        fragments.push_back(std::make_unique<PetFragment>(label + ".fragment", MakeKey(kFragmentClass, group, 0xf3, 0xf4)));
        Watch({outfits.back().get(), fragments.back().get()});
    }
    Obj *MakeObject(uint32_t classId)
    {
        switch (classId) {
        case kOutfitClass: return outfitsAreMade ? &world.Make<PetOutfit>("made outfit", Key{}) : nullptr;
        case kContextClass: return &world.Make<PictureContext>();
        case kNamesClass: return &world.Make<BreedNames>(names);
        case kBinClass: return binIsMade ? &world.Make<PetBinInfo>("made bin") : nullptr;
        case kFragmentClass: return &world.Make<PetFragment>("made fragment", Key{});
        case kDescClass: return &world.Make<ArchiveDesc>();
        case cITSArchiver::kClassId: return &archiver;
        default: return nullptr;
        }
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]));
        Obj *const made = gPetBin->MakeObject(a[0]);
        if (made) return made->Query(a[1], a[2]);
        return Put(a[2], nullptr), false;
    });
    com.On<7, 1>([](const uint32_t *a) {
        const uint32_t guid = 0xabcdef;
        return std::memcpy(reinterpret_cast<void *>(a[0]), &guid, sizeof guid), true;
    });
    return com.As<cIGZCOM>();
}
inline bool __cdecl StandGetOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionText(" + X(id) + "," + N(a) + "," + N(b) + "," + N(mask) + ")");
    out->FromChar(("folder " + X(id)).c_str());
    return true;
}
inline uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Log(std::string("EnsureDirectory(") + path->ToChar() + ")");
    return 1;
}
inline bool __cdecl StandFlagProperty(ifaces::cIGZWin *window, uint32_t id, bool *value)
{
    if (id != PetBin::kCoatsProperty) return false;
    *value = gPetBin->ofCoats;
    return window != nullptr;
}
// The dialog's window tells its procedure of itself; to run it is to type the texts.
inline bool __fastcall StandLoadWindow(cTSWinProcBaseUIDialog *dialog, void *)
{
    Log("LoadWindow of script " + X(CallSlot<uint32_t>(dialog, 25)));
    return CallSlot<bool>(dialog, 6, static_cast<Win *>(&gPetBin->dialogWindow), nullptr);
}
inline uint32_t __fastcall StandRunModal(cTSWinProcBaseUIDialog *, void *, uint32_t placement)
{
    Log("RunModal(" + X(placement) + ")");
    difftest::NotCounted quiet;
    gPetBin->firstName.text += " first";
    gPetBin->secondName.text += " second";
    gPetBin->description.text += " words";
    return gPetBin->dialogAccepts ? 0x7700u : 0u; // any but zero, whatever its low byte
}

struct PetBinStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandGetOption};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    shape::StandIn property{0x74360a, &GetWindowFlagProperty, &StandFlagProperty};
    shape::StandIn load{0x7baac4, &cTSWinProcBaseUIDialog::LoadWindow, &StandLoadWindow};
    shape::StandIn run{0x7baa5c, &cTSWinProcBaseUIDialog::RunModal, &StandRunModal};
    PetBinStands()
    {
        difftest::NotCounted quiet;
        StandCOM(); // made here, so that no run counts it
    }
};

} // namespace petbinfx
