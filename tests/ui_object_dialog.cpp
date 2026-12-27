// Differential tests for cTSObjectDialog (0xf8 bytes, vtable 0xde18a4; docs/subsystems/ui-game.md, "Object dialogs"): the
// dialog a behaviour script opens for an object.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table with
// the hook rows in it (tests/ui_object_dialogs_fx.h). The slots whose bodies the original folds with other classes'
// (0x148fb0, 0x151900, 0x149c60, 0x254bc0, 0x60d707, 0x46390, 0x142860) have no hook; the scenarios reach them through the
// tables like the rest. The functions that are no slots run through their hook rows.
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x614ff3 (the constructor) leaves mPictureArea unset (it stores the fields on both sides of it at 0x615052 and
//     0x615064), ours clears it; compared once Bind has run.
//   - 0x6159ce (Bind): getters without an effect are not compared, neither how often nor in which order they are asked: the
//     original asks for the script's definition with every parameter block (0x615a86), ours when the texts come from its
//     file. The frame is always there: the original tests it at 0x615a41 and uses it unchecked at 0x615a69.
//   - 0x6159ce with the icon a script names (kind 4): the original expands one more text, always an empty one (0x615d4a),
//     and parses a name that is always empty (0x615e8a to 0x616025); ours does neither, so in those scenarios the expansion
//     of an empty text is not logged. The control manager the original holds meanwhile (0x6159ee) and never uses shows only
//     in the references, which must all be given back.
//   - 0x6161a5 (FillWindow), 0x61542d (LoadPicture) and 0x6152f0 (ButtonPressed): how often a getter is asked is not
//     compared: of the window 0x6161a5 asks twice, at 0x6162ed and 0x6162fa, and 0x6152f0 at 0x6153ae and 0x6153c2;
//     0x61542d asks the mask's height at 0x615640 and 0x615854. What is made of the answers is compared.
//   - Bodies stood in on both sides, which have tests of their own: the tuning constants 0x4df4a0, 0x4df320 and 0x4df880,
//     the image functions 0x743877 and 0x741d03, and the COM 0x1ae18d.
#include "ui_object_dialogs_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace objdlg;
using ObjectDialog = cTSObjectDialog;
using Parameters = DialogPrimitiveParameters;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSObjectDialog+0", ObjectDialog::kOriginalVTable, &ObjectDialog::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kBufferClass = 0xc470d325, kDrawContextClass = 0xae6320e, kWrapperClass = 0x1797f002;
constexpr uint32_t kPictureBackground = 0xe9000005, kPictureOverlay = 0xe9000006, kPictureMask = 0xe9000007;

// ---- the world: the dialog's window ----------------------------------------------------------------------------------

struct DialogWorld : ObjectWorld {
    Obj wrapper{"wrapper"}, pictureDialog{"pictureDialog"};
    Win window{"window", 0x77}, desk{"desk", 3};
    Obj *pictureDialogObj = &pictureDialog, *windowObj = &window;
    Canvas picture{"picture", 1, 1};
    DrawContext context{"context"};
    std::string typed = "typed by the player";
    uint8_t background[3] = {0x12, 0x34, 0x56};
    std::function<void()> whileOpen = [] {};

    explicit DialogWorld(difftest::Context &ctx) : ObjectWorld(ctx)
    {
        wrapper.faces[cITSWinObjectDialogWrapper::kIID] = &wrapper;
        wrapper.GetObj<3>(windowObj);
        wrapper.GetObj<4>(pictureDialogObj);
        wrapper.On<5, 1>([](const uint32_t *a) { return Log(std::string("wrapper.SetObjectDialog ") + (a[0] ? "it" : "null")), 1u; });
        wrapper.On<6, 0>([](const uint32_t *) { return Log("wrapper.ClearObjectDialog"), 0u; });

        pictureDialog.On<4, 2>([this](const uint32_t *a) {
            Log("GetEditText(" + N(a[0]) + ")");
            reinterpret_cast<cIGZString *>(a[1])->Copy(cRZString(typed));
            return 1u;
        });
        pictureDialog.On<5, 2>([](const uint32_t *a) { return Log("AddButton('" + std::string(Text(a[0])) + "'," + N(a[1]) + ")"), 0u; });
        pictureDialog.On<6, 2>([](const uint32_t *a) { return Log("AddPictureButton(" + N(a[0]) + "," + X(a[1]) + ")"), 0u; });
        pictureDialog.On<7, 1>([](const uint32_t *a) { return Log("AddCloseBox(" + N(a[0]) + ")"), 0u; });
        pictureDialog.On<8, 2>([](const uint32_t *a) { return Log("AddTextEdit('" + std::string(Text(a[0])) + "'," + N(a[1]) + ")"), 0u; });
        pictureDialog.On<10, 1>([](const uint32_t *a) { return Log("SetMessage('" + std::string(Text(a[0])) + "')"), 0u; });
        pictureDialog.On<12, 2>([](const uint32_t *a) { return Log("SetPicture(" + NameOf(a[0]) + "," + Area(a[1]) + ")"), 0u; });
        pictureDialog.On<13, 1>([](const uint32_t *a) { return Log("SetWholePicture(" + NameOf(a[0]) + ")"), 0u; });
        pictureDialog.On<14, 2>([](const uint32_t *a) { return Log("SetKeyForButton(" + N(a[0]) + "," + X(a[1]) + ")"), 0u; });
        pictureDialog.On<15, 1>([](const uint32_t *a) { return Log("SetModeless(" + N(a[0] & 0xff) + ")"), 0u; });
        pictureDialog.On<16, 2>([](const uint32_t *a) { return Log("SetTimeout(" + N(a[0]) + "," + N(a[1]) + ")"), 0u; });
        pictureDialog.On<17, 1>([](const uint32_t *a) { return Log("SetTitle('" + std::string(Text(a[0])) + "')"), 0u; });

        window.parent = &desk;
        window.On<119, 1>([](const uint32_t *a) { return Log("window background " + X(a[0])), 0u; });
        window.On<121, 3>([](const uint32_t *a) { return 0x1000000u | (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff); });
        desk.On<21, 1>([](const uint32_t *a) { return Log("desk.DestroyWindow(" + NameOf(a[0]) + ")"), 1u; });
        winMgr.On<21, 1>([](const uint32_t *a) { return Log("winMgr.DestroyWindow(" + NameOf(a[0]) + ")"), 1u; });
        controls.On<31, 4>([this](const uint32_t *a) {
            Log("controls.GetColorRGB(" + X(a[0]) + ")");
            for (int i = 0; i < 3; ++i) *reinterpret_cast<uint8_t *>(a[i + 1]) = background[i];
            return 1u;
        });
        toolbar.On<81, 3>([this](const uint32_t *a) {
            Log("toolbar.RunPaused(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2]) + ")");
            whileOpen();
            return 1u;
        });

        picture.faces[kIidBuffer] = &picture;
        classes[kWrapperClass] = [this] { return &wrapper; };
        classes[kBufferClass] = [this] { return &picture; };
        classes[kDrawContextClass] = [this] { return &context; };
        for (const Obj *object : std::initializer_list<const Obj *>{&wrapper, &pictureDialog, &window, &desk, &picture, &context})
            watched.push_back(object);
        gLog.clear();
    }
};

using Tweak = std::function<void(DialogWorld &)>;
using Scenario = std::function<void(Subject<ObjectDialog> &, DialogWorld &)>;
const Tweak kPlain = [](DialogWorld &) {};

void CompareDialog(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                   const Scenario &scenario)
{
    Compare<ObjectDialog, DialogWorld>(ctx, what, expected, tweak, scenario);
}

// ---- the parameters --------------------------------------------------------------------------------------------------

Parameters MakeParameters(uint8_t type, uint8_t flags = 0, uint8_t options = 0)
{
    Parameters p;
    std::memset(&p, 0xee, sizeof p); // what the dialog does not read
    p.mThirdLabelLow = 5;
    p.mThirdLabelHigh = 0;
    p.mIconName = 6;
    p.mFirstLabel = 1;
    p.mSecondLabel = 2;
    p.mTitle = 3;
    p.mMessage = 4;
    p.mType = type;
    p.mFlags = flags;
    p.mOptions = options;
    return p;
}
uint8_t Options(Parameters::Icon icon, uint8_t others = 0) { return static_cast<uint8_t>(static_cast<uint8_t>(icon) << 1 | others); }

void LogTexts(ObjectDialog &d)
{
    for (const cRZString *text : {&d.mTitle, &d.mFirstLabel, &d.mSecondLabel, &d.mThirdLabel, &d.mMessage, &d.mTypedText})
        Log("text '" + text->mString + "'");
}
void LogState(ObjectDialog &d)
{
    Log("type " + N(d.mType) + ", state " + N(d.mState) + ", ignored " + N(d.mAnswerIgnored) + ", modal " + N(d.mModal) +
        ", stack " + N(d.mStackObjectId) + ", flags " + N(d.mUnidentifiedEC) + N(d.mUnidentifiedED) + ", target " +
        NameOf(U(d.mTarget)) + ", selector " + NameOf(U(d.mSelector)) + ", picture " + NameOf(U(d.mPicture.Get())) +
        ", wrapper " + NameOf(U(d.mWrapper.Get())));
    LogTexts(d);
}

void SetTarget(Subject<ObjectDialog> &dialog, DialogWorld &world) { dialog.Call<void>(5, &world.target); }
void Bind(Subject<ObjectDialog> &dialog, DialogWorld &world, const Parameters &p)
{
    dialog.Call<void>(6, &world.frame, &p);
}
void Press(Subject<ObjectDialog> &dialog, uint32_t button) { dialog.Call<void>(3, button); }
void Show(Subject<ObjectDialog> &dialog) { Log("modal " + N(dialog.Call<bool>(8))); }
// The scenario's own reference: Show takes and gives back one.
void Hold(Subject<ObjectDialog> &dialog) { dialog.Call<uint32_t>(1); }

void FillReferences(ObjectDialog &dialog, World &world)
{
    Fill(world, dialog.mPicture, "itsPicture");
    Fill(world, dialog.mWrapper, "itsWrapper");
    for (cRZString *text : {&dialog.mTitle, &dialog.mFirstLabel, &dialog.mSecondLabel, &dialog.mThirdLabel, &dialog.mMessage,
                            &dialog.mTypedText})
        text->mString = "a text too long for the string's own buffer";
}

} // namespace

