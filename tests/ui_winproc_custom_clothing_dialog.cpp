// Differential tests for cTSWinProcCustomClothingDialog (lane 261224zl; src/ui/cTSWinProcCustomClothingDialog.h), the
// sewing machine's design table (a cut, a cloth and a pattern make an outfit), and for SetRadioButton (0x5dc81a;
// src/ui/SetRadioButton.h): every slot of its own on its three faces, its helpers, and its factory. The world, how the
// sides are run and what is compared: tests/ui_clothing_dialogs_fx.h; the sewing machine and what both sewing dialogs'
// tests share: tests/ui_sewing_dialogs_fx.h.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them for example in
//    LoadWindows 0x712ecb: 0x712f38, 0x712f43; SewOutfit 0x71383e: 0x71388f, 0x71389b; Bind 0x714008: 0x714069, 0x714071,
//    0x714098; Show 0x714333: 0x714381, 0x71439e. Looking a child window up counts as one: OnButtonClick 0x7147bc
//    (0x714801, 0x714828, 0x71484f) and UpdateSwatchButtons 0x71448e (0x7144c2, 0x7144e9, 0x714510) fetch the three groups
//    of buttons before they know which they need; ours fetches the one it uses.
//  - mPart (+0x48), +0x8c, mSpecies, mAge and mGender (+0x94 to +0x9c) and mFamily (+0xd8) are not compared before
//    something sets them: the original's constructor (0x71269e) never writes them: it goes from +0x44 at 0x7126fc to +0x4c
//    at 0x712703, from +0x90 at 0x712738 to +0xa0 at 0x71273e, and writes +0xd4 at 0x71278c and the list at +0xdc at
//    0x7127a4. DEVIATION(init) in the source.
//  - SetArgument's value is compared as the 16 bits the target keeps (0x53dbe0 stores ax, 0x53dbee-0x53dbf3): for the low
//    halves of the skin's key SewOutfit passes the whole word (0x713ebb, 0x713edf, 0x713f03), ours the half.
//  - SewOutfit lets go of the three material handles together at the end (0x713d07, 0x713d1f, 0x713d32), ours of each after
//    its piece. References are compared as net counts.
//  - MaterialName (0x712bc1) for an age no design is made for: the original returns an empty text (0x712cc7) but leaves
//    the unfilled format in mMaterialName (0x712bed), which nothing reads before the next call fills it; ours leaves the
//    name as it was. Only the returned text is compared then.
// Preconditions (the original reads through these unchecked):
//  - LoadWindows: the script's window takes the dialog as its procedure, which sets mWindow and finds the swatches'
//    buttons: the original goes through the button lists (0x7133b1-0x7133d0) without a look; ours returns false.
//  - Bind: the class object service makes the outfit (0x7141e3-0x7141f1).
//  - SewOutfit: the package of sewn outfits can be opened (0x713e39-0x713e52, 0x713f16-0x713f20). ORIGINAL-BUG in the
//    source; not run, as both sides read through null.
//  - Bool arguments are 0 or 1: UpdateSwatchButtons tests the low byte (0x714516-0x714522).
//
// testselect: src/ui/SewingDialogShared.size.cpp

#include "ui_sewing_dialogs_fx.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportBlockers.h"
#include "fuzz_helpers.h"
#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ui/SetRadioButton.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcCustomClothingDialog.h"

