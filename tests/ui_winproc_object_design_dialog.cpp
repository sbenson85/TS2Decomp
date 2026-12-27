// Differential tests for cTSWinProcObjectDesignDialog (lane 261225zz; src/ui/cTSWinProcObjectDesignDialog.h), the dialog of
// the design tool. tests/ui_sim_dialog_fx.h says how a case runs. The two catalogs of materials
// (cTSWinProcMaterialCatalog) have their own tests: their constructor, stood in on both sides, makes a small object that
// logs what it is told.
//
// Getters without an effect are not compared, neither how often nor in which order they are asked.
//
// Narrowings:
// - 0x7b8d27 leaves +0x0e, +0x10 and +0x14 as its memory was; 0x7b9108 sets the first when the dialog shows, 0x7b99d0 and
//   0x7b99e4 the others when a drag starts: they are set to the same on both sides before a case.
//
// Preconditions:
// - 0x7b9918 finds the window manager when the mouse comes to the drag handle or leaves it: 0x7b9a7f and 0x7b9ac0 read
//   through it unchecked.

#include "ui_winproc_lot_info_dialog_fx.h"

#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZWinProc.h"
#include "sg/DesignMode.h"
#include "ts/cTSObject.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcObjectDesignDialog.h"

#include <memory>
#include <set>
#include <vector>

namespace object_design_dialog_test {

using lotinfo::GenControl;
using lotinfo::OneIn;
using lotinfo::StandMoney;
using lotinfo::TextControl;
using lotinfo::Wanted;
using namespace nhoodlot;
using Dialog = cTSWinProcObjectDesignDialog;
using A = cTSWinProcObjectDesignDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcObjectDesignDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcObjectDesignDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7b9034, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x7b8e67, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7b8dff, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x7b9691, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x7b9b03, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x7b9918, 0, 13, Code(&A::OnCommand)};
const Entry kOnTick{0x6ebed0, 0, 24, nullptr}; // folded with another dialog's: through the vtable only
const Entry kCreate{0x7b8f72, 8, 3, Code(&A::Create)};
const Entry kShow{0x7b90c1, 8, 4, Code(&A::Show)};
const Entry kGetFirstMaterial{0x7b8f06, 8, 5, Code(&A::GetFirstMaterial)};
const Entry kGetSecondMaterial{0x7b8f3c, 8, 6, Code(&A::GetSecondMaterial)};
const Entry kOnButtonClick{0x7b98d0, 0, -1, MemberAddress<&Dialog::OnButtonClick>()};
const Entry kApplyPickedMaterials{0x7b8e1e, 0, -1, MemberAddress<&Dialog::ApplyPickedMaterials>()};
const Entry kRestoreMaterials{0x7b9079, 0, -1, MemberAddress<&Dialog::RestoreMaterials>()};

constexpr uint32_t kCellMaterialService = 0x10faf7c, kCellCachedWinMgr = 0x10cc2e4;
constexpr size_t kCatalogFace = 0x160;

struct DesignScene;
DesignScene &Now();

// ---- what the stood-in constructor of the catalog makes ----

struct MadeCatalog : cITSWinProcMaterialCatalog {
    void *mBlock;
    int mIndex;
    uint32_t mCount = 0;
    bool mShown = false;
    cITSModelMaterialEntry *mSelected = nullptr;
    MadeCatalog(void *block, int index) : mBlock(block), mIndex(index) {}
    std::string Name() const { return "catalog" + N(mIndex); }
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override;
    bool Show() override
    {
        mShown = true;
        Log(Name() + ".Show()");
        return true;
    }
    bool Hide() override
    {
        mShown = false;
        Log(Name() + ".Hide()");
        return true;
    }
    bool IsVisible() override { return mShown; }
    ifaces::cIGZWin *GetWindow() override;
    cITSModelMaterialEntry *GetSelectedMaterial() override { return mSelected; }
    bool SelectMaterial(cITSModelMaterialEntry *material) override;
    bool SetObject(cITSObject *object, const cIGZString *modelName, const cIGZString *subsetName) override;
    bool SetMaterials(cITSObjectSelector *, const cIGZString *, const cIGZString *) override { std::abort(); }
    void SetSize(uint32_t, uint32_t) override { std::abort(); }
    uint32_t GetMaterialCount() override { std::abort(); }
    cITSModelMaterialEntry *GetMaterialAt(uint32_t) override { std::abort(); }
};
static_assert(sizeof(MadeCatalog) + kCatalogFace <= cTSWinProcMaterialCatalog::kSize);