// ---- construction and the small slots --------------------------------------------------------------------------------

DIFF_TEST(TSObjectDialog_Lifetime, 0x614ff3) // and 0x615085, 0x61514e, 0x615964, 0x6158d1
{
    ObjectStands stands;
    CheckInterfaces<ObjectDialog>(ctx, "ObjectDialog", {cITSObjectDialog::kIID});
    CheckDeletingSlot<ObjectDialog>(ctx, "ObjectDialog", 13, FillReferences);
    CheckLifetime<ObjectDialog>(ctx, "ObjectDialog", FillReferences,
                                [](const ObjectDialog &dialog) { LogState(const_cast<ObjectDialog &>(dialog)); });
    CheckFactory<ObjectDialog, cITSObjectDialog>(
        ctx, 0x6158d1, 0, [](const ObjectDialog &dialog) { LogState(const_cast<ObjectDialog &>(dialog)); });
}

DIFF_TEST(TSObjectDialog_Slots, 0x6159ad) // and 0x61598c, 0x61590c and the folded getters
{
    ObjectStands stands;
    CompareDialog(ctx, "target and selector", "target target", kPlain, [](Subject<ObjectDialog> &dialog, DialogWorld &world) {
        SetTarget(dialog, world);
        LogState(*dialog.get());
        Log("target " + NameOf(U(dialog.Call<void *>(12))));
        dialog.Call<void>(4, &world.stackSelector);
        LogState(*dialog.get());
        world.targetSelectorObj = nullptr;
        SetTarget(dialog, world);
        LogState(*dialog.get());
        dialog.Call<void>(4, &world.stackSelector);
        dialog.Call<void>(5, static_cast<void *>(nullptr));
        LogState(*dialog.get());
    });
    CompareDialog(ctx, "getters", "state 9", kPlain, [](Subject<ObjectDialog> &dialog, DialogWorld &) {
        dialog->mState = 9;
        dialog->mType = 0x1234;
        Log("state " + N(dialog.Call<int32_t>(7)) + " type " + N(dialog.Call<int32_t>(14)));
        Log("name at " + N(dialog.Call<uint32_t>(11) - U(dialog.get())));
        for (bool ignored : {false, true}) {
            dialog->mAnswerIgnored = ignored;
            Log("ignored " + N(dialog.Call<bool>(15)));
        }
    });
    CompareDialog(ctx, "used answers", "state 5", kPlain, [](Subject<ObjectDialog> &dialog, DialogWorld &) {
        for (uint32_t state : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0xffffffffu, 0x80000003u}) {
            dialog->mState = state;
            dialog.Call<void>(10);
            Log("state " + N(static_cast<int32_t>(dialog->mState)));
        }
    });
}

