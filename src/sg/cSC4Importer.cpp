#include "sg/cSC4Importer.h"

#include "app/ReportText.h"
#include "compgeom/Matrix4.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSNHoodFloraOccupant.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "ifaces/cITSNHoodPropOccupant.h"
#include "ifaces/cITSNHoodRoadOccupant.h"
#include "ifaces/cITSNHoodRoadOccupantWithModel.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZVariant.h"
#include "sg/cIndexedMeshBuilder.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_cSC4Importer_Constructor=??0cSC4Importer@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cSC4Importer_Destructor=??1cSC4Importer@nTSSG@@QAE@XZ")

namespace nTSSG {

namespace {

constexpr uint32_t kDBPFSegmentClsid = 0x086d4a89;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;
constexpr uint32_t kSC4HeaderType = 0x8a91e7e3;
constexpr uint32_t kSC4HeaderGroup = 0xe98f9525;
constexpr uint32_t kSC4SubfileGroup = 0x299b2d1b;
constexpr uint32_t kSC4DirectoryType = 0x499b23fe;
constexpr uint32_t kSC4FloraType = 0xa9c05c85;
constexpr uint32_t kSC4NetworkType = 0xc9c05c6e;
constexpr uint32_t kSC4ModelNetworkType = 0x49cc1bcd;
constexpr uint32_t kSC4PrebuiltNetworkType = 0x8a4bd52b;
constexpr uint32_t kSC4HeightMapType = 0xa9dd6ff4;
constexpr uint32_t kSC4RecordEntryTag = 0xa9bee9ac; // a record header sub-entry holding a count, not a variant
constexpr float kSC4ToTS2Scale = 1.25f;
constexpr float kSC4SeaLevel = 250.0f;
constexpr float kRoadLift = 0.4f;     // roads sit this far above the terrain
constexpr float kTileSize = 10.0f;    // a TS2 terrain tile, in world units
constexpr float kFloraMargin = 2.0f;  // trees stay this far inside the neighborhood's edges
constexpr float kFloraJitter = 2.6f;
constexpr float kFloraSpacing = 5.3f;

// The road kinds a plain network tile can become, and the catalog extras two of them carry as a prop.
constexpr uint32_t kRoadStraight = 0x4b00;
constexpr uint32_t kRoadEnd = 0x300;
constexpr uint32_t kRoadCorner = 0xf00;
constexpr uint32_t kRoadT = 0x5700;
constexpr uint32_t kRoadCross = 0x20700;
constexpr uint32_t kRoadTPropGuid = 0x31;
constexpr uint32_t kRoadCrossPropGuid = 0x32;

// A corner of a road quad as cITSNHoodRoadOccupant::SetQuad takes it.
struct RoadQuadCorner {
    float x, y, z;
    float u, v;
};
static_assert(sizeof(RoadQuadCorner) == 0x14);

// The corners of a terrain tile, counter-clockwise from its origin.
constexpr int32_t kCornerX[4] = {0, 0, 1, 1};
constexpr int32_t kCornerY[4] = {0, 1, 1, 0};

// Round to nearest (ties to even) the way the original does: adding 1.5 * 2^23 leaves the rounded value in the low
// mantissa bits of the float sum (exact for |value| < 2^22).
int32_t RoundToInt(float value)
{
    const float shifted = value + 12582912.0f;
    int32_t bits;
    std::memcpy(&bits, &shifted, sizeof(bits));
    return bits - 0x4b400000;
}

template <class T> void ReleaseAndClear(T *&ptr)
{
    if (T *old = ptr) {
        ptr = nullptr;
        old->Release();
    }
}

template <class T> void AssignRef(T *&slot, T *next)
{
    if (next == slot) return;
    T *old = slot;
    if (next) next->AddRef();
    slot = next;
    if (old) old->Release();
}

// Opens the `type` subfile of `segment` and calls readOne(serial) for each of its `count` records. Each record starts
// with its size, a CRC and a memory address (12 bytes); the next record starts `size` bytes after the current one,
// whatever readOne consumed.
template <class ReadOne>
void ForEachSubfileRecord(cIGZPersistDBSegment *segment, uint32_t type, uint32_t count, ReadOne readOne)
{
    const cGZPersistResourceKey key{type, kSC4SubfileGroup, 0, 0};
    cIGZPersistDBRecord *record = nullptr;
    if (segment->OpenRecord(key, &record, 1)) {
        cIGZPersistDBSerialRecord *serial = nullptr;
        void *rawSerial = nullptr;
        if (record->QueryInterface(kSerialRecordIid, &rawSerial)) {
            serial = static_cast<cIGZPersistDBSerialRecord *>(rawSerial);
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t start = serial->GetPosition();
                uint32_t size = 0;
                uint32_t crc = 0;
                uint32_t address = 0;
                serial->GetFieldUint32Array(&size, 1);
                serial->GetFieldUint32Array(&crc, 1);
                serial->GetFieldUint32Array(&address, 1);
                readOne(serial);
                serial->SeekAbsolute(start + size);
            }
        }
        segment->CloseRecord(record);
        if (serial) serial->Release();
    }
    if (record) record->Release();
}

} // namespace

