// Differential tests for Create-a-Sim's panel of breeds and coats (src/ui/cTSUICASComponentPetBin.h), what it saves
// (src/ui/PetBinOutfits.h) and the dialog that asks for a breed's name (src/ui/cTSWinProcNameArchiveDialog.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The bins, outfits, packages, string sets and the archiver
// are fakes behind the COM director and the services; the panel's base, its tab group and the bin's helpers are the real ones.
// The dialog is not run: a stand-in for RunModal types the texts.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x603db4 (the constructor) leaves mHasPicked (+0x2c1) as the memory had it, as its base's (0x5fc01a) does; ours clears
//     it. Nothing reads it before Open (0x5fc1dc) clears it.
//   - 0x605421 (SetMode) is not run for a mode past 2: no caller passes one. It would clear the bin's key (0x605519), as for none.
#include "ui_ts_uicas_panels_b_petbin_fx.h"
#include "vt_pairs.h"

#include "ts/cTSCustomContentSupport.h"

#include <algorithm>

using namespace petbinfx;
using PetBinSubject = TestSubject<PetBin>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentPetBin+0", PetBin::kOriginalVTable, &PetBin::OwnVTable},
    {"cTSUICASComponentPetBin+248", PetBin::kOriginalHandlerVTable, &PetBin::OwnHandlerVTable},
    {"cTSUICASComponentPetBin+360", PetBin::kOriginalComponentVTable, &PetBin::OwnComponentVTable},
    {"cTSUICASComponentPetBin+364", PetBin::kOriginalFilterVTable, &PetBin::OwnFilterVTable},
    {"cTSUICASComponentPetBin+656", PetBin::kOriginalBinVTable, &PetBin::OwnBinVTable},
    {"cTSWinProcNameArchiveDialog+0", NameDialog::kOriginalVTable, &NameDialog::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) PetBin; }
void __fastcall End(PetBin *panel, void *) { panel->PetBin::~PetBin(); }

