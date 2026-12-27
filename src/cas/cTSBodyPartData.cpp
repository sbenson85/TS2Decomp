// nTSCASCore::cTSBodyPartData (/O2): the points of a Sim's body parts by part id. See cas/cTSBodyPartData.h.
#include "cas/cTSBodyPartData.h"

#include <algorithm>

namespace nTSCASCore {
namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

constexpr uint32_t kKindAdult = 3;
constexpr uint32_t kKindYoungAdult = 7;

} // namespace

// 0xcdde50
cTSBodyPartData::cTSBodyPartData() {}

// 0xcdfa90
cTSBodyPartData::~cTSBodyPartData() {}

// 0xcebbc0
cTSBodyPartData *__cdecl cTSBodyPartData::Create() { return new cTSBodyPartData; }

// ---- cIGZUnknown ----

// 0xcf5ed0
bool cTSBodyPartData::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kPersistResourceIid && riid != kInterfaceId) return false;
    *out = static_cast<cITSBodyPartData *>(this);
    AddRef();
    return true;
}

uint32_t cTSBodyPartData::AddRef() { return ++mRefCount; }

uint32_t cTSBodyPartData::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSBodyPartData::GetKey() { return mKey; }

bool cTSBodyPartData::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSBodyPartData::GetType() { return mKey.type; }
uint32_t cTSBodyPartData::GetGroup() { return mKey.group; }
uint32_t cTSBodyPartData::GetInstance() { return mKey.instance; }

bool cTSBodyPartData::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSBodyPartData::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSBodyPartData::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSBodyPartData::GetRefCount() { return mRefCount; }

// ---- cITSBodyPartData ----

// 0xcf7f30
void cTSBodyPartData::SetPoints(uint32_t id, const PartPointVector *points)
{
    RemovePoints(id);
    if (!points) return;
    mPoints[id] = *points;
    mIds.push_back(id);
}

// 0xcf1d40
const PartPointVector *cTSBodyPartData::GetPoints(uint32_t id)
{
    const auto found = mPoints.find(id);
    return found != mPoints.end() ? &found->second : nullptr;
}

const std::vector<uint32_t> *cTSBodyPartData::GetIds() { return &mIds; }

// 0xce5bb0
uint32_t cTSBodyPartData::MakeId(uint32_t kind, uint8_t key, uint8_t level, uint32_t part, bool youngAdultAsAdult)
{
    if (youngAdultAsAdult && kind == kKindYoungAdult) kind = kKindAdult;
    return part << 24 | uint32_t{level} << 16 | uint32_t{key} << 8 | (kind & 0xff);
}

// 0xcfa290
void cTSBodyPartData::SplitId(uint32_t id, uint32_t *kind, uint32_t *key, uint32_t *level, uint32_t *part)
{
    *kind = id & 0xff;
    *key = id >> 8 & 0xff;
    *level = id >> 16 & 0xff;
    *part = id >> 24;
}

// 0xce9580
void cTSBodyPartData::RemovePoints(uint32_t id)
{
    if (mPoints.erase(id) == 0) return;
    const auto listed = std::find(mIds.begin(), mIds.end(), id);
    if (listed != mIds.end()) mIds.erase(listed);
}

// 0xce9500
void cTSBodyPartData::Clear()
{
    mIds.clear();
    mPoints.clear();
}

// 0xcea2a0
void cTSBodyPartData::CopyFrom(cITSBodyPartData *source)
{
    Clear();
    for (const uint32_t id : *source->GetIds()) {
        if (const PartPointVector *points = source->GetPoints(id)) SetPoints(id, points);
    }
}

} // namespace nTSCASCore