namespace clothing_test {
namespace {

using Dialog = cTSWinProcCustomClothingDialog;
using A = cTSWinProcCustomClothingDialogAdapters;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCustomClothingDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcCustomClothingDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcCustomClothingDialog+c", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);
constexpr std::pair<uint32_t, uint32_t> kFaces[] = {{0, Dialog::kOriginalVTable},
                                                    {8, Dialog::kOriginalFaceVTable},
                                                    {0xc, Dialog::kOriginalObjectDialogVTable}};

const Entry kConstructor{0x71269e, 0, -1, &cTSWinProcCustomClothingDialog_Constructor};
const Entry kDeletingDestructor{0x7129c3, 0, 5, Code(&A::DeletingDestructor)};
const Entry kQueryInterface{0x7137c3, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x7129fc, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kOnGenMessage5{0x71473f, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x714ae4, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnButtonClick{0x7147bc, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindows{0x712ecb, 0, 27, Code(&A::LoadWindows)};
const Entry kAcceptChanges{0x7134ac, 0, 28, Code(&A::AcceptChanges)};
const Entry kCancelChanges{0x713485, 0, 29, Code(&A::CancelChanges)};
const Entry kSelectSwatch{0x7134d8, 0, 30, Code(&A::SelectSwatch)};
const Entry kIsOwned{0x712ba6, 8, 3, Code(&A::IsOwned)};
const Entry kSetTarget{0x71382a, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x714008, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x714333, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x7129e5, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x71381f, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x712a63, 0xc, 11, Code(&A::GetName)};
const Entry kImage{0x712abd, 0, -1, Code(&A::Image)};
const Entry kShowSwatches{0x7135c5, 0, -1, Code(&A::ShowSwatches)};
const Entry kTurnPage{0x712d5a, 0, -1, Code(&A::TurnPage)};
const Entry kUpdateSwatchButtons{0x71448e, 0, -1, Code(&A::UpdateSwatchButtons)};
const Entry kMaterialName{0x712bc1, 0, -1, Code(&A::MaterialName)};
const Entry kSewOutfit{0x71383e, 0, -1, Code(&A::SewOutfit)};

constexpr uint32_t kPieceGroups[] = {0x10, 0x20, 0x30}, kPieceStrips[] = {0x1caef, 0x2caef, 0x3caef},
                   kSwatchCells[] = {0x1000caef, 0x2000caef, 0x3000caef};
constexpr uint32_t kPatternFrame = 0xcaef, kPatternPicture = 0x99, kCellMask = 1, kFirstCellPicture = 0x61;
constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40}, kNoAge = 0x20;
constexpr uint32_t kSewnInstance = 0x5000; // of the pattern; the sewn skins' follow

// A window with nothing but its children. fakes: cIGZWinFlatRect
struct FlatThing : Thing {
    WindowThing window;
    FlatThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        faces[cIGZWinFlatRect::kIID] = this;
        Get(&cIGZWinFlatRect::GetWindow, [this] { return U(window.get()); });
    }
};

// A button that can be made a radio button. fakes: cIGZWinBtn
struct RadioThing : ButtonThing {
    uint32_t type = 3;
    RadioThing(const std::string &name, uint32_t id) : ButtonThing(name, id)
    {
        Get(&cIGZWinBtn::GetType, [this] { return type; });
        Spy(&cIGZWinBtn::SetType, "SetType", [this](const uint32_t *a) { return type = a[0], 1u; });
        window.Spy(&Win::Invalidate, "Invalidate");
    }
};

// A material and the resource it was read from. fakes: nGZSceneGraph::cIMaterialDefinition, cISGResource
struct MaterialThing : Thing {
    Thing resource;
    Key key;
    MaterialThing(const std::string &name, const Key &materialKey)
        : Thing(name), resource(name + ".resource"), key(materialKey)
    {
        Get(&nGZSceneGraph::cIMaterialDefinition::GetResourceConst, [this] { return U(resource.get()); });
        resource.Do(22, 1, [this](const uint32_t *a) { // CopyKeyTo
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
            return a[0];
        });
    }
};

struct CustomScene;
CustomScene *gScene = nullptr;

struct CustomScene : SewingScene<Dialog> {
    Thing materials{"materials"}, package{"package"}, packageFace{"packageFace"};
    std::map<uint32_t, Thing *> images;          // of the resources, by instance
    std::map<int32_t, MaterialThing *> loaded;   // what the material manager has read, by index
    std::map<int32_t, int> materialCounts;       // net, by index
    std::vector<std::string> noMaterials;        // names there is no material for
    std::vector<std::string> materialNames;      // asked for, the index is the place
    std::string folder = "sewn";
    bool folderIsThere = true, saves = true, hasBin = true;
    cTSSkinEntry *pattern = nullptr;
    std::vector<cITSSkinEntry *> patterns; // what GetSkinFragments finds; null for a fragment without a skin

    CustomScene(difftest::Context &context, int whichSide, bool directRoute)
        : SewingScene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        gScene = this;
        for (Thing *t : {&materials, &package, &packageFace}) Know(*t);
        // Left as the memory was by the original's constructor.
        d->mPart = d->mUnidentified8c = 0;
        d->mSpecies = 1;
        d->mAge = 8;
        d->mGender = 1;
        d->mFamily = nullptr;
        target.Do(SlotOf(&cITSObject::SetArgument), 2, [](const uint32_t *a) {
            Log("target.SetArgument(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + ")"); // all that is kept (the narrowings)
            return 1u;
        });
        SetMaterialManager();
        SetStorage();
        MakePattern();
    }
    ~CustomScene() override
    {
        const InFake inFake;
        pattern->Release();
        gScene = nullptr;
    }

    void SetMaterialManager()
    {
        using M = nGZSceneGraph::cIMaterialManager;
        materials.Do(SlotOf(&M::FindOrLoad), 1, [this](const uint32_t *a) {
            const std::string name = reinterpret_cast<const char *>(a[0]);
            Log("materials.FindOrLoad(" + name + ")");
            const auto index = int32_t(materialNames.size()) + 100;
            materialNames.push_back(name);
            if (std::find(noMaterials.begin(), noMaterials.end(), name) == noMaterials.end())
                loaded[index] = &New<MaterialThing>("material" + N(index), Key{0x49596978, 7, uint32_t(index), 9});
            return uint32_t(index);
        });
        materials.Do(SlotOf(&M::AddRefIndex), 1, [this](const uint32_t *a) { return ++materialCounts[int32_t(a[0])], 1u; });
        materials.Do(SlotOf(&M::ReleaseIndex), 1, [this](const uint32_t *a) {
            --materialCounts[int32_t(a[0])];
            return 1u;
        });
        materials.Do(SlotOf(&M::GetInfo), 2, [this](const uint32_t *a) { // through a hidden pointer
            const auto it = loaded.find(int32_t(a[1]));
            void *material = it == loaded.end() ? nullptr : it->second->get();
            const nGZSceneGraph::MaterialInfo info{"a name", material, nullptr, 5, 6};
            std::memcpy(reinterpret_cast<void *>(a[0]), &info, sizeof info);
            return a[0];
        });
    }
    void SetStorage()
    {
        package.Get(&cITSPersistDBSegment::GetPersistDBSegment, [this] { return U(packageFace.get()); });
        persist.SpyWide<22>(&cITSPersistSystem::OpenSegment, "OpenSegment", [this](const uint32_t *a) {
            Log(std::string("in ") + reinterpret_cast<const cIGZString *>(a[3])->ToChar() + ", named " +
                reinterpret_cast<const cIGZString *>(a[4])->ToChar());
            package.HandOut(a[1]);
            return 1u;
        });
        persist.Do(SlotOf(&cITSPersistSystem::SaveResource), 2, [this](const uint32_t *a) {
            Log("persist.SaveResource into " + Tag(reinterpret_cast<void *>(a[1])) + " of " +
                EntryText(*reinterpret_cast<const cTSSkinEntry *>(a[0])));
            return Answered<uint8_t>(saves);
        });
        catalog.Do(SlotOf(&cITSSkinCatalog::AddSource), 2, [](const uint32_t *a) {
            Log("catalog.AddSource(" + Tag(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1] & 0xff) + ")");
            return Answered<bool>(1);
        });
        cas.Spy(&cITSCASSystem::FindBinByName, "FindBinByName", [this](const uint32_t *a) {
            if (hasBin) bin.HandOut(a[2]);
            return uint32_t(hasBin);
        });
        cas.SpyWide<31>(&cITSCASSystem::GetSkinFragments, "GetSkinFragments", [this](const uint32_t *a) {
            auto *out = reinterpret_cast<CASItemVector *>(a[1]);
            for (cITSSkinEntry *skin : patterns) {
                CASItem item{};
                if (skin != nullptr) item.refs[CASItem::kRefBinSkin] = static_cast<cIGZUnknown *>(skin);
                out->push_back(item);
            }
            return uint32_t(!patterns.empty());
        });
    }
    // A skin of the catalog's, a real one: the new skin is copied from it. Its pieces are given out of order, in either
    // case, with one that is none of them.
    void MakePattern()
    {
        pattern = new cTSSkinEntry;
        pattern->AddRef();
        pattern->SetKey(Key{0xebcf3e20, 0x1c050000, kSewnInstance, 3});
        pattern->SetAge(0x7f);
        pattern->SetSkinTone(Key{1, 2, 3, 4});
        pattern->SetFitness(6);
        uint32_t shapeOfPiece = 40;
        for (const char *subset : {"part2", "Flesh", "PART1", "shoes", "Part3"}) {
            cRZAutoRefCount<cTSSkinMaterialOverride> made(new cTSSkinMaterialOverride);
            made->SetSubset(subset);
            made->SetShape(++shapeOfPiece);
            made->SetResourceKey(Key{0x49596978, 1, shapeOfPiece, 2});
            pattern->AddMaterialOverride(made.Get());
        }
        patterns = {static_cast<cITSSkinEntry *>(pattern)};
    }
    static std::string EntryText(const cTSSkinEntry &entry)
    {
        std::string text = KeyText(&entry.mKey) + " age=" + Hex(entry.mAge) + " tone=" + KeyText(&entry.mSkinTone) +
                           " fitness=" + N(entry.mFitness) + " materials={";
        for (const auto &material : entry.mOverrides) {
            const auto &made = static_cast<const cTSSkinMaterialOverride &>(*material.Get());
            text += made.mSubset + ":" + N(made.mShape) + ":" + KeyText(&made.mResourceKey) + " ";
        }
        return text + "}";
    }

