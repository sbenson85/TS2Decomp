// Differential tests for the dialogs in which the player picks a picture of their own for a Sim to paint or to draft
// (src/ui/cTSWinProcCustomPaintingDialogs.h): cTSWinProcCustomPaintingDialog and cTSWinProcCustomDraftDialog (0xc4 bytes).
// Every scenario runs on both classes. The world is tests/ui_business_painting_dialogs_fx.h's; the grid of pictures is the
// real one (tests/ui_winproc_file_thumbnail_grid.cpp), and so is what loads a picture; what saves it is stood in for
// (tests/ui_custom_painting_helpers.cpp has both).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes): getters without an
// effect are not compared, neither how often nor in which order they are asked: all functions.
#include "ui_business_painting_dialogs_fx.h"
#include "vt_pairs.h"

#include "sg/cObject.h"
#include "simantics/PrimAA.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSWinProcCustomPaintingDialogs.h"

using namespace paintfx;
using Painting = cTSWinProcCustomPaintingDialog;
using Draft = cTSWinProcCustomDraftDialog;

namespace vacdlg {
inline const ClassFacts kCustomPaintingDialogFacts{0xc4, 0x6f8502, 0x6f85c0, {}};
template <> inline const ClassFacts &FactsOf<Painting>() { return kCustomPaintingDialogFacts; }
inline const ClassFacts kCustomDraftDialogFacts{0xc4, 0x6f93e7, 0x6f946c, {}};
template <> inline const ClassFacts &FactsOf<Draft>() { return kCustomDraftDialogFacts; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCustomPaintingDialog+0", Painting::kOriginalVTable, &Painting::OwnVTable},
    {"cTSWinProcCustomPaintingDialog+12", Painting::kOriginalObjectDialogVTable, &Painting::OwnObjectDialogVTable},
    {"cTSWinProcCustomPaintingDialog+32", Painting::kOriginalFaceVTable, &Painting::OwnFaceVTable},
    {"cTSWinProcCustomDraftDialog+0", Draft::kOriginalVTable, &Draft::OwnVTable},
    {"cTSWinProcCustomDraftDialog+12", Draft::kOriginalObjectDialogVTable, &Draft::OwnObjectDialogVTable},
    {"cTSWinProcCustomDraftDialog+32", Draft::kOriginalFaceVTable, &Draft::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCommandClick = 0x287259f6, kModelClass = 0xfa1c39f7;
constexpr uint32_t kOwnGroup = 0x44440001, kSemiGlobalGroup = 0x44440002, kGlobalGroup = 0x7fd46cd0;
constexpr uint32_t kPaintingsDirectoryOption = 0x10ede041;

// The model of an object: its cIGZUnknown is a virtual base, where the table at +4 says.
struct Model {
    void *table[105];
    void **vt = table;
    const int32_t *bases = kBases;
    Obj unknown{"model"};
    static const int32_t kBases[2];

    Model()
    {
        std::fill(std::begin(table), std::end(table), nullptr); // no other slot is called
        table[104] = reinterpret_cast<void *>(&ForEachSkinExtension);
    }
    static void __fastcall ForEachSkinExtension(void *, void *, const char *material, const char *subset, uint32_t force)
    {
        Log("model.ForEachSkinExtension(" + std::string(material) + "," + subset + "," + N(force & 0xff) + ")");
    }
    void *Face() { return &vt; }
};
const int32_t Model::kBases[2] = {-4, static_cast<int32_t>(offsetof(Model, unknown) - offsetof(Model, bases))};

struct DialogWorld : GridWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, inner{"inner", 5}, accept{"accept", Painting::kAcceptButton};
    Button stretch{"stretch", Painting::kFitButtons + 0u}, crop{"crop", Painting::kFitButtons + 1u},
        whole{"whole", Painting::kFitButtons + 2u};
    TextControl tooBig{"tooBig", Painting::kTooBigText};
    Bitmap preview{"preview", Painting::kPreview};
    Picture shown{"shown", 60, 90};
    Obj gameState{"gameState"}, info{"info"}, behavior{"behavior"}, objectFile_{"objectFile"}, lotSegment{"lotSegment"};
    Obj resourceManager{"resourceManager"}, imageFactory{"imageFactory"};
    Obj *infoObj = &info;
    Model model;
    std::map<uint32_t, uint16_t> arguments{{0, 4}, {1, 0}};
    uint32_t lotGroup = 0x7f000007;
    bool hasModel = true, savesTexture = true, savesMaterial = true, hasFactory = true;
    std::string directory = "C:\\Paint\\";

    explicit DialogWorld(difftest::Context &ctx) : GridWorld(ctx)
    {
        dialog.parent = &host;
        grid.id = Painting::kPicturesWindow;
        scripts[kCustomPainting.mScriptInstance] = scripts[kCustomDraft.mScriptInstance] = &dialog;
        dialog.children = {&preview, &inner};
        inner.children = {&grid, &accept, &stretch, &crop, &whole, &tooBig};
        preview.window.width = 60, preview.window.height = 90;
        preview.image = &shown;
        preview.On<4, 1>([this](const uint32_t *a) {
            Log("preview.SetImage(" + NameOf(a[0]) + ")");
            preview.image = reinterpret_cast<Obj *>(a[0]);
            return 0u;
        });
        for (Win *window : {&host, &dialog, &inner, &accept}) Watch(*window);
        for (Control *control : std::initializer_list<Control *>{&stretch, &crop, &whole, &tooBig, &preview}) Watch(*control);
        for (const Obj *object : std::initializer_list<const Obj *>{&resourceManager, &imageFactory, &shown, &gameState, &info, &behavior, &objectFile_,
                                                                    &lotSegment, &model.unknown, &stackObject, &target})
            watched.push_back(object);
        propertiesById[Painting::kPropertyHost] = {{"kPaintingWidth", "300"}, {"kPaintingHeight", "400"}, {"kOther", "1"}};

        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] != 0x056b906e || a[1] != 0x656b8efc) return others(a);
            ++resourceManager.refs;
            Put(a[2], &resourceManager);
            return 1u;
        });
        resourceManager.On<22, 2>([this](const uint32_t *a) {
            Log("resourceManager.FindFactoryByType(" + X(a[0]) + ")");
            if (!hasFactory) return false; // the caller's null stays
            ++imageFactory.refs;
            return Put(a[1], &imageFactory), true;
        });
        imageFactory.faces[cIGZGimexFactory::kIid] = &loader;

        gameState.Get<11>(lotGroup);
        cells.Set(0x10cc2a8, &gameState);
        stackObject.On<9, 3>([this](const uint32_t *a) {
            if (a[0] != kModelClass || a[1] != nTSSG::cIObject::kIid) Log("asks for " + X(a[0]) + " " + X(a[1]));
            if (hasModel) ++model.unknown.refs;
            Put(a[2], hasModel ? model.Face() : nullptr);
            return bool(hasModel);
        });
        stackObject.On<19, 1>([this](const uint32_t *a) { return 0x7e570000u | vacdlg::Find(arguments, a[0]); });
        stackObject.GetObj<61>(infoObj);
        info.On<18, 0>([this](const uint32_t *) { return U(&behavior); });
        info.On<70, 0>([this](const uint32_t *) { return U(&objectFile_); });
        behavior.On<11, 0>([](const uint32_t *) { return kOwnGroup; });
        objectFile_.On<11, 0>([](const uint32_t *) { return kSemiGlobalGroup; });
        Text_(kOwnGroup, 0x88, 1, "easel_blank_canvas_material");
        Text_(kOwnGroup, 0x87, 5, "canvas_own");
        Text_(kSemiGlobalGroup, 0x87, 5, "canvas_semiglobal");
        Text_(kGlobalGroup, 0x87, 5, "canvas_global");
    }
};
DialogWorld &TheWorld() { return *static_cast<DialogWorld *>(gPictures); }

