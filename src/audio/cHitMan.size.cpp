// cHitMan (lane 261223zf; LoadTrackData and GetControlGroup lane 261223o): see cHitMan.h. The game built this module for size (/O1).
#include "audio/cHitMan.h"

#include "app/FileSystemService.h"
#include "app/IniFile.h"
#include "audio/HitTrackProperties.h"
#include "audio/cHitControlGroup.h"
#include "audio/cHitDebugInfo.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "audio/cHitTrackDataBlock.h"
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cHitChannel.h"
#include "gz/cHitTrackPlayer.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDBSerialRecordAsIGZFile.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>

namespace {

using ResourceManager = cRZAutoRefCount<cIGZPersistResourceManager>;

constexpr uint32_t kPropertySetIid = 0xebb10cdd;  // cIGZPropertySetUint32
constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord
constexpr uint32_t kRecordFileClass = 0x0a32c0da; // cGZDBSerialRecordAsIGZFile
constexpr uint32_t kRecordFileIid = 0x8a32c0ac;   // cIGZDBSerialRecordAsIGZFile
constexpr uint32_t kOpenForReading = 1;           // a segment's OpenRecord

// The other two sets Init puts into the resource cache.
constexpr cGZPersistResourceKey kGlobalsKey{0xebfee345, 0xfc45caf7, 0x0bfd8404, 0xcdd2d923};
constexpr cGZPersistResourceKey kDefaultChannelKey{0xebfee345, 0xfc45caf7, 0xcb954e2c, 0x0dd2d94d};

// The table of the tracks in a script file: the first tag, then a pair {id, offset} for each track, then the last tag.
constexpr uint32_t kTrackTableStart = 0x50544e45; // "ENTP"
constexpr uint32_t kTrackTableEnd = 0x544e4545;   // "EENT"

struct DefaultValue {
    uint32_t mProperty;
    uint32_t mValue;
};

// What a track's registers are when neither its script nor its definition says (0x1078790).
constexpr DefaultValue kTrackDefaults[] = {
    {hittrack::kParentTrack, 0},
    // A number, where a definition's name is a string (0xb2f358). Nothing but this table has it (the image searched for the
    // number) and no code reads a default track's name.
    {hittrack::kName, 0xfffa9106},
    {hit::kTrackDataSource, 0x492106eb},
    {hit::kPatch, 0},
    {hit::kArgumentsType, 0},
    {hit::kPriority, 32},
    {hit::kControlGroup, 0},
    {hit::kUnidentified25, 0},
    {hit::kInterruptible, 0},
    {hit::kPlayIn3D, 0},
    {hit::kReferenceDistance, 4},
    {hit::kEnvironmentModel, hittrack::kSem2dDefault},
    {hit::kDuckPriority, 32},
    {hit::kLooped, 0},
    {hit::kSourceObject, 0xbaadb0de},
    {hit::kExternalVolume, 0x400},
    {hit::kVolume, 0x400},
    {hit::kHitList, 0},
    {hit::kUnidentified35, 0},
    {hit::kSubtrack, 0},
    {hit::kUnidentified3b, 0},
    {hit::kStartDelay, 0},
    {hit::kSemitonesDown, 0},
    {hit::kSemitonesUp, 0},
    {hit::kExternalPan, 0x200},
    {hit::kFadeInTime, 0},
    {hit::kFadeOutTime, 0},
    {hit::kFadeRegister, hit::kVolume},
    {hit::kFadeDestination, 0},
    {hit::kFadeSpeed, 10},
    {hit::kFadeOn, 0},
    {hit::kHeadRelative, 0},
    {hit::kPlayIn3D, 0},
    {hit::kMaxDistance, 1000000},
    {hit::kMinDistance, 1000000},
    {hit::kPositionX, 0},
    {hit::kPositionY, 0},
    {hit::kPositionZ, 0},
    {hit::kVelocityX, 0},
    {hit::kVelocityY, 0},
    {hit::kVelocityZ, 0},
    {hit::kUnidentified43, 0},
    {hit::kUnidentified44, 0},
    {hit::kUnidentified45, 0},
    {hit::kTarget, 0},
    {0, 0}, // the image's table has nine of these: one property 0
};

// The same for a channel's (0x1078948).
constexpr DefaultValue kChannelDefaults[] = {
    {hittrack::kParentTrack, 0},
    {hit::kMinDistance, 100},
    {hit::kMinDistance, 10000}, // ORIGINAL-BUG: kMaxDistance meant (0x1078950): the first is lost, and that one has no default
    {hit::kPriority, 32},
    {hit::kVolume, 0x400},
    {hit::kExternalVolume, 0x400},
    {hit::kExternalPan, 0x200},
    {hit::kPaused, 0},
    {hit::kDuckPriority, 0},
    {hit::kPlayIn3D, 0},
    {hit::kHeadRelative, 0},
    {hit::kPositionX, 0},
    {hit::kPositionY, 0},
    {hit::kPositionZ, 0},
    {hit::kUnidentified25, 0},
    {hit::kFadeDestination, 0},
    {hit::kFadeRegister, hit::kVolume},
    {hit::kFadeSpeed, 0},
    {hit::kLooped, 0},
    {hit::kFadeOn, 0},
    {hit::kFadeInTime, 0},
    {hit::kFadeOutTime, 0},
    {hit::kHitList, 0},
    {hit::kVelocityX, 0},
    {hit::kVelocityY, 0},
    {hit::kVelocityZ, 0},
    {hit::kUnidentified43, 0},
    {hit::kUnidentified44, 0},
    {hit::kUnidentified45, 0},
    {hit::kPatch, 0},
};

// The resource manager, counted (0x20db69).
ResourceManager GetResourceManager()
{
    ResourceManager manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
    return manager;
}

// Puts a new set into the resource cache and hands out its two interfaces. There must be a resource manager (0xb2dbef).
template <class Set>
void CacheSet(Set *created, cRZAutoRefCount<cIGZPersistResource> &resource, cRZAutoRefCount<cIGZPropertySetUint32> &properties)
{
    const cGZPersistResourceKey key = created->mKey;
    created->QueryInterface(cIHitResource::kPersistResourceIid, resource.AsPPVoid());
    GetResourceManager()->CacheResourceWithKey(key, resource.Get());
    resource->QueryInterface(kPropertySetIid, properties.AsPPVoid());
}

uint32_t WordAt(const uint8_t *at)
{
    uint32_t word;
    std::memcpy(&word, at, sizeof(word));
    return word;
}

// DEVIATION(ub-fix): 0xb2e005 compares words up to the last byte, and 0xb2e019 reads whole pairs until the last tag: past the
// file's end when it has no table or the table has no last tag.
void AddTracks(cHitTrackDataBlock &block, const uint8_t *data, uint32_t size)
{
    const uint8_t *const end = data + size;
    const uint8_t *at = data;
    while (end - at >= 4 && WordAt(at) != kTrackTableStart) ++at;
    if (end - at < 4) return;
    for (at += 4; end - at >= 8 && WordAt(at) != kTrackTableEnd; at += 8) block.AddTrack(WordAt(at), WordAt(at + 4));
}

// The next eight hexadecimal digits in a row from `at` on, as a number; false when there are none or the number is 0. `at` stays
// on the last digit (0xb2d771): it counts for the next number too when digits follow it at once.
bool NextHexNumber(const std::string &text, size_t &at, uint32_t &number)
{
    constexpr size_t kDigits = 8;
    for (size_t digits = 0; at < text.size(); ++at) {
        digits = std::strchr("0123456789abcdefABCDEF", text[at]) ? digits + 1 : 0;
        if (digits == kDigits) {
            number = hexparse::ParseHex32(&text[at + 1 - kDigits]);
            return number != 0;
        }
    }
    return false;
}

std::string FileNameOf(cIHitTrackDataBlock &block)
{
    cRZString name;
    block.GetFileName(name);
    return name.mString;
}

} // namespace

