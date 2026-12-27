// Makes the data sources of the sounds in the resource database: see cGZSndSegmentDataSourceCreator.h.
#include "audio/cGZSndSegmentDataSourceCreator.h"

#include "audio/SoundResourceServices.h"
#include "audio/cGZSndSegmentDataSourceUTalk.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZSndSegmentDataSources.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZString.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"

#include <algorithm>
#include <cstddef>

namespace {

using gzsnd::cIGZSndDataSource;

constexpr uint32_t kSoundType = 0x2026960b;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;
constexpr uint32_t kSpeexSourceClass = 0x6d4df5bf, kMp3SourceClass = 0x3cec2b47; // the registry's classes that read sounds

bool Supports(cIGZSndDataSource &source, cIGZPersistDBSerialRecord *stream)
{
    source.SetStream(stream);
    if (source.IsSupported()) return true;
    source.SetStream(nullptr);
    return false;
}

// The first source that supports the stream, or null.
// ORIGINAL-BUG: 0xb26999 doesn't go back to the start of the stream for the next source. cGZSndSegmentWavDataSource reads
// on to the end for a chunk, so a stream of cGZSndSegmentDataSourceUTalk's is never recognized.
cRZAutoRefCount<cIGZSndDataSource> FindSource(cIGZPersistDBSerialRecord *stream)
{
    cRZAutoRefCount<cIGZSndDataSource> source;
    for (const uint32_t classId : {kSpeexSourceClass, kMp3SourceClass}) {
        const uint32_t made = GZCOM()->GetClassObject(classId, cIGZSndDataSource::kIid, source.AsPPVoid());
        if (static_cast<uint8_t>(made) && Supports(*source.Get(), stream)) return source;
    }
    source = new cGZSndSegmentDataSourceXA;
    if (Supports(*source.Get(), stream)) return source;
    source = new cGZSndSegmentWavDataSource;
    if (Supports(*source.Get(), stream)) return source;
    source = new cGZSndSegmentDataSourceUTalk;
    if (Supports(*source.Get(), stream)) return source;
    source = nullptr;
    return source;
}

} // namespace

void cGZSndSegmentDataSourceCreator::CheckLayout()
{
    static_assert(offsetof(cGZSndSegmentDataSourceCreator, mResources) == 0x08);
    static_assert(offsetof(cGZSndSegmentDataSourceCreator, mGroups) == 0x0c);
}

cGZSndSegmentDataSourceCreator::cGZSndSegmentDataSourceCreator() : mResources(QueryResourceManager()) {}

cGZSndSegmentDataSourceCreator::~cGZSndSegmentDataSourceCreator() = default;

cGZSndSegmentDataSourceCreator *__cdecl cGZSndSegmentDataSourceCreator::Create()
{
    return new cGZSndSegmentDataSourceCreator;
}

bool cGZSndSegmentDataSourceCreator::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndSegmentDataSourceCreator::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cGZSndSegmentDataSourceCreator::CreateObject(uint64_t id, uint32_t, uint32_t, uint32_t iid, void **out)
{
    for (const uint32_t group : mGroups) {
        const cGZPersistResourceKey key{kSoundType, group, static_cast<uint32_t>(id), static_cast<uint32_t>(id >> 32)};
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        if (!mResources->FindSegmentWithKey(key, segment.AsOut())) continue;
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        if (!mResources->OpenRecord(key, record.AsOut(), 0)) continue;

        cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
        if (record->QueryInterface(kSerialRecordIid, stream.AsPPVoid())) {
            if (const auto source = FindSource(stream.Get())) return source->QueryInterface(iid, out);
        }
        record->Close();
    }
    return false;
}

bool cGZSndSegmentDataSourceCreator::AddType(uint32_t type, const cIGZString *classId)
{
    ForgetGroup(type);
    mGroups.push_back(StringKeyParser::ParseNumber(classId->ToChar()));
    return true;
}

void cGZSndSegmentDataSourceCreator::ForgetGroup(uint32_t group)
{
    const auto found = std::find(mGroups.begin(), mGroups.end(), group);
    if (found != mGroups.end()) mGroups.erase(found);
}
