// nTSUI::cAlbumManager's camera (src/ui/cAlbumManagerCamera.cpp): 0x60d08d SnapPicture, 0x60a20a TakePicture, 0x60a962
// SnapPictureWithoutMarker, 0x60cc60 ApplyCameraEffects with 0x60a4e2 and 0x609a7b, and 0x608fa2 AddFamilyPortrait. The
// picture files' functions (tests/ui_album_manager_images.cpp), the image scaling and the message box are stand-ins; each
// function's own callee in the class is one too, or runs for real below it. The three sides and the comparison:
// ui_album_manager_fixture.h.
//
// Narrowed:
// - 0x60a20a (TakePicture) with cropToFrame: there is a capture window with its frame; the original uses both without a
//   check (window at 0x60a281, frame at 0x60a290). Only a running capture asks for it, and StartCapture has loaded the window.
// - 0x60a4e2, 0x609a7b: the settings service is there; the original uses it without a check (0x60a52a, 0x609abb).
// - 0x60d08d (SnapPicture): byte +1 of the flash's EffectsTransform (padding between [ebp-0x84] set at 0x60d238 and
//   [ebp-0x82] bumped at 0x60d23f after 0x360530 at 0x60d20f) that neither side sets is not compared.
#include "ui_album_manager_fixture.h"

#include "gz/cGZAny.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZIniFile.h"
#include "ts/EffectsTransform.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <iterator>
#include <random>