cSC4Importer::cSC4Importer() { InitRoadPieces(); }

cSC4Importer::~cSC4Importer()
{
    ReleaseAndClear(mOccupantManager);
    ReleaseAndClear(mTerrain);
    ReleaseAndClear(mNeighborhood);
    Close();
    for (auto &pieces : mRoadPieces) std::vector<SC4RoadPiece>().swap(pieces);
    ReleaseAndClear(mSegment);
}

bool cSC4Importer::Close()
{
    if (mSegment && mSegment->IsOpen()) {
        mSegment->Close();
        mSegment->Shutdown();
        ReleaseAndClear(mSegment);
        return true;
    }
    return false;
}

bool cSC4Importer::Open(const cIGZString *path, bool writeMode)
{
    Close();
    cIGZCOM *com = GZCOM();
    ReleaseAndClear(mSegment);
    void *rawSeg = nullptr;
    com->GetClassObject(kDBPFSegmentClsid, cIGZPersistDBSegment::kIID, &rawSeg);
    mSegment = static_cast<cIGZPersistDBSegment *>(rawSeg);
    // ORIGINAL-BUG: 0x3a8690 does not null-check mSegment after GetClassObject.
    if (mSegment->Init()) {
        mSegment->SetPath(*path);
        if (mSegment->Open(!writeMode, writeMode) != 0) return true;
        mSegment->Shutdown();
    }
    ReleaseAndClear(mSegment);
    return false;
}

bool __stdcall cSC4Importer::ReadHeader(cIGZPersistDBSegment *segment, SC4Header *out)
{
    if (!segment) return false;
    uint32_t size = sizeof(SC4Header);
    std::memset(out, 0, sizeof(SC4Header));
    const cGZPersistResourceKey key{kSC4HeaderType, kSC4HeaderGroup, 3, 0};
    const uint32_t read = segment->ReadRecord(key, out, &size);
    return read == size;
}

bool cSC4Importer::IsCurrent()
{
    return ReadHeader(mSegment, &mHeader) && mHeader.width == kRequiredTileExtent &&
           mHeader.height == kRequiredTileExtent;
}

void cSC4Importer::AcquireNeighborhoodRefs()
{
    cITSGlobals *globals = TSGlobals();
    AssignRef(mNeighborhood, globals->GetNeighborhood());
    AssignRef(mTerrain, globals->GetNeighborhoodTerrain());
    AssignRef(mOccupantManager, static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager()));
}

void cSC4Importer::ResetTerrainSize(uint32_t width, uint32_t height)
{
    if (mTerrain) {
        mTerrain->Shutdown();
        mNeighborhood->SetSize(width, height);
        mTerrain->Initialize();
    }
    if (mOccupantManager) {
        mOccupantManager->Shutdown();
        mOccupantManager->Initialize();
    }
}

bool cSC4Importer::LoadTerrain()
{
    if (!ReadHeader(mSegment, &mHeader) || !mTerrain) return false;
    ResetTerrainSize(mHeader.width * 2u - 2u, mHeader.height * 2u - 2u);
    return LoadTerrainHeights(mSegment);
}

uint32_t cSC4Importer::ReadSubfileCount(uint32_t targetType)
{
    const cGZPersistResourceKey key{kSC4DirectoryType, kSC4SubfileGroup, 0, 0};
    uint32_t count = 0;
    cIGZPersistDBRecord *record = nullptr;
    if (mSegment->OpenRecord(key, &record, 1)) {
        cIGZPersistDBSerialRecord *serial = nullptr;
        void *rawSerial = nullptr;
        if (record->QueryInterface(kSerialRecordIid, &rawSerial)) {
            serial = static_cast<cIGZPersistDBSerialRecord *>(rawSerial);
            uint32_t version = 0;
            uint32_t numEntries = 0;
            uint32_t unused = 0;
            serial->GetFieldUint32Array(&version, 1);
            serial->GetFieldUint32Array(&numEntries, 1);
            serial->GetFieldUint32Array(&unused, 1);
            if (version == 1) {
                for (uint32_t i = 0; i < numEntries; ++i) {
                    uint32_t entryType = 0;
                    serial->GetFieldUint32Array(&entryType, 1);
                    // ORIGINAL-BUG: 0x3a7ac0 reads into `count` unconditionally, so a missing targetType returns the
                    // last entry's count rather than 0.
                    serial->GetFieldUint32Array(&count, 1);
                    if (entryType == targetType) break;
                }
            }
        }
        mSegment->CloseRecord(record);
        if (serial) serial->Release();
    }
    if (record) record->Release();
    return count;
}