    std::string Fields() override
    {
        std::string text =
            "view=" + RefText(d->mSimView) + " window=" + RefText(d->mWindow) + " outfits=" + RefText(d->mOutfit) + "," +
            RefText(d->mSimOutfit) + " format='" + d->mTotalFormat.ToChar() + "' busy=" + N(d->mBusy) + " category=" +
            Hex(d->mCategory) + " part=" + Hex(d->mPart) + " flags=" + N(d->mHasSeparates) + N(d->mIsPlan) + " sim=" +
            Hex(d->mSpecies) + "," + Hex(d->mAge) + "," + Hex(d->mGender) + " funds=" + N(d->mFunds) + " stock=" +
            N(d->mStockLeft) + "/" + N(d->mStockMax) + " family=" + Tag(d->mFamily) + " state=" + Hex(d->mState) +
            " target=" + Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " piece=" + N(d->mCurrentPiece) +
            " name='" + d->mMaterialName.ToChar() + "' properties=" + N(int32_t(d->mProperties.mProperties.size())) +
            " owned=" + KeysOf(d->mOwned) + " lists=" + KeysOf(d->mSelectedTops) + KeysOf(d->mSelectedBottoms) +
            KeysOf(d->mSelectedBodies) + " unknown=" + N(d->mUnidentifiedAc) + KeyText(&d->mUnidentifiedB8) + "," +
            KeyText(&d->mUnidentifiedC8) + "," + KeyText(&d->mUnidentified128) + "\n  swatches=";
        for (uint32_t piece = 0; piece < Dialog::kPieceCount; ++piece) {
            text += N(d->mSelectedSwatch[piece]) + "," + Hex(d->mSelectedButton[piece]) + "," + N(d->mFirstSwatch[piece]) +
                    " [";
            for (const auto &button : d->mSwatchButtons[piece]) text += RefText(button) + " ";
            text += "] ";
        }
        text += "\n  pattern:" + N(int32_t(pattern->mRefCount)) + " materials:";
        for (const auto &[index, count] : materialCounts) text += N(index) + "=" + N(count) + " ";
        return text;
    }
    std::string AtModal() override
    {
        return "busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " funds=" + N(d->mFunds);
    }

