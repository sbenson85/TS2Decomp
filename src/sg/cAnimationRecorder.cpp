// nTSSG::cAnimationRecorder (lanes 261128c, 261128f: Start, its codec settings parser and codec list).
#include "sg/cAnimationRecorder.h"

#include "app/AppInit.h"      // appinit::GetAppOptionText
#include "app/AppServices2.h" // as2::ConvertStringFrom
#include "app/SpecialFolders.h" // folders::EnsureDirectory
#include "game/game.h"
#include "game/import_slots.h"
#include "game/original.h"
#include "gz/GraphicModeSearch.h" // FindClosestColorFormat
#include "gz/GraphicServices.h"   // GetCurrentDeviceCached
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cFileParser.h"       // nGZCommandParser::ResetStopwatch
#include "gz/cGZEventReflector.h" // cIGZEventReflector, ReleaseIteratorRange
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "rz/PathFileOps.h"      // PathDelete
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"  // GetCachedMessageServer
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB (the main toolbar)
#include "rz/cRZStopwatch.h"    // cRZStopwatch::Stop
#include "rz/StringKeyParser.h"  // ParseNumber, cRZStringHelpers
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/TextureDescription.h" // AdjustTextureSize
#include "sg/cICustomAnimTimer2.h"
#include "sg/cImageReadback.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

#pragma comment(linker, "/alternatename:_AN_cAnimationRecorder_Constructor=??0cAnimationRecorder@nTSSG@@QAE@XZ")