void LogPetBin(PetBin &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::map<uint32_t, std::string> items; // sorted here
    for (const auto &item : panel.mItems)
        for (const auto &ref : item.second.refs) items[item.first] += " " + NameOf(U(ref.Get()));
    for (const auto &item : items) Log("  item " + X(item.first) + item.second);
    Log("  selected " + NameOf(U(panel.mSelectedOutfit.Get())) + ", bin " + NameOf(U(panel.mBin.Get())) + ", whole " +
        N(panel.mShowsWholeSims) + ", picked " + N(panel.mHasPicked) + ", prefers " + N(panel.mPrefersCollection) + ", type " + X(panel.mBinType));
    Log("  mode " + N(panel.mMode) + " " + KeyText(panel.mBinKey) + ", stale " + N(panel.mItemsStale) + ", listing " + N(panel.mIsListing) +
        ", look " + NameOf(U(panel.mOwnLook.Get())) + " " + N(panel.mHasOwnLook) + ", ready " + N(panel.mIsReady) + ", selecting " +
        N(panel.mIsSelecting) + ", dialog " + N(panel.mNameDialog.Get() != nullptr));
    for (const auto &names : panel.mBreedNameKeys) Log("  names of " + KeyText(names.first) + ": " + KeyText(names.second));
    for (const auto &names : panel.mBreedNames) Log("  names of thumbnail " + X(names.first) + ": " + NameOf(U(names.second.Get())));
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<PetBin>()
{
    static const PanelClass facts{0x603db4,
                                  0x603e8c,
                                  {{0, PetBin::kOriginalVTable, &PetBin::OwnVTable, 189},
                                   {0xf8, PetBin::kOriginalHandlerVTable, &PetBin::OwnHandlerVTable, 5},
                                   {0x168, PetBin::kOriginalComponentVTable, &PetBin::OwnComponentVTable, 22},
                                   {0x16c, PetBin::kOriginalFilterVTable, &PetBin::OwnFilterVTable, 4},
                                   {0x290, PetBin::kOriginalBinVTable, &PetBin::OwnBinVTable, 6}}};
    gOwnBodies.insert({{0x603db4, &Make}, {0x603e8c, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentPetBin_Create, 0x604718)
{
    CheckFactory<PetBin>(ctx, 0x604718, &LogPetBin, [](PetBin &panel) { panel.mHasPicked = false; });
}
DIFF_TEST(cTSUICASComponentPetBin_Lifetime, 0x603db4)
{
    // The deleting destructor is 0x603f2f.
    CheckLifetime<PetBin>(ctx, PetBin::kIid, {0u, 0xf8u, kFace, 0x16cu, 0x290u});
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Random {
    using Random::Random;
    bool reselects = false;

    void SetUp(PetBinWorld &bin)
    {
        difftest::NotCounted quiet;
        const uint32_t count = Below(6);
        for (uint32_t i = 0; i < count; ++i)
            bin.AddItem(MakeKey(kOutfitClass, 0x100 + Below(4), Below(40), Below(3)), Coin() ? 0 : 0x8000u >> Below(16), 0x500 + Below(3));
        for (const auto &fragment : bin.fragments)
            if (Coin()) bin.names[KeyText(custom_content::BreedNamesKey(fragment->key.group))] = "breed " + N(static_cast<int32_t>(Below(9)));
        PanelWorld &world = bin.world;
        world.partKind = Below(6), world.partSubKind = Below(2), world.ageIndex = 1 + Below(3);
        world.collectionCount = Below(3);
        world.selectedCollection = Coin() ? &bin.collectionBin : nullptr;
        world.showsHidden = Below(4) == 0;
        world.haveSegment = Below(8) != 0;
        bin.ofCoats = Coin();
        bin.binIsStored = Below(3) != 0;
        bin.binIsMade = Below(6) != 0;
        bin.packageOpens = Below(8) != 0;
        bin.failureLeavesPackage = Coin();
        bin.saves = Below(8) != 0;
        bin.namesAreStored = Coin();
        bin.rewardIsMapped = Coin();
        bin.thumbnailParts = Below(5) ? uint32_t{PetThumbnail::kAll} : Below(2);
        bin.pet.species = Below(12) ? 2u : 3u;
        if (Below(5) == 0) world.cells.Set(0x10faf90, nullptr);
        auto &children = world.root.children;
        if (Below(8) == 0) children.erase(children.begin() + 1 + Below(static_cast<uint32_t>(children.size()) - 1));
    }
    void Init(PetBinSubject &panel, PetBinWorld &bin)
    {
        PlacePanel(panel, bin.world);
        bin.grid.On<104, 0>([&panel, &bin](const uint32_t *) {
            Log("grid.ClearAllCells, stale " + N(panel->mItemsStale) + ", listing " + N(panel->mIsListing));
            bin.grid.window.children.clear();
            return true;
        });
        // The panels that are told may select another outfit.
        reselects = Coin();
        const auto state = [&panel] {
            return ", selecting " + N(panel->mIsSelecting) + ", picked " + N(panel->mHasPicked) + ", selected " + NameOf(U(panel->mSelectedOutfit.Get()));
        };
        bin.world.editor.On<3, 2>([state](const uint32_t *a) { return Log("editor.Refresh(" + B(a[0]) + "," + B(a[1]) + ")" + state()), 0u; });
        bin.world.editor.On<14, 2>([state](const uint32_t *a) {
            return Log("editor.QueueEvent(" + X(a[0]) + "," + X(a[1]) + ")" + state()), true;
        });
        bin.world.winMgr.On<38, 1>([&bin](const uint32_t *a) {
            return Log("winMgr.SetFocus(" + WindowName(a[0]) + "), references " + N(static_cast<int32_t>(bin.world.winMgr.refs))), 0u;
        });
        bin.world.editor.On<18, 1>([this, state, &panel, &bin](const uint32_t *a) {
            Log("editor.NotifyComponentChange(" + X(a[0]) + ")" + state());
            if (reselects && panel->mIsSelecting) panel->mSelectedOutfit.Assign(bin.pet.As<nTSCASCore::cITSSimOutfitData>());
            return 0u;
        });
        CallSlot<void>(&panel->mProperties, 1, "kCASBinGridNumPerPage", "3");
        CallSlot<void>(&panel->mProperties, 1, "kCASBinGridNumColumns", "2");
        CallSlot<void>(&panel->mProperties, 1, "kCASBinThumbnailScriptId", "0xabc123");
        if (Coin()) panel->mCatalog.Assign(bin.world.catalog.As<cITSWinProcCollectionsCatalog>());
        panel->mShowsWholeSims = true;
        Log("init " + N(panel.CallFace<bool>(kFace, 3, &bin.world.editor)));
        LogPetBin(*panel.get());
    }
    void EditName(PetBinSubject &panel, PetBinWorld &bin)
    {
        if (bin.thumbnails.empty() || Below(8) == 0) {
            Send(panel, 0x9b1552d5, 1, Coin() ? 0xdu : 0x41u); // a key
            Send(panel, 0x9b1552d9, 0);
            return;
        }
        const uint32_t recent = Below(std::min<uint32_t>(4, static_cast<uint32_t>(bin.thumbnails.size())));
        PetThumbnail &thumbnail = *bin.thumbnails[bin.thumbnails.size() - 1 - recent];
        Win &window = thumbnail.edit.window;
        const uint32_t id = window.id;
        Obj *const parent = window.parent;
        {
            difftest::NotCounted quiet;
            if (Coin()) thumbnail.edit.text = "a name " + N(static_cast<int32_t>(Below(3)));
        }
        if (Below(8) == 0) window.id = 0x99;
        if (Below(8) == 0) window.parent = nullptr;
        WindowMessage message = Message(0x9b1552d9, U(&thumbnail.edit));
        Log("name typed: " + N(panel.Call<bool>(3, &message)));
        window.id = id;
        window.parent = parent;
    }
    void Export(PetBinSubject &panel, PetBinWorld &bin)
    {
        bin.dialogAccepts = Below(4) != 0;
        bin.archiveResult = Below(3) ? 0 : 5;
        if (Coin() && !bin.outfits.empty())
            Log("select " + N(panel.CallFace<bool>(kFace, 14, &bin.outfits[Below(static_cast<uint32_t>(bin.outfits.size()))]->key)));
        Press(panel, PetBin::kExportButton);
    }
    void Save(PetBinSubject &panel, PetBinWorld &bin)
    {
        bin.petOutfit = Below(12) ? &bin.pet : nullptr;
        Press(panel, OneOf({PetBin::kSaveBreedButton, PetBin::kSaveCoatButton, PetBin::kSaveRewardButton}));
        bin.petOutfit = &bin.pet;
    }
    void Delete(PetBinSubject &panel, PetBinWorld &bin)
    {
        bin.world.dialogAnswer = Below(4) ? 0x1234u : 0x53018149u; // the last: no
        Press(panel, Coin() ? PetBin::kDeleteBreedButton : PetBin::kDeleteCoatButton);
    }
    void Ask(PetBinSubject &panel, PetBinWorld &bin)
    {
        bin.world.selectedCollection = Coin() ? &bin.collectionBin : nullptr;
        Log("collections " + X(panel.Call<uint32_t>(173)) + ", tab " + N(panel.Call<bool>(174)) + ", itself +" +
            X(U(panel.Call<void *>(188)) - U(panel.get())));
        panel.Call<void>(178, 5u);
    }
    void Step(PetBinSubject &panel, PetBinWorld &bin)
    {
        const uint32_t action = Below(26);
        if (action < 6) {
            Press(panel, PetBin::kFirstItemId + Below(6));
        } else if (action < 8) {
            EditName(panel, bin);
        } else if (action < 10) {
            Export(panel, bin);
        } else if (action < 13) {
            Save(panel, bin);
        } else if (action < 15) {
            Delete(panel, bin);
        } else if (action == 15) {
            Ask(panel, bin);
        } else if (action == 16) {
            Press(panel, OneOf({PetBin::kAllBreedsButton, PetBin::kUploadBreedButton, PetBin::kNextPageButton,
                PetBin::kPreviousPageButton}));
        } else if (action == 17) {
            Press(panel, Coin() ? PetBin::kAcceptButton : PetBin::kCancelButton);
        } else if (action < 20) {
            Open(panel, bin);
        } else if (action == 20) {
            const uint32_t event = OneOf({1u, 0x801u, 0x800u, 2u, 0x10u, 0u});
            Log("notify " + X(event));
            panel.CallFace<void>(kFace, 8, event);
        } else if (action == 21 && Below(3) == 0) {
            panel.Call<void>(187, Below(3));
        } else if (action == 22 && Below(3) == 0) {
            Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else if (action == 23) {
            panel.Call<void>(183, Coin() ? &bin.pet : nullptr);
            const uint32_t flags = std::exchange(panel->mFlags, Coin() ? panel->mFlags & ~0x4000u : panel->mFlags);
            if (Coin()) Send(panel, 0x9b1552d5, 1, 0xdu); // the key that ends a name
            else Send(panel, Coin() ? uint32_t{WindowMessage::kCommand} : 0x99u, 0x1234, 0x5678);
            panel->mFlags = flags;
        } else {
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        }
        LogPetBin(*panel.get());
    }
    void Open(PetBinSubject &panel, PetBinWorld &bin)
    {
        bin.outfitsAreMade = panel->mMode != PetBin::kCoats || Below(4) != 0;
        panel->mIsActive = panel->mIsActive && Coin();
        Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        bin.outfitsAreMade = true;
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentPetBin_InUse, 0x603f51)
{
    // Every method but the constructor: Init (0x604f54), Open, Close (0x604567), Update (0x605158), DoMessage (0x60457d), the
    // slots 0x6047a8, 0x6041eb, 0x6052d0, 0x604efe, 0x604234, 0x6051f2, 0x6049a5, 0x60492d, 0x6050fb, 0x605421, 0x6041de, the
    // buttons' handlers (0x6049d9, 0x604819, 0x604d14, 0x6047ae, 0x604ebc) with 0x604204 and 0x604761, and what they run:
    // saving (0xb5f160, 0xb5fb10, 0xb5fb40, 0xb5fb70, 0xb5e0e0) and the dialog's constructor and destructor.
    Occurrences seen{{"editor.CopyLookFrom(item", "editor.CopyLookFrom(made outfit,0x9000)", ",0xb800)", "made outfit.CopyFrom(pet,0x9200)",
                      "RecordUndoStep(0x801)", "mode 1 ", "mode 2 ", "mode 0 ", "type 0x2000", "type 0x4000", "names of 0x",
                      "names of thumbnail 0x", "SetText(no name", "SetText(breed ", "names.SetString(a name", "names.SetString(,",
                      "winMgr.SetFocus(", "RunModal(0x100)", "archiver.Archive(item", "text 0x10,text 0xc", "saved 'a breed", "archive.SetString(0xd1a37c94",
                      "casSystem.Delete(", "text 0x1c,text 0x1e", "text 0x1d,text 0x1f", "add item", "made outfit.SetValidParts(0x3800)",
                      "made outfit.SetValidParts(0x1000)", "made outfit,packageSegment", "made outfit,null", "SetBinKey(0xd1/",
                      "binCatalog.AddFragment(", "binCatalog.AddBin(", "packageSegment.Flush", "stale 1", "stale 0", "catalog.Deselect(false)",
                      "collections 0x10000, tab 1", "itself +0x290", "FilterFragments(storedBin", "bin made bin", "bin null", "dialog 1"}};
    for (uint32_t seed : fuzz::Seeds(400)) {
        const PetBinStands stands;
        ComparePanel<PetBin, PetBinWorld>(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](PetBinSubject &panel, PetBinWorld &bin) {
            Session session(seed);
            session.SetUp(bin);
            session.Init(panel, bin);
            session.Open(panel, bin);
            LogPetBin(*panel.get());
            for (int i = 0; i < 25; ++i) session.Step(panel, bin);
        });
        seen.Read();
        if (ctx.failures.size() >= 5) return; // enough to go by
    }
    seen.Require(ctx);
}

// ---- a breed saved by the dialog that registers a pet ----------------------------------------------------------------

DIFF_TEST(PetBinOutfits_SavePetBreed, 0xb5fb10)
{
    // All of the look and only what was edited, with a name and without, as a reward and not, with a bin at hand and none; a
    // human, no pet, and each step that can fail.
    using SaveFn = bool(__cdecl *)(nTSCASCore::cITSSimOutfitData *, bool, const Key *, cRZAutoRefCount<nTSCASCore::cITSBinInfo> *,
                                   const char *, uint32_t, bool, Key *);
    Occurrences seen{{"names.SetString(Rex,1,-1)", "names.SetString(,1,-1)", "made outfit.CopyAllFrom(pet)", "saved 1", "saved 0",
                      "made outfit.SetPsdNames(", "binCatalog.AddFragment(", "rewards.GetMappedKey(", "bin made bin", "bin collectionBin"}};
    for (uint32_t seed : fuzz::Seeds(300)) {
        const PetBinStands stands;
        ComparePanel<PetBin, PetBinWorld>(ctx, "save " + N(static_cast<int32_t>(seed)), "saved ", [&](PetBinSubject &panel, PetBinWorld &bin) {
            Session session(seed);
            session.SetUp(bin);
            if (session.Below(10) == 0) bin.pet.species = 1; // a human
            if (session.Below(6) == 0) bin.packageGroup = 0; // the name goes by the outfit's group then
            const SaveFn save = panel.route == Route::kOriginal
                                    ? ctx.Original<SaveFn>(0xb5fb10)
                                    : reinterpret_cast<SaveFn>(hookedtable::HookAt(0xb5fb10)->replacement);
            cRZAutoRefCount<nTSCASCore::cITSBinInfo> info;
            if (session.Coin()) info.Assign(bin.collectionBin.As<nTSCASCore::cITSBinInfo>());
            Key saved = MakeKey(1, 2, 3, 4);
            const Key binKey = MakeKey(kBinClass, 0x71, 0x72, 0);
            Obj *const pet = session.Below(16) ? &bin.pet : nullptr;
            const char *const name = session.Coin() ? "Rex" : nullptr;
            const bool asEdited = session.Coin(), asReward = session.Coin(), wantsKey = session.Below(4) != 0;
            Log("saved " + N(save(pet ? pet->As<nTSCASCore::cITSSimOutfitData>() : nullptr, asEdited, &binKey, &info, name, session.Below(2),
                                  asReward, wantsKey ? &saved : nullptr)));
            Log("key " + KeyText(saved) + ", bin " + NameOf(U(info.Get())));
        });
        seen.Read();
        if (ctx.failures.size() >= 5) return; // enough to go by
    }
    seen.Require(ctx);
}

DIFF_TEST(PetBinOutfits_SaveBreedName, 0xb5fb70)
{
    // No outfit, which no caller passes; the package's group and none, a set that is there and a new one.
    using SaveFn = bool(__cdecl *)(nTSCASCore::cITSSimOutfitData *, const cRZString *, uint32_t);
    Occurrences seen{{"named 0", "named 1", "names.SetString(Rex,1,-1)", "names.SetKey("}};
    for (int32_t which = 0; which < 24; ++which) {
        const PetBinStands stands;
        ComparePanel<PetBin, PetBinWorld>(ctx, "name " + N(which), "named ", [&](PetBinSubject &panel, PetBinWorld &bin) {
            const cRZString name("Rex");
            const uint32_t group = which & 1 ? bin.packageGroup : 0;
            bin.namesAreStored = (which & 2) != 0;
            bin.pet.key.group = 0x90u + static_cast<uint32_t>(which / 8);
            auto *const outfit = which & 4 ? bin.pet.As<nTSCASCore::cITSSimOutfitData>() : nullptr;
            const bool named = panel.route == Route::kOriginal ? ctx.Original<SaveFn>(0xb5fb70)(outfit, &name, group)
                                                               : pet_bin::SaveBreedName(outfit, name, group);
            Log("named " + N(named));
        });
        seen.Read();
    }
    seen.Require(ctx);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcNameArchiveDialog_Alone, 0x75de59)
{
    // The destructors 0x75dea7 and 0x75df17, 0x75e06f, 0x75e10c, 0x75df91, 0x75df97, 0x75e010, 0x75e000, 0x75dfdf, 0x75dfad,
    // 0x75df5e and 0x75df36, with and without each of the window's children. LoadWindow (0x7baac4) is the base's and is run by
    // the panel's test.
    const PetBinStands stands;
    std::unique_ptr<PetBinWorld> bin; // outlives the count of references
    for (int32_t missing = 0; missing < 7; ++missing)
        ComparePart<NameDialog, bool>(ctx, "dialog " + N(missing), 0x75de59, 0x75dea7, [&](NameDialog &dialog, PanelWorld &world, auto make) {
            {
                difftest::NotCounted quiet;
                bin.reset();
                bin = std::make_unique<PetBinWorld>(world);
                auto &children = bin->dialogWindow.children;
                if (missing < 5) children.erase(children.begin() + missing);
                if (missing == 5) children.clear();
            }
            uint32_t table;
            std::memcpy(&table, &dialog, sizeof table);
            const bool isOriginals = table == U(GameAddress<void>(NameDialog::kOriginalVTable));
            const auto setKind = [&](NameDialog::Kind kind, bool clear) {
                if (isOriginals) ctx.Original<void(__thiscall *)(void *, uint32_t, bool)>(0x75dfdf)(&dialog, kind, clear);
                else dialog.SetKind(kind, clear);
            };
            const auto logTexts = [&] {
                for (bool isName : {true, false}) {
                    cRZString text("before");
                    const bool found = isOriginals ? ctx.Original<bool(__thiscall *)(void *, cIGZString *)>(isName ? 0x75df5e : 0x75df36)(&dialog, &text)
                                       : isName    ? dialog.GetName(&text)
                                                   : dialog.GetDescription(&text);
                    Log("text " + N(found) + " '" + text.ToChar() + "'");
                }
            };
            Log("kind " + N(dialog.mKind) + ", window " + N(dialog.mWindow.mObject != nullptr) + ", script " + X(CallSlot<uint32_t>(&dialog, 25)));
            LogDeletes(dialog, 5, make);
            dialog.mRefCount = 100;
            setKind(NameDialog::kUpload, true); // without a window
            logTexts();
            Log("no window " + N(CallSlot<bool>(&dialog, 6, nullptr, nullptr)));
            Log("window " + N(CallSlot<bool>(&dialog, 6, static_cast<Win *>(&bin->dialogWindow), nullptr)));
            for (NameDialog::Kind kind : {NameDialog::kBreed, NameDialog::kUpload, static_cast<NameDialog::Kind>(2)})
                for (bool accepts : {true, false}) {
                    bin->dialogAccepts = accepts;
                    setKind(kind, accepts);
                    Log("run " + N(CallSlot<bool>(&dialog, 31)));
                    logTexts();
                    CallSlot<void>(&dialog, 30);
                    Log("accept " + N(CallSlot<bool>(&dialog, 27)));
                }
            if (missing % 2 == 0) Log("let go " + N(CallSlot<bool>(&dialog, 7, nullptr, nullptr)));
            logTexts();
        }, false);
}