bool cSC4Importer::SkipRecordHeader(cIGZPersistDBSerialRecord *record)
{
    uint16_t tag = 0;
    record->GetFieldUint16Array(&tag, 1);
    if (tag != 4) return false;
    record->SeekRelative(0xc);
    record->GetFieldUint16Array(&tag, 1);
    if (tag != 2) return false;
    record->GetFieldUint16Array(&tag, 1);
    if (tag != 2) return false;
    uint32_t subCount = 0;
    record->GetFieldUint32Array(&subCount, 1);
    for (uint32_t i = 0; i < subCount; ++i) {
        if (!SkipRecordEntry(record)) return false;
    }
    record->SeekRelative(0xc);
    return true;
}

void cSC4Importer::ConvertPosition(float *pos)
{
    if (!pos) return;
    const float y = pos[1];
    pos[1] = pos[2] * kSC4ToTS2Scale;
    pos[0] = pos[0] * kSC4ToTS2Scale;
    pos[2] = y * kSC4ToTS2Scale;
}

bool cSC4Importer::ReadFloraRecord(SC4FloraRecord *out, cIGZPersistDBSerialRecord *record)
{
    if (!out || !record) return false;
    uint16_t version = 0;
    record->GetFieldUint16Array(&version, 1);
    if (version != 3) return false;
    if (!SkipRecordHeader(record)) return false;
    record->GetFieldUint32Array(&out->typeId, 1);
    record->GetFieldFloat32Array(&out->pos[0], 1);
    record->GetFieldFloat32Array(&out->pos[1], 1);
    record->GetFieldFloat32Array(&out->pos[2], 1);
    ConvertPosition(out->pos);
    record->SeekRelative(8);
    record->GetFieldSint8Array(&out->flag, 1);
    record->SeekRelative(5);
    return true;
}

bool cSC4Importer::LoadFlora()
{
    if (!mSegment) return false;
    const uint32_t count = ReadSubfileCount(kSC4FloraType);
    if (count != 0) {
        ForEachSubfileRecord(mSegment, kSC4FloraType, count, [this](cIGZPersistDBSerialRecord *serial) {
            SC4FloraRecord flora{};
            if (ReadFloraRecord(&flora, serial)) PlaceFlora(&flora);
        });
    }
    return true;
}

bool cSC4Importer::SkipRecordEntry(cIGZPersistDBSerialRecord *record)
{
    uint32_t unused = 0;
    uint32_t tag = 0;
    record->GetFieldUint32Array(&unused, 1);
    record->GetFieldUint32Array(&unused, 1);
    record->GetFieldUint32Array(&tag, 1);
    if (tag == kSC4RecordEntryTag) {
        uint32_t count = 0;
        record->GetFieldUint32Array(&count, 1);
        if (count != 0) record->GetFieldUint32Array(&unused, 1);
    } else {
        cRZVariant *value = nullptr;
        record->GetFieldVariant(&value);
        if (value) value->Release();
    }
    return true;
}

float cSC4Importer::ScaleHeight(float height) { return height * kSC4ToTS2Scale; }

void cSC4Importer::ToTerrainVertex(int32_t x, int32_t y, int32_t *outX, int32_t *outY)
{
    *outX = x * 2;
    *outY = y * 2;
}