// ---- what the dialog says ---------------------------------------------------------------------------------------------

DIFF_TEST(TSObjectDialog_Texts, 0x615229) // and 0x615913
{
    ObjectStands stands;
    using Append = void __cdecl(uint32_t, cIGZString *, uint32_t, const char *, uint32_t);
    using Default = void __fastcall(ObjectDialog *, void *, cRZString *, uint32_t);
    CompareDialog(ctx, "texts", "'before: text 2 of", [](DialogWorld &w) { w.Text_(kPrivateGroup, 0x12d, 9, ""); },
                  [&](Subject<ObjectDialog> &dialog, DialogWorld &) {
                      Append *const append = Body<Append>(ctx, dialog.route, 0x615229);
                      for (uint32_t group : {0u, kPrivateGroup, kGlobalTextGroup})
                          for (uint32_t entry : {2u, 9u, 77u, 0x70002u})
                              for (const char *fallback : {static_cast<const char *>(nullptr), "", "a fallback"}) {
                                  cRZString text("before: ");
                                  append(group, &text, entry, fallback, 0xcccccccc);
                                  Log("'" + text.mString + "'");
                              }
                      Default *const standard = Body<Default>(ctx, dialog.route, 0x615913);
                      for (uint32_t entry : {1u, 4u, 5u, 0x7b7b0002u}) {
                          cRZString label("before");
                          standard(dialog.get(), nullptr, &label, entry);
                          Log("'" + label.mString + "'");
                      }
                  });
}