bool __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    if (id != kPaintingsDirectoryOption || a != 1 || b != 0 || mask != -1)
        Log("asks for option " + X(id) + " " + N(a) + " " + N(b) + " " + N(mask));
    out->FromChar(TheWorld().directory.c_str());
    return true;
}
bool __cdecl StandLotSegment(void **out)
{
    ++TheWorld().lotSegment.refs;
    *out = &TheWorld().lotSegment;
    return true;
}
bool __cdecl StandSaveTexture(cIGZBuffer *picture, const cIGZString &name, cIGZUnknown *segment)
{
    Log("SaveTexture(" + NameOf(U(picture)) + "," + name.ToChar() + "," + NameOf(U(segment)) + ")");
    return TheWorld().savesTexture;
}
bool __cdecl StandSaveMaterial(const cIGZString &from, const cIGZString &name, cIGZUnknown *segment)
{
    Log("SaveMaterial(" + std::string(from.ToChar()) + "," + name.ToChar() + "," + NameOf(U(segment)) + ")");
    return TheWorld().savesMaterial;
}
void __cdecl StandSketch(cIGZBuffer *picture) { Log("ApplySketchEffect(" + NameOf(U(picture)) + ")"); }
// 0x7b255d (another lane's).
bool __stdcall StandShowMessage(uint32_t table, uint32_t entry, uint32_t group, uint32_t titleTable, uint32_t titleEntry,
                                uint32_t titleGroup)
{
    Log("ShowMessage(" + X(table) + "," + X(entry) + "," + X(group) + "," + X(titleTable) + "," + X(titleEntry) + "," +
        X(titleGroup) + ")");
    return true;
}