bool cSC4Importer::LoadTerrainHeights(cIGZPersistDBSegment *segment)
{
    if (!segment) return false;
    mTerrain->SetWaterLevel(ScaleHeight(kSC4SeaLevel));
    bool loaded = false;
    const cGZPersistResourceKey key{kSC4HeightMapType, kSC4HeaderGroup, 1, 0};
    segment->GetRecordSize(key);
    cIGZPersistDBRecord *record = nullptr;
    if (segment->OpenRecord(key, &record, 1)) {
        cIGZPersistDBSerialRecord *serial = nullptr;
        void *rawSerial = nullptr;
        if (record->QueryInterface(kSerialRecordIid, &rawSerial)) {
            serial = static_cast<cIGZPersistDBSerialRecord *>(rawSerial);
            uint16_t version = 0;
            serial->GetFieldUint16Array(&version, 1);
            for (uint32_t y = 0; y < mHeader.height; ++y) {
                for (uint32_t x = 0; x < mHeader.width; ++x) {
                    float height = 0;
                    serial->GetFieldFloat32Array(&height, 1);
                    height = ScaleHeight(height);
                    int32_t vx = 0;
                    int32_t vy = 0;
                    ToTerrainVertex(x, y, &vx, &vy);
                    mTerrain->SetHeightAt(vx, vy, height, false);
                }
            }
            loaded = true;
        }
        segment->CloseRecord(record);
        if (serial) serial->Release();
        if (loaded) mTerrain->ResampleGrid(2);
    }
    if (record) record->Release();
    return loaded;
}

void cSC4Importer::InitRoadPieces()
{
    for (auto &pieces : mRoadPieces) pieces.clear();
    // Bits of the mask: 1 = -x, 2 = +y, 4 = +x, 8 = -y (see DecodeConnections). Mask 0 (no roads) has no pieces.
    auto add = [this](uint8_t mask, int32_t dx, int32_t dy, uint32_t kind, uint8_t rotation, uint8_t pieceMask) {
        SC4RoadPiece piece;
        piece.dx = dx;
        piece.dy = dy;
        piece.kind = kind;
        piece.rotation = rotation;
        piece.mask = pieceMask;
        mRoadPieces[mask].push_back(piece);
    };
    add(1, 0, 0, kRoadEnd, 1, 1);
    add(2, 0, 1, kRoadEnd, 0, 2);
    add(3, 0, 0, kRoadCorner, 1, 3);
    add(3, 0, 1, kRoadStraight, 0, 10);
    add(4, 1, 0, kRoadEnd, 3, 4);
    add(5, 0, 0, kRoadStraight, 1, 5);
    add(5, 1, 0, kRoadStraight, 1, 5);
    add(6, 0, 0, kRoadCorner, 0, 6);
    add(6, 1, 0, kRoadStraight, 1, 5);
    add(6, 0, 1, kRoadStraight, 0, 10);
    add(7, 0, 0, kRoadT, 1, 7);
    add(7, 1, 0, kRoadStraight, 1, 5);
    add(7, 0, 1, kRoadStraight, 0, 10);
    add(8, 0, 0, kRoadEnd, 2, 8);
    add(9, 0, 0, kRoadCorner, 2, 9);
    add(10, 0, 0, kRoadStraight, 0, 10);
    add(10, 0, 1, kRoadStraight, 0, 10);
    add(11, 0, 0, kRoadT, 2, 11);
    add(11, 0, 1, kRoadStraight, 0, 10);
    add(12, 0, 0, kRoadCorner, 3, 12);
    add(12, 1, 0, kRoadStraight, 1, 5);
    add(13, 0, 0, kRoadT, 3, 13);
    add(13, 1, 0, kRoadStraight, 1, 5);
    add(14, 0, 0, kRoadT, 0, 14);
    add(14, 1, 0, kRoadStraight, 1, 5);
    add(14, 0, 1, kRoadStraight, 0, 10);
    add(15, 0, 0, kRoadCross, 0, 15);
    add(15, 1, 0, kRoadStraight, 1, 5);
    add(15, 0, 1, kRoadStraight, 0, 10);
}

bool __stdcall cSC4Importer::DecodeConnections(uint32_t connections, uint8_t *mask)
{
    // Byte i of `connections` is SC4 edge i; its TS2 mask bit.
    static constexpr uint8_t kEdgeBit[4] = {0, 3, 2, 1};
    *mask = 0;
    for (int edge = 0; edge < 4; ++edge) {
        const uint32_t kind = (connections >> (edge * 8)) & 3;
        if (kind == 0) continue;
        if (kind != 2) return false;
        *mask |= 1 << kEdgeBit[edge];
    }
    return true;
}