void cHitMan::CheckLayout()
{
    static_assert(offsetof(cHitMan, mInitialized) == 0x20);
    static_assert(offsetof(cHitMan, mLock) == 0x24);
    static_assert(offsetof(cHitMan, mSoundSystem) == 0x2c);
    static_assert(offsetof(cHitMan, mUnused38) == 0x38);
    static_assert(offsetof(cHitMan, mGlobalsResource) == 0x40);
    static_assert(offsetof(cHitMan, mSourceParameterProvider) == 0x58);
    static_assert(offsetof(cHitMan, mDuckPriorities) == 0x5c);
    static_assert(offsetof(cHitMan, mChannels) == 0x64);
    static_assert(offsetof(cHitMan, mEnvironmentModels) == 0x6c);
    static_assert(offsetof(cHitMan, mTrackData) == 0x74);
    static_assert(offsetof(cHitMan, mTrackDataUsers) == 0x7c);
    static_assert(offsetof(cHitMan, mSequenceGroups) == 0x80);
    static_assert(offsetof(cHitMan, mRandom) == 0x88);
    static_assert(offsetof(cHitMan, mErrorFunction) == 0xa0);
    static_assert(offsetof(cHitMan, mControlGroups) == 0xac);
    static_assert(offsetof(cHitMan, mSegments) == 0xb4);
    static_assert(offsetof(cHitMan, mTypeGroups) == 0xbc);
    static_assert(offsetof(cHitMan, mSem2d) == 0xc4);
    static_assert(offsetof(cHitMan, mSem3d) == 0xf0);
}