namespace album_camera_test {

using namespace album_fixture;

enum : unsigned {
    kFramework,
    kGlobals,
    kGameState,
    kHoodInfo,
    kSettings,
    kProperties,
    kSceneProperties,
    kServer,
    kScene,
    kWindow,
    kFrame,
    kParent,
    kGrabber,
    kPicture,
    kEffects,
    kSystem,
    kFlash,
    kNewFlash,
    kEvent,
    kSound,
    kObjects,
    kMarker,
    kCount,
    // The family portrait's, which needs none of the camera's.
    kServices = kScene,
    kThumbnails,
    kCas,
    kBackground,
    kThumbnail,
    kDrawing,
    kCanvas, // three
    kCanvasEnd = kCanvas + 3,
};
static_assert(kCount <= svcfx::kFakes && kCanvasEnd <= svcfx::kFakes);

struct Draw : Files {
    bool hasGlobals = true;
    bool hasGameState = true;
    bool hasHoodInfo = true;
    uint32_t kind = 1;
    bool hasSettings = true;
    bool hasProperty = true;
    uint32_t sizeChoice = 1;
    uint32_t qualityChoice = 1;
    bool effectsAllowed = true;
    bool hasScene = true;
    bool hasParent = true;
    bool hasFrame = true;
    bool createsGrabber = true;
    bool loadsPicture = true;
    bool createsFlash = true;
    bool hasSound = true;
    bool hasSection = false;
    bool hasObjects = true;
    bool hasMarker = true;
    bool hasModel = true;
    bool markerShown = true;
    uint32_t familyId = 5;
    bool hasServices = true;
    bool hasThumbnails = true;
} gDraw;

int32_t gFrameArea[4];
cGZRect gBounds;
unsigned gCanvases;

template <class T> T *As(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

void EvRect(const cGZRect *rect)
{
    if (!rect) return Ev(0);
    Ev(1);
    for (int32_t side : {rect->left, rect->top, rect->right, rect->bottom}) Ev(uint32_t(side));
}

uint32_t ClassObject(Obj *, uint32_t *a)
{
    unsigned fake = kCount;
    if (a[0] == 0x8c7aab73 && gDraw.createsGrabber) fake = kGrabber;
    if (a[0] == 0xcbc79579) fake = kEvent;
    if (a[0] == 0x0ae6320e) fake = kDrawing;
    if (a[0] == 0xc470d325) fake = kCanvas + gCanvases++;
    if (fake == kCount) return 0xabcd00;
    WriteOut(a[2], fake);
    return 0xabcd01;
}
uint32_t Service(Obj *, uint32_t *a)
{
    unsigned fake = kCount;
    if (a[1] == 0x6bb22f38 && gDraw.hasSettings) fake = kSettings;
    if (a[1] == 0x4bb0d269) fake = kSceneProperties;
    if (fake == kCount) return 0;
    WriteOut(a[2], fake);
    return 1;
}
void LogKey(uint32_t key) { EvChars(As<const GZServiceString>(key)->c_str()); }
uint32_t GetSetting(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    auto *const value = As<gz::AnyUint32>(a[1]);
    Ev(value->GetType());
    Ev(value->mValue);
    if (!gDraw.hasProperty) return 0xabcd00;
    value->mValue = *As<const GZServiceString>(a[0]) == "snapshotPictureSize" ? gDraw.sizeChoice : gDraw.qualityChoice;
    return 0xabcd01;
}
uint32_t GetSceneFlag(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    auto *const value = As<gz::AnyBoolean>(a[1]);
    Ev(value->GetType());
    Ev(value->mValue);
    if (!gDraw.hasProperty) return 0xabcd00;
    value->mValue = gDraw.effectsAllowed;
    return 0xabcd01;
}
uint32_t SetSceneFlag(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    Ev(As<gz::AnyBoolean>(a[1])->GetType());
    Ev(As<gz::AnyBoolean>(a[1])->mValue);
    return 1;
}
uint32_t FrameFace(Obj *, uint32_t *a)
{
    WriteOut(a[2], kFrame);
    return 1;
}
uint32_t CaptureScreen(Obj *, uint32_t *a)
{
    EvRect(As<const cGZRect>(a[5]));
    return 0;
}
uint32_t CreateFlash(Obj *, uint32_t *a)
{
    EvChars(As<const char>(a[0]));
    Ev(P(As<void>(a[1])) - P(gObject));
    Ev(Tag(*As<uint32_t>(a[1])));
    if (!gDraw.createsFlash) return 0xabcd00;
    WriteOut(a[1], kNewFlash);
    return 0xabcd01;
}
uint32_t PlaceFlash(Obj *, uint32_t *a)
{
    auto *const place = As<fx::EffectsTransform>(a[0]);
    Ev(place->flags);
    Ev(place->Version());
    uint32_t words[13];
    std::memcpy(words, &place->m, sizeof(words));
    for (uint32_t word : words) Ev(word);
    return 0;
}
uint32_t PostMessageTo(Obj *, uint32_t *a)
{
    auto *const message = As<cIGZMessage2Standard>(a[0]);
    Ev(message->GetType());
    Ev(message->HasData1());
    void *out = nullptr;
    Ev(message->GetString(cRZString::kGZIID_cIGZString, &out));
    auto *const text = static_cast<cIGZString *>(out);
    EvText(text);
    if (text) {
        Ev(text->Release());
        text->FromChar("the text the server's targets see");
    }
    return 1;
}
uint32_t FamilyThumbnail(Obj *, uint32_t *a)
{
    WriteOut(a[2], kThumbnail);
    return 1;
}
uint32_t DrawStretched(Obj *, uint32_t *a)
{
    EvRect(As<const cGZRect>(a[1]));
    EvRect(As<const cGZRect>(a[2]));
    return 0;
}

// The marker object's model, an object whose cIGZUnknown is a virtual base (nTSSG::cIObject): the calls the manager makes.
struct Model {
    void *const *table;
    const int32_t *bases;
    void *const *unknownTable;

    static void Log(uint32_t slot)
    {
        Ev(kMark | 0x40);
        Ev(slot);
    }
    static bool __fastcall TestOption(void *, void *, uint32_t option)
    {
        Log(128);
        Ev(option);
        return gDraw.markerShown;
    }
    static void __fastcall SetOption(void *, void *, uint32_t option, uint8_t on)
    {
        Log(96);
        Ev(option);
        Ev(on);
    }
    static void __fastcall InvalidateLastDetailFrame(void *, void *) { Log(117); }
    static void __fastcall Update(void *, void *) { Log(89); }
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(2);
        return 1;
    }
};
void *gModelSlots[129];
void *gModelUnknownSlots[3];
constexpr int32_t kModelBases[] = {-4, 4}; // from +4: the object, and the base at +8
Model gModel;

uint32_t MarkerModel(Obj *, uint32_t *a)
{
    if (!gDraw.hasModel) return 0;
    Model *const model = &gModel;
    std::memcpy(As<void>(a[2]), &model, 4);
    return 1;
}

void Configure()
{
    gCanvases = 0;
    gFrameArea[0] = 101;
    gFrameArea[1] = 52;
    gFrameArea[2] = 702;
    gFrameArea[3] = 507;
    gBounds = {3, 4, 503, 404};
    *GameAddress<uint32_t>(svcfx::kAppCell) = P(If(gDraw.hasGlobals, kGlobals));
    *GameAddress<uint32_t>(0x10f51b4) = P(If(gDraw.hasSound, kSound));
    F(kFramework).Set(3, "ddx", 0, &ClassObject);
    F(kFramework).Set(5, "ddx", 0, &Service);
    F(kGlobals).Set(22, "", If(gDraw.hasScene, kScene));
    F(kGlobals).Set(23, "", If(gDraw.hasGameState, kGameState));
    F(kGlobals).Set(26, "", If(gDraw.hasObjects, kObjects));
    F(kGameState).Set(6, "", If(gDraw.hasHoodInfo, kHoodInfo));
    F(kHoodInfo).Set(18, "", gDraw.kind);
    F(kSettings).Set(3, "", &F(kProperties));
    F(kProperties).Set(9, "xx", 0, &GetSetting);
    F(kSceneProperties).Set(3, "xx", 0, &SetSceneFlag);
    F(kSceneProperties).Set(9, "xx", 0, &GetSceneFlag);
    F(kServer).Set(4, "xd", 0, &PostMessageTo);
}

void ConfigureCamera()
{
    Configure();
    F(kScene).Set(21, "dddd", 0u);
    F(kScene).Set(22, "ddd", 0u);
    F(kScene).Set(23, "d", 0u);
    F(kScene).Set(24, "d", 0u);
    F(kWindow).Set(11, "", If(gDraw.hasParent, kParent));
    F(kWindow).Set(39, "d", If(gDraw.hasFrame, kFrame));
    F(kWindow).Set(45, "ddx", 0, &FrameFace);
    F(kFrame).Set(59, "", gFrameArea);
    F(kParent).Set(49, "", 1280u);
    F(kParent).Set(50, "", 769u);
    F(kGrabber).Set(15, "dddddx", 0, &CaptureScreen);
    F(kPicture).Set(12, "", &gBounds);
    F(kEffects).Set(14, "xx", 0, &CreateFlash);
    F(kSystem).Set(4, "", &F(kEffects));
    for (unsigned flash : {kFlash, kNewFlash}) {
        F(flash).Set(3, "d", 0u);
        F(flash).Set(10, "x", 0, &PlaceFlash);
    }
    F(kEvent).Set(5, "d", 0u);
    F(kEvent).Set(12, "dd", 0u);
    F(kSound).Set(12, "p", 1u);
    F(kObjects).Set(42, "d", If(gDraw.hasMarker, kMarker));
    F(kMarker).Set(9, "ddx", 0, &MarkerModel);
    gModelSlots[89] = reinterpret_cast<void *>(&Model::Update);
    gModelSlots[96] = reinterpret_cast<void *>(&Model::SetOption);
    gModelSlots[117] = reinterpret_cast<void *>(&Model::InvalidateLastDetailFrame);
    gModelSlots[128] = reinterpret_cast<void *>(&Model::TestOption);
    gModelUnknownSlots[2] = reinterpret_cast<void *>(&Model::Release);
    gModel = {gModelSlots, kModelBases, gModelUnknownSlots};
}

void ConfigurePortrait()
{
    Configure();
    F(kServices).Set(4, "", If(gDraw.hasThumbnails, kThumbnails));
    F(kThumbnails).Set(7, "ddx", 0, &FamilyThumbnail);
    F(kCas).Set(3, "", gDraw.familyId);
    for (unsigned canvas = kCanvas; canvas < kCanvasEnd; ++canvas) F(canvas).Set(3, "dddd", 1u);
    F(kDrawing).Set(17, "p", 0u);
    for (unsigned slot : {21, 22, 23, 24}) F(kDrawing).Set(slot, "d", 0u);
    F(kDrawing).Set(39, "pxx", 0, &DrawStretched);
}

// ---- the stand-ins ----

bool __cdecl StandLoadPicture(const char *path, uint32_t format, cIGZBuffer **out)
{
    Ev(kMark | 0x50);
    EvChars(path);
    Ev(format);
    Ev(TagOf(*out));
    if (!gDraw.loadsPicture) return false;
    WriteOut(P(out), format == 2 ? kBackground : kPicture);
    return true;
}
bool __cdecl StandSaveBitmap(cIGZBuffer *picture, const char *path, cGZRect bounds)
{
    Ev(kMark | 0x51);
    Ev(TagOf(picture));
    EvChars(path);
    EvRect(&bounds);
    return false;
}
bool __cdecl StandAddAlbumPicture(const char *path, const cGZRect *bounds, uint32_t quality, bool withKind)
{
    Ev(kMark | 0x52);
    EvChars(path);
    EvRect(bounds);
    Ev(quality);
    Ev(withKind);
    return false;
}
void __cdecl StandSketch(cIGZBuffer *picture)
{
    Ev(kMark | 0x53);
    Ev(TagOf(picture));
}
bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t mode)
{
    Ev(kMark | 0x54);
    Ev(TagOf(target));
    Ev(TagOf(source));
    Ev(mode);
    return true;
}
void __cdecl StandMessageBox(const cIGZString *text)
{
    Ev(kMark | 0x55);
    EvText(text);
    Ev(gObject[offsetof(cAlbumManager, mCameraHelpShown)]);
}
bool __fastcall StandHasSection(cRZIniFile *file, void *, const cIGZString *section)
{
    Ev(kMark | 0x56);
    EvText(file->GetPath());
    EvText(section);
    return gDraw.hasSection;
}
bool __fastcall StandSetIniString(cRZIniFile *file, void *, const cIGZString *section, const cIGZString *key,
                                  const cIGZString *value)
{
    Ev(kMark | 0x57);
    EvText(file->GetPath());
    EvText(section);
    EvText(key);
    EvText(value);
    return true;
}
uint32_t __fastcall StandContextId(nTSUI::cIAlbumManager *face, void *)
{
    Ev(kMark | 0x58);
    Ev(P(face) - P(gObject));
    return 0x1a2b3c;
}
bool __fastcall StandTakePicture(cAlbumManager *self, void *, const cIGZString *copyTo, uint32_t quality, uint32_t width,
                                 uint32_t height, bool cropToFrame)
{
    Ev(kMark | 0x59);
    Ev(P(self) - P(gObject));
    EvText(copyTo);
    for (uint32_t word : {quality, width, height, uint32_t(cropToFrame)}) Ev(word);
    return false;
}
bool __fastcall StandSnapPicture(cAlbumManager *self, void *, const cIGZString *copyTo, bool capturing, uint32_t quality,
                                 uint32_t size)
{
    Ev(kMark | 0x5a);
    Ev(P(self) - P(gObject));
    EvText(copyTo);
    for (uint32_t word : {uint32_t(capturing), quality, size}) Ev(word);
    return false;
}