struct DialogStands : PictureStands {
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    shape::StandIn lotSegment{0x54a410, &GetCurrentLotSegment, &StandLotSegment};
    shape::StandIn saveTexture{0xc251a0, &custom_painting::SaveTexture, &StandSaveTexture};
    shape::StandIn saveMaterial{0xc24f90, &custom_painting::SaveMaterial, &StandSaveMaterial};
    shape::StandIn sketch{0x76160b, &nTSUI::ApplySketchEffect, &StandSketch};
    shape::StandIn showMessage{0x7b255d, &kissing_points::ShowMessage, &StandShowMessage};
};

template <class T> void LogState(Subject<T> &dialog)
{
    std::string line = "picture " + NameOf(U(dialog->mPicture.Get())) + ", preview " + NameOf(U(dialog->mPreview.Get())) +
                       ", loader " + NameOf(U(dialog->mImageLoader.Get())) + ", text " + NameOf(U(dialog->mTooBigText.Get())) +
                       ", background " + X(dialog->mBackground) + ", fit " + N(dialog->mFitMode) + ", id " +
                       X(dialog->mPictureId) + " '" + dialog->mPictureName.ToChar() + "' '" + dialog->mMaterialName.ToChar() +
                       "' '" + dialog->mTemplateMaterial.ToChar() + "' '" + dialog->mSubset.ToChar() + "', state " +
                       N(dialog->mState);
    if (cTSWinProcFileThumbnailGrid *const grid = dialog->mGrid.Get()) {
        line += ", grid " + N(static_cast<int32_t>(grid->mFiles.size())) + " in " + grid->mDirectory.ToChar() + ", limits " +
                N(grid->mMaxFileSize) + " " + N(grid->mMaxWidth) + " " + N(grid->mMaxHeight) + ", its loader " +
                NameOf(U(grid->mLoader.Get())) + ", selected";
        for (uint32_t id : grid->mSelectedIds) line += " " + N(id);
    }
    Log(line);
}
template <class T> void Bind(Subject<T> &dialog, DialogWorld &world, bool toObject = true)
{
    dialog.template CallFace<void>(0xc, 5, &world.target);
    dialog.template CallFace<void>(0xc, 6, toObject ? &world.frame : nullptr, nullptr);
}
template <class T> void Attach(Subject<T> &dialog, Win *window)
{
    Log("attached " + N(dialog.template Call<bool>(6, window, nullptr)));
    LogState(dialog);
}
template <class T> void Open(Subject<T> &dialog, DialogWorld &world)
{
    Bind(dialog, world);
    Attach(dialog, &world.dialog);
}
template <class T> void Command(Subject<T> &dialog, Win *window, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    Log("command " + X(command) + " " + X(id) + ": " + N(dialog.template Call<bool>(13, window, &message)));
    LogState(dialog);
}
template <class T> void Click(Subject<T> &dialog, DialogWorld &world, uint32_t id)
{
    Command(dialog, &world.dialog, kCommandClick, id);
}
template <class T> void Select(Subject<T> &dialog, DialogWorld &world, uint32_t id)
{
    dialog->mGrid->SetItemSelected(id, true, false, false);
    WindowMessage message = Message(cTSWinProcGrid::kMsgSelectionChanged);
    Log("chosen " + N(dialog.template Call<bool>(3, &world.grid, &message)));
    LogState(dialog);
}
template <class T> void Detach(Subject<T> &dialog, DialogWorld &world)
{
    gLogReleases = true; // what goes first
    Log("detached " + N(dialog.template Call<bool>(7, &world.dialog, nullptr)));
    gLogReleases = false;
    LogState(dialog);
}

