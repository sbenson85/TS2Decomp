// nTSCASCore::cTSBodyPartDataFactory (/O2): reads and writes the points of a Sim's body parts. The record's format is in
// cas/cTSBodyPartDataFactory.h.
#include "cas/cTSBodyPartDataFactory.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // kServiceId
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h" // RZFramework

#include <algorithm>
#include <cmath>
#include <map>

namespace nTSCASCore {
namespace {

constexpr uint32_t kInputStreamIid = 0x051b11bd;  // the record as a cIGZIStream
constexpr uint32_t kOutputStreamIid = 0xc51b11cb; // the record as a cIGZOStream

constexpr uint32_t kVersionPlainPoints = 1;
constexpr uint32_t kVersionDeltas = 2;
constexpr uint32_t kVersionCurrent = 5;

// What ends each section of a record.
constexpr uint32_t kIdsMarker = 0x6b657965;     // 'keye'
constexpr uint32_t kPaletteMarker = 0x6d737472; // 'mstr'
constexpr uint32_t kPointsMarker = 0x64617461;  // 'data'

// How far apart two points of the palette may be and still be stored as one.
constexpr float kSamePointTolerance = 0.0001f;

using IdList = std::vector<uint32_t>;

// 0xcdda50
void AcquireBodyPartSystem(cRZAutoRefCount<cITSCASBodyPartSystem> &system)
{
    if (cIGZFrameWork *framework = RZFramework()) {
        framework->GetSystemService(cTSCASBodyPartSystem::kServiceId, cITSCASBodyPartSystem::kIid, system.AsPPVoid());
    }
}

uint32_t ReadUint32(cIGZIStream *stream)
{
    uint32_t value = 0;
    stream->GetUint32(&value);
    return value;
}

uint16_t ReadUint16(cIGZIStream *stream)
{
    uint16_t value = 0;
    stream->GetUint16(&value);
    return value;
}

void ReadPoints(cIGZIStream *stream, PartPointVector &points, uint32_t count)
{
    points.resize(count);
    stream->GetVoid(points.data(), count * sizeof(PartPoint));
}

// The part ids and the marker after them; false without the marker.
bool ReadIds(cIGZIStream *stream, IdList &ids)
{
    const uint32_t count = ReadUint32(stream);
    for (uint32_t i = 0; i < count; ++i) ids.push_back(ReadUint32(stream));
    return ReadUint32(stream) == kIdsMarker;
}

// Version 1, after the version number.
bool ReadPlainPoints(cIGZIStream *stream, cIGZUnknown *resource)
{
    cRZAutoRefCount<cITSBodyPartData> data;
    if (!resource->QueryInterface(cITSBodyPartData::kInterfaceId, data.AsPPVoid())) return false;
    data->Clear();

    IdList ids;
    if (!ReadIds(stream, ids)) return false;
    for (const uint32_t id : ids) {
        if (const uint32_t count = ReadUint32(stream)) {
            PartPointVector points;
            ReadPoints(stream, points, count);
            data->SetPoints(id, &points);
        }
    }
    return ReadUint32(stream) == kPointsMarker;
}

// Versions 2 to 5, after the version number.
bool ReadIndexedPoints(cIGZIStream *stream, cIGZUnknown *resource, uint32_t version)
{
    IdList ids;
    if (!ReadIds(stream, ids)) return false;

    PartPointVector palette;
    ReadPoints(stream, palette, ReadUint16(stream));
    if (ReadUint32(stream) != kPaletteMarker) return false;

    cRZAutoRefCount<cITSBodyPartData> data;
    if (!resource->QueryInterface(cITSBodyPartData::kInterfaceId, data.AsPPVoid())) return false;
    data->Clear();

    const cRZAutoRefCount<cITSBodyPartData> stored(new cTSBodyPartData);
    for (const uint32_t id : ids) {
        if (const uint16_t count = ReadUint16(stream)) {
            PointIndexVector indices(count);
            stream->GetVoid(indices.data(), count * sizeof(uint16_t));
            PartPointVector points;
            ExpandPoints(indices, &points, palette);
            stored->SetPoints(id, &points);
        }
    }
    if (ReadUint32(stream) != kPointsMarker) return false;

    cRZAutoRefCount<cITSCASBodyPartSystem> system;
    AcquireBodyPartSystem(system);
    if (version == kVersionDeltas) {
        system->ExportPointPositions(stored.Get(), data.Get());
    } else {
        system->ExportPositionsByUv(stored.Get(), data.Get(), version);
    }
    return true;
}

// The place of `point` in the palette, where it is added unless a point close enough is there already. The number is 16
// bits wide in the record; a face has far fewer distinct points.
uint16_t FindOrAddPoint(PartPointVector &palette, const PartPoint &point)
{
    const auto same = std::find_if(palette.begin(), palette.end(), [&point](const PartPoint &known) {
        return std::fabs(known.mXyz[0] - point.mXyz[0]) < kSamePointTolerance &&
               std::fabs(known.mXyz[1] - point.mXyz[1]) < kSamePointTolerance &&
               std::fabs(known.mXyz[2] - point.mXyz[2]) < kSamePointTolerance;
    });
    const auto index = static_cast<uint16_t>(same - palette.begin());
    if (same == palette.end()) palette.push_back(point);
    return index;
}

} // namespace

// 0xce7e10
void __cdecl ExpandPoints(const PointIndexVector &indices, PartPointVector *points, const PartPointVector &palette)
{
    points->clear();
    points->reserve(indices.size());
    for (const uint16_t index : indices) points->push_back(palette.at(index));
}

bool cTSBodyPartDataFactory::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kInterfaceId) {
        *out = static_cast<cIGZPersistResourceFactory *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

uint32_t cTSBodyPartDataFactory::AddRef() { return cRZUnknown::AddRef(); }

uint32_t cTSBodyPartDataFactory::Release() { return cRZUnknown::Release(); }

bool cTSBodyPartDataFactory::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                                            uint32_t a5)
{
    cRZAutoRefCount<cIGZUnknown> created;
    // cIGZPersistResourceFactory::CreateInstance takes ifaces::cIGZPersistDBRecord * (shared across 8+ factory classes).
    auto *const rec = reinterpret_cast<cIGZPersistDBRecord *>(record);
    if (!CreateInstanceByType(rec->GetKey().type, riid, created.AsPPVoid(), a4, a5)) return false;
    if (!Read(created.Get(), rec)) return false;
    return created->QueryInterface(riid, out);
}