bool cSC4Importer::ReadNetworkTile(SC4NetworkTile *out, cIGZPersistDBSerialRecord *record)
{
    if (!out || !record) return false;
    uint16_t version = 0;
    record->GetFieldUint16Array(&version, 1);
    if (version < 4 || version > 8) return false;
    if (!SkipRecordHeader(record)) return false;

    auto readFloat = [record](float *dst) { record->GetFieldFloat32Array(dst, 1); };
    auto readMatrix = [&] {
        for (int column = 0; column < 3; ++column)
            for (int row = 0; row < 3; ++row) readFloat(&out->matrix[row * 3 + column]);
    };
    auto readPosition = [&] {
        readFloat(&out->position[0]);
        readFloat(&out->position[1]);
        readFloat(&out->position[2]);
    };
    float unused = 0;
    if (version < 5) {
        readMatrix();
        readPosition();
        readFloat(&unused);
        record->SeekRelative(4);
    } else {
        uint8_t present = 0;
        record->GetFieldUint8Array(&present, 1);
        if (present & 4) readMatrix();
        if (present & 1) readPosition();
        if (present & 2) readFloat(&unused);
    }
    ConvertPosition(out->position);
    out->position[2] += kRoadLift;

    for (SC4NetworkVertex &corner : out->corners) {
        readFloat(&corner.pos[0]);
        readFloat(&corner.pos[1]);
        readFloat(&corner.pos[2]);
        ConvertPosition(corner.pos);
        corner.pos[2] += kRoadLift;
        readFloat(&corner.uv[0]);
        readFloat(&corner.uv[1]);
        for (uint8_t &channel : corner.color) record->GetFieldUint8Array(&channel, 1);
    }

    record->GetFieldUint32Array(&out->roadType, 1);
    record->SeekRelative(1);
    record->GetFieldUint32Array(&out->unidentified64, 1);
    record->GetFieldUint8Array(&out->orientation, 1);

    uint16_t connectionsTag = 0;
    record->GetFieldUint16Array(&connectionsTag, 1);
    if (connectionsTag != 2) return false;
    // Each connection word follows an edge byte that nothing uses; it is read (and dropped) to keep the stream in step.
    uint8_t extraCount = 0;
    uint8_t unusedEdge = 0;
    record->GetFieldUint8Array(&extraCount, 1);
    record->GetFieldUint8Array(&unusedEdge, 1);
    record->GetFieldUint32Array(&out->connections, 1);
    for (int i = 0; i < extraCount; ++i) {
        uint32_t more = 0;
        record->GetFieldUint8Array(&unusedEdge, 1);
        record->GetFieldUint32Array(&more, 1);
        out->connections |= more;
    }

    uint32_t triangleCount = 0;
    record->GetFieldUint32Array(&triangleCount, 1);
    out->triangles.resize(triangleCount);
    for (SC4NetworkTriangle &triangle : out->triangles) {
        record->GetFieldUint32Array(&triangle.id, 1);
        for (int k = 0; k < 3; ++k) {
            readFloat(&triangle.pos[k][0]);
            readFloat(&triangle.pos[k][1]);
            readFloat(&triangle.pos[k][2]);
            ConvertPosition(triangle.pos[k]);
            triangle.pos[k][2] += kRoadLift;
            readFloat(&triangle.uv[k][0]);
            readFloat(&triangle.uv[k][1]);
            for (uint8_t &channel : triangle.color[k]) record->GetFieldUint8Array(&channel, 1);
        }
    }

    record->SeekRelative(0x18);
    uint32_t skipped = 0;
    record->GetFieldUint32Array(&skipped, 1);
    record->GetFieldUint32Array(&skipped, 1);
    record->GetFieldUint32Array(&out->unidentifiedB8, 1);
    record->GetFieldUint32Array(&out->unidentifiedBC, 1);
    record->GetFieldUint32Array(&out->unidentifiedC0, 1);
    record->SeekRelative(8);
    return true;
}

bool cSC4Importer::ReadModelNetworkTile(SC4ModelNetworkTile *out, cIGZPersistDBSerialRecord *record)
{
    if (!out || !record) return false;
    uint16_t version = 0;
    record->GetFieldUint16Array(&version, 1);
    if (version != 3 && version != 4) return false;
    if (!ReadNetworkTile(out, record)) return false;
    record->GetFieldFloat32Array(&out->modelPos[0], 1);
    record->GetFieldFloat32Array(&out->modelPos[1], 1);
    record->GetFieldFloat32Array(&out->modelPos[2], 1);
    ConvertPosition(out->modelPos);
    if (version < 4) record->SeekRelative(0x18);
    record->SeekRelative(5);
    record->GetFieldUint32Array(&out->hasExtra, 1);
    if (out->hasExtra) {
        record->GetFieldFloat32Array(&out->extraValue, 1);
        record->GetFieldFloat32Array(&out->extraPos[0], 1);
        record->GetFieldFloat32Array(&out->extraPos[1], 1);
        record->GetFieldFloat32Array(&out->extraPos[2], 1);
        ConvertPosition(out->extraPos);
    }
    return true;
}