// 0x9c5993
void __cdecl GetDataDirectory(cRZString &out)
{
    out.mString = CachedFileSystem()->DataDirectory();
}

// 0xb2d697
bool __cdecl UpdateSoundForView(cIGZUnknown *target, uint32_t, void *)
{
    cRZAutoRefCount<cIGZSndViewUpdateTarget> sound;
    if (target->QueryInterface(cIGZSndViewUpdateTarget::kIid, sound.AsPPVoid())) sound->UpdateForView();
    return true;
}

// 0xb2daf4
void __cdecl FailTrack(cIHitTrackPlayer *player, const char *)
{
    player->AsSnd()->Finish();
    player->SetFailed();
}

// 0xb2cdc7
cHitMan::cHitMan() : cRZSystemService(kServiceId, 0x7a116), mErrorFunction(&FailTrack)
{
    mRandom.Construct(0xffffffff); // from the clock
}

// 0xb2cfe0. ORIGINAL-BUG: the control groups are dropped without their Release (0xb2d08b), and the list of current tracks and the
// type groups' lists are not deleted (0xb2d050, 0xb2d0d2): Shutdown does that for the last two.
cHitMan::~cHitMan() noexcept
{
    while (!mTrackData.empty()) RemoveTrackDataAndBytes(mTrackData.begin());
    if (mCurrentTracks) mCurrentTracks->clear();
    mSequenceGroups.clear();
    mSegments.clear();
}

// 0xb2a343
cHitMan *__cdecl cHitMan::Create()
{
    return new cHitMan;
}

// ---- cIGZUnknown ----

// 0xb2e1bb
bool cHitMan::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIHitMan::kIid) return cRZSystemService::QueryInterface(riid, out);
    *out = static_cast<cIHitMan *>(this);
    AddRef();
    return true;
}

// ---- cIGZSystemService ----

// 0xb2db22
bool cHitMan::Init()
{
    if (mInitialized) return true;
    AddEnvironmentModel(&mSem2d);
    AddEnvironmentModel(&mSem3d);
    const SoundSystemRef soundSystem;
    mSoundSystem = soundSystem.Get();
    mCurrentTracks = new std::list<cIGZSnd *>;
    CreateGlobals();
    CreateDefaultTrack();
    CreateDefaultChannel();
    mInitialized = true;
    return true;
}

void cHitMan::CreateGlobals()
{
    CacheSet(new cHitPropertySetResource(kGlobalsKey), mGlobalsResource, mGlobals);
}