std::map<std::string, std::string> &Properties(DialogWorld &world) { return world.propertiesById[Painting::kPropertyHost]; }

// Runs a scenario on both classes. A generic lambda takes the subject.
template <class Scenario>
void CompareDialogs(difftest::Context &ctx, const std::string &what, const std::string &expected,
                    const std::function<void(DialogWorld &)> &tweak, Scenario scenario)
{
    Compare<Painting, DialogWorld>(ctx, "Painting: " + what, expected, tweak, scenario, {Route::kOriginal, Route::kOurs});
    Compare<Draft, DialogWorld>(ctx, "Draft: " + what, expected, tweak, scenario, {Route::kOriginal, Route::kOurs});
}
const std::function<void(DialogWorld &)> kAsItIs = [](DialogWorld &) {};

// Runs Create (at `rva`) on both sides: the interfaces the new dialog answers for, and its end with the last reference.
template <class Face> void CheckCreate(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *create)())
{
    constexpr uint32_t kFaceOffset = 0x20;
    Both<PictureWorld>(ctx, "Create " + X(rva), "at +32", [](PictureWorld &) {}, [&](PictureWorld &, bool ours) {
        void *const face = ours ? create() : ctx.Original<Face *(__cdecl *)()>(rva)();
        void *const object = static_cast<uint8_t *>(face) - kFaceOffset;
        Log("references " + N(CallSlot<uint32_t>(face, 1)));
        for (uint32_t iid : {cITSObjectDialog::kIID, cITSWinProcCustomPaintingDialog::kIid, cITSWinProcCustomDraftDialog::kIid,
                             cIGZWinProc::kIid, 1u, 0x999u}) {
            void *out = nullptr;
            const bool known = CallSlot<bool>(object, 0, iid, &out);
            Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(object))) : "no, " + X(U(out))));
            Log("without out: " + N(CallSlot<bool>(object, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(CallSlot<uint32_t>(face, 2)));
        }
        CallSlot<uint32_t>(face, 2); // the last reference: gone
    });
}