bool cSC4Importer::ReadPrebuiltNetworkTile(SC4ModelNetworkTile *out, cIGZPersistDBSerialRecord *record)
{
    if (!out || !record) return false;
    uint16_t version = 0;
    record->GetFieldUint16Array(&version, 1);
    if (version != 2) return false;
    if (!ReadModelNetworkTile(out, record)) return false;
    uint8_t entryCount = 0;
    record->GetFieldUint8Array(&entryCount, 1);
    record->SeekRelative(entryCount * 12);
    return true;
}

bool cSC4Importer::LoadNetworkTiles(SC4NetworkTileList *out)
{
    if (!mSegment) return false;
    const uint32_t count = ReadSubfileCount(kSC4NetworkType);
    if (count != 0) {
        ForEachSubfileRecord(mSegment, kSC4NetworkType, count, [this, out](cIGZPersistDBSerialRecord *serial) {
            SC4NetworkTile tile;
            if (ReadNetworkTile(&tile, serial)) out->push_back(tile);
        });
    }
    return true;
}

bool cSC4Importer::ReadModelNetworkTiles(uint32_t type, SC4ModelNetworkTileList *out)
{
    if (!mSegment) return false;
    const uint32_t count = ReadSubfileCount(type);
    if (count != 0) {
        ForEachSubfileRecord(mSegment, type, count, [this, out](cIGZPersistDBSerialRecord *serial) {
            SC4ModelNetworkTile tile;
            if (ReadModelNetworkTile(&tile, serial)) out->push_back(tile);
        });
    }
    return true;
}

bool cSC4Importer::ReadPrebuiltNetworkTiles(SC4ModelNetworkTileList *out)
{
    if (!mSegment) return false;
    const uint32_t count = ReadSubfileCount(kSC4PrebuiltNetworkType);
    if (count != 0) {
        ForEachSubfileRecord(mSegment, kSC4PrebuiltNetworkType, count, [this, out](cIGZPersistDBSerialRecord *serial) {
            SC4ModelNetworkTile tile;
            if (ReadPrebuiltNetworkTile(&tile, serial)) out->push_back(tile);
        });
    }
    return true;
}

bool cSC4Importer::LoadModelNetworkTiles(SC4ModelNetworkTileList *out)
{
    return ReadModelNetworkTiles(kSC4ModelNetworkType, out) && ReadPrebuiltNetworkTiles(out);
}

bool cSC4Importer::PlaceRoads(const SC4NetworkTileList *tiles)
{
    if (!mOccupantManager) return false;
    for (const SC4NetworkTile &tile : *tiles) PlaceRoadPieces(&tile);
    return true;
}

bool cSC4Importer::PlaceModelRoads(const SC4ModelNetworkTileList *tiles)
{
    if (!mOccupantManager) return false;
    for (const SC4ModelNetworkTile &tile : *tiles) PlaceModelRoad(&tile);
    return true;
}

void cSC4Importer::PlaceRoadPieces(const SC4NetworkTile *tile)
{
    switch (tile->roadType) {
    case kRoadStraight:
    case kRoadEnd:
    case kRoadCorner:
    case kRoadT:
    case kRoadCross:
        break;
    default:
        return;
    }
    const int32_t baseX = RoundToInt(tile->corners[0].pos[0] / kTileSize);
    const int32_t baseY = RoundToInt(tile->corners[0].pos[1] / kTileSize);
    uint8_t mask = 0;
    if (!DecodeConnections(tile->connections, &mask)) return;
    const std::vector<SC4RoadPiece> &pieces = mRoadPieces[mask];
    const size_t count = pieces.size();
    for (size_t i = 0; i < count; ++i) {
        const SC4RoadPiece &piece = pieces[i];
        const cRZAutoRefCount<ifaces::cITSNHoodRoadOccupant> road(
            static_cast<ifaces::cITSNHoodRoadOccupant *>(mOccupantManager->CreateRoadOccupant()));
        PlaceRoadPiece(road.Get(), piece.dx + baseX, piece.dy + baseY, &piece, tile);
        mOccupantManager->AddOccupant(road->AsOccupant());
    }
}