struct Image : World {
    shape::StandIn loadPicture{0x75f4d6, &nTSUI::LoadPicture, &StandLoadPicture};
    shape::StandIn saveBitmap{0x75fdda, &nTSUI::SaveBitmap, &StandSaveBitmap};
    shape::StandIn addAlbumPicture{0x75f5b3, &nTSUI::AddAlbumPicture, &StandAddAlbumPicture};
    shape::StandIn sketch{0x76160b, &nTSUI::ApplySketchEffect, &StandSketch};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn messageBox{0x743e2d, &nTSUI::ShowMessageBox, &StandMessageBox};
    shape::StandIn hasSection{0x9c6a0e, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::HasSection), &StandHasSection};
    shape::StandIn setIniString{0x9c6bbc, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::SetString), &StandSetIniString};
    shape::StandIn contextId{0x60a85c, OurFaceBody(8, 15), &StandContextId};

    Image()
    {
        gFiles = &gDraw;
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kMessageServerCell, &F(kServer));
        globals.Set(0x10faf64, &F(kSystem));
        globals.Set(0x10f51b4, &F(kSound));
        globals.Set(0x10cc2a0, &F(kServices));
        globals.Set(0x10cc8ec, &F(kCas));
    }
};

// A path for a copy: none, an empty one or a real one.
struct CopyTo {
    cRZString text;
    const cIGZString *path;