template <class T> void CheckLife(difftest::Context &ctx, const char *name)
{
    const auto fill = [](T &dialog, World &world) {
        Fill(world, dialog.mPicture, "picture");
        Fill(world, dialog.mPreview, "preview");
        Fill(world, dialog.mImageLoader, "imageLoader");
        Fill(world, dialog.mTooBigText, "text");
        dialog.mPictureName.mString = dialog.mMaterialName.mString = kLongText;
        dialog.mTemplateMaterial.mString = dialog.mSubset.mString = kLongText;
    };
    CheckDeleting<T>(ctx, name, fill);
    CheckLifetime<T>(ctx, name, fill, [](const T &dialog) {
        Log("background " + X(dialog.mBackground) + " fit " + N(dialog.mFitMode) + " id " + X(dialog.mPictureId) + " '" +
            dialog.mPictureName.ToChar() + dialog.mMaterialName.ToChar() + dialog.mTemplateMaterial.ToChar() +
            dialog.mSubset.ToChar() + "' " + X(U(dialog.mGrid.Get())) + X(U(dialog.mPicture.Get())) +
            X(U(dialog.mPreview.Get())) + X(U(dialog.mImageLoader.Get())) + X(U(dialog.mTooBigText.Get())));
    });
}

} // namespace

DIFF_TEST(TSWinProcCustomPaintingDialog_Lifetime, 0x6f888d) // and 0x6f8502, 0x6f85c0, 0x6f86a6, 0x6f8f74
{
    DialogStands stands;
    CheckCreate(ctx, 0x6f888d, &Painting::Create);
    CheckLife<Painting>(ctx, "CustomPaintingDialog");
}

DIFF_TEST(TSWinProcCustomDraftDialog_Lifetime, 0x6f95bc) // and 0x6f93e7, 0x6f946c, 0x6f9552, 0x6f9948
{
    DialogStands stands;
    CheckCreate(ctx, 0x6f95bc, &Draft::Create);
    CheckLife<Draft>(ctx, "CustomDraftDialog");
}

DIFF_TEST(TSWinProcCustomPictureDialogs_Attach, 0x6f929c) // and 0x6f9bcb, 0x6f8a59, 0x6f8dd4, 0x6f8c5c, 0x6f9608, 0x6f891b,
                                                          // 0x6f920b, 0x6f9b3a, 0x6f8fd0, 0x6f9004, 0x6f93a6, 0x6f8915, 0x6f9602
{
    DialogStands stands;
    const auto open = [](auto &dialog, DialogWorld &world) {
        Log("script " + X(dialog.template Call<uint32_t>(25)));
        Attach(dialog, nullptr);
        Open(dialog, world);
        Detach(dialog, world);
        dialog->mImageLoader = world.loader.As<cIGZGimexFactory>(); // it stays, and so does the background
        {
            difftest::NotCounted quiet;
            Properties(world).erase("kPaintingBg");
        }
        Attach(dialog, &world.dialog);
    };
    CompareDialogs(ctx, "attached", "image0.Init(300,400,9,32)", kAsItIs, open);
    const Variant<DialogWorld> variants[] = {
        {"without properties", [](DialogWorld &w) { w.propertiesById.clear(); }},
        {"with a width only", [](DialogWorld &w) { Properties(w).erase("kPaintingHeight"); }},
        {"with a height only", [](DialogWorld &w) { Properties(w).erase("kPaintingWidth"); }},
        {"with a background",
         [](DialogWorld &w) { Properties(w) = {{"kPaintingBg", "0xff8040"}, {"kPaintingWidth", "0x40"}}; }},
        {"with limits",
         [](DialogWorld &w) {
             Properties(w)["kMaxFileSizeInKB"] = "3";
             Properties(w)["kMaxImageWidth"] = "1024";
             Properties(w)["kMaxImageHeight"] = "0x300";
         }},
        {"without a preview", [](DialogWorld &w) { Remove(w.dialog, Painting::kPreview); }},
        {"without a preview, with a width only",
         [](DialogWorld &w) {
             Remove(w.dialog, Painting::kPreview);
             Properties(w).erase("kPaintingHeight");
         }},
        {"with a flat preview and a height only",
         [](DialogWorld &w) {
             w.preview.window.height = 0;
             Properties(w).erase("kPaintingWidth");
         }},
        {"with a narrow preview and a width only",
         [](DialogWorld &w) {
             w.preview.window.width = 0;
             Properties(w).erase("kPaintingHeight");
         }},
        {"with a preview without an image", [](DialogWorld &w) { w.preview.image = nullptr; }},
        {"without the grid's window", [](DialogWorld &w) { Remove(w.inner, Painting::kPicturesWindow); }},
        {"without buttons and text",
         [](DialogWorld &w) {
             for (uint32_t id : {0xb1u, 0xb2u, 0xb3u, 0xa2u, 0xa4u}) Remove(w.inner, id);
         }},
        {"without an image factory", [](DialogWorld &w) { w.hasFactory = false; }},
        {"with an image factory of another kind", [](DialogWorld &w) { w.imageFactory.faces.clear(); }},
        {"with a directory that is not there", [](DialogWorld &w) { w.directory = "C:\\Nowhere\\"; }},
    };
    for (const Variant<DialogWorld> &variant : variants)
        CompareDialogs(ctx, std::string("attached ") + variant.name, "attached 1", variant.tweak, open);
}