void cSC4Importer::PlaceRoadPiece(ifaces::cITSNHoodRoadOccupant *road, int32_t x, int32_t y,
                                  const SC4RoadPiece *piece, const SC4NetworkTile *tile)
{
    RoadQuadCorner quad[4];
    float center[3] = {0, 0, 0};
    for (int i = 0; i < 4; ++i) {
        RoadQuadCorner &corner = quad[i];
        corner.x = static_cast<float>(x + kCornerX[i]) * kTileSize;
        corner.y = static_cast<float>(y + kCornerY[i]) * kTileSize;
        corner.z = mTerrain->GetHeightAt(x + kCornerX[i], y + kCornerY[i]) + kRoadLift;
        // The texture turns with the piece.
        const int uvCorner = (piece->rotation + i) & 3;
        corner.u = static_cast<float>(kCornerX[uvCorner]);
        corner.v = static_cast<float>(kCornerY[uvCorner]);
        center[0] += corner.x;
        center[1] += corner.y;
        center[2] += corner.z;
    }
    center[0] *= 0.25f;
    center[1] *= 0.25f;
    center[2] *= 0.25f;
    road->SetQuad(quad);
    road->SetConnectionMask(piece->mask);
    road->SetRoadType(piece->kind);
    road->SetUnidentified80(tile->unidentified64);
    road->SetOrientation(piece->rotation, false);
    road->AsOccupant()->SetPosition(center);
    road->SetUnidentifiedFlag(true);
    PlaceRoadProp(piece, center);
}

void cSC4Importer::PlaceRoadProp(const SC4RoadPiece *piece, const float *pos)
{
    uint32_t guid;
    if (piece->kind == kRoadT)
        guid = kRoadTPropGuid;
    else if (piece->kind == kRoadCross)
        guid = kRoadCrossPropGuid;
    else
        return;
    const cRZAutoRefCount<ifaces::cITSNHoodPropOccupant> prop(
        static_cast<ifaces::cITSNHoodPropOccupant *>(mOccupantManager->CreatePropOccupant()));
    ifaces::cITSNHoodOccupant *occupant = prop->AsOccupant();
    if (cITSCatalog *catalog = TSGlobals()->GetCatalog()) {
        if (void *resource = catalog->FindExtra(guid)) {
            prop->SetCatalogResource(resource);
            occupant->SetPosition(pos);
            prop->SetRotation(static_cast<float>(piece->rotation) * 90.0f);
            mOccupantManager->AddOccupant(occupant);
        }
    }
}

void cSC4Importer::PlaceModelRoad(const SC4ModelNetworkTile *tile)
{
    const cRZAutoRefCount<ifaces::cITSNHoodRoadOccupantWithModel> modelRoad(
        static_cast<ifaces::cITSNHoodRoadOccupantWithModel *>(mOccupantManager->CreateModelRoadOccupant()));
    ifaces::cITSNHoodRoadOccupant *road = modelRoad->AsRoadOccupant();
    ifaces::cITSNHoodOccupant *occupant = road->AsOccupant();
    uint8_t mask = 0;
    if (DecodeConnections(tile->connections, &mask) && (mask == 5 || mask == 10)) {
        RoadQuadCorner quad[4];
        for (int i = 0; i < 4; ++i) {
            const SC4NetworkVertex &from = tile->corners[i];
            quad[i] = {from.pos[0], from.pos[1], from.pos[2], from.uv[0], from.uv[1]};
        }
        // A model road covers only the first half of its tile along the road: the far corners move to the middle.
        float center[3];
        if (mask == 5) {
            const float middle = (tile->corners[1].pos[1] + tile->corners[0].pos[1]) * 0.5f;
            quad[1].y = middle;
            quad[2].y = middle;
            center[0] = tile->position[0];
            center[1] = (tile->corners[0].pos[1] + middle) * 0.5f;
            center[2] = tile->position[2];
        } else {
            const float middle = (tile->corners[3].pos[0] + tile->corners[0].pos[0]) * 0.5f;
            quad[3].x = middle;
            quad[2].x = middle;
            center[0] = (tile->corners[0].pos[0] + middle) * 0.5f;
            center[1] = tile->position[1];
            center[2] = tile->position[2];
        }
        const uint8_t quarterTurns = tile->orientation & 0x7f;
        road->SetQuad(quad);
        road->SetRoadType(tile->roadType);
        road->SetUnidentified80(tile->unidentified64);
        road->SetOrientation(quarterTurns, (tile->orientation >> 7) != 0);
        occupant->SetPosition(center);
        modelRoad->SetModelPosition(tile->modelPos);

        // The SC4 model's orientation, turned from SC4's y-up axes into TS2's z-up ones, then by the tile's turns.
        math::Quaternion rotation;
        nGZSceneGraph::indexedmesh::QuaternionFromMatrix(&rotation.x, tile->matrix);
        static const float kSwapYZ[9] = {1.0f, 0, 0, 0, 0, 1.0f, 0, -1.0f, 0};
        math::Quaternion axes;
        nGZSceneGraph::indexedmesh::QuaternionFromMatrix(&axes.x, kSwapYZ);
        const float upright[3] = {1.5707964f, 0, 0};
        math::Quaternion uprightTurn;
        nGZCompGeom::EulerAnglesToQuaternion(&uprightTurn.x, upright);
        axes.PreMultiplyNormalised(&uprightTurn);
        rotation.PreMultiplyNormalised(&axes);
        const float turn[3] = {0, 0, static_cast<float>(quarterTurns) * 90.0f * 0.017453292f};
        math::Quaternion tileTurn;
        nGZCompGeom::EulerAnglesToQuaternion(&tileTurn.x, turn);
        rotation.PreMultiplyNormalised(&tileTurn);
        modelRoad->SetModelRotation(&rotation.x);
        mOccupantManager->AddOccupant(occupant);
    }
}