DIFF_TEST(TSObjectDialog_Bind, 0x6159ce)
{
    ObjectStands stands;
    using Icon = Parameters::Icon;
    const auto bind = [&](const std::string &what, const std::string &expected, const Parameters &p, const Tweak &tweak) {
        CompareDialog(ctx, "bind: " + what, expected, tweak, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
            SetTarget(dialog, world);
            std::memset(&dialog->mPictureArea, 0x55, sizeof dialog->mPictureArea);
            dialog->mUnidentifiedEC = dialog->mUnidentifiedED = true;
            dialog->mTypedText.mString = "kept";
            dialog->mTitle.mString = "an old title";
            dialog->mMessage.mString = "an old message";
            Bind(dialog, world, p);
            LogState(*dialog.get());
            Log("area " + Area(U(&dialog->mPictureArea)));
        });
    };
    const uint8_t noIcon = Options(Icon::kNone);
    for (uint8_t type = 0; type <= 6; ++type) bind("type " + N(type), "text 'text 3 of", MakeParameters(type, 0, noIcon), kPlain);

    // Each flag alone, with arguments that name other entries.
    const Tweak withArguments = [](DialogWorld &w) { w.arguments = {7, 8, 9, 10, 11}; };
    for (uint32_t bit = 0; bit < 8; ++bit)
        bind("flag " + N(bit), "expand", MakeParameters(2, static_cast<uint8_t>(1 << bit), noIcon), withArguments);
    bind("all flags", "expand", MakeParameters(2, 0xff, noIcon), withArguments);
    bind("no title in the argument", "expand ''", MakeParameters(2, Parameters::kTitleFromArgument, noIcon),
         [](DialogWorld &w) { w.arguments = {7, 8, 9, 0, 11}; });
    bind("negative arguments", "no text", MakeParameters(2, 0x3e, noIcon),
         [](DialogWorld &w) { w.arguments = {-7, -8, -9, -10, -11}; });
    {
        Parameters p = MakeParameters(2, 0, noIcon);
        p.mTitle = 0;
        bind("no title", "expand ''", p, kPlain);
        p.mThirdLabelHigh = 1;
        p.mMessage = 0x105;
        bind("wide entries", "'wide label+'", p, [](DialogWorld &w) {
            w.Text_(kPrivateGroup, 0x12d, 0x105, "wide label");
        });
    }
    bind("nothing in the file", "standard label", MakeParameters(2, 0, noIcon), [](DialogWorld &w) {
        for (uint32_t entry : {1u, 2u, 5u}) w.strings.erase({kPrivateGroup, 0x12du << 16 | entry});
    });
    bind("no private texts", "standard label", MakeParameters(2, 0, noIcon), [](DialogWorld &w) { w.privateGroup = 0; });
    bind("the object has no file", "standard label", MakeParameters(1, Parameters::kTextsFromObjectFile, noIcon),
         [](DialogWorld &w) { w.ownerSelector.fileObj = nullptr; });
    for (uint8_t options : {uint8_t(0x01), uint8_t(0x80), uint8_t(0x81), uint8_t(0x70)})
        bind("options " + X(options), "ignored", MakeParameters(0, 0, noIcon | options), kPlain);

    // The picture.
    for (uint8_t icon = 0; icon < 8; ++icon) {
        const auto options = static_cast<uint8_t>(icon << 1);
        const std::string kind = "icon " + N(icon);
        const auto quiet = [icon](DialogWorld &w) { w.logEmptyTexts = icon != 4; };
        // Whose picture is drawn. The icons without one here only have their texts expanded.
        const auto drawn = [icon](const char *stack, const char *neighbor) {
            const char *const master = icon == 0 ? stack : icon == 2 ? neighbor : icon == 3 ? "ownerMaster" : nullptr;
            return master ? "catalogue thumbnail(" + std::string(master) : std::string("expand");
        };
        bind(kind, drawn("masterSelector", nullptr), MakeParameters(0, 0, options), quiet);
        bind(kind + ", something named", drawn("namedMaster", nullptr), MakeParameters(0, 0, options),
             [&](DialogWorld &w) {
            quiet(w);
            w.named = &w.namedSelector;
        });
        bind(kind + ", nobody there", "expand", MakeParameters(0, 0, options), [&](DialogWorld &w) {
            quiet(w);
            w.objectsObj = &w.objects;
            w.objects.On<29, 1>([](const uint32_t *) { return 0u; });
            w.ownerSelectorObj = nullptr;
        });
        bind(kind + ", a neighbour", drawn("masterSelector", "namedMaster"), MakeParameters(0, 0, options),
             [&](DialogWorld &w) {
            quiet(w);
            Neighbor &neighbor = w.AddNeighbor(-5, 0x77, "Al", "Dee");
            neighbor.On<10, 0>([](const uint32_t *) { return U(&gObjectWorld->namedSelector); });
        });
    }
    bind("a stack object without a master", "expand", MakeParameters(0, 0, 0),
         [](DialogWorld &w) { w.stackSelector.master = nullptr; });

    // Bound twice: the labels add up.
    CompareDialog(ctx, "bind: twice", "standard label 1", [](DialogWorld &w) { w.privateGroup = 0; },
                  [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
                      SetTarget(dialog, world);
                      for (uint8_t type : {uint8_t(2), uint8_t(0)}) {
                          Bind(dialog, world, MakeParameters(type));
                          LogState(*dialog.get());
                      }
                  });
    // Without a target there are texts, but no tokens and no picture.
    CompareDialog(ctx, "bind: no target", "text 'text 3 of", kPlain, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
        dialog.Call<void>(4, &world.stackSelector);
        Bind(dialog, world, MakeParameters(2));
        LogState(*dialog.get());
    });
}