void cHitMan::CreateDefaultTrack()
{
    auto *const set = new cHitPropertySetTrackResource(kDefaultTrackKey);
    CacheSet(set, mDefaultTrackResource, mDefaultTrack);
    for (const DefaultValue &value : kTrackDefaults) set->SetNumber(value.mProperty, value.mValue);
}

void cHitMan::CreateDefaultChannel()
{
    auto *const set = new cHitPropertySetTrackResource(kDefaultChannelKey);
    CacheSet(set, mDefaultChannelResource, mDefaultChannel);
    for (const DefaultValue &value : kChannelDefaults) set->SetNumber(value.mProperty, value.mValue);
}

// 0xb2e5ec. The globals and the default sets stay until the destructor.
// ORIGINAL-BUG: the script files' bytes are lost (0xb2e6b2): only the blocks go, and a block does not own its bytes.
bool cHitMan::Shutdown()
{
    if (!mInitialized) return true;
    mSequenceGroups.clear();
    if (mCurrentTracks) {
        for (cIGZSnd *const track : *mCurrentTracks)
            if (track) track->Finish();
        delete mCurrentTracks;
        mCurrentTracks = nullptr;
    }
    while (!mTypeGroups.empty()) {
        delete mTypeGroups.begin()->second;
        mTypeGroups.erase(mTypeGroups.begin());
    }
    mDefaultTrackResource = nullptr;
    mDefaultChannelResource = nullptr;
    mSourceParameterProvider = nullptr;
    mEnvironmentModels.clear();
    mTrackData.clear();
    mSequenceGroups.clear(); // again: a track that finishes may have set one
    mSegments.clear();
    mInitialized = false;
    return true;
}

// ---- the script files ----

// 0xb2d6cb
bool cHitMan::ParseResourceKey(const cRZString &name, cGZPersistResourceKey *key)
{
    const std::string text = name.mString;
    size_t at = 0;
    uint32_t type, group, instance;
    if (!NextHexNumber(text, at, type) || !NextHexNumber(text, at, group) || !NextHexNumber(text, at, instance)) return false;
    key->type = type;
    key->group = group;
    key->instance = instance;
    return true;
}

// 0xb2e07c
bool cHitMan::LoadTrackResource(const cGZPersistResourceKey *key)
{
    const ResourceManager manager = GetResourceManager();
    if (!manager) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!manager->FindSegmentWithKey(*key, segment.AsOut())) return false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->OpenRecord(*key, record.AsOut(), kOpenForReading)) return false;
    cRZAutoRefCount<cIGZDBSerialRecordAsIGZFile> file;
    cRZAutoRefCount<cIGZPersistDBSerialRecord> fields;
    if (!record->QueryInterface(kSerialRecordIid, fields.AsPPVoid())) return false;
    GZCOM()->GetClassObject(kRecordFileClass, kRecordFileIid, file.AsPPVoid());
    if (!file) return false;
    file->SetRecord(fields.Get());
    const bool loaded = LoadTrackData(file->AsFile());
    file->AsFile()->Close();
    return loaded;
}

// 0xb2df5c
bool cHitMan::LoadTrackData(cIGZFile *file)
{
    const cRZString path(*file->GetPath());
    const uint32_t size = file->Length();
    uint32_t header; // read, never looked at
    file->Read(&header, sizeof(header));
    auto *const data = new uint8_t[size];
    file->SeekToBegin();
    file->Read(data, size);

    auto *const block = new cHitTrackDataBlock;
    block->AddRef();
    block->SetFileName(path);
    block->SetData(data, size);
    AddTrackData(block);
    block->Release(); // the manager's now
    AddTracks(*block, data, size);

    cRZAutoRefCount<cIHitDebugInfo> debugInfo; // 0xb29d53
    QueryServiceInto<cHitDebugInfo::kServiceId, cHitDebugInfo::kIid>(debugInfo.AsPPVoid());
    if (debugInfo) debugInfo->LoadLineInfo(path, reinterpret_cast<uintptr_t>(data), size); // it takes addresses as numbers
    return true;
}