DIFF_TEST(TSWinProcCustomPictureDialogs_Choose, 0x6f913e) // and 0x6f9a6d, 0x6f9081, 0x6f99a4, 0x6f88f4, 0x6f88d3, 0x6f879b,
                                                          // 0x6f8f1e, 0x6f9914, 0x6f886d, 0x6f959c, 0x6f8f31, 0x6f9927, 0x6f8f04,
                                                          // 0x6f98fa, 0x6f8edd, 0x6f98d3, 0x6f931e, 0x6f9c4d, 0x6f9385, 0x6f9cb4
{
    DialogStands stands;
    const auto choose = [](auto &dialog, DialogWorld &world) {
        Open(dialog, world);
        for (uint32_t id : {0u, 1u, 2u, 0u}) Select(dialog, world, id);
        for (uint32_t button : {0xb1u, 0xb2u, 0xb2u, 0xb3u}) {
            Click(dialog, world, button);
            for (uint32_t id : {1u, 0u}) Select(dialog, world, id); // larger than the painting, and smaller
        }
        for (uint32_t button : {0xb1u, 0xb0u, 0xb4u}) Click(dialog, world, button);
        world.AddFile({"C:\\Paint\\fox.png", 1005, 9, 10, 10});
        Click(dialog, world, Painting::kRefreshButton);
        world.Delete("C:\\Paint\\barn.png");
        Click(dialog, world, Painting::kRefreshButton);
        Click(dialog, world, Painting::kHelpButton);
        dialog->mFitMode = 3; // no such mode
        Select(dialog, world, 1);
    };
    CompareDialogs(ctx, "chosen", "StretchBlit(image0,contents,", kAsItIs, choose);
    const Variant<DialogWorld> variants[] = {
        {"with a limit", [](DialogWorld &w) { Properties(w)["kMaxFileSizeInKB"] = "2"; }},
        {"with a limit and a background, without the text",
         [](DialogWorld &w) {
             Properties(w)["kMaxFileSizeInKB"] = "2";
             Properties(w)["kPaintingBg"] = "255";
             Remove(w.inner, Painting::kTooBigText);
         }},
        {"without a preview", [](DialogWorld &w) { Remove(w.dialog, Painting::kPreview); }},
        {"with a preview that loses its image",
         [](DialogWorld &w) { w.preview.On<4, 1>([](const uint32_t *) { return 0u; }), w.preview.image = nullptr; }},
    };
    for (const Variant<DialogWorld> &variant : variants)
        CompareDialogs(ctx, std::string("chosen ") + variant.name, "command 0x287259f6 0xb1: 1", variant.tweak, choose);
    CompareDialogs(ctx, "chosen several", "selected 0 1", kAsItIs, [](auto &dialog, DialogWorld &world) {
        Open(dialog, world);
        dialog->mGrid->SetSelectionMode(2);
        dialog->mGrid->SetItemSelected(1, true, true, false);
        Select(dialog, world, 0);
        dialog->mGrid->SetItemSelected(1, true, true, false);
        WindowMessage message = Message(cTSWinProcGrid::kMsgSelectionChanged);
        Log("chosen " + N(dialog.template Call<bool>(3, &world.grid, &message)));
        LogState(dialog);
    });
    CompareDialogs(ctx, "without a picture or a grid", "preview.win.Hide", kAsItIs, [](auto &dialog, DialogWorld &world) {
        Open(dialog, world);
        dialog->mPicture = nullptr;
        Select(dialog, world, 0);
        dialog->mGrid = nullptr;
        Click(dialog, world, Painting::kRefreshButton);
    });
    CompareDialogs(ctx, "other messages", "state 4", kAsItIs, [](auto &dialog, DialogWorld &world) {
        Open(dialog, world);
        WindowMessage other = Message(0x1234);
        Log("another message " + N(dialog.template Call<bool>(3, &world.grid, &other)));
        WindowMessage command = Message(WindowMessage::kCommand, kCommandClick, Painting::kCancelButton);
        Log("told of a command " + N(dialog.template Call<bool>(3, &world.dialog, &command)));
        LogState(dialog);
        dialog->mState = 0;
        for (uint32_t id : {0xa1u, 0xa2u, 0xb2u, 0x11111111u, 0x22222222u}) {
            Command(dialog, nullptr, kCommandClick, id);
            Command(dialog, &world.dialog, 0x5555, id);
        }
        for (uint32_t id : {0x11111111u, 0x22222222u, 0xa1u}) Click(dialog, world, id);
    });
}