void cSC4Importer::PlaceFlora(const SC4FloraRecord *flora)
{
    if (!mOccupantManager || !mTerrain) return;
    cITSCatalog *catalog = TSGlobals()->GetCatalog();
    if (!catalog) return;
    const float cellSize = mNeighborhood->GetTerrainCellSize();
    const float maxX = static_cast<float>(mNeighborhood->GetWidth()) * cellSize - kFloraMargin;
    const float maxY = static_cast<float>(mNeighborhood->GetHeight()) * cellSize - kFloraMargin;

    // A 3x3 grid of spots around the record's position; each tree takes a free spot, jittered.
    static const float kSpots[9][2] = {
        {-kFloraSpacing, kFloraSpacing},  {0, kFloraSpacing},  {kFloraSpacing, kFloraSpacing},
        {-kFloraSpacing, 0},              {0, 0},              {kFloraSpacing, 0},
        {-kFloraSpacing, -kFloraSpacing}, {0, -kFloraSpacing}, {kFloraSpacing, -kFloraSpacing},
    };
    // The low nibble of the SC4 type id is the density (2 = one tree ... 6 or anything else = nine).
    static const uint32_t kTreeCounts[5] = {1, 3, 5, 7, 9};
    uint32_t density = (flora->typeId & 0xf) - 2;
    if (density >= 5) density = 4;

    cRZRandomSuper rng;
    rng.Construct(appbase::cRZTime().seconds);
    bool taken[9] = {};
    for (uint32_t n = 0; n < kTreeCounts[density]; ++n) {
        const cRZAutoRefCount<ifaces::cITSNHoodFloraOccupant> tree(
            static_cast<ifaces::cITSNHoodFloraOccupant *>(mOccupantManager->CreateFloraOccupant()));
        tree->SetCatalogResource(catalog->GetRandomRootExtra());
        uint32_t spot = rng.RandomUint32Uniform(9);
        while (taken[spot]) spot = spot == 8 ? 0 : spot + 1;
        taken[spot] = true;
        const float dx =
            static_cast<float>(rng.RandomDoubleRangeUniform(-kFloraJitter, kFloraJitter) + kSpots[spot][0]);
        const float dy =
            static_cast<float>(rng.RandomDoubleRangeUniform(-kFloraJitter, kFloraJitter) + kSpots[spot][1]);
        tree->SetRotation(static_cast<float>(rng.RandomDoubleRangeUniform(0.0, 359.0))); // degrees, 359 not 360
        float pos[3];
        pos[0] = flora->pos[0] + dx;
        if (pos[0] < kFloraMargin)
            pos[0] = kFloraMargin;
        else if (pos[0] > maxX)
            pos[0] = maxX;
        pos[1] = flora->pos[1] + dy;
        if (pos[1] < kFloraMargin)
            pos[1] = kFloraMargin;
        else if (pos[1] > maxY)
            pos[1] = maxY;
        pos[2] = mTerrain->GetInterpolatedHeight(pos[0], pos[1]);
        ifaces::cITSNHoodOccupant *occupant = tree->AsOccupant();
        occupant->SetPosition(pos);
        mOccupantManager->AddOccupant(occupant);
    }
}

cSC4Importer *__fastcall cSC4ImporterAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cSC4Importer();
}

void __fastcall cSC4ImporterAdapters::Destruct(cSC4Importer *self, void *) { self->~cSC4Importer(); }

SC4NetworkTile *__fastcall cSC4ImporterAdapters::ConstructTile(void *memory, void *)
{
    return ::new (memory) SC4NetworkTile;
}

SC4NetworkTile *__fastcall cSC4ImporterAdapters::CopyTile(void *memory, void *, const SC4NetworkTile *from)
{
    return ::new (memory) SC4NetworkTile(*from);
}

void __fastcall cSC4ImporterAdapters::DestructTile(SC4NetworkTile *self, void *) { self->~SC4NetworkTile(); }

} // namespace nTSSG