// 0xb2de2f. A name that is a resource's key loads that record; any other is a file's. ORIGINAL-BUG: the blocks keep their names in
// capitals (cHitTrackDataBlock::SetFileName), so a path with small letters is loaded again each time (0xb2de84).
bool cHitMan::AddTrackFile(const cIGZString *path)
{
    const cRZString name(*path);
    for (const TrackData &loaded : mTrackData) {
        const TrackData block = loaded;
        if (FileNameOf(*block.Get()) == name.mString) return false;
    }
    cGZPersistResourceKey key{};
    if (ParseResourceKey(name, &key) && LoadTrackResource(&key)) return true;

    cRZFile file(name);
    if (!file.Open(1, 2, 1)) return false; // to read, an existing file, shared for reading
    const bool added = LoadTrackData(&file);
    file.Close();
    return added;
}

// 0xb2de27
bool cHitMan::AddTrackResource(const cGZPersistResourceKey *key)
{
    return LoadTrackResource(key);
}

// 0xb2e73c. ORIGINAL-BUG: a name without a drive is looked for in the data directory (0xb2e797), but the block was named after the
// application's (cHitTrackDataBlock::SetFileName, 0xb2e50c), so it is not found.
bool cHitMan::RemoveTrackFile(const cIGZString *path)
{
    cRZString name(*path);
    if (cRZFileName(name).GetDrive()->IsEmpty()) {
        cRZString directory;
        GetDataDirectory(directory);
        char full[260];
        // DEVIATION(ub-fix): 0xb2e7c6 takes the buffer as it is when the name goes above the root or does not fit
        if (inifile::CombinePath(full, name.ToChar(), sizeof(full), directory.ToChar())) name = full;
    }
    rzstring::UpperCase(name);
    const auto known = std::find_if(mTrackData.begin(), mTrackData.end(), [&name](const TrackData &loaded) {
        const TrackData block = loaded;
        return FileNameOf(*block.Get()) == name.mString;
    });
    if (known != mTrackData.end()) RemoveTrackDataAndBytes(known);
    return true;
}

// The bytes LoadTrackData allocated go with the block.
void cHitMan::RemoveTrackDataAndBytes(std::list<TrackData>::iterator at)
{
    const TrackData block = *at;
    delete[] block->GetBase();
    mTrackData.erase(at);
}

// 0xb2e33d
bool cHitMan::AddTrackData(cIHitTrackDataBlock *block)
{
    if (!block) return false;
    TrackData known;
    if (!block->QueryInterface(cIHitTrackDataBlock::kIid, known.AsPPVoid())) return false;
    RemoveTrackData(block);
    ++mTrackDataUsers;
    mTrackData.push_front(TrackData(block));
    --mTrackDataUsers;
    return true;
}

// 0xb2e46e
bool cHitMan::RemoveTrackData(cIHitTrackDataBlock *block)
{
    ++mTrackDataUsers;
    const TrackData removed(block);
    mTrackData.remove_if([block](const TrackData &data) { return data.Get() == block; });
    --mTrackDataUsers;
    return true;
}

// 0xb2daa2
bool cHitMan::FindTrack(uint32_t id, cIHitTrackDataBlock **block, int32_t *offset)
{
    ++mTrackDataUsers;
    bool found = false;
    for (const TrackData &data : mTrackData) {
        uint32_t start;
        if (!data->FindTrack(id, &start)) continue;
        *block = data.Get();
        *offset = static_cast<int32_t>(start);
        found = true;
        break;
    }
    --mTrackDataUsers;
    return found;
}

// 0xb2e6f2
const uint8_t *cHitMan::GetTrackAddress(uint32_t id)
{
    const HitManRef hitMan; // the registered manager, not this one
    cIHitTrackDataBlock *block = nullptr;
    int32_t offset = 0;
    return hitMan->FindTrack(id, &block, &offset) ? block->GetBase() + offset : nullptr;
}

// ---- the players and channels ----

// 0xb2d344
bool cHitMan::SetCurrentTrack(cIGZSnd *track)
{
    ClearCurrentTrack(track);
    mCurrentTracks->push_back(track);
    return true;
}