// ---- the scene ----

struct DesignScene : LotScene {
    Dialog *d = nullptr;
    // fakes: cITSObject, cITSObjectSelector, cIGZCursor, cITSMaterialCatalog, cITSModelMaterialEntry
    Thing item{"item"}, tile{"tile"}, kind{"kind"}, handCursor{"cursor 0x19"}, dragCursor{"cursor 0x1a"}, materialService{"materialService"};
    std::vector<Thing *> materials;
    std::vector<int> worn; // the object's: indices of materials, -1 for a null one
    std::vector<int> removes; // the materials that match a removed one
    std::set<int> notInCatalog; // that a catalog can't select
    GenControl firstHost{"firstHost", Dialog::kFirstCatalog}, secondHost{"secondHost", Dialog::kSecondCatalog};
    TextControl name{"name", Dialog::kObjectName}, price{"price", Dialog::kPriceText};
    ButtonThing handle{"handle", Dialog::kDragHandle};
    FullWindow onePart{"onePart", Dialog::kOnePartPage}, twoParts{"twoParts", Dialog::kTwoPartsPage}, buttons{"buttons", Dialog::kButtonBar};
    std::unique_ptr<FullWindow> catalogWindows[4];
    bool catalogHasWindow = true, answersWinProc = true, hasCursors = true, hasTile = true, hasKind = true;
    bool hasPart[2] = {true, true}; // whether a catalog finds materials for the object's part
    int catalogs = 0;
    int32_t cursorX = 100, cursorY = 90;

    DesignScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&item, &tile, &kind, &handCursor, &dragCursor, &materialService, static_cast<Thing *>(&firstHost),
                         static_cast<Thing *>(&secondHost), static_cast<Thing *>(&name), static_cast<Thing *>(&price),
                         static_cast<Thing *>(&handle), static_cast<Thing *>(&handle.window), static_cast<Thing *>(&onePart),
                         static_cast<Thing *>(&twoParts), static_cast<Thing *>(&buttons)})
            Know(*t);
        for (int i = 0; i < 4; ++i) {
            catalogWindows[i] = std::make_unique<FullWindow>("catalog window " + N(i), 0x800u + uint32_t(i));
            catalogWindows[i]->shown.isShown = true;
            Know(*catalogWindows[i]);
        }
        cells.Set(kCellMaterialService, materialService.get());
        cells.Set(kCellCachedWinMgr, winMgr.get());
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        for (int i = 0; i < 5; ++i) {
            Thing &material = New<Thing>("material" + N(i));
            material.faces[cITSModelMaterialEntry::kIid] = &material;
            material.Do(11, 1, [](const uint32_t *) { return Al(false); });
            materials.push_back(&material);
        }
        SetUpObject();
        SetUpWindow();
        winMgr.Answer(33, [this] { return hasCursors ? U(cursors.get()) : 0u; });
        winMgr.Do(34, 2, [this](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = cursorX;
            *reinterpret_cast<int32_t *>(a[1]) = cursorY;
            return Al(true);
        });
        winMgr.Do(49, 2, [](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) -= 3;
            *reinterpret_cast<int32_t *>(a[1]) -= 5;
            return 1u;
        });
        mainWindow.Do(74, 2, [](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) += 20;
            *reinterpret_cast<int32_t *>(a[1]) += 30;
            return 1u;
        });
        cursors.Do(9, 1, [this](const uint32_t *a) {
            return a[0] == 0x19 ? U(handCursor.get()) : a[0] == 0x1a ? U(dragCursor.get()) : 0u;
        });
    }
    ~DesignScene() override = default;

    // Slots 290, 291, 293 and 296, past the shared fakes' table.
    static bool __fastcall ApplyMaterialOverride(void *, void *, void *entry)
    {
        Log("item.ApplyMaterialOverride(" + Tag(entry) + ")");
        return true;
    }
    static uint32_t __fastcall GetMaterialOverrideCount(void *) { return uint32_t(Now().worn.size()); }
    static void *__fastcall GetMaterialOverrideAt(void *, void *, uint32_t index)
    {
        const int material = Now().worn.at(index);
        return material < 0 ? nullptr : Now().materials[size_t(material)]->get();
    }
    static void __fastcall SetPhaseState(void *, void *, uint32_t state) { Log("item.SetPhaseState(" + Hex(state) + ")"); }

    void SetUpObject()
    {
        item.Answer(61, [this] { return hasTile ? U(tile.get()) : 0u; });
        item.PutPastTheEnd(296, Address(&SetPhaseState));
        item.longTable[290] = Address(&ApplyMaterialOverride);
        item.longTable[291] = Address(&GetMaterialOverrideCount);
        item.longTable[293] = Address(&GetMaterialOverrideAt);
        tile.Answer(27, [this] { return hasKind ? U(kind.get()) : 0u; });
        kind.On(49, 1, [](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("the catalog's name of the object");
            return Al(true);
        });
    }
    template <class Fn> static void *Address(Fn fn) { return reinterpret_cast<void *>(fn); }

    void SetUpWindow()
    {
        for (GenControl *const host : {&firstHost, &secondHost})
            window.directParts[{host->window.id, cIGZWinGen::kIID}] = host;
        window.directParts[{Dialog::kObjectName, cIGZWinText::kIID}] = &name;
        window.parts[{Dialog::kPriceText, cIGZWinText::kIID}] = &price;
        window.directParts[{Dialog::kDragHandle, cIGZWinBtn::kIID}] = &handle;
        window.children[Dialog::kDragHandle] = &handle.window;
        handle.window.Say(98, "SetCursor", "pb");
        for (FullWindow *const child : {&onePart, &twoParts, &buttons}) window.children[child->id] = child;
        onePart.Size(280, 333);
        twoParts.Size(290, 555);
        buttons.Size(270, 40);
    }

    void Make()
    {
        Build(Dialog::kSize, 0x7b8d27, cTSWinProcObjectDesignDialog_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(static_cast<cRZWinProc4 *>(object));
        d->mAllOriginalsLeft = true;
        d->mDragX = d->mDragY = 0;
    }
    void MakeLoaded()
    {
        Make();
        WindowMessage created{};
        CallBool("comes", kOnGenMessage5, window.As<ifaces::cIGZWin>(), &created);
    }
    cITSModelMaterialEntry *Material(int index) { return materials[size_t(index)]->As<cITSModelMaterialEntry>(); }
    MadeCatalog *Catalog(int index)
    {
        return static_cast<MadeCatalog *>((index == 0 ? d->mFirstCatalog : d->mSecondCatalog).Get());
    }
    bool Command(int32_t command, int32_t param2, uint32_t param3 = 1)
    {
        WindowMessage message = Message(WindowMessage::kCommand, uint32_t(command), uint32_t(param2), param3);
        Log("command " + Hex(uint32_t(command)) + " " + Hex(uint32_t(param2)) + " " + Hex(param3));
        return Call<bool>(kOnCommand, window.As<ifaces::cIGZWin>(), &message);
    }
    // The two getters of the window manager each keep it: which of them a function calls is not compared.
    void TakeManagerAway()
    {
        services.erase({0xa417445e, 0x5a4});
        cells.Set(kCellCachedWinMgr, nullptr);
        cells.Set(uiworld::kCellWinMgrCache, nullptr);
    }
    void Tick() { CallSlotBool("tick", kOnTick, window.As<ifaces::cIGZWin>()); }

    std::string Running() override
    {
        return "showing " + N(d->mShowing) + " dragging " + N(d->mDragging) + " at " + N(d->mDragX) + "," + N(d->mDragY) + " all left " +
               N(d->mAllOriginalsLeft);
    }
    void DumpFields(const std::string &at) override
    {
        std::string originals;
        for (const auto &material : d->mOriginalMaterials) originals += " " + Tag(material.Get());
        Log(at + "window " + Tag(d->mWindow.Get()) + " object " + Tag(d->mObject.Get()) + " catalogs " + Tag(d->mFirstCatalog.Get()) +
            " " + Tag(d->mSecondCatalog.Get()) + " " + Running() + " originals" + originals);
        if (side == 0) Wanted::Look();
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
};
DesignScene &Now() { return static_cast<DesignScene &>(*gScene); }

bool MadeCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinProc::kIid || !Now().answersWinProc) return false;
    AddRef();
    *ppv = this;
    return true;
}
uint32_t MadeCatalog::Release()
{
    if (--mCount != 0) return mCount;
    Log(Name() + " let go for good");
    {
        difftest::NotCounted notCounted;
        gScene->names.erase(this);
    }
    ::operator delete(mBlock);
    return 0;
}
ifaces::cIGZWin *MadeCatalog::GetWindow()
{
    return Now().catalogHasWindow ? Now().catalogWindows[mIndex % 4]->As<ifaces::cIGZWin>() : nullptr;
}
bool MadeCatalog::SelectMaterial(cITSModelMaterialEntry *material)
{
    Log(Name() + ".SelectMaterial(" + Tag(material) + ")");
    for (const int index : Now().notInCatalog)
        if (Now().Material(index) == material) return false;
    mSelected = material;
    return true;
}
bool MadeCatalog::SetObject(cITSObject *object, const cIGZString *modelName, const cIGZString *subsetName)
{
    Log(Name() + ".SetObject(" + Tag(object) + ",'" + modelName->ToChar() + "','" + subsetName->ToChar() + "')");
    return Now().hasPart[std::strcmp(subsetName->ToChar(), "the first part") == 0 ? 0 : 1];
}