    explicit CopyTo(std::mt19937 &rng)
    {
        const uint32_t kind = rng() % 4;
        if (kind >= 2) text.mString = "C:/somewhere else/the copy.bmp";
        path = kind ? &text : nullptr;
    }
};

void PrepareCapture(cAlbumManager &m, std::mt19937 &rng)
{
    if (rng() % 5) Hold(m.mCaptureWindow, kWindow);
    m.mCaptureActive = rng() % 4 != 0;
    m.mCaptureMode = rng() % 4;
    m.mCaptureArgument = rng() % 4 ? int32_t(rng() % 32) : int32_t(rng() % 2 * 0x10);
}

} // namespace album_camera_test

DIFF_TEST(AlbumManager_CameraEffects, 0x60cc60, 0x60a4e2, 0x609a7b)
{
    using namespace album_camera_test;
    Image image;
    RunSides(
        ctx, "AlbumManager_CameraEffects", 400,
        [](std::mt19937 &rng) {
            gDraw = Draw{};
            gDraw.hasGlobals = rng() % 8 != 0;
            gDraw.hasProperty = rng() % 4 != 0;
            gDraw.effectsAllowed = rng() % 5 != 0;
            gDraw.hasScene = rng() % 8 != 0;
            gDraw.hasParent = rng() % 8 != 0;
            gDraw.hasFrame = rng() % 8 != 0;
            ConfigureCamera();
        },
        &PrepareCapture,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            switch (rng() % 8) {
            case 0: b.push_back(ALBUM_MEMBER(bool, 0x60a4e2, EnableCameraEffects)); break;
            case 1: ALBUM_MEMBER(void, 0x609a7b, DisableCameraEffects); break;
            default: ALBUM_MEMBER(void, 0x60cc60, ApplyCameraEffects); break;
            }
        });
}

