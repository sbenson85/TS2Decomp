// nTSUI::cAlbumManager's camera: the pictures it takes, with their effects, and the portrait of a new family.
#include "ui/cAlbumManager.h"

#include "app/AppServices2.h"
#include "audio/cTSAudioEvent.h"
#include "cas/cTSCASSystem.h"
#include "gz/cGZAny.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "ifaces/GscObjectTable.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cObject.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSConfigurationChangeManager.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSRoutingAggregateHelpers.h" // AggregateRef
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cScreenGrabber.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

namespace nTSUI {
using namespace album;
namespace {

constexpr uint32_t kMsgPictureAdded = 0x6d067282; // sent by SnapPicture, with the picture's path

constexpr uint32_t kCaptureFrameId = 0x6d3388d3; // the child of the capture window that frames the picture
constexpr char kScreenshotFile[] = "Screenshot.bmp";
constexpr char kSnapshotFile[] = "Snapshot.bmp";
constexpr uint32_t kBitmapFormat = 5, kJpegFormat = 2; // of Gimex

// The camera's sizes and qualities, small to large.
constexpr cGZRect kPictureSizes[] = {{0, 0, 200, 150}, {0, 0, 400, 300}, {0, 0, 600, 450}};
constexpr uint32_t kPictureQualities[] = {20, 50, 90};
constexpr uint32_t kLastChoice = 2;
constexpr cGZRect kCaptureSize = {0, 0, 600, 450};

// The player's camera settings.
class CameraSettings {
public:
    CameraSettings() { as2::AcquireTestingService(mService); }
    ~CameraSettings() { mService.ReleaseObject(); }
    CameraSettings(const CameraSettings &) = delete;
    CameraSettings &operator=(const CameraSettings &) = delete;

    const cGZRect &PictureSize() const
    {
        uint32_t choice = 0;
        if (!Read("snapshotPictureSize", &choice)) return kPictureSizes[1];
        return kPictureSizes[std::clamp(int32_t(choice - 1), 0, int32_t(kLastChoice))];
    }
    // `otherwise` when the setting is missing.
    uint32_t PictureQuality(uint32_t otherwise) const
    {
        uint32_t choice = 0;
        if (!Read("snapshotPictureQuality", &choice)) return otherwise;
        return kPictureQualities[std::min(choice - 1, kLastChoice)];
    }

private:
    // The setting `name`: 1 to 3.
    bool Read(const char *name, uint32_t *choice) const
    {
        if (!mService.mObject) return false;
        gz::AnyUint32 value(0);
        const GZServiceString key(name);
        auto *const manager = static_cast<cIGZPropertyManagerString *>(mService.mObject);
        const bool found = manager->GetPropertySet()->GetPropertyValue(&key, &value);
        *choice = value.mValue;
        return found;
    }

    ScopedRef mService;
};

// The settings the scene's post-processing follows.
class SceneSettings {
public:
    SceneSettings() { AcquireSettingsService(&mService); }
    ~SceneSettings() { mService.ReleaseObject(); }
    SceneSettings(const SceneSettings &) = delete;
    SceneSettings &operator=(const SceneSettings &) = delete;

    bool GetFlag(const char *name, bool otherwise) const
    {
        gz::AnyBoolean value(otherwise);
        const GZServiceString key(name);
        Properties()->GetPropertyValue(&key, &value);
        return value.mValue;
    }
    void EnablePostProcessing(bool enabled) const
    {
        const GZServiceString key("enablePostProcessing");
        gz::AnyBoolean value(enabled);
        Properties()->SetProperty(&key, &value);
    }

private:
    cIGZPropertySetString *Properties() const { return static_cast<cIGZPropertySetString *>(mService.mObject); }