    // The windows of the script: around each piece's buttons, with its swatches and the pages'; and the pictures. `visit`
    // tells the swatches' buttons of one loading from another's.
    void FillWindow(const std::string &visit = "")
    {
        for (uint32_t piece = 0; piece < Dialog::kPieceCount; ++piece) {
            WindowThing &group = NewWindow("group" + N(piece), kPieceGroups[piece], window);
            for (uint32_t place = 0; place < Dialog::kSwatchesPerPage; ++place) {
                const uint32_t id = Dialog::SwatchButton(piece, place);
                RadioThing &button = New<RadioThing>(visit + "swatch" + Hex(id), id);
                Know(button.window);
                if (place == 1) button.type = 1;
                group.inside.push_back(&button.window);
                window.parts[{id, cIGZWinBtn::kIID}] = group.parts[{id, cIGZWinBtn::kIID}] = &button;
            }
            FlatThing &strip = NewFlat("strip" + N(piece), kPieceStrips[piece], window);
            for (uint32_t place = 0; place < Dialog::kSwatchesPerPage; ++place) {
                FlatThing &cell = NewFlat("cell" + N(piece) + N(place), kSwatchCells[place], strip.window);
                NewPicture("mask" + N(piece) + N(place), kCellMask, cell.window).image =
                    &New<Thing>("maskImage" + N(piece) + N(place));
                NewPicture("picture" + N(piece) + N(place), kFirstCellPicture + place, cell.window);
            }
        }
        NewFlat("frame", kPatternFrame, window);
        NewPicture("patternPicture", kPatternPicture, window);
    }
    FlatThing &NewFlat(const std::string &name, uint32_t id, WindowThing &parent)
    {
        FlatThing &made = New<FlatThing>(name, id);
        Know(made.window);
        parent.parts[{id, cIGZWinFlatRect::kIID}] = &made;
        return made;
    }
    BitmapThing &NewPicture(const std::string &name, uint32_t id, WindowThing &parent)
    {
        BitmapThing &made = New<BitmapThing>(name, id);
        Know(made.window);
        parent.parts[{id, cIGZWinBitmap::kIID}] = &made;
        return made;
    }
    // The three pieces' swatches: 4 (the second page's second), 2 and 5.
    void Choose(uint32_t first = 4, uint32_t second = 2, uint32_t third = 5)
    {
        d->mSelectedSwatch[0] = first;
        d->mSelectedSwatch[1] = second;
        d->mSelectedSwatch[2] = third;
    }
};

bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    const InFake inFake;
    Thing *&image = gScene->images[instance];
    if (image == nullptr) image = &gScene->New<Thing>("image" + Hex(instance));
    image->HandOut(U(out));
    return true;
}
bool __cdecl StandApplyMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionText(" + Hex(id) + "," + N(a) + "," + N(b) + "," + N(mask) + ")");
    out->FromChar(gScene->folder.c_str());
    return true;
}
bool __cdecl StandDirectoryExists(cRZString *path)
{
    Log(std::string("DirectoryExists(") + path->ToChar() + ")");
    return gScene->folderIsThere;
}
uint32_t __cdecl StandCreateDirectories(cRZString *path)
{
    Log(std::string("CreateDirectories(") + path->ToChar() + ")");
    return 1;
}
nGZSceneGraph::cIMaterialManager *StandMaterials() { return gScene->materials.As<nGZSceneGraph::cIMaterialManager>(); }