namespace nTSSG {

namespace {

// The import address table slots the original's calls read (through the image's jump stubs 0x859f46-0x859f94).
constexpr IatSlot kIatAVIFileExit = &ts2_rva_d9a070, kIatAVIFileRelease = &ts2_rva_d9a074,
                  kIatAVIStreamRelease = &ts2_rva_d9a068, kIatAVIStreamWrite = &ts2_rva_d9a06c,
                  kIatICClose = &ts2_rva_d9a448, kIatICSeqCompressFrameEnd = &ts2_rva_d9a454,
                  kIatICSeqCompressFrame = &ts2_rva_d9a464, kIatICCompressorFree = &ts2_rva_d9a45c;

HRESULT StreamWrite(PAVISTREAM stream, LONG start, LONG samples, void *data, LONG bytes, DWORD flags)
{
    return ImportSlot<decltype(&::AVIStreamWrite), kIatAVIStreamWrite>()(stream, start, samples, data, bytes, flags,
                                                                         nullptr, nullptr);
}

// The ini's default output directory and file name prefix.
constexpr const char *kDefaultBaseName = "movie", *kDefaultDirectory = "Movies";

// The system service's slots the recorder calls (sg/SgSystemService.h: the state service).
cITSSGSystemRecorderView *SystemService()
{
    return static_cast<cITSSGSystemRecorderView *>(GetCachedStateService());
}

// The game clock handed back to real time (Pause, Stop): the scene's fixed step cleared, and the clock reset to its
// ticks (dropping the override time), left running when it was.
void ReleaseGameClock()
{
    cITSSGSystemRecorderView *const system = SystemService();
    system->SetFixedStep(0);
    cICustomAnimTimer2 *const clock = system->GetAnimTimer();
    const int32_t ticks = clock->GetTicks();
    const bool running = clock->IsRunning();
    clock->Reset(ticks);
    if (running) clock->Start();
}

// The range's copy constructor (0x167180): the cursor cloned and counted, then the ends counted (as in
// sg/cRenderTargetTexture.cpp).
nGZGraphic4::cPixelFormatRange CopyRange(const nGZGraphic4::cPixelFormatRange &range)
{
    nGZGraphic4::cPixelFormatRange copy;
    copy.mCurrent = range.mCurrent->Clone();
    if (copy.mCurrent) copy.mCurrent->AddRef();
    copy.mBegin = range.mBegin;
    if (copy.mBegin) copy.mBegin->AddRef();
    copy.mEnd = range.mEnd;
    if (copy.mEnd) copy.mEnd->AddRef();
    return copy;
}

constexpr uint32_t kUsageColour = 7;     // the usage word asked of the display's colour formats
constexpr int32_t kCaptureBits = 0x18;   // 24-bit colour, no alpha

// Start's import slots.
constexpr IatSlot kIatAVIFileInit = &ts2_rva_d9a07c, kIatAVIFileOpenA = &ts2_rva_d9a078,
                  kIatAVIFileCreateStreamA = &ts2_rva_d9a084, kIatAVIStreamSetFormat = &ts2_rva_d9a080,
                  kIatICOpen = &ts2_rva_d9a458, kIatICSendMessage = &ts2_rva_d9a44c, kIatICGetInfo = &ts2_rva_d9a460,
                  kIatICSeqCompressFrameStart = &ts2_rva_d9a450;

// VideoCapture.ini's names: the [Config] section's keys and the [Codecs] section.
constexpr const char *kConfigSection = "Config", *kAllowAntialiasingKey = "AllowAntialiasing",
                     *kFilenameBaseKey = "FilenameBase", *kFolderKey = "Folder", *kPreferredCodecKey = "PreferredCodec",
                     *kAudioCaptureKey = "AudioCapture", *kNoFillFramesKey = "NoFillFrames",
                     *kAudioRateDivisorKey = "AudioRateDivisor", *kAudioStereoOutputKey = "AudioStereoOutput",
                     *kCodecsSection = "Codecs";
// The options' settings names: quality (1-4, 4 uncompressed), size (1-3), audio on.
constexpr const char *kQualitySetting = "videoCaptureQuality", *kSizeSetting = "videoCaptureSize",
                     *kAudioOnSetting = "videoCaptureAudioOn";
constexpr uint32_t kUncompressedQuality = 4;
// The default preferred codec is 'VP60'.
constexpr uint32_t kVp60 = 0x30365056, kVp61 = 0x31365056, kDefaultCodec = kVp60;
constexpr uint32_t kYv12 = 0x32315659;
constexpr uint32_t kCodecStateBytes = 0x870; // the VP6 codecs' state block (ICM_GETSTATE / ICM_SETSTATE)
// The tables by quality index (codec quality, data rate, name) and size index (width and height pairs, name).
constexpr uint32_t kQualityTable[4] = {5000, 7500, 10000, 10000};
constexpr uint32_t kRateTable[4] = {75, 150, 300, 600};
constexpr uint32_t kSizeTable[3][2] = {{160, 120}, {320, 240}, {640, 480}};
constexpr const char *kSizeNames[3] = {"Small", "Medium", "Large"};
constexpr const char *kQualityNames[4] = {"Low", "Medium", "High", "High"};
constexpr char kListDelimiter = ','; // joins setting lists
// App options: the ini's directory, and the movies directory a Folder key is put under.
constexpr uint32_t kIniDirectoryOption = 0xade2e3ba, kDirectoryOption = 0x2bcfce83;
// The no-codec message's strings (table 0xa9 of the group's text resources) and the quality-changed message.
constexpr uint16_t kStringTable = 0xa9, kNoCodecTitle = 0x2a, kNoCodecText2 = 0x59, kNoCodecText1 = 0x5a;
constexpr uint32_t kStringGroup = 0x7fa7dc7c, kStringType = 0x2026960b;
constexpr uint32_t kQualityChangedMessage = 0x0dd0342c;
// The device events' reflector class (Start reflects the device's events to the recorder's message face).
constexpr uint32_t kReflectorClass = 0xad6c43e8, kReflectorIid = 0xad6c43f1;

LRESULT SendCodec(HIC hic, UINT message, DWORD_PTR a, DWORD_PTR b)
{
    return ImportSlot<decltype(&::ICSendMessage), kIatICSendMessage>()(hic, message, a, b);
}

HRESULT CreateStream(PAVIFILE file, PAVISTREAM *stream, AVISTREAMINFOA *info)
{
    return ImportSlot<decltype(&::AVIFileCreateStreamA), kIatAVIFileCreateStreamA>()(file, stream, info);
}

// A string of the game's text resources on the stack.
struct LocalTSString {
    union {
        cTSString t;
    };
    explicit LocalTSString(uint16_t entry) { t.Construct(kStringTable, entry, kStringGroup, kStringType); }
    LocalTSString(const LocalTSString &) = delete;
    LocalTSString &operator=(const LocalTSString &) = delete;
    ~LocalTSString() { t.Destruct(); }
};

void TrimBoth(cRZString &text) { reinterpret_cast<cRZIniStringHelpers *>(&text)->TrimBoth(); }

// The cRZString split 0x1ad622 (as src/gz/LoadUIScript.cpp): the text before the first `delimiter` into `head`, removed
// from `text` with the delimiter; without one, all of `text` moves to `head`. True when a delimiter was found.
bool SplitAt(std::string &text, char delimiter, std::string &head)
{
    const size_t at = text.find(delimiter);
    if (at == std::string::npos) {
        head.erase(0);
        text.swap(head);
        return false;
    }
    head.assign(text, 0, at);
    text.erase(0, at + 1);
    return true;
}

// The settings service (the framework's 0x0ac1887e, as its property manager face 0x6bb22f38), released at scope end.
struct SettingsRef {
    void *mObject = nullptr;
    SettingsRef()
    {
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(0x0ac1887e, cIGZPropertyManagerString::kIid,
                                                                      &mObject);
    }
    SettingsRef(const SettingsRef &) = delete;
    SettingsRef &operator=(const SettingsRef &) = delete;
    ~SettingsRef()
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
    }
    cIGZPropertySetString *Set() { return static_cast<cIGZPropertyManagerString *>(mObject)->GetPropertySet(); }
};

// A 1-based choice of the options (the setting `nameCell`) as an index 0..last; `index` when the setting is not there.
uint32_t SettingIndex(SettingsRef &settings, const char *name, uint32_t last, uint32_t index)
{
    GZServiceString key(name);
    gz::AnyUint32 value{0};
    if (settings.Set()->GetPropertyValue(&key, &value)) {
        int32_t chosen = static_cast<int32_t>(value.mValue - 1);
        if (chosen < 0) chosen = 0;
        index = static_cast<uint32_t>(chosen) > last ? last : static_cast<uint32_t>(chosen);
    }
    return index;
}

// A new counted standard message (null when the allocation fails).
cIGZMessage2Standard *NewMessage()
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    return message;
}

} // namespace

cAnimationRecorder::cAnimationRecorder()
{
    mBaseName.value.mString.assign(kDefaultBaseName);
    mDirectory.value.mString.assign(kDefaultDirectory);
    mAudioBuffer.resize(kAudioBytes);
    std::memset(&mCompVars, 0, sizeof(mCompVars));
}

cAnimationRecorder::~cAnimationRecorder() noexcept = default;

cAnimationRecorder *__cdecl cAnimationRecorder::Create()
{
    return new (std::nothrow) cAnimationRecorder; // null when the allocation fails, as the original checks
}

bool cAnimationRecorder::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1:
    case kIid:
        *ppv = static_cast<cIAnimationRecorder *>(this);
        break;
    case kMessageTargetIid:
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