// ---- stand-ins ----

void *__fastcall StandCatalog(void *memory)
{
    auto *const made = ::new (static_cast<char *>(memory) + kCatalogFace) MadeCatalog(memory, Now().catalogs++);
    difftest::NotCounted notCounted;
    Now().names[made] = made->Name();
    return memory;
}
void __cdecl StandModeNames(cIGZUnknown *holder, cRZString *primary, cRZString *primaryMesh, cRZString *secondary, cRZString *secondaryMesh)
{
    Log("GetPortalDesignModeNames(" + Tag(holder) + ")");
    primary->FromChar("the first part");
    primaryMesh->FromChar("the first part's model");
    secondary->FromChar("the second part");
    secondaryMesh->FromChar("the second part's model");
}
void __fastcall StandAttach(cTSUIKeyboardAndMouseRouter *router, void *, ifaces::cIGZWin *window)
{
    Log("router for " + Tag(router->mTarget) + " attached to " + Tag(window));
}

struct DesignStands : LotStands {
    shape::StandIn catalog{0x7c2132, const_cast<uint8_t *>(&cTSWinProcMaterialCatalog_Constructor), &StandCatalog};
    shape::StandIn attach{0x741eff, &cTSUIKeyboardAndMouseRouter::Attach, &StandAttach};
    shape::StandIn modeNames{0x3aaec0, &DesignMode::GetPortalDesignModeNames, &StandModeNames};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    DesignStands() : LotStands("for %s, text ") {}
};

// ---- random cases ----

void MixWorld(DesignScene &s, std::mt19937 &rng)
{
    for (const uint32_t id : {Dialog::kFirstCatalog, Dialog::kSecondCatalog})
        if (OneIn(rng, 14)) s.window.directParts.erase({id, cIGZWinGen::kIID});
    if (OneIn(rng, 10)) s.window.directParts.erase({Dialog::kObjectName, cIGZWinText::kIID});
    if (OneIn(rng, 10)) s.window.parts.erase({Dialog::kPriceText, cIGZWinText::kIID});
    if (OneIn(rng, 10)) s.window.directParts.erase({Dialog::kDragHandle, cIGZWinBtn::kIID});
    for (const uint32_t id : {Dialog::kDragHandle, Dialog::kOnePartPage, Dialog::kTwoPartsPage, Dialog::kButtonBar})
        if (OneIn(rng, 10)) s.window.children.erase(id);
    s.answersWinProc = !OneIn(rng, 10);
    s.catalogHasWindow = !OneIn(rng, 10);
    for (const auto &window : s.catalogWindows) window->shown.isShown = !OneIn(rng, 5);
    s.hasCursors = !OneIn(rng, 10);
    s.hasTile = !OneIn(rng, 14);
    s.hasKind = !OneIn(rng, 14);
    if (OneIn(rng, 14)) s.cells.Set(kCellMaterialService, nullptr);
    s.hasMainWindow = !OneIn(rng, 10);
    for (bool &has : s.hasPart) has = !OneIn(rng, 3);
    s.window.Size(int32_t(rng() % 300 + 50), int32_t(rng() % 300 + 50));
    s.windowShown.isShown = !OneIn(rng, 8);
    s.worn.clear();
    for (uint32_t i = rng() % 5; i > 0; --i) s.worn.push_back(int32_t(rng() % 6) - 1);
    for (int i = 0; i < 5; ++i)
        if (OneIn(rng, 3)) s.notInCatalog.insert(i);
    s.modalAnswer = rng() % 3;
}