DIFF_TEST(TSObjectDialog_BindRandom, 0x6159ce)
{
    ObjectStands stands;
    std::mt19937 random(0x6159ce);
    for (int round = 0; round < 250; ++round) {
        Parameters p;
        for (size_t i = 0; i < sizeof p; ++i) reinterpret_cast<uint8_t *>(&p)[i] = static_cast<uint8_t>(random());
        p.mType = static_cast<uint8_t>(random() % 6);
        for (uint8_t *entry : {&p.mThirdLabelLow, &p.mFirstLabel, &p.mSecondLabel, &p.mTitle})
            *entry = static_cast<uint8_t>(random() % 14);
        p.mThirdLabelHigh = random() % 4 == 0;
        p.mMessage = static_cast<uint16_t>(random() % 14);
        p.mIconName = static_cast<uint8_t>(1 + random() % 12); // there is such a text: the original loads it
        const uint32_t seed = random();
        CompareDialog(ctx, "random bind " + N(round), "expand", [&](DialogWorld &w) {
            std::mt19937 local(seed);
            for (int16_t &argument : w.arguments) argument = static_cast<int16_t>(local() % 14);
            w.logEmptyTexts = p.GetIcon() != Parameters::Icon::kNamed;
            if (local() % 3 == 0) w.named = &w.namedSelector;
            w.stackSelector.isPortal = local() % 2 != 0;
            for (Selector *master : {&w.masterSelector, &w.ownerMaster, &w.namedMaster})
                master->isPortal = local() % 2 != 0;
            if (local() % 2) w.masterSelector.master = &w.namedSelector;
            w.ownerSelector.isPortal = local() % 2 != 0;
        }, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
            SetTarget(dialog, world);
            Bind(dialog, world, p);
            LogState(*dialog.get());
        });
    }
}

