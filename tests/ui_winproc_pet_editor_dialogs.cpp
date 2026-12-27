// Differential tests for the dialogs that make a pet, dress one and choose a breed (src/ui/cTSWinProcMakePetDialog.h,
// cTSWinProcPetVanityDialog.h, cTSWinProcChooseBreedDialog.h, lane 261226zi) and for what their base has for them:
// cTSWinProcSimEditorDialog::OpenPanel, GetOpenPanelId and GetPanel, and CASComponentList::SelectWindow and Find. The world
// is tests/ui_winproc_pet_editor_dialogs_fx.h.
//
// The compiler's adjustor thunks are entered through every face's QueryInterface and deleting destructor in the _Life tests:
//  - cTSWinProcMakePetDialog: 0x6fbbc4, 0x6fc061, 0x6fc069, 0x6fc074, 0x6fc07f
//  - cTSWinProcPetVanityDialog: 0x6fc47b, 0x6fc5df, 0x6fc5e7, 0x6fc5f2, 0x6fc5fd
//  - cTSWinProcChooseBreedDialog: 0x6fc82e, 0x6fca58, 0x6fca60, 0x6fca6b, 0x6fca76
//
// Narrowings:
//  - 0x6fc773 (cTSWinProcChooseBreedDialog's constructor) leaves the three pets' ids as the block had them; ours clears them.
//    The dialog is only used after Bind (0x6fca81), which sets them, so the fixture does the same and nothing reads them
//    before. The destructor's own clearing of them (0x6fc7bc) can't be seen: the block is let go.
//  - 0x6fca81 (Bind) throws 0x7c or 0x14 for a frame without the locals (0x6fcb25) or without such a pet (0x6fcb12). The
//    harness can't catch the game's exceptions, so ours alone throws, against those literals.
//  - 0x6fc1d5 (CheckName) shows its message through the toolbar without asking whether there is one (0x6fc2b6); ours shows
//    none then. The tests always have a toolbar.
// Preconditions (the original reads through these unchecked):
//  - 0x6fc9dc (cTSWinProcChooseBreedDialog's OnCommandA) runs with a target (0x6fca01), as Bind needs one.
//  - 0x7c3c99, 0x7c3e56: a list holds no null panel (0x7c3cb0, 0x7c3e6a); CASComponentList::Add takes none.

#include "ui_winproc_pet_editor_dialogs_fx.h"

#include "fuzz_helpers.h"
#include "gz/cIGZWinProc.h"
#include "ui/cTSWinProcChooseBreedDialog.h"
#include "ui/cTSWinProcMakePetDialog.h"
#include "ui/cTSWinProcPetVanityDialog.h"

