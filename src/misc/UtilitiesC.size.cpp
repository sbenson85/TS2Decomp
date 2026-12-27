#include "misc/UtilitiesC.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Rigid.h"
#include "compgeom/SeparatingAxes.h" // Matrix3x3
#include "game/owned.h"
#include "misc/Quaternion.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZFrameWork.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"

// The caches of the two cached getters (GetCachedServiceObjectC and D).
TS2_OWNED_STATIC(void *, 10cc648);
TS2_OWNED_STATIC(void *, 10f51ac);

namespace {

// Clears *out, then asks the framework (game global 0x10c9378) for the system service with the two
// identifiers, the output in *out. Nothing else happens when there is no framework. Same as the
// query in ServiceHolder::QueryFromService (0x1c02bf).
void QueryService(void **out, uint32_t first, uint32_t second)
{
    *out = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(first, second, out);
}

// Identifiers of the queries (the first parameter is the last one pushed).
constexpr uint32_t kQueryAFirst = 0xa417445e;
constexpr uint32_t kQueryASecond = 0x5a4;
constexpr uint32_t kQueryBFirst = 0xcba95d2d;
constexpr uint32_t kQueryBSecond = 0x4ba8123a;
constexpr uint32_t kQueryCFirst = 0xc2c2eb0f;
constexpr uint32_t kQueryCSecond = 0x22c2eb1f;

// The cached getter shape: the global, when null, takes the object from the query into a local
// reference, stores it and releases the local (ScopedRef::ReleaseObject, 0x1cbd79). Returns the
// global re-read after the release.
void *CachedGetter(void *&cache, uint32_t first, uint32_t second)
{
    if (cache == nullptr) {
        ScopedRef held{nullptr};
        QueryService(&held.mObject, first, second);
        cache = held.mObject;
        held.ReleaseObject();
    }
    return cache;
}

} // namespace

ServiceQueryHolder *ServiceQueryHolder::QueryWithIdsA()
{
    QueryService(&mObject, kQueryAFirst, kQueryASecond);
    return this;
}

ServiceQueryHolder *ServiceQueryHolder::QueryWithIdsB()
{
    QueryService(&mObject, kQueryBFirst, kQueryBSecond);
    return this;
}

ServiceQueryHolder *ServiceQueryHolder::QueryWithIdsC()
{
    QueryService(&mObject, kQueryCFirst, kQueryCSecond);
    return this;
}

void MessageIdSet::AddNotifications(cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    if (server == nullptr) {
        // The holder is a temporary, released right after the query through 0x1466e0.
        ServiceHolder holder{nullptr};
        holder.QueryFromService();
        server = static_cast<cIGZMessageServer2 *>(holder.mObject);
        ReleaseHeldObject(holder.mObject);
    }
    // ORIGINAL-BUG: there is no null check after the query. With no service object and a non-empty
    // set, the first call below goes through a null object (access violation). Reproduced as is.
    // (The walker pair with MessageIdSet::RemoveNotifications: AddNotification here, RemoveNotification there.)
    for (uint32_t id : *this) server->AddNotification(target, id);
}

void *GetCachedServiceObjectC()
{
    return CachedGetter(ts2_rva_10cc648, kQueryBFirst, kQueryBSecond);
}

void *GetCachedServiceObjectD()
{
    return CachedGetter(ts2_rva_10f51ac, kQueryAFirst, kQueryASecond);
}

void AffineTransform3::TransformPoint(float *out, const float *in) const
{
    // The three inputs are read before out is written, so out may alias in.
    const float x = in[0], y = in[1], z = in[2];
    for (int i = 0; i < 3; ++i) {
        const float *row = mMatrix + 3 * i;
        float v = y * row[1];
        v = v + x * row[0];
        v = v + z * row[2];
        out[i] = v + mOffset[i];
    }
}

nGZCompGeom::Matrix3x3 *__cdecl nGZCompGeom::Matrix3x3::MakeScale(Matrix3x3 *out, float x, float y, float z)
{
    *out = Matrix3x3{};
    out->m[0] = x;
    out->m[4] = y;
    out->m[8] = z;
    return out;
}

void AffineTransform3::SetScale(float x, float y, float z)
{
    mFlags = (mFlags & 1) | 0xc;
    nGZCompGeom::Matrix3x3 scale;
    nGZCompGeom::Matrix3x3::MakeScale(&scale, x, y, z);
    for (int i = 0; i < 9; ++i) mMatrix[i] = scale.m[i];
}

void AffineTransform3::SetRotationAndScale(const math::Quaternion *q, float scale)
{
    mFlags = (mFlags & 1) | 2;
    float rotation[9];
    nGZCompGeom::QuaternionToMatrix(rotation, &q->x);
    for (int i = 0; i < 9; ++i) mMatrix[i] = rotation[i];
    if (!nGZCompGeom::NearlyEqual(scale, 1.0f)) {
        mFlags |= 4;
        for (float &m : mMatrix) m *= scale;
    }
}