struct CustomStands : SewingStands {
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyMask};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn directoryExists{0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists};
    shape::StandIn createDirectories{0x1c4caf, &appbase::CreateDirectories, &StandCreateDirectories};
    shape::StandIn materials{0xae8900, &GetCachedQueriedObject, &StandMaterials};
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(CustomScene &)> &body)
{
    Both<CustomScene>(ctx, what, body);
}

// ---- Lifetime and the faces -----------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_Lifetime, 0x71269e)
{
    CustomStands stands;
    Run(ctx, "constructed", [](CustomScene &s) {
        s.Dump("new");
        s.LogTables(kFaces);
        for (const auto &buttons : s.d->mSwatchButtons) Log("room " + N(int32_t(buttons.capacity())));
    });
    const auto fill = [](CustomScene &s) {
        s.TakeWindow();
        s.TakeTarget();
        s.FillWindow();
        s.d->mOutfit = s.outfit.As<cITSSimOutfitData>();
        s.d->mSimOutfit = s.simOutfit.As<cITSSimOutfitData>();
        s.d->mSimView = s.simView.As<cITSWinSimView>();
        s.OwnIt(1);
        s.OwnIt(2);
        s.Counted([&s] {
            s.d->mTotalFormat.FromChar("a total's text of more than fifteen");
            s.d->mMaterialName.FromChar("a material's name of more than fifteen");
            for (Dialog::KeyList *keys : {&s.d->mSelectedTops, &s.d->mSelectedBottoms, &s.d->mSelectedBodies})
                keys->push_back(SkinKeyOf(3));
            for (auto &buttons : s.d->mSwatchButtons) {
                for (Thing *button : {&s.package, &s.packageFace}) // any two counted objects
                    buttons.emplace_back(button->As<cIGZWinBtn>());
            }
        });
    };
    DestroyedByEither<CustomScene, Dialog>(ctx, 0x7128cd, &cTSWinProcCustomClothingDialog_Destructor, kDeletingDestructor,
                                           fill);
    Run(ctx, "destroyed with properties", [&](CustomScene &s) {
        fill(s);
        s.AddProperty();
    });
}

DIFF_TEST(CustomClothing_Create, 0x712a1d)
{
    CustomStands stands;
    Run(ctx, "created",
        [](CustomScene &s) { MadeByFactory(s, 0x712a1d, &CreateCustomClothingDialog, Dialog::kOriginalFaceVTable); });
}

DIFF_TEST(CustomClothing_QueryInterface, 0x7137c3)
{
    CustomStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, cITSWinProcCustomClothingDialog::kIid,
                               cIGZWinProc::kIid, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [&](CustomScene &s) { AskEveryFace(s, kQueryInterface, iid); });
}

DIFF_TEST(CustomClothing_ObjectDialogFace, 0x71382a)
{
    CustomStands stands;
    Run(ctx, "states", [](CustomScene &s) { WalkStates(s, {kSetTarget, kMarkClosed, kAccept, kCancelChanges}); });
}

DIFF_TEST(CustomClothing_Face, 0x712ba6)
{
    CustomStands stands;
    Run(ctx, "face", [](CustomScene &s) {
        s.d->mOutfit = s.outfit.As<cITSSimOutfitData>();
        AskOwned(s, kIsOwned);
        cc_test::CallSlot<void>(s.Face(8), 5, 1u); // a nop
        Log("outfit " + Tag(cc_test::CallSlot<void *>(s.Face(8), 4)) + " dialog " +
            Tag(cc_test::CallSlot<void *>(s.Face(8), 6)));
    });
}