// 0xceaa30
bool cTSBodyPartDataFactory::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    if (type != cTSBodyPartData::kResourceType) return false;
    const cRZAutoRefCount<cITSBodyPartData> created(new cTSBodyPartData);
    created->SetType(type);
    return created->QueryInterface(riid, out);
}

// 0xcf5f50
bool cTSBodyPartDataFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZIStream> stream;
    if (!record->QueryInterface(kInputStreamIid, stream.AsPPVoid())) return false;
    const uint32_t version = ReadUint32(stream.Get());
    if (version == kVersionPlainPoints) return ReadPlainPoints(stream.Get(), resource);
    if (version >= kVersionDeltas && version <= kVersionCurrent) {
        return ReadIndexedPoints(stream.Get(), resource, version);
    }
    return false;
}

// 0xcfc460
bool cTSBodyPartDataFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    cRZAutoRefCount<cIGZOStream> stream;
    if (!record->QueryInterface(kOutputStreamIid, stream.AsPPVoid())) return false;
    cRZAutoRefCount<cITSBodyPartData> data;
    if (!resource->QueryInterface(cITSBodyPartData::kInterfaceId, data.AsPPVoid())) return false;

    // Stored relative to the body the Sim starts from.
    const cRZAutoRefCount<cITSBodyPartData> deltas(new cTSBodyPartData);
    cRZAutoRefCount<cITSCASBodyPartSystem> system;
    AcquireBodyPartSystem(system);
    system->ExportPointDeltas(data.Get(), deltas.Get());

    stream->SetUint32(kVersionCurrent);
    const IdList &ids = *deltas->GetIds();
    stream->SetUint32(static_cast<uint32_t>(ids.size()));
    for (const uint32_t id : ids) stream->SetUint32(id);
    stream->SetUint32(kIdsMarker);

    PartPointVector palette;
    std::map<uint32_t, PointIndexVector> indicesById;
    for (const uint32_t id : ids) {
        const PartPointVector *const points = deltas->GetPoints(id);
        if (!points || points->empty()) continue;
        PointIndexVector &indices = indicesById[id];
        for (const PartPoint &point : *points) indices.push_back(FindOrAddPoint(palette, point));
    }

    const auto paletteSize = static_cast<uint16_t>(palette.size());
    stream->SetUint16(paletteSize);
    // ORIGINAL-BUG: 0xcfc460 takes the address of the palette's first point unchecked by its size, so saving a body
    // without points throws std::out_of_range.
    stream->SetVoid(&palette.at(0), paletteSize * sizeof(PartPoint));
    stream->SetUint32(kPaletteMarker);

    for (const uint32_t id : ids) {
        const auto found = indicesById.find(id);
        if (found == indicesById.end()) {
            stream->SetUint16(0);
            continue;
        }
        const PointIndexVector &indices = found->second;
        const auto count = static_cast<uint16_t>(indices.size());
        stream->SetUint16(count);
        if (count != 0) stream->SetVoid(indices.data(), count * sizeof(uint16_t));
    }
    stream->SetUint32(kPointsMarker);
    return true;
}

} // namespace nTSCASCore