    ScopedRef mService;
};

void PlayShutterSound()
{
    if (!GetCachedSoundProbe()) return;
    cRZAutoRefCount<cITSAudioEvent> event;
    GZCOM()->GetClassObject(0xcbc79579, cITSAudioEvent::kIid, event.AsPPVoid());
    event->SetEventId(0xea451903);
    event->SetUint32(0x0bd63077, StringKeyParser::Crc24("ui_camera_photo", true) | 0xff000000);
    event->SetUint32(0x6bd63081, 0);
    event->SetUint32(0xac5b5b4f, 0);
    event->SetUint32(0x8bd63087, 5);
    event->SetUint32(0x8bd63096, 0);
    static_cast<cIGZSndSys *>(GetCachedSoundProbe())->QueueEvent(event.Get());
}

void ShowFlash(cRZAutoRefCount<cITSVisualEffect> &flash)
{
    auto *const effects = static_cast<cITSEffectsManager *>(GetCachedCommonSystem()->GetEffectsManager());
    if (!effects->CreateVisualEffect("flashCam", flash.AsPPVoid())) return;
    fx::EffectsTransform place{};
    place.Reset();
    place.translation = {24.0f, 24.0f, 0.0f};
    place.flags |= fx::EffectsTransform::kTranslated;
    ++place.Version();
    flash->UpdateFrom(&place);
    flash->StartEffect(0);
}

// The camera's help text, once for each album. AlbumHelpHistory.inf in the user's folder has a section for each album
// that had it.
void ShowCameraHelp(cAlbumManager &manager)
{
    const cRZString path = Joined(manager.mUserDirectory, "AlbumHelpHistory.inf");
    if (!cRZFile::PathExists(path)) PathCreateOrTouch(&path, false);
    cRZString section;
    section.Sprintf("%08lx", manager.GetContextAlbumId());
    cRZIniFile history(path);
    if (history.HasSection(section)) return;

    cRZString text(TableText(0xa9, 0x2c).ToChar());
    if (TSGlobals() && TSGlobals()->GetGameStateController()) {
        cITSNeighborhoodInfo *const neighborhood = GlobalGameState()->GetNeighborhoodInfo();
        if (neighborhood && neighborhood->GetKind() == 2) text.mString = TableText(0xcb, 1).ToChar();
    }
    ShowMessageBox(&text);
    history.SetString(section, cRZString("HelpHistory"), cRZString("1"));
}

int32_t WidthOf(const cGZRect &rect) { return rect.right - rect.left; }
int32_t HeightOf(const cGZRect &rect) { return rect.bottom - rect.top; }

// A new buffer of the rectangle's size.
void MakeCanvas(cRZAutoRefCount<cIGZBuffer> &canvas, const cGZRect &size)
{
    constexpr uint32_t kFormat = 9; // 32 bits a pixel
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, canvas.AsPPVoid());
    canvas->Init(uint32_t(WidthOf(size)), uint32_t(HeightOf(size)), kFormat, ColorFormatBits(kFormat));
}

} // namespace

// ---- the camera ----

bool cAlbumManager::EnableCameraEffects()
{
    const SceneSettings settings;
    const bool enabled = settings.GetFlag("CameraSpecialEventEnabled", true);
    if (enabled) settings.EnablePostProcessing(true);
    return enabled;
}

void cAlbumManager::DisableCameraEffects()
{
    const SceneSettings settings;
    settings.EnablePostProcessing(false);
}