// ---- the picture ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSObjectDialog_LoadPicture, 0x61542d)
{
    ObjectStands stands;
    using Load = bool __fastcall(ObjectDialog *, void *, void *, uint32_t);
    const auto load = [&](const std::string &what, const std::string &expected, const Tweak &tweak) {
        CompareDialog(ctx, "picture: " + what, expected, tweak, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
            const bool drawn =
                Body<Load>(ctx, dialog.route, 0x61542d)(dialog.get(), nullptr, &world.targetSelector, 0xcccccccc);
            Log("loaded " + N(drawn) + ", picture " + NameOf(U(dialog->mPicture.Get())));
        });
    };
    load("an object", "loaded 1, picture picture", kPlain);
    load("a prebuilt one", "premultiplied 0", [](DialogWorld &w) { w.isPrebuilt = true; });
    load("no master", "loaded 1, picture null", [](DialogWorld &w) { w.targetSelector.master = nullptr; });
    load("a Sim", "Sim thumbnail", [](DialogWorld &w) { w.targetSelector.isPortal = true; });
    load("a Sim on the lot", "realtime Sim thumbnail", [](DialogWorld &w) {
        w.targetSelector.isPortal = true;
        w.handles[0x101] = 1;
    });
    load("no thumbnail", "loaded 1, picture null", [](DialogWorld &w) { w.haveThumbnail = false; });
    load("no picture service", "loaded 1, picture null", [](DialogWorld &w) { w.havePictureService = false; });
    load("no UI services", "loaded 1, picture null", [](DialogWorld &w) {
        w.cells.Set(0x10cc2a0, nullptr);
        w.framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), 0u; });
    });
    for (uint32_t image : {kPictureBackground, kPictureOverlay, kPictureMask})
        load("without image " + X(image), "loaded 1, picture null", [image](DialogWorld &w) { w.missingImages = {image}; });
    load("no buffer", "loaded 0, picture null", [](DialogWorld &w) { w.classes.erase(kBufferClass); });
    load("a buffer that fails", "loaded 0, picture null", [](DialogWorld &w) { w.picture.initOk = false; });
    load("no context", "loaded 0, picture null", [](DialogWorld &w) { w.classes.erase(kDrawContextClass); });
    load("a wider buffer", "loaded 1, picture picture", [](DialogWorld &w) { w.picture.extraWidth = 16; });
    load("a higher buffer", "loaded 1, picture picture", [](DialogWorld &w) { w.picture.extraHeight = 16; });

    std::mt19937 random(0x61542d);
    for (int round = 0; round < 60; ++round) {
        const uint32_t seed = random();
        load("random " + N(round), "loaded 1, picture picture", [seed](DialogWorld &w) {
            std::mt19937 local(seed);
            w.thumbnailWidth = 1 + local() % 90, w.thumbnailHeight = 1 + local() % 90;
            w.thumbnailLeft = static_cast<int32_t>(local() % 20) - 10, w.thumbnailTop = static_cast<int32_t>(local() % 20) - 10;
            w.thumbnailColor = {local() % 9, local() % 33};
            for (uint32_t image : {kPictureBackground, kPictureOverlay, kPictureMask})
                w.imageSizes[image] = {1 + local() % 80, 1 + local() % 80};
            w.isPrebuilt = local() % 2 != 0;
        });
    }
}