DIFF_TEST(CustomClothing_GetName, 0x712a63)
{
    CustomStands stands;
    const NameStatic name(ctx, 0x10ddfb0, 0x10ddfd0);
    Run(ctx, "name", [](CustomScene &s) { AskName(s, kGetName); });
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_WindowComesAndGoes, 0x71473f)
{
    CustomStands stands;
    WindowMessage message = Message(0);
    for (const int variant : {0, 1, 2}) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            if (variant != 2) s.FillWindow();
            s.Choose();
            s.d->mFirstSwatch[1] = 3;
            s.d->mOutfit = s.outfit.As<cITSSimOutfitData>();
            s.d->mSimView = s.simView.As<cITSWinSimView>();
            s.OwnIt(1);
            s.AddProperty();
            s.CallBool("comes", kOnGenMessage5, variant == 1 ? nullptr : s.window.get(), &message);
            s.Dump("came");
            s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(CustomClothing_LoadWindows, 0x712ecb)
{
    CustomStands stands;
    for (int variant = 0; variant < 9; ++variant) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            s.FillWindow();
            if (variant == 1) s.TakeWindow();
            if (variant == 2) s.scriptLoads = false;
            if (variant == 3) s.scriptHasSet = false;
            if (variant == 4) s.scriptHasWindow = false;
            if (variant == 5) s.window.parts.erase({kPatternFrame, cIGZWinFlatRect::kIID});
            if (variant == 6) s.window.parts.erase({kPatternPicture, cIGZWinBitmap::kIID});
            if (variant == 7) s.d->mAge = 2, s.d->mGender = 2;
            if (variant == 8) s.d->mAge = kNoAge;
            if (variant != 0) s.window.parent = &s.oldParent;
            s.CallBool("LoadWindows", kLoadWindows);
        });
    }
    // Shown again after a page was turned, with buttons of its own. The page is kept, so its first fabric (3) is chosen;
    // the list still has the first visit's three buttons, so that is this visit's first button.
    Run(ctx, "again", [](CustomScene &s) {
        s.FillWindow();
        s.CallBool("LoadWindows", kLoadWindows);
        s.CallVoid("TurnPage", kTurnPage, uint32_t(Dialog::kFirstPageButton + 3));
        WindowMessage message = Message(0);
        s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
        s.window.children.clear();
        s.window.inside.clear();
        s.window.parts.clear();
        s.FillWindow("again ");
        s.CallBool("LoadWindows", kLoadWindows);
    });
}

DIFF_TEST(CustomClothing_Show, 0x714333)
{
    CustomStands stands;
    for (int variant = 0; variant < 8; ++variant) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            s.TakeTarget();
            s.FillWindow();
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.d->mBusy = true;
            if (variant == 3) s.cells.Set(kCellWinMgr, 0u);
            if (variant == 4) s.hasMainWindow = false;
            if (variant == 5) s.cells.Set(kCellToolbar, 0u);
            if (variant == 6) s.cells.Set(kCellGlobals, 0u);
            if (variant == 7) s.hasSimulator = false;
            s.CallBool("Show", kShow);
        });
    }
}

// ---- The fabrics ----------------------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_Image, 0x712abd)
{
    CustomStands stands;
    Run(ctx, "images", [](CustomScene &s) {
        for (uint32_t age = 0; age <= 0x80; ++age) {
            for (const uint32_t gender : {0u, 1u, 2u, 3u}) {
                s.d->mAge = age;
                s.d->mGender = gender;
                const std::string what = Hex(age) + "," + N(gender) + ": ";
                for (const uint32_t swatch : {0u, 1u, 17u}) Log(what + Hex(s.Call<uint32_t>(kImage, swatch, 0u)));
                Log(what + Hex(s.Call<uint32_t>(kImage, 1u, uint32_t(Dialog::kPatternImage))));
            }
        }
    });
}

DIFF_TEST(CustomClothing_ShowSwatches, 0x7135c5)
{
    CustomStands stands;
    for (uint32_t piece = 0; piece < Dialog::kPieceCount; ++piece) {
        for (int variant = 0; variant < 7; ++variant) {
            Run(ctx, "piece " + N(piece) + " variant " + N(variant), [&](CustomScene &s) {
                s.FillWindow();
                s.TakeWindow();
                const std::pair<uint32_t, uint32_t> strip{kPieceStrips[piece], cIGZWinFlatRect::kIID};
                WindowThing &strips = static_cast<FlatThing *>(s.window.parts.at(strip))->window;
                const std::pair<uint32_t, uint32_t> second{kSwatchCells[1], cIGZWinFlatRect::kIID};
                WindowThing &cell = static_cast<FlatThing *>(strips.parts.at(second))->window;
                if (variant == 1) s.d->mWindow = nullptr;
                if (variant == 2) s.window.parts.erase(strip);
                if (variant == 3) strips.parts.erase(second);
                if (variant == 4) cell.parts.erase({kFirstCellPicture + 1, cIGZWinBitmap::kIID});
                if (variant == 5) cell.parts.erase({kCellMask, cIGZWinBitmap::kIID});
                if (variant == 6) s.d->mAge = 0x10, s.d->mGender = 2;
                s.CallVoid("ShowSwatches", kShowSwatches, uint32_t(piece), piece * 6 + (variant == 0 ? 3u : 0u));
            });
        }
    }
}

DIFF_TEST(CustomClothing_TurnPage, 0x712d5a)
{
    CustomStands stands;
    for (uint32_t button = 0x4003; button <= 0x400a; ++button) {
        for (uint32_t selected = 0; selected < 6; ++selected) {
            Run(ctx, "button " + Hex(button) + " selected " + N(selected), [&](CustomScene &s) {
                s.FillWindow();
                s.TakeWindow();
                s.Choose(selected, (selected + 1) % 6, (selected + 2) % 6);
                for (uint32_t &first : s.d->mFirstSwatch) first = 77;
                s.CallVoid("TurnPage", kTurnPage, uint32_t(button));
            });
        }
    }
}