void cAlbumManager::ApplyCameraEffects()
{
    if (!mCaptureActive) return;
    if (!(mCaptureArgument & ~kEffectSketch)) return DisableCameraEffects();
    if (!EnableCameraEffects() || !TSGlobals()) return;
    auto *const scene = static_cast<cITSConfigurationChangeManager *>(TSGlobals()->GetConfigurationChangeManager());
    if (!scene) return;

    if (mCaptureArgument & kEffectBloom) scene->SetBloomParams(1.0f, 1.0f, 1.0f, 1.0f);
    if (mCaptureArgument & kEffectFilmGrain) scene->SetFilmGrainParam(0.5f);
    if (mCaptureArgument & kEffectLetterbox) scene->SetLetterboxParam(0.25f);
    if (!(mCaptureArgument & kEffectVignette) || !mCaptureWindow || !mCaptureWindow->GetParent()) return;
    // Around the middle of the frame, as a part of the screen.
    if (auto *const frame = As<cIGZWin>(mCaptureWindow->GetChildWindowFromIDRecursive(kCaptureFrameId))) {
        const int32_t *const area = frame->GetScreenAreaPtr();
        const int32_t centerX = (area[0] + area[2]) / 2;
        const int32_t centerY = (area[1] + area[3]) / 2;
        const auto screenWidth = float(As<cIGZWin>(mCaptureWindow->GetParent())->GetWidth());
        const auto screenHeight = float(As<cIGZWin>(mCaptureWindow->GetParent())->GetHeight());
        scene->SetVignetteParams(float(centerX) / screenWidth, float(centerY) / screenHeight, 1.0f);
    }
}

bool cAlbumManager::TakePicture(const cIGZString *copyTo, uint32_t quality, uint32_t width, uint32_t height,
                                bool cropToFrame)
{
    cRZAutoRefCount<cITSScreenGrabber> grabber;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(0x8c7aab73, cITSScreenGrabber::kIid, grabber.AsPPVoid()))) {
        ApplyCameraEffects();
        const float ratio = float(height) / float(width);
        if (cropToFrame) {
            cRZAutoRefCount<cIGZWin> frame;
            mCaptureWindow->GetChildInterfaceRecursive(kCaptureFrameId, cIGZWin::kIid, frame.AsPPVoid());
            const int32_t *const area = frame->GetScreenAreaPtr();
            const cGZRect crop = {area[0], area[1], area[2], area[3]};
            grabber->CaptureScreen(width, height, 1, 0, ratio, &crop);
        } else {
            grabber->CaptureScreen(width, height, 0, 1, ratio, nullptr);
        }
        DisableCameraEffects();
    }

    // The grabber leaves the screen in one file; the finished picture goes into another.
    const cRZString screenshot = Joined(mUserDirectory, kScreenshotFile);
    const cRZString snapshot = Joined(mUserDirectory, kSnapshotFile);
    cRZAutoRefCount<cIGZBuffer> picture;
    if (LoadPicture(screenshot.ToChar(), kBitmapFormat, picture.AsOut())) {
        picture->GetBoundsPtr(); // asked for and not used
        if (mCaptureActive && (mCaptureArgument & kEffectSketch)) ApplySketchEffect(picture.Get());
        SaveBitmap(picture.Get(), snapshot.ToChar(), *picture->GetBoundsPtr());
        if (!cropToFrame) AddAlbumPicture(snapshot.ToChar(), picture->GetBoundsPtr(), quality, false);
    }
    if (copyTo) cRZFile::CopyPath(snapshot, *copyTo, 1);
    return true;
}

bool cAlbumManager::SnapPicture(const cIGZString *copyTo, bool capturing, uint32_t quality, uint32_t size)
{
    const bool forAlbum = !copyTo || !copyTo->Strlen();
    mSelectedContextId = GetContextAlbumId();
    if (forAlbum && (!capturing || mCaptureMode == 1 || (mCaptureMode == 2 && !(mCaptureArgument & kEffectSketch)))) {
        PlayShutterSound();
        ShowFlash(mCameraFlash);
    }

    cGZRect bounds = kCaptureSize;
    const CameraSettings settings;
    if (capturing) {
        quality = kBestQuality;
    } else {
        bounds = size == kPlayersChoice ? settings.PictureSize() : kPictureSizes[std::min(size, kLastChoice)];
        if (quality == kPlayersChoice) quality = settings.PictureQuality(kPlayersChoice);
        if (forAlbum && !mCameraHelpShown) {
            ShowCameraHelp(*this);
            mCameraHelpShown = true;
        }
    }
    TakePicture(copyTo, quality, uint32_t(WidthOf(bounds)), uint32_t(HeightOf(bounds)), capturing);

    if (forAlbum) {
        const cRZString snapshot = Joined(mUserDirectory, kSnapshotFile);
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgPictureAdded);
        message->SetString(new cRZString(snapshot));
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    }
    return true;
}