void PickSome(DesignScene &s, std::mt19937 &rng)
{
    for (int i = 0; i < 2; ++i) {
        MadeCatalog *const catalog = s.Catalog(i);
        if (catalog && !OneIn(rng, 3)) catalog->mSelected = OneIn(rng, 4) ? nullptr : s.Material(int(rng() % 5));
    }
}

// ---- tests ----

DIFF_TEST(ObjectDesignDialog_Constructor, 0x7b8d27)
{
    DesignStands stands;
    Both<DesignScene>(ctx, "made", [](DesignScene &s) { s.Make(); });
}

DIFF_TEST(ObjectDesignDialog_QueryInterface, 0x7b9034)
{
    DesignStands stands;
    Both<DesignScene>(ctx, "interfaces", [](DesignScene &s) {
        s.Make();
        for (const uint32_t iid : {0xec606348u, 0x22e85d8eu, 1u, 0u, 0xffffffffu, 0xec606349u, 0xaca3a85eu}) {
            void *found = nullptr;
            s.CallBool("query", kQueryInterface, iid, &found);
            Log(Hex(iid) + ": " + Tag(found));
        }
        s.CallBool("nowhere", kQueryInterface, 0xec606348u, static_cast<void **>(nullptr));
    });
}

// Covers 0x7b8d7b
// Covers 0x7b8dff
DIFF_TEST(ObjectDesignDialog_Destructors, 0x7b8d7b)
{
    DesignStands stands;
    DestroyedEitherWay<DesignScene>(ctx, 0x7b8d7b, cTSWinProcObjectDesignDialog_Destructor, kDeletingDestructor,
                                    [](DesignScene &s) { s.Make(); });
    DestroyedEitherWay<DesignScene>(ctx, 0x7b8d7b, cTSWinProcObjectDesignDialog_Destructor, kDeletingDestructor, [](DesignScene &s) {
        s.MakeLoaded();
        s.worn = {1, 2, 3};
        s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
        gLog.clear();
    });
}