DIFF_TEST(AlbumManager_TakePicture, 0x60a20a)
{
    using namespace album_camera_test;
    Image image;
    RunSides(
        ctx, "AlbumManager_TakePicture", 300,
        [](std::mt19937 &rng) {
            gDraw = Draw{};
            gDraw.createsGrabber = rng() % 5 != 0;
            gDraw.loadsPicture = rng() % 4 != 0;
            ConfigureCamera();
        },
        &PrepareCapture,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const CopyTo copy(rng);
            const uint32_t quality = rng() % 101;
            const uint32_t width = 1 + rng() % 2000;
            const uint32_t height = rng() % 16 ? 1 + rng() % 2000 : 0x90000000u; // the size is unsigned
            const uint32_t cropToFrame = PushedFlag(rng, m.mCaptureWindow && rng() % 2 != 0);
            b.push_back(ALBUM_MEMBER(bool, 0x60a20a, TakePicture, copy.path, quality, width, height, cropToFrame));
        });
}

DIFF_TEST(AlbumManager_SnapPicture, 0x60d08d)
{
    using namespace album_camera_test;
    Image image;
    shape::StandIn takePicture(0x60a20a, &cAlbumManager::TakePicture, &StandTakePicture);
    RunSides(
        ctx, "AlbumManager_SnapPicture", 900,
        [](std::mt19937 &rng) {
            const uint32_t choices[] = {0, 1, 2, 3, 4, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff};
            gDraw = Draw{};
            gDraw.hasSettings = rng() % 8 != 0;
            gDraw.hasProperty = rng() % 6 != 0;
            gDraw.sizeChoice = choices[rng() % std::size(choices)];
            gDraw.qualityChoice = choices[rng() % std::size(choices)];
            gDraw.createsFlash = rng() % 4 != 0;
            gDraw.hasSound = rng() % 4 != 0;
            gDraw.exists = uint32_t(rng());
            gDraw.hasSection = rng() % 3 == 0;
            gDraw.hasGlobals = rng() % 12 != 0;
            gDraw.hasGameState = rng() % 6 != 0;
            gDraw.hasHoodInfo = rng() % 6 != 0;
            gDraw.kind = 1 + rng() % 3;
            ConfigureCamera();
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            PrepareCapture(m, rng);
            if (rng() % 2) Hold(m.mCameraFlash, kFlash);
            m.mCameraHelpShown = rng() % 3 == 0;
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const CopyTo copy(rng);
            const uint32_t capturing = PushedFlag(rng, rng() % 3 == 0);
            const uint32_t quality = rng() % 2 ? 0xffffffffu : rng() % 101;
            const uint32_t sizes[] = {0xffffffff, 0xffffffff, 0, 1, 2, 3, 0xfffffffe};
            const uint32_t size = sizes[rng() % std::size(sizes)];
            b.push_back(ALBUM_MEMBER(bool, 0x60d08d, SnapPicture, copy.path, capturing, quality, size));
        });
}

