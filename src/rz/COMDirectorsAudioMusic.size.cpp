// The audio director's splash music and output mode (comdir::AudioDirector, src/rz/COMDirectors.h).
#include "rz/COMDirectors.h"

#include "app/AppInit.h" // GetAppOptionList
#include "audio/cTSAudioMusicCommon.h"
#include "audio/cTSAudioResourceManager.h" // cITSAudioResourceManager
#include "gz/cGZAny.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cGZSndEaRenderer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"

#include <list>

namespace comdir {

namespace {

constexpr char kFile[] = R"(C:\dev\sims2remaster\DL\TS\TSAudioD\source\TSAudioCOMDirector.cpp)";

constexpr uint32_t kSettingsService = 0x0ac1887e;      // cIGZPropertySetString: the game's settings
constexpr uint32_t kSoundFileType = 0x2026960b;        // the resource type of the game's MP3 / WAV sounds
constexpr uint32_t kContentDirectoriesOption = 0x4bcfce5e;
constexpr char kSplashFolder[] = "Res/Sound/Music/Splash/", kSplashName[] = "splash";

constexpr uint32_t kDirectorySegmentClass = 0xa079ce1b, kKeyConverterClass = 0x4df25a9d;
constexpr uint32_t kAudioResourceManagerClass = 0xcce5d633, kAudioResourceManagerIid = 0xcce5d62f;
constexpr uint32_t kSoundClass = 0xa99b181a;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;

constexpr uint32_t kFullVolume = 0x400, kCentrePan = 0x200;

// The sound renderer's output modes.
enum OutputMode : uint32_t { kMono = 0, kStereo = 1, kQuadraphonic = 2, k5Point1 = 3 };

using SettingsRef = cRZAutoRefCount<cIGZPropertySetString>;
void GetSettings(SettingsRef &out) { QueryServiceInto<kSettingsService, music::kSettingsIid>(out.AsPPVoid()); }

using ResourceManagerRef = cRZAutoRefCount<cIGZPersistResourceManager>;
void GetResourceManager(ResourceManagerRef &out)
{
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(out.AsPPVoid());
}

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

OutputMode OutputModeOf(const cIGZString &name)
{
    cRZString mode(name);
    rzstring::LowerCase(mode);
    if (mode.IsEqual("mono", true)) return kMono;
    if (mode.IsEqual("stereo", true)) return kStereo;
    if (mode.IsEqual("4.0", true)) return kQuadraphonic;
    if (mode.IsEqual("5.1", true)) return k5Point1;
    music::Report(kFile, ts2_rva_ff5f10, 0x2a1, 2, "Invalid output mode %s. Defaulting to stereo.\n", mode.ToChar());
    return kStereo;
}

// The music volume of the settings (0 to 100), as a sound's; full without one.
uint32_t MusicVolume()
{
    SettingsRef settings;
    GetSettings(settings);
    const GZServiceString name("MusicVolume");
    if (!settings || !settings->HasProperty(&name)) return kFullVolume;
    gz::AnyUint32 percent(0);
    settings->GetPropertyValue(&name, &percent);
    return percent.mValue * kFullVolume / 100;
}

} // namespace

void AudioDirector::ApplyDefaultOutputMode()
{
    cRZAutoRefCount<cIGZSndEaRenderer> renderer;
    QueryServiceInto<cGZSndEaRenderer::kServiceId, cIGZSndEaRenderer::kIid>(renderer.AsPPVoid());
    if (!renderer) return;

    constexpr char kSettingsName[] = "SoundManager";
    const uint32_t key[4] = {music::kSettingsType, music::kSettingsGroup, music::GroupOf(kSettingsName), music::WordOf(kSettingsName)};
    cRZAutoRefCount<cIGZPropertySetString> properties;
    if (!static_cast<uint8_t>(PersistSystem()->GetResource(key, music::kSettingsIid, properties.AsPPVoid(), 0, 0))) return;

    gz::AnyString name;
    const GZServiceString nameKey("DefaultOutputMode");
    const OutputMode mode = properties->GetPropertyValue(&nameKey, &name) ? OutputModeOf(*name.mString) : kStereo;
    renderer->Shutdown();
    renderer->SetOutputMode(mode);
    renderer->Init();
}

bool AudioDirector::StartSplashMusic()
{
    SettingsRef settings;
    GetSettings(settings);
    if (settings) {
        gz::AnyBoolean musicOn(true);
        const GZServiceString name("SoundMasterGroupMusicEnabled");
        settings->GetPropertyValue(&name, &musicOn);
        if (!musicOn.mValue) return true;
    }
    ResourceManagerRef resources;
    GetResourceManager(resources);
    if (!resources) return false;

    // The splash folder of each content directory, from the last, becomes a segment of the splash music's group.
    const uint32_t group = music::GroupOf(kSplashName);
    const cGZPersistResourceKey key = {kSoundFileType, group, group, music::WordOf(kSplashName)};
    std::list<GZString, GZServiceAllocator<GZString>> directories;
    appinit::GetAppOptionList(kContentDirectoriesOption, &directories, 1, 0, -1);
    for (auto directory = directories.rbegin(); directory != directories.rend(); ++directory) {
        cRZString folder(directory->c_str());
        folder += kSplashFolder;
        if (!cRZFile::PathExists(folder)) continue;

        cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> files;
        GZCOM()->GetClassObject(kDirectorySegmentClass, cIGZPersistDBSegmentDirectoryFiles::kIid, files.AsPPVoid());
        if (!files) return false;
        cRZAutoRefCount<cIGZFileNameToResKeyConverter> converter;
        GZCOM()->GetClassObject(kKeyConverterClass, cIGZFileNameToResKeyConverter::kIid, converter.AsPPVoid());
        if (!converter) return false;
        files->SetHexInstanceDigits(true, true);
        files->SetHashNameInstances(true);
        files->SetKeyConverter(converter.Get());
        files->SetGroupID(group);
        cIGZPersistRESIDtoExtensionMap *const extensions = files->GetExtensionMap();
        if (!extensions) continue;
        for (const char *const extension : {"xa", "wav", "mp3"}) extensions->AddExtension(kSoundFileType, cRZString(extension));
        files->Init();
        files->SetPath(folder);
        files->Open(true, false);
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        files->QueryInterface(cIGZPersistDBSegment::kIID, segment.AsPPVoid());
        resources->AddSegment(segment.Get());
    }

    cRZAutoRefCount<cIGZPersistDBSegment> found;
    return resources->FindSegmentWithKey(key, found.AsOut()) && PlaySplashMusic(key);
}

bool AudioDirector::PlaySplashMusic(const cGZPersistResourceKey &key)
{
    ResourceManagerRef resources;
    GetResourceManager(resources);
    if (!resources) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!resources->FindSegmentWithKey(key, segment.AsOut())) return false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->OpenRecord(key, record.AsOut(), 1)) return false;
    cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
    if (!record->QueryInterface(kSerialRecordIid, stream.AsPPVoid())) return false;

    cRZAutoRefCount<cITSAudioResourceManager> decoders;
    GZCOM()->GetClassObject(kAudioResourceManagerClass, kAudioResourceManagerIid, decoders.AsPPVoid());
    if (!decoders) return false;
    cRZAutoRefCount<cIGZUnknown> source;
    if (!decoders->CreateDecoder(stream.Get(), source.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZSnd> sound;
    GZCOM()->GetClassObject(kSoundClass, cIGZSnd::kIid, sound.AsPPVoid());
    if (!sound) return false;
    cRZAutoRefCount<cIGZSndDataSourceHolder> sourceHolder;
    sound->QueryInterface(cIGZSndDataSourceHolder::kIid, sourceHolder.AsPPVoid());
    sourceHolder->SetDataSource(source.Get(), 0);

    AssignRef(mRefs[AudioServiceRefs::kSplashSound], sound.Get());
    sound->Init();
    sound->SetPan(kCentrePan);
    const uint32_t volume = MusicVolume();
    sound->SetVolume(volume);
    sound->Play(volume, 1, 1);
    mSplashMusicKey = key;
    return true;
}

} // namespace comdir
