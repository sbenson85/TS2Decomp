// The creators of the sounds nobody has registered: see cHitSegmentCreators.h.
#include "audio/cHitSegmentCreators.h"

#include "audio/HitTrackProperties.h"
#include "audio/SoundResourceServices.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cIHit.h"
#include "rz/StaticGetters.h"

#include <cstddef>

namespace {

constexpr uint32_t kSoundClass = 0x3b1ea5be;       // the renderer's sound (cGZSndEa)
constexpr uint32_t kPropertySetIid = 0xebb10cdd;   // cIGZPropertySetUint32
constexpr uint32_t kSndDefParserIid = 0x7b8c0324;

// What both creators do for a query: the faces that `riid` can be.
template <class Creator> bool QueryCreator(Creator *creator, uint32_t riid, void **out)
{
    if (riid == 1 || riid == cIGZSoundCreatorSoundDefRegistrar::kIid)
        *out = static_cast<cIGZSoundCreatorSoundDefRegistrar *>(creator);
    else if (riid == cIGZSoundCreator::kIid)
        *out = static_cast<cIGZSoundCreator *>(creator);
    else if (riid == cIGZSndDefParserRegistrar::kIid)
        *out = static_cast<cIGZSndDefParserRegistrar *>(creator);
    else
        return false;
    creator->AddRef();
    return true;
}

// DEVIATION(ub-fix): 0xb2a6bd releases the parser even when the candidate isn't one, through a null pointer.
cRZAutoRefCount<cIGZUnknown> QueryParser(cIGZUnknown *candidate)
{
    cRZAutoRefCount<cIGZUnknown> parser;
    candidate->QueryInterface(kSndDefParserIid, parser.AsPPVoid());
    return parser;
}

} // namespace

// ---- cHitSegmentTrackCreator -----------------------------------------------------------------------------------------

void cHitSegmentTrackCreator::CheckLayout()
{
    static_assert(offsetof(cHitSegmentTrackCreator, mRefCount) == 0x0c);
    static_assert(offsetof(cHitSegmentTrackCreator, mResources) == 0x10);
    static_assert(offsetof(cHitSegmentTrackCreator, mGroups) == 0x14);
    static_assert(offsetof(cHitSegmentTrackCreator, mParser) == 0x1c);
}

cHitSegmentTrackCreator::cHitSegmentTrackCreator() : mResources(QueryResourceManager()) {}

cHitSegmentTrackCreator::~cHitSegmentTrackCreator() = default;

cHitSegmentTrackCreator *__cdecl cHitSegmentTrackCreator::Create() { return new cHitSegmentTrackCreator; }

bool cHitSegmentTrackCreator::QueryInterface(uint32_t riid, void **out) { return QueryCreator(this, riid, out); }

uint32_t cHitSegmentTrackCreator::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cHitSegmentTrackCreator::RegisterGroup(uint32_t group, const cIGZString *, uint32_t, uint32_t)
{
    mGroups.push_back(group);
    return true;
}

bool cHitSegmentTrackCreator::SetParser(cIGZUnknown *parser)
{
    mParser = QueryParser(parser);
    return true;
}

bool cHitSegmentTrackCreator::CreateSound(uint32_t instance, uint32_t instanceHigh, uint32_t, uint32_t, uint32_t riid, void **out)
{
    const auto findTrack = [&](cRZAutoRefCount<cIGZUnknown> &track) {
        for (const uint32_t group : mGroups)
            for (const uint32_t type : {cHitPropertySetTrackResource::kTextType, cHitPropertySetTrackResource::kXmlType}) {
                const cGZPersistResourceKey key{type, group, instance, instanceHigh};
                if (static_cast<uint8_t>(mResources->GetResource(key, kPropertySetIid, track.AsPPVoid(), 0, 0))) return true;
            }
        return false;
    };
    cRZAutoRefCount<cIGZUnknown> track;
    if (!findTrack(track)) return false;

    HitManRef hitMan;
    cRZAutoRefCount<cIHitTrackPlayer> player;
    if (!hitMan->CreateTrackPlayer(cIHitTrackPlayer::kIid, player.AsPPVoid()) || !player) return false;
    player->SetPropertySet(track.Get());
    player->ClearRuntimeRegisters();
    return player->QueryInterface(riid, out);
}

// ---- cHitSegmentDataSourceChannelCreator -----------------------------------------------------------------------------

void cHitSegmentDataSourceChannelCreator::CheckLayout()
{
    static_assert(offsetof(cHitSegmentDataSourceChannelCreator, mRefCount) == 0x0c);
    static_assert(offsetof(cHitSegmentDataSourceChannelCreator, mGroups) == 0x10);
    static_assert(offsetof(cHitSegmentDataSourceChannelCreator, mResources) == 0x18);
    static_assert(offsetof(cHitSegmentDataSourceChannelCreator, mParser) == 0x1c);
    static_assert(offsetof(cHitSegmentDataSourceChannelCreator, mSoundManager) == 0x20);
}

cHitSegmentDataSourceChannelCreator::cHitSegmentDataSourceChannelCreator()
    : mResources(QueryResourceManager()), mSoundManager(SoundManagerRef().Get())
{
}

cHitSegmentDataSourceChannelCreator::~cHitSegmentDataSourceChannelCreator() = default;

cHitSegmentDataSourceChannelCreator *__cdecl cHitSegmentDataSourceChannelCreator::Create()
{
    return new cHitSegmentDataSourceChannelCreator;
}

bool cHitSegmentDataSourceChannelCreator::QueryInterface(uint32_t riid, void **out) { return QueryCreator(this, riid, out); }

uint32_t cHitSegmentDataSourceChannelCreator::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cHitSegmentDataSourceChannelCreator::RegisterGroup(uint32_t group, const cIGZString *, uint32_t, uint32_t)
{
    mGroups.push_back(group);
    return true;
}

bool cHitSegmentDataSourceChannelCreator::SetParser(cIGZUnknown *parser)
{
    mParser = QueryParser(parser);
    return true;
}

bool cHitSegmentDataSourceChannelCreator::CreateSound(uint32_t instance, uint32_t instanceHigh, uint32_t a, uint32_t b,
                                                      uint32_t riid, void **out)
{
    constexpr uint32_t kDataSourceMode = 2; // 0xb2a06b passes it; the sounds' SetDataSource ignores it
    const uint64_t id = uint64_t{instanceHigh} << 32 | instance;
    cRZAutoRefCount<gzsnd::cIGZSndDataSource> source;
    if (!mSoundManager->CreateObject2(id, a, b, gzsnd::cIGZSndDataSource::kIid, source.AsPPVoid())) return false;

    cRZAutoRefCount<cIGZSndDataSourceHolder> sound;
    GZCOM()->GetClassObject(kSoundClass, cIGZSndDataSourceHolder::kIid, sound.AsPPVoid());
    if (!sound) return false;
    sound->SetDataSource(source.Get(), kDataSourceMode);

    // What the sound lacks comes from the default channel's definition (cHitMan's kDefaultChannelKey).
    cRZAutoRefCount<cIGZSndRegisterSet> registers;
    sound->QueryInterface(cIGZSndRegisterSet::kIid, registers.AsPPVoid());
    registers->SetRegister(hittrack::kParentTrackHigh, 0x0dd2d94d, false);
    registers->SetRegister(hittrack::kParentTrack, 0xcb954e2c, false);
    return sound->QueryInterface(riid, out);
}