DIFF_TEST(AlbumManager_SnapPictureWithoutMarker, 0x60a962)
{
    using namespace album_camera_test;
    Image image;
    shape::StandIn snapPicture(0x60d08d, &cAlbumManager::SnapPicture, &StandSnapPicture);
    RunSides(
        ctx, "AlbumManager_SnapPictureWithoutMarker", 100,
        [](std::mt19937 &rng) {
            gDraw = Draw{};
            gDraw.hasObjects = rng() % 5 != 0;
            gDraw.hasMarker = rng() % 5 != 0;
            gDraw.hasModel = rng() % 5 != 0;
            gDraw.markerShown = rng() % 3 != 0;
            ConfigureCamera();
        },
        &PrepareCapture,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &) {
            const CopyTo copy(rng);
            const uint32_t quality = uint32_t(rng());
            const uint32_t size = uint32_t(rng());
            ALBUM_MEMBER(void, 0x60a962, SnapPictureWithoutMarker, copy.path, quality, size);
        });
}

DIFF_TEST(AlbumManager_AddFamilyPortrait, 0x608fa2)
{
    using namespace album_camera_test;
    Image image;
    RunSides(
        ctx, "AlbumManager_AddFamilyPortrait", 200,
        [&](std::mt19937 &rng) {
            gDraw = Draw{};
            gDraw.hasSettings = rng() % 8 != 0;
            gDraw.hasProperty = rng() % 6 != 0;
            gDraw.sizeChoice = rng() % 5;
            gDraw.loadsPicture = rng() % 6 != 0;
            gDraw.familyId = rng() % 3 ? uint32_t(rng()) : 0xffffffffu;
            gDraw.hasServices = rng() % 6 != 0;
            gDraw.hasThumbnails = rng() % 6 != 0;
            *GameAddress<uint32_t>(0x10cc2a0) = P(If(gDraw.hasServices, kServices));
            ConfigurePortrait();
        },
        [](cAlbumManager &, std::mt19937 &) {},
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_MEMBER(bool, 0x608fa2, AddFamilyPortrait));
        });
}