// 0xb2e42c
bool cHitMan::ClearCurrentTrack(cIGZSnd *)
{
    if (!mCurrentTracks->empty()) mCurrentTracks->pop_front();
    return true;
}

// 0xb2d56f
bool cHitMan::CreateTrackPlayer(uint32_t riid, void **out)
{
    return cHitTrackPlayer::CreateTrackPlayer(riid, out);
}

// 0xb2d42c
bool cHitMan::CreateChannel(uint32_t, cIGZSnd **out)
{
    void *made = nullptr;
    const bool created = (new cHitChannel)->QueryInterface(cIGZSnd::kIid, &made);
    cIGZSnd *const channel = static_cast<cIGZSnd *>(made);
    if (created && channel) mChannels.push_back(channel);
    *out = channel;
    return created;
}

// 0xb2d83e
void cHitMan::RemoveChannel(cIGZSnd *channel)
{
    const auto known = std::find(mChannels.begin(), mChannels.end(), channel);
    if (known == mChannels.end()) return;
    mChannels.erase(known);
    channel->Release();
}

// 0xb2e906
void cHitMan::UpdateSoundsForView()
{
    if (mSoundSystem) mSoundSystem->ForEachUpdateTarget(&UpdateSoundForView, 0, nullptr);
}

// 0xb2db0f
void cHitMan::ReportError(cIHitTrackPlayer *player, const char *text)
{
    mErrorFunction(player, text);
}

// 0xb2e2d6: at least `low`, below `high`
uint32_t cHitMan::Random(int32_t high, int32_t low)
{
    return mRandom.RandomUint32Uniform(static_cast<uint32_t>(high) - low) + low;
}

// ---- the sound environment models ----

// 0xb2e2ee
bool cHitMan::AddEnvironmentModel(cIHitSem *model)
{
    const uint32_t id = model->GetId();
    mEnvironmentModels[id] = model;
    return id != 0;
}

// 0xb2e448
bool cHitMan::RemoveEnvironmentModel(uint32_t id)
{
    return mEnvironmentModels.erase(id) != 0;
}

// 0xb2e3fe
bool cHitMan::RemoveEnvironmentModels()
{
    mEnvironmentModels.clear();
    return true;
}

// 0xb2d9e9
cIHitSem *cHitMan::GetEnvironmentModel(uint32_t id)
{
    const auto known = mEnvironmentModels.find(id);
    return known != mEnvironmentModels.end() ? known->second.Get() : nullptr;
}

// 0xb2da08
bool cHitMan::QueryEnvironmentModel(uint32_t id, uint32_t riid, void **out)
{
    const auto known = mEnvironmentModels.find(id);
    return known != mEnvironmentModels.end() && known->second->QueryInterface(riid, out);
}

// 0xb2da33
cIHitSem *cHitMan::GetEnvironmentModelAt(uint32_t index)
{
    return std::next(mEnvironmentModels.begin(), index)->second.Get();
}

// ---- what the scripts share ----

// 0xb2e598
bool cHitMan::SetGlobal(uint32_t id, uint32_t value)
{
    gz::AnyUint32 number(value);
    mGlobals->SetProperty(&id, &number);
    return true;
}

// 0xb2d9bc
uint32_t cHitMan::GetGlobal(uint32_t id)
{
    gz::AnyUint32 number(0);
    mGlobals->GetPropertyValue(&id, &number);
    return number.mValue;
}

// 0xb2da9a
bool cHitMan::GetSourceParameter(uint32_t object, uint32_t parameter, uint32_t *out)
{
    return mSourceParameterProvider->GetSourceParameter(object, parameter, out);
}

// 0xb2e32c
bool cHitMan::SetSourceParameterProvider(cIHitSourceParameterProvider *provider)
{
    mSourceParameterProvider = provider;
    return true;
}

// 0xb2d488
cIHitControlGroup *cHitMan::GetControlGroup(int32_t id)
{
    const auto known = mControlGroups.find(id);
    if (known != mControlGroups.end()) return known->second;
    cIHitControlGroup *const group = new cHitControlGroup(id);
    group->AddRef();
    mControlGroups[id] = group;
    return group;
}