DIFF_TEST(TSWinProcCustomPictureDialogs_Accept, 0x6f8756) // and 0x6f9574, 0x6f8b09, 0x6f9780, 0x6f880d, 0x6f87b2, 0x6f86c8,
                                                          // 0x6f8ef4, 0x6f98ea
{
    DialogStands stands;
    const auto accept = [](auto &dialog, DialogWorld &world) {
        Open(dialog, world);
        Select(dialog, world, 0);
        Click(dialog, world, Painting::kAcceptButton);
        world.arguments[1] = 2;
        Click(dialog, world, Painting::kAcceptButton); // under the same names
        dialog->mPicture = nullptr;
        Click(dialog, world, Painting::kAcceptButton);
    };
    CompareDialogs(ctx, "accepted", "model.ForEachSkinExtension(#0x7f000007!custom_", kAsItIs, accept);
    const Variant<DialogWorld> variants[] = {
        {"for a semi-global subset", [](DialogWorld &w) { w.arguments[1] = 1; }},
        {"for a global subset", [](DialogWorld &w) { w.arguments[1] = 2; }},
        {"for a subset of an unknown scope", [](DialogWorld &w) { w.arguments[1] = 3; }},
        {"for a subset without a name", [](DialogWorld &w) { w.arguments[0] = 0xffff; }},
        {"without a definition", [](DialogWorld &w) { w.infoObj = nullptr; }},
        {"without a model", [](DialogWorld &w) { w.hasModel = false; }},
        {"without the texture", [](DialogWorld &w) { w.savesTexture = false; }},
        {"without the material", [](DialogWorld &w) { w.savesMaterial = false; }},
    };
    for (const Variant<DialogWorld> &variant : variants)
        CompareDialogs(ctx, std::string("accepted ") + variant.name, "SaveTexture(image0,custom_", variant.tweak, accept);
    CompareDialogs(ctx, "accepted for no object", "SaveMaterial(,custom_", kAsItIs, [](auto &dialog, DialogWorld &world) {
        Bind(dialog, world, false);
        Attach(dialog, &world.dialog);
        Click(dialog, world, Painting::kAcceptButton);
    });
    CompareDialogs(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs, [](auto &dialog, DialogWorld &world) {
        world.modal = [&] { Click(dialog, world, Painting::kAcceptButton); };
        Bind(dialog, world);
        Log("shown " + N(dialog.template CallFace<bool>(0xc, 8)));
        LogState(dialog);
    });
}