// ---- the window -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSObjectDialog_Show, 0x616523) // and 0x6161a5
{
    ObjectStands stands;
    struct Case {
        std::string name;
        uint8_t type;
        bool modal;
        std::function<void(ObjectDialog &, DialogWorld &)> tweak;
    };
    std::vector<Case> cases;
    for (uint8_t type = 0; type <= 5; ++type)
        for (bool modal : {false, true}) {
            const std::string name = "type " + N(type) + (modal ? " modal" : "");
            cases.push_back({name, type, modal, [](ObjectDialog &, DialogWorld &) {}});
            cases.push_back({name + ", +0xec", type, modal, [](ObjectDialog &d, DialogWorld &) { d.mUnidentifiedEC = true; }});
        }
    cases.push_back({"+0xed", 1, true, [](ObjectDialog &d, DialogWorld &) { d.mUnidentifiedED = true; }});
    cases.push_back({"a whole picture", 1, true, [](ObjectDialog &d, DialogWorld &w) { d.mPicture = w.picture.As<cIGZBuffer>(); }});
    cases.push_back({"a part of a picture", 1, true, [](ObjectDialog &d, DialogWorld &w) {
                         d.mPicture = w.picture.As<cIGZBuffer>();
                         d.mPictureArea = {1, 2, 3, 4};
                     }});
    cases.push_back({"a picture's area without a width", 1, true, [](ObjectDialog &d, DialogWorld &w) {
                         d.mPicture = w.picture.As<cIGZBuffer>();
                         d.mPictureArea = {3, 2, 3, 4};
                     }});
    cases.push_back({"no message", 1, true, [](ObjectDialog &d, DialogWorld &) { d.mMessage.mString.clear(); }});
    cases.push_back({"no control manager", 1, true, [](ObjectDialog &, DialogWorld &w) { w.controlsService = nullptr; }});
    cases.push_back({"no toolbar", 1, true, [](ObjectDialog &, DialogWorld &w) { w.cells.Set(0x10cc28c, nullptr); }});
    cases.push_back({"no toolbar, not modal", 1, false, [](ObjectDialog &, DialogWorld &w) { w.cells.Set(0x10cc28c, nullptr); }});
    cases.push_back({"no wrapper", 1, true, [](ObjectDialog &, DialogWorld &w) { w.classes.clear(); }});
    cases.push_back({"no wrapper, not modal", 1, false, [](ObjectDialog &, DialogWorld &w) { w.classes.clear(); }});
    cases.push_back({"timeouts not loaded", 1, true, [](ObjectDialog &, DialogWorld &w) { w.SetTimeouts(0, 0); }});
    cases.push_back({"timeouts tuned", 1, true, [](ObjectDialog &, DialogWorld &w) {
                         w.SetTimeouts(0, 7);
                         w.tuning = {{"dialog TimeOut Default Milliseconds", 2500.75f},
                                     {"dialog TimeOut Multipler Milliseconds", 12.5f}};
                     }});
    cases.push_back({"timeouts not in the file", 1, true, [](ObjectDialog &, DialogWorld &w) {
                         w.SetTimeouts(0, 7);
                         w.tuningDirty = true;
                     }});
    for (const Case &c : cases) {
        CompareDialog(ctx, "show: " + c.name, "modal", kPlain, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
            dialog->mType = c.type;
            dialog->mModal = c.modal;
            dialog->mTitle.mString = "title";
            dialog->mFirstLabel.mString = "first";
            dialog->mSecondLabel.mString = "second";
            dialog->mThirdLabel.mString = "third";
            dialog->mMessage.mString = "a message of 25 characters";
            {
                difftest::NotCounted quiet; // the world's blocks
                c.tweak(*dialog.get(), world);
            }
            Hold(dialog);
            world.whileOpen = [&] {
                Log("while open: state " + N(dialog->mState) + ", references " + N(dialog->mRefCount));
                dialog->mModal = !dialog->mModal; // the answer of Show is what it was before
            };
            Show(dialog);
            LogState(*dialog.get());
            Log("references " + N(dialog->mRefCount) + ", timeouts " + N(static_cast<int32_t>(ts2_rva_10dc514)) + " " +
                N(static_cast<int32_t>(ts2_rva_10dc518)));
        });
    }

    // Let go of while it is open: Show's own reference keeps it until the window is closed.
    CompareDialog(ctx, "show: released while open", "while open", kPlain, [](Subject<ObjectDialog> &dialog, DialogWorld &world) {
        Hold(dialog);
        Hold(dialog);
        world.whileOpen = [&] { Log("while open " + N(dialog.Call<int32_t>(2))); };
        Show(dialog);
        Log("after " + N(dialog->mRefCount));
    });

    using FillBody = void __fastcall(ObjectDialog *);
    for (int missing = 0; missing < 4; ++missing) {
        CompareDialog(ctx, "fill, missing " + N(missing), "filled", [missing](DialogWorld &w) {
            if (missing == 1) w.pictureDialogObj = nullptr;
            if (missing == 2) w.windowObj = nullptr;
        }, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
            if (missing != 0) dialog->mWrapper = world.wrapper.As<cITSWinObjectDialogWrapper>();
            Body<FillBody>(ctx, dialog.route, 0x6161a5)(dialog.get());
            Log("filled");
        });
    }
}