namespace simedit {
namespace {

using MakePet = cTSWinProcMakePetDialog;
using PetVanity = cTSWinProcPetVanityDialog;
using ChooseBreed = cTSWinProcChooseBreedDialog;

#define PET_TABLES(cls)                                                                                                    \
    const void *cls##Primary() { return &ts2_##cls##_vftable; }                                                            \
    const void *cls##Editor() { return &ts2_##cls##_editor_vftable; }                                                      \
    const void *cls##Dialog() { return &ts2_##cls##_dialog_vftable; }                                                      \
    const void *cls##ObjectDialog() { return &ts2_##cls##_objectdialog_vftable; }                                          \
    const void *cls##Face() { return &ts2_##cls##_face_vftable; }                                                          \
    const vtpair::Entry k##cls##Pairs[] = {                                                                                \
        {#cls, cls::kOriginalVTable, &cls##Primary},                                                                       \
        {#cls " (editor)", cls::kOriginalEditorVTable, &cls##Editor},                                                      \
        {#cls " (dialog)", cls::kOriginalDialogVTable, &cls##Dialog},                                                      \
        {#cls " (object dialog)", cls::kOriginalObjectDialogVTable, &cls##ObjectDialog},                                   \
        {#cls " (face)", cls::kOriginalFaceVTable, &cls##Face},                                                            \
    }
PET_TABLES(cTSWinProcMakePetDialog);
PET_TABLES(cTSWinProcPetVanityDialog);
PET_TABLES(cTSWinProcChooseBreedDialog);
#undef PET_TABLES
REGISTER_VT_PAIRS(kcTSWinProcMakePetDialogPairs);
REGISTER_VT_PAIRS(kcTSWinProcPetVanityDialogPairs);
REGISTER_VT_PAIRS(kcTSWinProcChooseBreedDialogPairs);

template <class D> DialogClass ClassOf(uint32_t factory)
{
    return {factory,
            Code(&D::Create),
            D::kSize,
            {{kPrimary, D::kOriginalVTable},
             {kEditor, D::kOriginalEditorVTable},
             {kDialog, D::kOriginalDialogVTable},
             {kObjectDialog, D::kOriginalObjectDialogVTable},
             {kOwnFace, D::kOriginalFaceVTable}}};
}
const DialogClass kMakePet = ClassOf<MakePet>(0x6fbc1f);
const DialogClass kPetVanity = ClassOf<PetVanity>(0x6fc4a8);
const DialogClass kChooseBreed = ClassOf<ChooseBreed>(0x6fc863);

constexpr uint32_t kFirstButton = pet_editor::kFirstPanelButton;
constexpr uint32_t kAcceptButton = cTSWinProcBaseDialog::kCommandShown, kCancelButton = cTSWinProcBaseDialog::kCommandHidden;

// ---- what the three have alike ----

// A new dialog, its interfaces on every face, its script and its panels' ids, and its end by each of the ways.
void CheckLife(difftest::Context &ctx, const DialogClass &which, uint32_t ownIid)
{
    PetStands stands;
    EachSide(ctx, "new", [&](PetScene &s) {
        s.Make(which);
        s.Dump("new");
        Log("script " + Hex(s.Virtual<uint32_t>(kDialog, 25)) + " panels " + Hex(s.Virtual<uint32_t>(kPrimary, 6)) + " to " +
            Hex(s.Virtual<uint32_t>(kPrimary, 7)));
    });
    for (const uint32_t riid : {ownIid, ownIid + 1, 1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSUISimEditor::kIid, 0u}) {
        EachSide(ctx, "asked for " + Hex(riid), [&](PetScene &s) {
            s.Make(which);
            s.Virtual<uint32_t>(kPrimary, 1); // held, so that a Release does not delete it
            for (const DialogClass::Face &face : which.faces) {
                void *out = &s;
                const bool has = s.Virtual<bool>(face.offset, 0, riid, &out);
                Log("face " + Hex(face.offset) + " " + N(has) +
                    (has ? " +" + Hex(uint32_t(static_cast<uint8_t *>(out) - s.object)) : out == &s ? " untouched" : " cleared"));
                Log("null " + N(s.Virtual<bool>(face.offset, 0, riid, static_cast<void **>(nullptr))));
                Log("one more " + N(s.Virtual<uint32_t>(face.offset, 1)));
                Log("one less " + N(s.Virtual<uint32_t>(face.offset, 2)));
            }
            s.Dump("asked");
        });
    }
    for (const bool byDialog : {false, true}) { // through the first face and the dialog's
        for (const uint32_t flags : {0u, 2u, 0x100u, 1u, 0x101u}) {
            EachSide(ctx, "deleted " + Hex(flags) + N(byDialog), [&](PetScene &s) {
                s.Make(which);
                s.Attach();
                void *const answer = byDialog ? s.Virtual<void *>(kDialog, 5, flags) : s.Virtual<void *>(kPrimary, 3, flags);
                Log(answer == s.object ? "answers the object" : "answers something else");
                if (!(flags & 1)) s.Counted([&] { ::operator delete(s.object); });
                s.object = nullptr;
            });
        }
    }
    EachSide(ctx, "without a window", [&](PetScene &s) {
        s.Make(which);
        Log("comes " + N(s.Attach(false)));
        s.Dump("came");
    });
    EachSide(ctx, "released", [&](PetScene &s) {
        s.Make(which);
        for (int i = 0; i < 2; ++i) s.Virtual<uint32_t>(kOwnFace, 1);
        Log("one less " + N(s.Virtual<uint32_t>(kOwnFace, 2)));
        Log("the last " + N(s.Virtual<uint32_t>(kOwnFace, 2)));
        s.object = nullptr;
    });
}

} // namespace

DIFF_TEST(MakePetDialog_Life, 0x6fbc1f) // with 0x6fbac3, 0x6fbb26, 0x6fbbcf, 0x6fc021, 0x6fbc68, 0x6fbc6e, 0x6fbc74
{
    CheckLife(ctx, kMakePet, cITSWinProcMakePetDialog::kIid);
}
DIFF_TEST(PetVanityDialog_Life, 0x6fc4a8) // with 0x6fc402, 0x6fc44b, 0x6fc486, 0x6fc59f, 0x6fc4f1, 0x6fc4f7, 0x6fc4fd
{
    CheckLife(ctx, kPetVanity, cITSWinProcPetVanityDialog::kIid);
}
DIFF_TEST(ChooseBreedDialog_Life, 0x6fc863) // with 0x6fc773, 0x6fc7bc, 0x6fc839, 0x6fca18, 0x6fc8ac
{
    CheckLife(ctx, kChooseBreed, cITSWinProcChooseBreedDialog::kIid);
}

// ---- making a pet ----

DIFF_TEST(MakePetDialog_Window, 0x6fc308) // with 0x6fc3e2, 0x6fbc7a, 0x6fc1cd and 0x7c7166
{
    PetStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        EachSide(ctx, "variant " + N(variant), [&](PetScene &s) {
            s.Make(kMakePet);
            if (variant == 1) s.arguments[0] = 0; // a new pet, not a copy
            if (variant == 2) s.hasNameWindow = false;
            if (variant == 3) s.hasNameClass = false;
            if (variant == 4) s.takesProcedure = false;
            if (variant == 5) s.absentPanels = 1; // no breeds
            if (variant == 6) s.absentPanels = 0x3f;
            s.locals = {0, 0, 0, 0, 0, 0};
            s.Bind();
            for (int i = 0; i < 2; ++i) { // the second time there is a name's procedure already
                Log("comes " + N(s.Attach()));
                s.Dump("came");
            }
            Log("loads " + N(s.Virtual<bool>(kPrimary, 8)));
            Log("goes " + N(s.Detach()));
            s.Dump("gone");
        });
    }
}

DIFF_TEST(MakePetDialog_Buttons, 0x6fbcda) // with 0x6fbe8c, 0x6fbdba, 0x6fbe23, 0x6fbcad, 0x6fc0bd and 0x7c732c
{
    PetStands stands;
    constexpr uint32_t kButtons[] = {MakePet::kFemaleButton,   MakePet::kMaleButton,     MakePet::kAdultButton,
                                     MakePet::kElderButton,    MakePet::kSmallDogButton, MakePet::kLargeDogButton,
                                     MakePet::kCatButton,      kFirstButton,             kFirstButton + 1,
                                     kFirstButton + 2,         kFirstButton + 3,         kFirstButton + 4,
                                     kFirstButton + 5,         kFirstButton - 1,         kFirstButton + 6,
                                     MakePet::kMaleButton + 1, MakePet::kCatButton + 1,  0u};
    uint64_t species = 0, ages = 0, genders = 0, opened = 0, again = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        EachSide(ctx, "seed " + N(int32_t(seed)), [&](PetScene &s) {
            std::mt19937 rng(seed);
            s.Make(kMakePet);
            s.arguments[0] = rng() % 3 ? 0 : 0x11;
            s.absentPanels = rng() % 4 ? 0 : rng() & 0x3f;
            s.locals = {0, 0, 0, 0, 0, 0};
            s.Bind();
            s.Attach();
            for (int step = 0; step < 10; ++step) {
                const uint32_t id = kButtons[rng() % std::size(kButtons)];
                const auto state = [&] {
                    return std::array<uint32_t, 3>{s.Species(), s.Virtual<uint32_t>(kEditor, 24), s.Virtual<uint32_t>(kEditor, 26)};
                };
                const auto before = state();
                const PanelThing *const open = s.OpenPanel();
                Log("button " + Hex(id) + " " + N(s.Command(id)));
                const auto after = state();
                species += after[0] != before[0], ages += after[1] != before[1], genders += after[2] != before[2];
                opened += s.OpenPanel() != open, again += after == before && s.OpenPanel() == open;
                Log("is " + Hex(after[0]) + "," + Hex(after[1]) + "," + Hex(after[2]));
            }
            s.Dump("pressed");
            s.Detach();
        });
    }
    fuzz::RequireOccurred(ctx, "another species", species, 20);
    fuzz::RequireOccurred(ctx, "another age", ages, 20);
    fuzz::RequireOccurred(ctx, "another gender", genders, 20);
    fuzz::RequireOccurred(ctx, "another panel", opened, 20);
    fuzz::RequireOccurred(ctx, "the same again", again, 20);
}

DIFF_TEST(MakePetDialog_Accept, 0x6fbf3e) // with 0x6fc1d5 and 0x6fc0b8
{
    PetStands stands;
    struct Name {
        const char *text;
        bool has;
    };
    for (const Name name : {Name{"Rex", true}, Name{"  Rex \t", true}, Name{"", true}, Name{" \t ", true}, Name{"hint", false},
                            Name{"a/b", true}, Name{"a:b ", true}, Name{"R. x", true}}) {
        for (int variant = 0; variant < 5; ++variant) {
            EachSide(ctx, std::string("name '") + name.text + "' variant " + N(variant), [&](PetScene &s) {
                s.Make(kMakePet);
                s.arguments[0] = 0;
                s.locals = {0, 0, 0, 0, 0, 0};
                s.Bind();
                if (variant == 1) s.hasNameClass = false; // no procedure
                s.Attach();
                s.name.text = name.text;
                s.name.hasText = name.has;
                if (variant == 2) s.Virtual<void>(kObjectDialog, 5, static_cast<void *>(nullptr)); // no target
                if (variant == 3) s.Virtual<void>(kEditor, 88);                                    // the pet is gone already
                if (variant == 4) s.created.id = 0xfffe;                                           // read as unsigned
                Log("accepted " + N(variant & 1 ? s.Command(kAcceptButton) : s.Virtual<bool>(kDialog, 27)));
                s.Dump("accepted");
                s.Detach();
            });
        }
    }
}

DIFF_TEST(MakePetDialog_Cancel, 0x6fbd70)
{
    PetStands stands;
    for (const bool hasPet : {true, false}) {
        EachSide(ctx, "pet " + N(hasPet), [&](PetScene &s) {
            s.Make(kMakePet);
            s.locals = {0, 0, 0, 0, 0, 0};
            s.Bind();
            if (hasPet) s.Attach();
            Log("cancelled " + N(s.Command(kCancelButton)));
            s.Dump("cancelled");
        });
    }
}

// ---- dressing a pet ----

DIFF_TEST(PetVanityDialog_Window, 0x6fc739) // with 0x6fc608, 0x7c734f and 0x7c3e56
{
    PetStands stands;
    uint64_t offered = 0;
    for (int variant = 0; variant < 8; ++variant) {
        for (const uint32_t familyId : {0x29u, 0x8001u}) { // the second is negative
            EachSide(ctx, "variant " + N(variant) + " family " + Hex(familyId), [&](PetScene &s) {
                s.Make(kPetVanity);
                s.neighbor.attributes[clothing::kPersonDataFamily] = familyId;
                s.panels[2].hasOverlays = variant != 1;
                if (variant == 2) s.absentPanels = 4; // no overlay panel
                if (variant == 3) s.arguments[0] = 0;
                if (variant == 4) s.arguments[0] = 0x33; // no such neighbour
                if (variant == 5) s.hasFamily = false;
                if (variant == 6) s.absentPanels = 0x3f;
                if (variant == 7) s.absentPanels = 2; // no head panel
                s.Bind();
                Log("comes " + N(s.Attach()));
                offered += variant == 0;
                s.Dump("came");
                Log("goes " + N(s.Detach()));
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a family's overlays", offered);
}

DIFF_TEST(PetVanityDialog_Buttons, 0x6fc527) // with 0x6fc503, 0x6fc700 and 0x6fc555
{
    PetStands stands;
    for (const uint32_t absent : {0u, 8u}) {
        EachSide(ctx, "without " + Hex(absent), [&](PetScene &s) {
            s.Make(kPetVanity);
            s.absentPanels = absent;
            s.Bind();
            s.Attach();
            for (const uint32_t button : {1u, 1u, 2u, 3u, 3u, 0u, 4u, 5u, 2u}) {
                Log("button " + N(int32_t(button)) + " " + N(s.Command(kFirstButton + button)));
                s.Dump("pressed");
            }
            s.Detach();
        });
    }
    for (const uint32_t button : {kAcceptButton, kCancelButton}) {
        for (const bool saves : {true, false}) {
            EachSide(ctx, "ends " + Hex(button) + N(saves), [&](PetScene &s) {
                s.Make(kPetVanity);
                s.stored.species = 2;
                s.storesOutfit = saves;
                s.Bind();
                s.Attach();
                Log("ends " + N(s.Command(button)));
                s.Dump("ended");
                s.Detach();
            });
        }
    }
}

// ---- choosing a breed ----

DIFF_TEST(ChooseBreedDialog_Bind, 0x6fca81)
{
    PetStands stands;
    for (const uint32_t first : {0u, 2u, 5u}) {
        for (const uint32_t shown : {0u, 1u, 2u}) {
            EachSide(ctx, "from local " + N(int32_t(first)) + " shows " + N(int32_t(shown)), [&](PetScene &s) {
                s.Make(kChooseBreed);
                s.locals.assign(first, 0x5a);
                for (const uint32_t local : {0x11u, 0xffffu, 0x22u, shown}) s.locals.push_back(local);
                while (s.locals.size() + first < 6) s.locals.push_back(0); // exactly as many as it asks for
                s.Bind(first);
                Log("pets " + N(s.At<int32_t>(0x364)) + "," + N(s.At<int32_t>(0x368)) + "," + N(s.At<int32_t>(0x36c)));
                s.Dump("bound");
            });
        }
    }

    // Ours alone: what is thrown.
    const auto thrown = [&](size_t count, uint32_t first, uint32_t shown) {
        PetScene s(ctx, 1, true);
        s.Make(kChooseBreed);
        s.locals.assign(count, 0);
        if (first + 3 < count) s.locals[first + 3] = shown;
        int code = 0;
        try {
            s.Bind(first);
        } catch (int value) {
            code = value;
        }
        s.Finish();
        gLog.clear();
        ++ctx.cases;
        return code;
    };
    const auto expect = [&](const char *what, int code, int expected) {
        if (code != expected) ctx.Fail("%s: %#x thrown, not %#x", what, code, expected);
    };
    expect("five locals", thrown(5, 0, 0), 0x7c);
    expect("three locals from the third", thrown(3, 2, 0), 0x7c);
    expect("six locals", thrown(6, 0, 0), 0);
    expect("four locals from the third: past the count (ORIGINAL-BUG), what is read is no pet", thrown(4, 2, 0), 0x14);
    expect("the pet after the last", thrown(6, 0, 3), 0x14);
    expect("a negative pet", thrown(6, 0, 0xffff), 0x14);
}

DIFF_TEST(ChooseBreedDialog_Buttons, 0x6fc8b2) // with 0x6fc92d, 0x6fc85b, 0x6fcb3d, 0x6fcbf5, 0x6fcbdd and 0x6fc9dc
{
    PetStands stands;
    constexpr uint32_t kButtons[] = {ChooseBreed::kLargeDogButton, ChooseBreed::kSmallDogButton, ChooseBreed::kCatButton,
                                     ChooseBreed::kCatButton + 1};
    uint64_t made = 0, turned = 0, same = 0, selected = 0, accepted = 0;
    for (const uint32_t seed : fuzz::Seeds(80)) {
        EachSide(ctx, "seed " + N(int32_t(seed)), [&](PetScene &s) {
            std::mt19937 rng(seed);
            constexpr uint32_t kPets[] = {0x11, 0x22, 0, 0xffff};
            s.Make(kChooseBreed);
            s.locals = {kPets[rng() % 4], kPets[rng() % 4], kPets[rng() % 4], rng() % 3, 0, 0};
            s.absentPanels = rng() % 5 ? 0 : 1;
            s.stored.species = 2u << rng() % 3;
            s.Bind();
            Log("comes " + N(s.Attach()));
            for (int step = 0; step < 8; ++step) {
                s.panels[0].hasSelection = rng() % 2 != 0;
                const uint32_t before = s.Species();
                const int32_t pet = s.At<int32_t>(0x358);
                if (rng() % 4 == 0) {
                    s.Virtual<void>(kEditor, 18, uint32_t(rng() % 3)); // NotifyComponentChange
                    selected += s.panels[0].open && s.panels[0].hasSelection;
                } else {
                    const uint32_t id = kButtons[rng() % std::size(kButtons)];
                    const uint32_t species = id - ChooseBreed::kLargeDogButton + kEditorLargeDog;
                    const bool known = species <= kEditorCat && s.At<int32_t>(0x364 + 4 * (species - 1)) > 0;
                    s.createdId = rng() % 6 ? 0x22 : 0;
                    Log("button " + Hex(id) + " " + N(s.Command(id)));
                    same += species == before;
                    if (species <= kEditorCat && species != before) ++(known ? turned : made);
                }
                Log("is " + Hex(s.Species()) + " pet " + N(s.At<int32_t>(0x358)) + " was " + N(pet) + " pets " +
                    N(s.At<int32_t>(0x364)) + "," + N(s.At<int32_t>(0x368)) + "," + N(s.At<int32_t>(0x36c)));
            }
            const uint32_t end = rng() % 2 ? kAcceptButton : kCancelButton;
            accepted += end == kAcceptButton;
            Log("ends " + N(s.Command(end)));
            s.Dump("ended");
            Log("goes " + N(s.Detach()));
        });
    }
    fuzz::RequireOccurred(ctx, "a species whose pet is still to be made", made, 20);
    fuzz::RequireOccurred(ctx, "a species with a pet", turned, 20);
    fuzz::RequireOccurred(ctx, "the same species again", same, 20);
    fuzz::RequireOccurred(ctx, "a breed selected", selected, 5);
    fuzz::RequireOccurred(ctx, "accepted", accepted, 5);
}

// ---- the base's helpers and the list ----

DIFF_TEST(SimEditorDialog_OpenPanel, 0x7c7166) // with 0x7c732c, 0x7c734f, 0x7c3c99 and 0x7c3e56
{
    PetStands stands;
    struct Open : cTSWinProcSimEditorDialog {
        using cTSWinProcSimEditorDialog::GetOpenPanelId;
        using cTSWinProcSimEditorDialog::GetPanel;
        using cTSWinProcSimEditorDialog::OpenPanel;
    };
    for (uint32_t open = 0; open < 8; ++open) {
        for (const uint32_t id : {0xfeedca02u, 0xfeedca03u, 0xfeedca04u, 0xfeedca07u, 0u}) {
            EachSide(ctx, "open " + Hex(open) + " asked for " + Hex(id), [&](PetScene &s) {
                s.Make(kPetVanity);
                auto *const dialog = reinterpret_cast<Open *>(s.object);
                const auto openId = [&] {
                    return s.side == 0 ? s.Call<uint32_t>(0x7c732c, nullptr, s.object)
                                       : s.Counted([&] { return (dialog->*&Open::GetOpenPanelId)(); });
                };
                Log("none open " + Hex(openId()));
                for (uint32_t i = 0; i < 3; ++i) {
                    s.Counted([&] { s.At<CASComponentList>(0x340).Add(s.panels[i].As<Panel>()); });
                    s.panels[i].open = (open >> i & 1) != 0;
                }
                Log("open " + Hex(openId()));
                if (s.side == 0) s.Call<void>(0x7c7166, nullptr, s.object, id);
                else s.Counted([&] { (dialog->*&Open::OpenPanel)(id); });
                Log("open " + Hex(openId()));
                Log("panel " + Tag(s.side == 0 ? s.Call<void *>(0x7c734f, nullptr, s.object, id)
                                               : s.Counted([&] { return (void *)(dialog->*&Open::GetPanel)(id); })));
                s.Dump("asked");
            });
        }
    }
}

DIFF_TEST(CASComponentList_SelectWindow, 0x7c3c99) // with 0x7c3e56
{
    PetStands stands;
    for (uint32_t count = 0; count < 4; ++count) {
        for (uint32_t open = 0; open < 1u << count; ++open) {
            for (uint32_t chosen = 0; chosen <= count; ++chosen) {
                EachSide(ctx, N(int32_t(count)) + " panels, open " + Hex(open) + ", chosen " + N(int32_t(chosen)), [&](PetScene &s) {
                    if (chosen == 1) s.panels[2].id = s.panels[1].id; // Add would refuse it: two with one id
                    CASComponentList list;
                    s.Counted([&] {
                        for (uint32_t i = 0; i < count; ++i) {
                            list.mComponents.emplace_back(s.panels[i].As<Panel>());
                            s.panels[i].open = (open >> i & 1) != 0;
                        }
                    });
                    const uint32_t id = s.panels[chosen].id;
                    void *const found = s.side == 0 ? s.Call<void *>(0x7c3e56, nullptr, &list, id)
                                                    : s.Counted([&] { return static_cast<void *>(list.Find(id)); });
                    Log("found " + Tag(found));
                    if (s.side == 0) s.Call<void>(0x7c3c99, nullptr, &list, id);
                    else s.Counted([&] { list.SelectWindow(id); });
                    for (uint32_t i = 0; i < count; ++i) Log(N(int32_t(i)) + " open " + N(s.panels[i].open));
                    s.Counted([&] { std::vector<cRZAutoRefCount<Panel>>().swap(list.mComponents); });
                });
            }
        }
    }
}

} // namespace simedit