DIFF_TEST(ObjectDesignDialog_OnGenMessage5, 0x7b9691)
{
    DesignStands stands;
    const Wanted wanted(ctx, {"firstHost.SetWinProc(catalog0)", "secondHost.SetWinProc(catalog1)", "attached to handle.win",
                              "window.SetFlag(0x2000,true)"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<DesignScene>(ctx, "window comes, seed " + N(int32_t(seed)), [seed](DesignScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.Make();
            if (OneIn(rng, 10)) {
                WindowMessage created{};
                s.CallBool("no window comes", kOnGenMessage5, static_cast<ifaces::cIGZWin *>(nullptr), &created);
                return;
            }
            WindowMessage created{};
            s.CallBool("comes", kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
            if (OneIn(rng, 4)) s.CallBool("comes again", kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
        });
    }
}

DIFF_TEST(ObjectDesignDialog_OnGenMessage6, 0x7b9b03)
{
    DesignStands stands;
    Both<DesignScene>(ctx, "window goes", [](DesignScene &s) {
        s.MakeLoaded();
        s.worn = {0};
        s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
        WindowMessage gone{};
        gLogRefs = true;
        s.CallBool("goes", kOnGenMessage6, s.window.As<ifaces::cIGZWin>(), &gone);
        gLogRefs = false;
    });
}

// Materials the player removes from the game, and every other message.
DIFF_TEST(ObjectDesignDialog_DoWinProcMessage, 0x7b8e67)
{
    DesignStands stands;
    const Wanted wanted(ctx, {"all left 0 originals material", "all left 1 originals material"});
    for (const uint32_t seed : fuzz::Seeds(100)) {
        Both<DesignScene>(ctx, "messages, seed " + N(int32_t(seed)), [seed](DesignScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.hasTile = s.hasKind = s.hasPart[0] = true;
            s.MakeLoaded();
            s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
            for (int i = 0; i < 3; ++i) {
                const int removed = int(rng() % 5);
                // One in the game matches itself and, here, sometimes the next.
                const bool alsoNext = OneIn(rng, 3);
                s.materials[size_t(removed)]->Do(11, 1, [&s, removed, alsoNext](const uint32_t *a) {
                    return Al(a[0] == U(s.Material(removed)) || (alsoNext && a[0] == U(s.Material((removed + 1) % 5))));
                });
                WindowMessage message = Message(cTSWinProcMaterialCatalog::kMsgMaterialRemoved);
                message.object = OneIn(rng, 8) ? nullptr : OneIn(rng, 8) ? s.item.get() : s.materials[size_t(removed)]->get();
                s.CallBool("removed", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &message);
                s.Dump("then");
            }
            for (const uint32_t id : {0x3u, 0x5u, 0x6u, 0x11u, 0x6ddac4aau}) {
                WindowMessage message = Message(id, 0x1b, 2, 3);
                s.CallBool("another", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &message);
            }
        });
    }
}

// Commands and drags in any order. Covers the folded OnTick (0x6ebed0) too.
// Covers 0x7b98d0
DIFF_TEST(ObjectDesignDialog_OnCommand, 0x7b9918)
{
    DesignStands stands;
    const Wanted wanted(ctx, {"handle.win.SetCursor(cursor 0x19,true)", "handle.win.SetCursor(cursor 0x1a,true)",
                              "handle.win.SetCursor(null,true)", "EndModal(window,0x1)", "EndModal(window,0x0)",
                              "SetWindowEnabled(window,0xa6002,0x1)", "item.ApplyMaterialOverride(material", "item.ApplyMaterialOverride(null)",
                              "window.MoveTo(0,", ",0)"});
    static const int32_t kCommands[] = {nhood_preview::kCommandButtonClick,
                                        nhood_preview::kCommandButtonClick,
                                        0x287259f8,
                                        0x287259f8,
                                        0x287259f8,
                                        0x1000,
                                        0x2000,
                                        cTSWinProcMaterialCatalog::kCommandSelectionChanged,
                                        0x287259f7};
    static const uint32_t kChildren[] = {Dialog::kDragHandle, Dialog::kDragHandle, Dialog::kDragHandle,
                                         Dialog::kOkButton,   Dialog::kCancelButton, 5};
    for (const uint32_t seed : fuzz::Seeds(250)) {
        Both<DesignScene>(ctx, "commands, seed " + N(int32_t(seed)), [seed](DesignScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.mainWindow.area = {0, 0, 800, 600};
            if (OneIn(rng, 10)) s.Make();
            else s.MakeLoaded();
            if (!OneIn(rng, 6)) s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
            if (OneIn(rng, 6)) s.d->mAllOriginalsLeft = false;
            const bool hasManager = !OneIn(rng, 12);
            if (!hasManager) s.TakeManagerAway();
            for (int i = 0; i < 6; ++i) {
                PickSome(s, rng);
                s.cursorX = int32_t(rng() % 1000) - 100;
                s.cursorY = int32_t(rng() % 800) - 100;
                int32_t command = kCommands[rng() % std::size(kCommands)];
                if (!hasManager && (command == 0x1000 || command == 0x2000)) command = 0x287259f8;
                const bool did = s.Command(command, int32_t(kChildren[rng() % std::size(kChildren)]),
                                           OneIn(rng, 4) ? 0 : 1);
                Log("did " + N(did));
                s.Tick();
                if (OneIn(rng, 2)) {
                    s.cursorX = int32_t(rng() % 1200) - 200;
                    s.cursorY = int32_t(rng() % 1000) - 200;
                }
                // To the very edges of the main window.
                const WindowThing::Rect &at = s.window.area;
                if (OneIn(rng, 5)) s.cursorX = s.d->mDragX + (OneIn(rng, 2) ? 0 : 800 - (at.right - at.left));
                if (OneIn(rng, 5)) s.cursorY = s.d->mDragY + (OneIn(rng, 2) ? 0 : 600 - (at.bottom - at.top));
                s.Tick();
                Log(s.Running());
            }
        });
    }
}

DIFF_TEST(ObjectDesignDialog_OnButtonClick, 0x7b98d0)
{
    DesignStands stands;
    Both<DesignScene>(ctx, "clicked", [](DesignScene &s) {
        s.MakeLoaded();
        s.worn = {2, -1, 4};
        s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
        for (const uint32_t button : {uint32_t(Dialog::kOkButton), uint32_t(Dialog::kCancelButton), 0xa6004u}) {
            WindowMessage message = nhood_preview::ButtonClick(button);
            s.CallBool("no window", kOnButtonClick, static_cast<ifaces::cIGZWin *>(nullptr), &message);
            s.CallBool("click", kOnButtonClick, s.window.As<ifaces::cIGZWin>(), &message);
        }
    });
}

// Covers 0x7b9079
// Covers 0x7b8f06
// Covers 0x7b8f3c
DIFF_TEST(ObjectDesignDialog_Materials, 0x7b8e1e)
{
    DesignStands stands;
    const Wanted wanted(ctx, {"first material", "second material", "first null", "second null", "item.ApplyMaterialOverride(material"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<DesignScene>(ctx, "materials, seed " + N(int32_t(seed)), [seed](DesignScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.MakeLoaded();
            s.CallVoid("applies without an object", kApplyPickedMaterials);
            s.CallVoid("restores without an object", kRestoreMaterials);
            s.CallBool("shows", kShow, s.item.As<cITSObject>(), 250, 400, 300);
            PickSome(s, rng);
            Log("first " + Tag(s.Call<void *>(kGetFirstMaterial)));
            Log("second " + Tag(s.Call<void *>(kGetSecondMaterial)));
            s.CallVoid("applies", kApplyPickedMaterials);
            s.CallVoid("restores", kRestoreMaterials);
        });
    }
}

DIFF_TEST(ObjectDesignDialog_Create, 0x7b8f72)
{
    DesignStands stands;
    for (int kind = 0; kind < 7; ++kind) {
        Both<DesignScene>(ctx, "loaded " + N(kind), [kind](DesignScene &s) {
            s.scriptLoads = kind != 1;
            s.scriptHasSet = kind != 2;
            s.scriptHasWindow = kind != 3;
            if (kind == 4) s.window.faces.clear();
            s.hostAnswer = kind != 5;
            if (kind != 6) s.window.parent = &s.oldParent;
            s.Make();
            cIGZScriptableControlSet *controls = nullptr;
            s.CallBool("create", kCreate, &controls);
            Log("controls " + Tag(controls));
            s.CallBool("nowhere", kCreate, static_cast<cIGZScriptableControlSet **>(nullptr));
        });
    }
}

DIFF_TEST(ObjectDesignDialog_Show, 0x7b90c1)
{
    DesignStands stands;
    const Wanted wanted(ctx, {"DoModal(window) showing 1", "shows = true", "shows = false", "again while it runs = 0",
                              "price.SetCaption('for $", "name.SetCaption('the catalog's name of the object')", "twoParts.SetVisible(true)",
                              "onePart.SetVisible(true)", "catalog0.SetObject(item,'the second part's model','the second part')",
                              "catalog1.SelectMaterial(", "buttons.MoveTo("});
    for (const uint32_t seed : fuzz::Seeds(250)) {
        Both<DesignScene>(ctx, "shown, seed " + N(int32_t(seed)), [seed](DesignScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            if (OneIn(rng, 10)) s.Make();
            else s.MakeLoaded();
            if (OneIn(rng, 10)) s.TakeManagerAway();
            const bool twice = OneIn(rng, 3);
            s.whileModal = [&s, twice] {
                if (twice) s.CallVirtual("again while it runs", kShow, s.item.As<cITSObject>(), 1, 2, 3);
                Log(s.Running());
            };
            for (int i = 0; i < 2; ++i) {
                PickSome(s, rng);
                cITSObject *const object = OneIn(rng, 10) ? nullptr : s.item.As<cITSObject>();
                s.CallBool("shows", kShow, object, int32_t(rng() % 1000), int32_t(rng() % 800), int32_t(rng() % 800));
                s.Dump("after");
            }
        });
    }
}

} // namespace object_design_dialog_test