DIFF_TEST(TSObjectDialog_Answers, 0x6152f0) // and 0x615170
{
    ObjectStands stands;
    const std::vector<std::pair<std::string, Tweak>> places = {
        {"in a window", kPlain},
        {"without a parent", [](DialogWorld &w) { w.window.parent = nullptr; }},
        {"without a window manager", [](DialogWorld &w) {
             w.window.parent = nullptr;
             w.winMgrService = nullptr;
         }},
        {"without a picture dialog", [](DialogWorld &w) { w.pictureDialogObj = nullptr; }},
    };
    const auto open = [](Subject<ObjectDialog> &dialog, DialogWorld &world, uint32_t type, bool modal) {
        dialog->mWrapper = world.wrapper.As<cITSWinObjectDialogWrapper>();
        dialog->mType = type;
        dialog->mModal = modal;
        dialog->mState = ObjectDialog::kOpen;
    };
    for (const auto &place : places)
        for (bool modal : {false, true})
            for (uint32_t type : {0u, 2u, 3u, 4u}) {
                const std::string name = place.first + ", type " + N(type) + (modal ? ", modal" : "");
                CompareDialog(ctx, "press " + name, "state", place.second, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
                    for (uint32_t button : {0u, 1u, 2u, 3u, 4u, 5u, 0xffffffffu})
                        for (bool ignored : {false, true}) {
                            open(dialog, world, type, modal);
                            dialog->mAnswerIgnored = ignored;
                            dialog->mTypedText.mString = "before";
                            Press(dialog, button);
                            LogState(*dialog.get());
                        }
                });
                CompareDialog(ctx, "close " + name, "state 5", place.second, [&](Subject<ObjectDialog> &dialog, DialogWorld &world) {
                    open(dialog, world, type, modal);
                    dialog.Call<void>(9);
                    LogState(*dialog.get());
                    dialog->mWrapper = nullptr;
                    dialog->mState = ObjectDialog::kOpen;
                    dialog.Call<void>(9);
                    LogState(*dialog.get());
                });
            }

    // Bound, shown and answered, as the script does it.
    CompareDialog(ctx, "the whole way", "state 3", kPlain, [](Subject<ObjectDialog> &dialog, DialogWorld &world) {
        Hold(dialog);
        SetTarget(dialog, world);
        Bind(dialog, world, MakeParameters(1, 0, Parameters::kNotModal));
        Show(dialog);
        LogState(*dialog.get());
        Press(dialog, 3);
        LogState(*dialog.get());
        dialog.Call<void>(10);
        LogState(*dialog.get());
    });
}