void cAlbumManager::SnapPictureWithoutMarker(const cIGZString *copyTo, uint32_t quality, uint32_t size)
{
    // UNKNOWN (0x60a962, the only reader): which object has this GUID. Its model's option 6 is off while the picture is
    // taken.
    constexpr uint32_t kMarkerGuid = 0xf37e5ae0;
    constexpr uint32_t kModelClassId = 0xfa1c39f7;
    constexpr uint32_t kMarkerOption = 6;

    if (ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable()) {
        if (auto *const marker = As<cITSObject>(objects->FindObjectWithGuid(kMarkerGuid))) {
            routing::AggregateRef<nTSSG::cIObject> model;
            marker->QueryComponent(kModelClassId, nTSSG::cIObject::kIid, model.AsPPVoid());
            if (model && model->TestOption(kMarkerOption)) {
                model->SetOption(kMarkerOption, 0);
                model->InvalidateLastDetailFrame();
                model->Update();
                SnapPicture(copyTo, mCaptureActive, quality, size);
                model->SetOption(kMarkerOption, 1);
                return;
            }
        }
    }
    SnapPicture(copyTo, mCaptureActive, quality, size);
}

bool cAlbumManager::AddFamilyPortrait()
{
    const CameraSettings settings;
    const cGZRect full = settings.PictureSize();
    cRZAutoRefCount<cIGZBuffer> background;
    if (!LoadPicture(Joined(mUserDirectory, "CAS_auto_bg.jpg").ToChar(), kJpegFormat, background.AsOut())) return false;
    cRZAutoRefCount<cIGZBuffer> scaledBackground;
    MakeCanvas(scaledBackground, full);
    ui_image::ResampleBuffer(scaledBackground.Get(), background.Get(), 0);

    cRZAutoRefCount<cIGZBuffer> thumbnail;
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (services && services->GetService3()) {
        auto *const cas = CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
        const uint32_t familyId = cas->GetEditedSimId(); // of the family, while Create-A-Family runs
        if (familyId != 0xffffffff) {
            auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());
            thumbnails->GetFamilyThumbnail(familyId, cIGZBuffer::kIid, thumbnail.AsPPVoid());
        }
    }
    const cGZRect square = {0, 0, full.bottom, full.bottom};
    cRZAutoRefCount<cIGZBuffer> portrait;
    MakeCanvas(portrait, square);
    ui_image::ResampleBuffer(portrait.Get(), thumbnail.Get(), 0);

    // The portrait in the middle of the background.
    cRZAutoRefCount<cIGZBuffer> canvas;
    MakeCanvas(canvas, full);
    cRZAutoRefCount<cIGZDrawContext> drawing;
    GZCOM()->GetClassObject(0x0ae6320e, cIGZDrawContext::kIid, drawing.AsPPVoid());
    drawing->SetTarget(canvas.Get());
    drawing->SetBlendMode(cIGZDrawContext::kBlendNone);
    drawing->DrawTextureStretched(scaledBackground.Get(), &full, &full);
    const int32_t margin = (WidthOf(full) - WidthOf(square)) / 2;
    const cGZRect target = {square.left + margin, square.top, square.right + margin, square.bottom};
    drawing->SetBlendMode(cIGZDrawContext::kBlendAlpha);
    drawing->SetTextureModulate(1);
    drawing->SetPremultipliedAlpha(1);
    drawing->SetColor(0xffffffff);
    drawing->DrawTextureStretched(portrait.Get(), &square, &target);

    const cRZString snapshot = Joined(mUserDirectory, kSnapshotFile);
    SaveBitmap(canvas.Get(), snapshot.ToChar(), full);
    AddAlbumPicture(snapshot.ToChar(), &full, kBestQuality, false);
    return true;
}

} // namespace nTSUI