DIFF_TEST(CustomClothing_UpdateSwatchButtons, 0x71448e)
{
    CustomStands stands;
    for (uint32_t pieceNumber = 1; pieceNumber <= Dialog::kPieceCount; ++pieceNumber) {
        for (const uint32_t secondPage : {0u, 1u}) {
            for (uint32_t selected = 0; selected < 7; ++selected) {
                Run(ctx, "piece " + N(pieceNumber) + N(secondPage) + N(selected), [&](CustomScene &s) {
                    s.FillWindow();
                    if (selected == 6) s.window.children.clear(), s.window.parts.clear(); // no such windows
                    s.TakeWindow();
                    s.Choose(9, 9, 9);
                    s.d->mSelectedSwatch[pieceNumber - 1] = selected % 6;
                    s.CallVoid("UpdateSwatchButtons", kUpdateSwatchButtons, uint32_t(secondPage), uint32_t(pieceNumber));
                });
            }
        }
    }
}

DIFF_TEST(CustomClothing_SelectSwatch, 0x7134d8)
{
    CustomStands stands;
    for (uint32_t button = 0; button < 0x50; ++button) {
        Run(ctx, "button " + Hex(button), [&](CustomScene &s) {
            s.Choose();
            s.d->mFirstSwatch[0] = 3;
            s.d->mFirstSwatch[2] = 3;
            s.CallBool("SelectSwatch", kSelectSwatch, uint32_t(button));
        });
    }
}

DIFF_TEST(CustomClothing_SetRadioButton, 0x5dc81a)
{
    CustomStands stands;
    using Fn = void(__stdcall *)(Win *, uint32_t, uint32_t); // a flag's word may hold more than its low byte
    for (const uint32_t on : {0u, 1u, 0x100u, 0x7e57ab01u}) {
        for (const int variant : {0, 1, 2, 3}) {
            Run(ctx, "on " + Hex(on) + " variant " + N(variant), [&](CustomScene &s) {
                s.FillWindow();
                const Fn set = s.side == 0 ? s.ctx.Original<Fn>(0x5dc81a) : reinterpret_cast<Fn>(&SetRadioButton);
                const uint32_t id = variant == 0 ? 0x1a : variant == 1 ? 0x2a : variant == 2 ? 0x77 : 0x1a;
                set(variant == 3 ? nullptr : s.window.As<Win>(), id, on);
            });
        }
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_OnButtonClick, 0x7147bc)
{
    CustomStands stands;
    std::vector<uint32_t> buttons{Dialog::kButtonAccept, Dialog::kButtonCancel, 0x19, 0x1d, 0x29, 0x3d, 0x4003, 0x400a, 0};
    for (uint32_t piece = 0; piece < Dialog::kPieceCount; ++piece) {
        for (uint32_t place = 0; place < Dialog::kSwatchesPerPage; ++place)
            buttons.push_back(Dialog::SwatchButton(piece, place));
        buttons.push_back(Dialog::kFirstPageButton + 2 * piece);
        buttons.push_back(Dialog::kFirstPageButton + 2 * piece + 1);
    }
    for (const uint32_t button : buttons) {
        for (const int variant : {0, 1, 2, 3}) {
            Run(ctx, "button " + Hex(button) + N(variant), [&](CustomScene &s) {
                s.FillWindow();
                s.TakeTarget();
                s.Choose();
                s.d->mFirstSwatch[1] = 3;
                if (variant != 2) s.TakeWindow();
                if (variant == 3) s.window.children.clear(), s.window.parts.clear(); // no such windows
                void *window = variant == 1 ? nullptr : s.window.get();
                WindowMessage message = Message(0, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
                // And as the window procedure gets it: slot 13 is 0x62d007, which is folded with other classes'.
                s.CallBool("DoWinProcMessage", kDoWinProcMessage, window, &message);
                Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, window, &message)));
            });
        }
    }
    Run(ctx, "another command", [](CustomScene &s) {
        s.TakeWindow();
        WindowMessage message = Message(0, 0x1234, Dialog::kButtonCancel);
        s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
        Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message)));
    });
}