// 0xb2d365
bool cHitMan::AddToControlGroup(int32_t group, int32_t number)
{
    const HitManRef hitMan; // the registered manager, not this one
    hitMan->GetControlGroup(group)->AddNumber(number);
    return true;
}

// 0xb2e5c6
void cHitMan::SetSequenceGroupTrack(uint32_t group, cIGZSnd *track)
{
    mSequenceGroups[group] = track;
}

// 0xb2da5f
bool cHitMan::GetSequenceGroupTrack(uint32_t group, cIGZSnd **track)
{
    const auto known = mSequenceGroups.find(group);
    *track = known != mSequenceGroups.end() ? known->second.Get() : nullptr;
    return known != mSequenceGroups.end();
}

// 0xb2d2f8
void cHitMan::SetSegment(uint32_t group, cIGZUnknown *segment)
{
    mSegments[group] = segment;
}

// 0xb2d810
bool cHitMan::QuerySegment(uint32_t group, uint32_t riid, void **out)
{
    const auto known = mSegments.find(group);
    return known != mSegments.end() && known->second->QueryInterface(riid, out);
}

// 0xb2e409
void cHitMan::RemoveSegment(uint32_t group)
{
    mSegments.erase(group);
}

// 0xb2d8a7
uint32_t cHitMan::GetSegmentGroup(cIGZUnknown *segment)
{
    for (const auto &[group, known] : mSegments)
        if (known.Get() == segment) return group;
    return 0;
}

// 0xb2d3b0
bool cHitMan::AddTypeGroup(uint32_t type, uint32_t group)
{
    std::list<uint32_t> *&groups = mTypeGroups[type];
    if (!groups) groups = new std::list<uint32_t>;
    if (std::find(groups->begin(), groups->end(), group) == groups->end()) groups->push_back(group);
    return true;
}

// 0xb2d8e0: the list in the first group that has it. The interface asked for is not looked at: always cIHitList.
bool cHitMan::GetHitList(uint32_t idLow, uint32_t idHigh, uint32_t, void **out)
{
    const ResourceManager manager = GetResourceManager();
    const auto known = mTypeGroups.find(kHitListType);
    if (known == mTypeGroups.end() || !known->second) return false;
    for (const uint32_t group : *known->second) {
        const cGZPersistResourceKey key{kHitListType, group, idLow, idHigh};
        if (static_cast<uint8_t>(manager->GetResource(key, cIHitList::kIid, out, 0, 0))) return true;
    }
    return false;
}

// ---- ducking: the tracks with a priority below the highest of these play at half volume (ChannelVolume, cHitSemDefaults) ----

// 0xb2d5e3
void cHitMan::Duck(cIGZSnd *track, uint32_t priority)
{
    if (!mInitialized) return;
    const auto known = mDuckPriorities.find(track);
    if (priority == 0) {
        if (known == mDuckPriorities.end()) return;
        mDuckPriorities.erase(known);
    } else {
        const auto value = static_cast<int32_t>(priority);
        if (known != mDuckPriorities.end() && known->second == value) return;
        mDuckPriorities[track] = value;
    }
    SetGlobal(hit::kRegDuckPriority, GetHighestDuckPriority());
    UpdateSoundsForView();
}

// 0xb2d662
uint32_t cHitMan::GetDuckPriority(cIGZSnd *track)
{
    const auto known = mDuckPriorities.find(track);
    return known != mDuckPriorities.end() ? known->second : 0;
}

// 0xb2d58f
uint32_t cHitMan::GetHighestDuckPriority()
{
    int32_t highest = 0;
    for (const auto &[track, priority] : mDuckPriorities) highest = std::max(highest, priority);
    return highest;
}

// 0xb2d5c0
void cHitMan::ClearDucking()
{
    mDuckPriorities.clear();
    SetGlobal(hit::kRegDuckPriority, 0);
    UpdateSoundsForView();
}

// 0xb2e176
bool cHitMan::Reset()
{
    ClearDucking();
    return true;
}