uint32_t cAnimationRecorder::Release()
{
    if (mRefCount == 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cAnimationRecorder::Start(const int32_t *, int32_t, const cRZString *)
{
    if (mStarted) return true;
    mFramesWritten = 0;
    mAudioPosition = 0;
    // A failed AVI or codec step: its status, everything let go.
    auto fail = [this](HRESULT result) {
        mStatus = AviErrorToStatus(result);
        Stop();
        return false;
    };

    // VideoCapture.ini in the directory of the app option 0xade2e3ba.
    cRZString iniPath;
    appinit::GetAppOptionText(kIniDirectoryOption, &iniPath, 1, 1, 0xffffffffu);
    iniPath.mString += "VideoCapture.ini";
    cRZIniFile ini(*iniPath.AsInterface());
    cRZString value;
    auto lookup = [&](const char *key) {
        cRZString section(kConfigSection);
        cRZString name(key);
        return ini.cRZIniFile::GetString(*section.AsInterface(), *name.AsInterface(), value.AsInterface()); // directly
    };

    // A multisampled device records only when the ini allows it (a missing key allows it).
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (device && device->GetSettings().mMultisampleType != 0) {
        if (lookup(kAllowAntialiasingKey) && StringKeyParser::ParseNumber(value.mString.c_str()) == 0) {
            mStatus = 4;
            Stop();
            return false;
        }
    }

    // The file name: <Folder>/<FilenameBase>NNN.avi, the first unused number (up to 999999).
    if (lookup(kFilenameBaseKey)) as2::ConvertStringFrom(value.AsInterface(), -1, mBaseName.value.AsInterface());
    if (lookup(kFolderKey)) {
        cRZString folder;
        as2::ConvertStringFrom(value.AsInterface(), -1, folder.AsInterface());
        appinit::GetAppOptionText(kDirectoryOption, &mDirectory.value, 1, 0, 0xffffffffu);
        mDirectory.value.mString += folder.mString + '/';
        cRZFileName::NormaliseSeparators(&mDirectory.value, '/');
    }
    folders::EnsureDirectory(&mDirectory.value);
    int32_t number = 0;
    do {
        mFileName.value.AsInterface()->Sprintf("%s%s%0.3ld.avi", mDirectory.value.mString.c_str(),
                                               mBaseName.value.mString.c_str(), number);
    } while (cRZFile::PathExists(*mFileName.value.AsInterface()) && ++number < 999999);

    // The preferred codec (its fcc kept for CollectCodec) first in the codec list.
    uint32_t &preferred = cAnimationRecorder::PreferredCodec();
    if (lookup(kPreferredCodecKey)) {
        std::memcpy(&preferred, value.mString.c_str(), sizeof(preferred));
    } else {
        preferred = kDefaultCodec;
    }
    mList.push_front(preferred);

    // The options' quality (1-4) and size (1-3) choices, as indices (defaults 1 and 1).
    SettingsRef settings;
    uint32_t quality = 1, size = 1;
    if (settings.mObject) quality = SettingIndex(settings, kQualitySetting, 3, quality);
    mQuality = kQualityTable[quality];
    if (settings.mObject) size = SettingIndex(settings, kSizeSetting, 2, size);
    mKeyInterval = 5;
    mDataRate = kRateTable[quality];
    uint32_t width = kSizeTable[size][0];
    uint32_t height = kSizeTable[size][1];

    // The codec settings: the global ones, then the size's, the quality's and the pair's, joined by the list delimiter.
    const char *const sizeName = kSizeNames[size];
    const char *const qualityName = kQualityNames[quality];
    std::string settingsText;
    if (lookup("GlobalSettings")) settingsText.assign(value.mString);
    auto addSettings = [&](const std::string &key) {
        if (!lookup(key.c_str())) return;
        if (!settingsText.empty()) settingsText.append(1, kListDelimiter);
        settingsText.append(value.mString);
    };
    addSettings(std::string(sizeName) + "Settings");
    addSettings(std::string(qualityName) + "QualitySettings");
    addSettings(std::string(sizeName) + qualityName + "Settings");
    uint8_t codecState[kCodecStateBytes]; // ORIGINAL-BUG: written before it is cleared (only the codec's copy is used)
    ParseCodecSettings(settingsText.c_str(), codecState, &width, &height, &mFramesPerSecond, &mDataRate, &mKeyInterval);
    if (mFramesPerSecond == 0) mFramesPerSecond = 1;

    // Audio: the ini's switch, overridden by the options'; the fill frames, the rate divisor and the stereo switch.
    if (lookup(kAudioCaptureKey)) {
        TrimBoth(value);
        if (value.mString[0] == '0') mAudioCapture = false;
    }
    if (settings.mObject) {
        GZServiceString key(kAudioOnSetting);
        gz::AnyBoolean on{false};
        if (settings.Set()->GetPropertyValue(&key, &on)) mAudioCapture = on.mValue != 0;
    }
    if (lookup(kNoFillFramesKey)) {
        TrimBoth(value);
        if (!value.mString.empty()) mNoFillFrames = value.mString[0] != '0';
    }
    if (lookup(kAudioRateDivisorKey)) {
        TrimBoth(value);
        if (!value.mString.empty()) mChannels = StringKeyParser::ParseNumber(value.mString.c_str());
    }
    // The divisor rounded down to a power of two, 1 to 4.
    uint32_t bit = 0x80000000u;
    while (bit && !(mChannels & bit)) bit >>= 1;
    mChannels = bit;
    if (mChannels == 0) mChannels = 1;
    if (mChannels > 4) mChannels = 4;
    if (lookup(kAudioStereoOutputKey)) {
        TrimBoth(value);
        if (!value.mString.empty()) mStereo = value.mString[0] != '0';
    }
    {
        cRZString codecs(kCodecsSection);
        ini.ForEachKey(*codecs.AsInterface(), &CollectCodec, &mList);
    }
    // Without audio the game clock follows the capture: one frame's milliseconds per frame.
    mFixedStep = mAudioCapture ? 0
                               : static_cast<uint32_t>(static_cast<int64_t>(
                                     1000.0f / static_cast<float>(static_cast<double>(mFramesPerSecond))));

    // The capture size: the chosen size within the back buffer's, a multiple of 8.
    if (!device || !device->IsDeviceReady()) {
        mStatus = 1;
        return false;
    }
    // The back buffer is taken as a surface without asking for the interface, and not released (as the original).
    auto *const backBuffer = static_cast<nGZGraphic4::cISurface *>(static_cast<void *>(device->GetBackBuffer(0)));
    const uint32_t bufferWidth = backBuffer->GetWidth();
    mWidth = (width < bufferWidth ? width : bufferWidth) & ~7u;
    const uint32_t bufferHeight = backBuffer->GetHeight();
    mHeight = (height < bufferHeight ? height : bufferHeight) & ~7u;

    // The AVI file, replacing any file of the name.
    ImportSlot<decltype(&::AVIFileInit), kIatAVIFileInit>()();
    mAviInited = true;
    cRZString fileName(mFileName.value);
    RZText::ConvertStringToString(*mFileName.value.AsInterface(), *fileName.AsInterface(), -1);
    PathDelete(mFileName.value.AsInterface());
    HRESULT result = ImportSlot<decltype(&::AVIFileOpenA), kIatAVIFileOpenA>()(&mFile, fileName.mString.c_str(),
                                                                               OF_CREATE, nullptr);
    if (result != 0) return fail(result);

    // The video stream, with the first codec of the list the file takes.
    AVISTREAMINFOA video;
    std::memset(&video, 0, sizeof(video));
    video.fccType = streamtypeVIDEO;
    video.dwScale = 1;
    video.dwRate = mFramesPerSecond;
    video.dwQuality = 0xffffffffu;
    video.rcFrame.right = static_cast<LONG>(mWidth);
    video.rcFrame.bottom = static_cast<LONG>(mHeight);
    auto node = mList.begin();
    for (; node != mList.end(); ++node) {
        video.fccHandler = *node;
        result = CreateStream(mFile, &mVideoStream, &video);
        if (result == 0) break;
    }
    if (node == mList.end()) return fail(result); // an empty list fails with result 0 (status 0)

    // The frame formats offered to the codecs: bottom-up 24-bit rows, or YV12 planes.
    gz::AnyUint32 chosenQuality{0};
    {
        GZServiceString key(kQualitySetting);
        // ORIGINAL-BUG: the settings service is used here without a null check.
        settings.Set()->GetPropertyValue(&key, &chosenQuality);
    }
    BITMAPINFOHEADER rgb = {sizeof(BITMAPINFOHEADER), static_cast<LONG>(mWidth), static_cast<LONG>(mHeight), 1, 24,
                            BI_RGB, ((mWidth + 1) * 3 & ~3u) * mHeight, 0, 0, 0, 0};
    BITMAPINFOHEADER yuv = {sizeof(BITMAPINFOHEADER), static_cast<LONG>(mWidth), static_cast<LONG>(mHeight), 1, 12,
                            kYv12, (mHeight * mWidth * 3) >> 1, 0, 0, 0, 0};
    mReadback.Assign(new (std::nothrow) cImageReadback);
    if (!mReadback->Begin(mWidth, mHeight)) return false;
    const bool yuvReadback = mReadback->IsMode1();
    std::memset(&mCompVars, 0, sizeof(mCompVars));

    // The codec: the first of the list that opens and takes one of the formats (YV12 first when the readback makes it).
    // Quality 4 ("uncompressed") skips the search.
    if (chosenQuality.mValue != kUncompressedQuality) {
        mCompVars.lKey = static_cast<LONG>(mKeyInterval);
        mCompVars.cbSize = sizeof(mCompVars);
        mCompVars.dwFlags = ICMF_COMPVARS_VALID;
        mCompVars.fccType = ICTYPE_VIDEO;
        auto codec = mList.begin();
        for (; codec != mList.end(); ++codec) {
            mCompVars.fccHandler = *codec;
            HIC const hic = ImportSlot<decltype(&::ICOpen), kIatICOpen>()(ICTYPE_VIDEO, *codec, ICMODE_COMPRESS);
            if (!hic) continue;
            if (!yuvReadback || SendCodec(hic, ICM_COMPRESS_QUERY, reinterpret_cast<DWORD_PTR>(&yuv), 0) != 0) {
                if (SendCodec(hic, ICM_COMPRESS_QUERY, reinterpret_cast<DWORD_PTR>(&rgb), 0) != 0) {
                    ImportSlot<decltype(&::ICClose), kIatICClose>()(hic);
                    continue;
                }
                mFormat = rgb;
            } else {
                mFormat = yuv;
            }
            ICINFO info;
            std::memset(&info, 0, sizeof(info));
            info.dwSize = sizeof(info);
            if (ImportSlot<decltype(&::ICGetInfo), kIatICGetInfo>()(hic, &info, sizeof(info)) != 0) {
                if (mDataRate == 0 || !(info.dwFlags & VIDCF_CRUNCH)) {
                    mCompVars.lQ = static_cast<LONG>(mQuality);
                    mCompVars.lDataRate = 0;
                } else {
                    mCompVars.lQ = ICQUALITY_HIGH;
                    mCompVars.lDataRate = static_cast<LONG>(mDataRate);
                }
            }
            // The VP60/VP61 codecs take the parsed settings into their state block (the size and rates parsed again
            // are not used).
            if (*codec == kVp60 || *codec == kVp61) {
                const LRESULT stateBytes = SendCodec(hic, ICM_GETSTATE, 0, 0);
                std::memset(codecState, 0, sizeof(codecState));
                uint32_t fccInState;
                if (stateBytes == kCodecStateBytes && SendCodec(hic, ICM_GETSTATE, reinterpret_cast<DWORD_PTR>(codecState), kCodecStateBytes) == 0 &&
                    ((fccInState = *reinterpret_cast<const uint32_t *>(codecState)) == kVp60 || fccInState == kVp61)) {
                    uint32_t unusedFps, unusedRate, unusedKey;
                    ParseCodecSettings(settingsText.c_str(), codecState, &width, &height, &unusedFps, &unusedRate,
                                       &unusedKey);
                    SendCodec(hic, ICM_SETSTATE, reinterpret_cast<DWORD_PTR>(codecState), kCodecStateBytes);
                }
            }
            mCompVars.hic = hic;
            break;
        }
        if (codec == mList.end()) {
            // No codec: the player told (the toolbar's message box), and quality set to uncompressed.
            if (void *const toolbar = GetCachedSingletonB()) {
                LocalTSString title(kNoCodecTitle);
                LocalTSString second(kNoCodecText2);
                LocalTSString first(kNoCodecText1);
                cRZString newline("\n", 1);
                cRZString text((first.t.mString.mString + newline.mString) + second.t.mString.mString);
                static_cast<cITSMainToolbar *>(toolbar)->ShowDialog(text.AsInterface(), title.t.AsInterface(), 0, 0, 0);
            }
            {
                GZServiceString key(kQualitySetting);
                gz::AnyUint32 uncompressed{kUncompressedQuality};
                settings.Set()->SetProperty(&key, &uncompressed); // ORIGINAL-BUG: no null check
            }
            cIGZMessage2Standard *const message = NewMessage();
            // ORIGINAL-BUG: a failed allocation is used anyway.
            cIGZMessage2Standard *volatile posted = message;
            posted->SetType(kQualityChangedMessage);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message, false);
            if (message) message->Release();
        } else {
            mList.push_front(video.fccHandler);
        }
    }

    // The compressed format (the input format itself when there is no codec), and the codec's sequence.
    if (!mCompVars.hic) {
        mFormat = rgb;
        mCompressedFormat.resize(sizeof(BITMAPINFOHEADER));
        std::memcpy(mCompressedFormat.data(), &mFormat, sizeof(BITMAPINFOHEADER));
    } else {
        const LRESULT formatBytes = SendCodec(mCompVars.hic, ICM_COMPRESS_GET_FORMAT, reinterpret_cast<DWORD_PTR>(&mFormat), 0);
        mCompressedFormat.resize(static_cast<size_t>(formatBytes));
        SendCodec(mCompVars.hic, ICM_COMPRESS_GET_FORMAT, reinterpret_cast<DWORD_PTR>(&mFormat), reinterpret_cast<DWORD_PTR>(mCompressedFormat.data()));
        ICCOMPRESSFRAMES frames;
        std::memset(&frames, 0, sizeof(frames));
        frames.lpbiOutput = reinterpret_cast<LPBITMAPINFOHEADER>(mCompressedFormat.data());
        frames.lpbiInput = &mFormat;
        frames.lFrameCount = 10000;
        frames.lQuality = mCompVars.lQ;
        frames.lDataRate = mCompVars.lDataRate << 10;
        frames.lKeyRate = mCompVars.lKey;
        frames.dwRate = video.dwRate;
        frames.dwScale = video.dwScale;
        SendCodec(mCompVars.hic, ICM_COMPRESS_FRAMES_INFO, reinterpret_cast<DWORD_PTR>(&frames), sizeof(frames));
        mFrameSizeLimit = static_cast<uint32_t>(static_cast<int64_t>(
            static_cast<double>(frames.dwScale) / static_cast<double>(frames.dwRate) *
            static_cast<double>(frames.lDataRate)));
        if (!ImportSlot<decltype(&::ICSeqCompressFrameStart), kIatICSeqCompressFrameStart>()(
                &mCompVars, reinterpret_cast<LPBITMAPINFO>(&mFormat)))
            return fail(AVIERR_BADFORMAT);
        mCompressing = true;
    }
    result = ImportSlot<decltype(&::AVIStreamSetFormat), kIatAVIStreamSetFormat>()(
        mVideoStream, 0, mCompressedFormat.data(), static_cast<LONG>(mCompressedFormat.size()));
    if (result != 0) return fail(result);

    // The audio stream: 16-bit PCM at 44100 Hz over the rate divisor, mono or stereo.
    if (mAudioCapture) {
        const uint32_t block = mStereo ? 4 : 2;
        const uint32_t rate = 44100 / mChannels;
        AVISTREAMINFOA audio;
        std::memset(&audio, 0, sizeof(audio));
        audio.fccType = streamtypeAUDIO;
        audio.dwQuality = 0xffffffffu;
        audio.dwScale = block;
        audio.dwSampleSize = block;
        audio.dwRate = rate * block;
        if (CreateStream(mFile, &mAudioStream, &audio) != 0) {
            Stop(); // no status for this one
            return false;
        }
        const WORD channels = static_cast<WORD>(mStereo + 1);
        WAVEFORMAT wave = {WAVE_FORMAT_PCM, channels, rate, channels * 2u * rate, static_cast<WORD>(channels * 2)};
        PCMWAVEFORMAT pcm = {wave, 16};
        result = ImportSlot<decltype(&::AVIStreamSetFormat), kIatAVIStreamSetFormat>()(mAudioStream, 0, &pcm,
                                                                                       sizeof(pcm));
        if (result != 0) return fail(result);
    }

    // The capture: the texture, the device events reflected to this object, and the request in the scene's queue.
    if (!EnsureCaptureTexture()) return false;
    cIGZCOM *const com = GZCOM();
    mDeviceReflector.Assign(nullptr);
    com->GetClassObject(kReflectorClass, kReflectorIid, mDeviceReflector.AsPPVoid());
    if (mDeviceReflector) {
        mDeviceReflector->ReflectRegistered();
        mDeviceReflector->SetTarget(static_cast<cIGZMessageTarget2 *>(this));
        mDeviceReflector->Reflect(
            reinterpret_cast<nGZEvent::cIAbstractBehavior *>(nGZGraphic4::GetCurrentDeviceCached()), kDeviceEvent);
    }
    cICaptureQueue *const queue = SystemService()->GetCaptureQueue();
    if (!queue) return false;
    mCaptureQueue.Assign(queue);
    mRequest.mSurface = mTexture->GetTargetSurface(0);
    mRequest.mRect[0] = 0;
    mRequest.mRect[1] = 0;
    mRequest.mRect[2] = static_cast<int32_t>(mWidth);
    mRequest.mRect[3] = static_cast<int32_t>(mHeight);
    mRequest.mFlags[0] = 1;
    mRequest.mFlags[1] = 1;
    mRequest.mReady = false;
    mRequest.mFailed = false;
    queue->AddRequest(&mRequest);
    if (mFixedStep) {
        cITSSGSystemRecorderView *const system = SystemService();
        system->SetFixedStep(mFixedStep);
        cICustomAnimTimer2 *const clock = system->GetAnimTimer();
        mClockTime = clock->GetTicks();
        clock->SetOverrideTime(mClockTime);
    }
    mStarted = true;
    return true;
}


void __cdecl cAnimationRecorder::ParseCodecSettings(const char *text, void *codecState, uint32_t *width,
                                                    uint32_t *height, uint32_t *fps, uint32_t *dataRate,
                                                    uint32_t *keyInterval)
{
    uint8_t *const state = static_cast<uint8_t *>(codecState);
    auto put = [state](uint32_t offset, uint32_t v) { std::memcpy(state + offset, &v, sizeof(v)); };
    cRZString rest(text, static_cast<uint32_t>(std::strlen(text)));
    cRZString item;
    bool more;
    do {
        more = SplitAt(rest.mString, ',', item.mString);
        if (item.mString.empty()) continue;
        cRZString key;
        SplitAt(item.mString, ':', key.mString);
        TrimBoth(key);
        reinterpret_cast<cRZStringHelpers *>(&key)->LowerCase();
        TrimBoth(item);
        const uint32_t v = StringKeyParser::ParseNumber(item.mString.c_str());
        const std::string &name = key.mString;
        if (name == "size") {
            uint32_t w, h;
            if (std::sscanf(item.mString.c_str(), "%u x %u", &w, &h) == 2) {
                *width = w;
                *height = h;
            }
        } else if (name == "fps") {
            *fps = v;
        } else if (name == "datarate") {
            *dataRate = v;
        } else if (name == "minq") {
            put(0x94, v);
        } else if (name == "maxq") {
            put(0x18, v);
        } else if (name == "vbr") {
            put(0xbc, v != 0);
        } else if (name == "keyinterval") {
            *keyInterval = v;
            put(0x38, v);
        } else if (name == "mode") {
            put(0xb8, v);
        } else if (name == "reset") {
            // The codec's defaults.
            static constexpr struct { uint16_t offset; uint16_t value; } kReset[] = {
                {0x18, 0x38}, {0x2c, 1}, {0x38, 0}, {0x3c, 0}, {0x40, 0}, {0x44, 0}, {0x64, 0}, {0x68, 0},
                {0x6c, 1},    {0x70, 2}, {0x94, 4}, {0x98, 0x5a}, {0x9c, 100}, {0xa0, 3}, {0xb8, 1}, {0xbc, 1}};
            for (const auto &entry : kReset) put(entry.offset, entry.value);
        }
    } while (more);
}

void __cdecl cAnimationRecorder::CollectCodec(const cIGZString *, const cIGZString *value, void *list)
{
    uint32_t fcc;
    std::memcpy(&fcc, reinterpret_cast<const cRZString *>(value)->mString.c_str(), sizeof(fcc));
    if (fcc != cAnimationRecorder::PreferredCodec()) static_cast<std::list<uint32_t> *>(list)->push_back(fcc);
}

void cAnimationRecorder::Stop()
{
    if (mStarted && mFixedStep && !mPaused) ReleaseGameClock();
    if (mDeviceReflector) {
        mDeviceReflector->Reset();
        mDeviceReflector.Assign(nullptr);
    }
    if (mCaptureQueue) {
        mCaptureQueue->RemoveRequest(&mRequest);
        mCaptureQueue.Assign(nullptr);
    }
    if (mTexture) {
        mTexture->ReleaseResource();
        mTexture.Assign(nullptr);
    }
    if (mVideoStream) {
        ImportSlot<decltype(&::AVIStreamRelease), kIatAVIStreamRelease>()(mVideoStream);
        mVideoStream = nullptr;
    }
    if (mAudioStream) {
        ImportSlot<decltype(&::AVIStreamRelease), kIatAVIStreamRelease>()(mAudioStream);
        mAudioStream = nullptr;
    }
    if (mThirdStream) {
        ImportSlot<decltype(&::AVIStreamRelease), kIatAVIStreamRelease>()(mThirdStream);
        mThirdStream = nullptr;
    }
    if (mAviInited) {
        ImportSlot<decltype(&::AVIFileExit), kIatAVIFileExit>()();
        mAviInited = false;
    }
    if (mFile) {
        ImportSlot<decltype(&::AVIFileRelease), kIatAVIFileRelease>()(mFile);
        mFile = nullptr;
    }
    if (mReadback) {
        mReadback->ReleaseAll();
        mReadback.Assign(nullptr);
    }
    if (mCompressing) {
        ImportSlot<decltype(&::ICSeqCompressFrameEnd), kIatICSeqCompressFrameEnd>()(&mCompVars);
        mCompressing = false;
    }
    if (mCompVars.hic) {
        ImportSlot<decltype(&::ICClose), kIatICClose>()(mCompVars.hic);
        mCompVars.hic = nullptr;
    }
    if (mCompVars.dwFlags & ICMF_COMPVARS_VALID) {
        ImportSlot<decltype(&::ICCompressorFree), kIatICCompressorFree>()(&mCompVars);
        std::memset(&mCompVars, 0, sizeof(mCompVars));
    }
    mStarted = false;
}

bool cAnimationRecorder::CaptureFrame()
{
    if (!mStarted) {
        mStatus = 3;
        return false;
    }
    if (mStatus != 0) return false;
    if (mPaused) return true;
    if (mRequest.mFailed) {
        mStatus = 3;
        return false;
    }
    if (!mRequest.mReady) return true;

    // The frame due: the game clock's time taken at the first frame (fixed step), then the stopwatch's time since
    // frame 0 at the frame rate. With a fixed step the frame is never past the next one; in real time a frame already
    // written waits.
    if (mFixedStep) {
        cICustomAnimTimer2 *const clock = SystemService()->GetAnimTimer();
        if (mFrame == 0) mClockTime = clock->GetTicks();
    }
    uint32_t due = mFramesPerSecond * (mStopwatch.Elapsed() - mStartElapsed) / 1000;
    if (mFixedStep && due > mFrame) {
        due = mFrame;
    } else if (due < mFrame) {
        return true;
    }

    // The texture read back into the buffer, aligned to 16 bytes: bottom-up 24-bit rows (the rows' pitch a multiple
    // of 4), or the Y plane then the half-size Cr and Cb planes.
    LONG size = static_cast<LONG>(mFormat.biSizeImage);
    mFrameBuffer.resize(mFormat.biSizeImage + 15);
    char *frame = mFrameBuffer.data();
    frame += (0u - reinterpret_cast<uintptr_t>(frame)) & 15;
    uint8_t *const pixels = reinterpret_cast<uint8_t *>(frame);
    const int32_t rect[4] = {0, 0, static_cast<int32_t>(mWidth), static_cast<int32_t>(mHeight)};
    bool read;
    if (mFormat.biCompression == BI_RGB) {
        const int32_t pitch = (mWidth * 3 + 3) & ~3u;
        read = mReadback->ReadFrame(pixels + (mHeight - 1) * pitch, -pitch, mTexture.Get(), rect);
    } else {
        const uint32_t chromaPitch = mWidth >> 1;
        uint8_t *const cr = pixels + mWidth * mHeight;
        read = mReadback->ReadYuv(pixels, mWidth, cr, chromaPitch, cr + (mHeight >> 1) * chromaPitch, chromaPitch,
                                  mTexture.Get(), rect);
    }
    if (!read) {
        mStatus = 1;
        return false;
    }
    if (mFrame == 0) {
        nGZCommandParser::ResetStopwatch(&mStopwatch);
        mStopwatch.Start();
        mStartElapsed = mStopwatch.Elapsed();
    }

    BOOL key = TRUE;
    void *data = pixels;
    if (mCompressing) {
        size = mFrameSizeLimit ? static_cast<LONG>(mFrameSizeLimit) : 0xffffff;
        data = ImportSlot<decltype(&::ICSeqCompressFrame), kIatICSeqCompressFrame>()(&mCompVars, 0, pixels, &key,
                                                                                     &size);
        if (!data) {
            mStatus = AviErrorToStatus(kNoFrame);
            return false;
        }
    }
    const HRESULT result = StreamWrite(mVideoStream, static_cast<LONG>(due), 1, data, size, key ? AVIIF_KEYFRAME : 0);
    if (result != 0) {
        mStatus = AviErrorToStatus(result);
        return false;
    }
    mFrame = due + 1;

    // The game clock moved on by one step when it runs.
    if (mFixedStep) {
        cICustomAnimTimer2 *const clock = SystemService()->GetAnimTimer();
        if (clock->IsRunning()) {
            mClockTime += mFixedStep;
            clock->SetOverrideTime(mClockTime);
        }
    }
    ++mFramesWritten;
    return true;
}

void cAnimationRecorder::AddAudio(uint32_t count, uint8_t *samples)
{
    if (mPaused || mStatus != 0 || !mAudioStream) return;

    // Packed in place: big-endian 16-bit pairs to the stream's little-endian stereo pairs (the first of each
    // mChannels-pair group kept), or to their mean as a mono sample.
    uint8_t *const end = samples + count * 4;
    uint8_t *out = samples;
    const uint32_t outStep = mStereo ? 4 : 2;
    const uint32_t inStep = mChannels * 4;
    if (samples < end) {
        if (mStereo) {
            for (uint8_t *in = samples; in < end; in += inStep) {
                uint16_t *const pair = reinterpret_cast<uint16_t *>(in);
                pair[0] = static_cast<uint16_t>(pair[0] << 8 | pair[0] >> 8);
                pair[1] = static_cast<uint16_t>(pair[1] << 8 | pair[1] >> 8);
                if (mChannels > 1) {
                    *reinterpret_cast<uint32_t *>(out) = *reinterpret_cast<const uint32_t *>(in);
                    out += outStep;
                }
            }
        } else {
            for (const uint8_t *in = samples; in < end; in += inStep) {
                const int32_t left = static_cast<int16_t>(in[0] << 8) | in[1];
                const int32_t right = static_cast<int16_t>(in[2] << 8) | in[3];
                *reinterpret_cast<int16_t *>(out) = static_cast<int16_t>((left + right) >> 1);
                out += outStep;
            }
        }
    }

    // Buffered while it fits (flushed past half the buffer); otherwise the buffer flushed and the samples written
    // straight after it.
    const uint32_t frames = count / mChannels;
    uint32_t bytes = (mStereo ? 4 : 2) * frames;
    bool flush;
    if (bytes < kAudioBytes - mAudioPending) {
        std::memcpy(mAudioBuffer.data() + mAudioPending, samples, bytes);
        mAudioPending += bytes;
        bytes = 0;
        flush = mAudioPending > kAudioFlushAt;
    } else {
        flush = bytes != 0 || mAudioPending > kAudioFlushAt;
    }
    if (flush && FlushAudio() && bytes != 0) {
        if (StreamWrite(mAudioStream, static_cast<LONG>(mAudioPosition), static_cast<LONG>(frames), samples,
                        static_cast<LONG>(bytes), 0) >= 0)
            mAudioPosition += frames;
    }
}

bool cAnimationRecorder::Pause()
{
    if (!mPaused) {
        mPaused = true;
        mStopwatch.Stop();
        if (mFixedStep) ReleaseGameClock();
    }
    return true;
}

bool cAnimationRecorder::Resume()
{
    if (mPaused) {
        mPaused = false;
        mStopwatch.Start();
        if (mFixedStep) {
            cITSSGSystemRecorderView *const system = SystemService();
            system->SetFixedStep(mFixedStep);
            cICustomAnimTimer2 *const clock = system->GetAnimTimer();
            mClockTime = clock->GetTicks();
            clock->SetOverrideTime(mClockTime);
        }
    }
    return true;
}

bool cAnimationRecorder::DoMessage(void *message)
{
    auto *const generic = static_cast<cIGZMessage2 *>(message);
    if (generic->GetType() != kGraphicsMessage) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    generic->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
    if (standard->GetData1() == kDeviceEvent && static_cast<const uint32_t *>(standard->GetVoid3())[1] == kDeviceLost)
        mStatus = 1;
    return true;
}

uint32_t cAnimationRecorder::AviErrorToStatus(HRESULT result)
{
    if (result == 0) return 0;
    if (result == AVIERR_FILEWRITE || result == AVIERR_FILEOPEN) return 2;
    return 3;
}

bool cAnimationRecorder::FlushAudio()
{
    const uint32_t samples = mAudioPending >> (mStereo ? 2 : 1);
    const HRESULT result = StreamWrite(mAudioStream, static_cast<LONG>(mAudioPosition), static_cast<LONG>(samples),
                                       mAudioBuffer.data(), static_cast<LONG>(mAudioPending), 0);
    if (result < 0) {
        mStatus = AviErrorToStatus(result);
        return false;
    }
    mAudioPosition += samples;
    mAudioPending = 0;
    return true;
}

bool cAnimationRecorder::EnsureCaptureTexture()
{
    if (mTexture && mTexture->IsCreated()) return true;

    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    auto *const formats =
        static_cast<nGZGraphic4::cIDeviceEnum *>(static_cast<void *>(device->GetDeviceEnumConst()));
    nGZGraphic4::cPixelFormatRange range = formats->GetColorFormatsForDisplay(kUsageColour, 0);
    nGZGraphic4::cIPixelFormat *const format = nGZGraphic4::FindClosestColorFormat(CopyRange(range), kCaptureBits, 0);
    bool made = false;
    if (format) {
        // The capture size fitted to the device; when that came out smaller, fitted once more without rounding up to
        // powers of two (the levels as the first fitting left them).
        int32_t width = static_cast<int32_t>(mWidth), height = static_cast<int32_t>(mHeight);
        uint32_t levels = 0;
        nGZSceneGraph::AdjustTextureSize(device, format, &width, &height, &levels, true);
        bool fits = true;
        if (static_cast<uint32_t>(width) < mWidth || static_cast<uint32_t>(height) < mHeight) {
            width = static_cast<int32_t>(mWidth);
            height = static_cast<int32_t>(mHeight);
            nGZSceneGraph::AdjustTextureSize(device, format, &width, &height, &levels, false);
            fits = static_cast<uint32_t>(width) >= mWidth && static_cast<uint32_t>(height) >= mHeight;
        }
        if (fits) {
            cIGZCOM *const com = GZCOM();
            com->GetClassObject(kTextureClass, kTextureIid, mTexture.AsPPVoid());
            made = mTexture->CreateRenderTarget(device, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                                                format, 1);
        }
    }
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&range));
    return made;
}