// A visit: pages turned and fabrics chosen in any order, then the outfit sewn.
DIFF_TEST(CustomClothing_RandomVisit, 0x7147bc)
{
    CustomStands stands;
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Run(ctx, "seed " + N(int32_t(seed)), [&](CustomScene &s) {
            std::mt19937 rng(seed);
            s.FillWindow();
            s.TakeTarget();
            s.TakeWindow();
            for (int step = 0; step < 12; ++step) {
                const uint32_t piece = rng() % Dialog::kPieceCount;
                const uint32_t button = rng() % 3 == 0 ? Dialog::kFirstPageButton + 2 * piece + rng() % 2
                                                       : Dialog::SwatchButton(piece, rng() % Dialog::kSwatchesPerPage);
                WindowMessage message = Message(0, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
            }
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

// ---- Sewing ---------------------------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_MaterialName, 0x712bc1)
{
    CustomStands stands;
    for (const uint32_t age : kAges) {
        Run(ctx, "age " + Hex(age), [&](CustomScene &s) {
            s.d->mAge = age;
            for (const uint32_t gender : {0u, 1u, 2u, 3u}) {
                s.d->mGender = gender;
                for (const uint32_t piece : {1u, 3u}) {
                    const char *name = s.Call<const char *>(kMaterialName, uint32_t(piece), 6u);
                    Log(std::string(name) + " its own " + N(name == s.d->mMaterialName.ToChar()));
                }
            }
        });
    }
    Run(ctx, "no age", [](CustomScene &s) {
        s.d->mAge = kNoAge; // the name's field is not compared then (see the narrowings): its first content
        Log(std::string("'") + s.Call<const char *>(kMaterialName, 1u, 1u) + "'");
    });
}

DIFF_TEST(CustomClothing_SewOutfit, 0x71383e)
{
    CustomStands stands;
    for (int variant = 0; variant < 16; ++variant) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            s.TakeTarget();
            s.TakeWindow();
            s.Choose();
            if (variant == 1) s.hasBin = false; // of all the clothes then
            if (variant == 2) s.bin.typeMask = 0x81;
            if (variant == 3) s.patterns.clear();
            if (variant == 4) s.patterns.insert(s.patterns.begin(), nullptr);
            if (variant == 5) s.patterns.push_back(nullptr);
            if (variant == 6) s.pattern->mOverrides.clear();
            if (variant == 7) s.pattern->mOverrides.erase(s.pattern->mOverrides.begin()); // without its second piece
            if (variant == 8) s.pattern->mOverrides.erase(s.pattern->mOverrides.begin() + 1); // without the flesh
            if (variant == 9) s.noMaterials = {"afBodySewingMachine_Part1_dm5"};
            if (variant == 10) s.noMaterials = {"afBodySewingMachine_Part2_dm3", "afBodySewingMachine_Part3_dm6"};
            if (variant == 11) s.folderIsThere = false;
            if (variant == 12) s.saves = false;
            if (variant == 13) s.saves = false, s.NewSkin(kSewnInstance + 524, kPartBody); // sewn before
            if (variant == 14) s.d->mAge = 0x40, s.d->mGender = 2, s.Choose(0, 0, 0);
            if (variant == 15) s.pattern->SetKey(Key{0x12345678, 0x9abcdef0, 0xfffffffe, 3});
            s.CallVoid("SewOutfit", kSewOutfit);
        });
    }
}

DIFF_TEST(CustomClothing_AcceptChanges, 0x7134ac)
{
    CustomStands stands;
    for (const bool hasWindow : {true, false}) {
        Run(ctx, "window " + N(hasWindow), [&](CustomScene &s) {
            s.TakeTarget();
            if (hasWindow) s.TakeWindow();
            s.Choose();
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

// ---- Bind -----------------------------------------------------------------------------------------------------------

DIFF_TEST(CustomClothing_BindSim, 0x714008)
{
    CustomStands stands;
    for (int variant = 0; variant < 11; ++variant) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            s.products[clothing::kOutfitTypeId] = {&s.outfit, &s.simOutfit};
            s.TakeTarget();
            s.d->mState = 3;
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            s.d->mCategory = kCategoryFormal;
            for (const uint32_t instance : {0x31u, 0x11u, 0x31u}) s.Own(instance);
            s.Own(0x51, false);
            s.bodyKind = 3;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.hasFamilies = false;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.clothes.clear();
            if (variant == 8) s.hasFamily = false;
            if (variant == 9) s.d->mOutfit = s.simOutfit.As<cITSSimOutfitData>(); // of the last time
            if (variant == 10) s.machine[4] = -2, s.machine[5] = -3;
            s.BindTo(kBind);
        });
    }
    Run(ctx, "no object", [](CustomScene &s) {
        s.TakeTarget();
        s.CallVoid("Bind", kBind, 0u, U(s.operand));
    });
}

// Nothing in the dialog sets mIsPlan; it is the shop's code for a business's rack.
DIFF_TEST(CustomClothing_BindPlan, 0x714008)
{
    CustomStands stands;
    for (int variant = 0; variant < 9; ++variant) {
        Run(ctx, "variant " + N(variant), [&](CustomScene &s) {
            s.products[clothing::kOutfitTypeId] = {&s.outfit};
            s.TakeTarget();
            s.d->mIsPlan = true;
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            s.locals = {90, 91, 3, 1234, 10567, 21, -22, 2, 3, 92}; // after two locals of the tree's
            if (variant >= 1 && variant <= 7) s.locals.resize(1 + variant);
            if (variant == 8) s.locals[5] = -21;
            s.BindTo(kBind);
        });
    }
}

} // namespace
} // namespace clothing_test