// The hooks' adapters.
cAnimationRecorder *__fastcall cAnimationRecorderAdapters::Destruct(cAnimationRecorder *self, void *)
{
    self->cAnimationRecorder::~cAnimationRecorder();
    return self;
}

cAnimationRecorder *__fastcall cAnimationRecorderAdapters::DeletingDestructor(cAnimationRecorder *self, void *,
                                                                              uint32_t flags)
{
    self->cAnimationRecorder::~cAnimationRecorder();
    if (flags & 1) ::operator delete(self, cAnimationRecorder::kSize);
    return self;
}

bool __fastcall cAnimationRecorderAdapters::QueryInterface(cAnimationRecorder *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::QueryInterface(riid, ppv);
}

uint32_t __fastcall cAnimationRecorderAdapters::Release(cAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::Release();
}

bool __fastcall cAnimationRecorderAdapters::Start(cAnimationRecorder *self, void *, const int32_t *rect, int32_t mode,
                                                  const cRZString *fileName)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::Start(rect, mode, fileName);
}

void __fastcall cAnimationRecorderAdapters::Stop(cAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] self->cAnimationRecorder::Stop();
}

bool __fastcall cAnimationRecorderAdapters::CaptureFrame(cAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::CaptureFrame();
}

void __fastcall cAnimationRecorderAdapters::AddAudio(cAnimationRecorder *self, void *, uint32_t count, uint8_t *samples)
{
    [[msvc::forceinline_calls]] self->cAnimationRecorder::AddAudio(count, samples);
}

bool __fastcall cAnimationRecorderAdapters::Pause(cAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::Pause();
}

bool __fastcall cAnimationRecorderAdapters::Resume(cAnimationRecorder *self, void *)
{
    [[msvc::forceinline_calls]] return self->cAnimationRecorder::Resume();
}

bool __fastcall cAnimationRecorderAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<cAnimationRecorder *>(face)->cAnimationRecorder::DoMessage(message);
}

} // namespace nTSSG
