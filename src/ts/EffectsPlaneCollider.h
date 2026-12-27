#pragma once

#include "ts/cTSCommonSystemObjects.h"
#include "world/WorldPlaneCollider.h"

#include <cstring>

namespace fx {

class PlaneCollider : public common_system::cITSEffectsCollider, public rz::cRZUnknown, private world_plane::cTSPlaneCollider {
public:
    bool QueryInterface(uint32_t iid, void **out) override { return rz::cRZUnknown::QueryInterface(iid, out); }
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }
    uint32_t Release() override { return rz::cRZUnknown::Release(); }
    uint32_t GetStateSize() override { return cTSPlaneCollider::GetStateSize(); }
    void CopyState(void *params, void *transform, const EffectsTransform *placement, EffectsTransform *state) override
    {
        PrepareState(static_cast<const world_plane::PlaneParams *>(params), static_cast<const EffectsTransform *>(transform),
                     placement, reinterpret_cast<world_plane::PlaneState *>(state));
    }
    bool Collide(const void *context, const void *state, float radius, const Vector3 *from, Vector3 *to,
                 Vector3 *normal) override
    {
        return cTSPlaneCollider::Collide(static_cast<const cTSParticleCollider *>(context),
                                         static_cast<const world_plane::PlaneState *>(state), radius, from, to, normal);
    }
    bool Slot6(uint32_t unused, uint32_t state, uint32_t out) override
    {
        void *node = nullptr;
        const bool drawn = Draw(unused, reinterpret_cast<const world_plane::PlaneState *>(state), &node);
        std::memcpy(reinterpret_cast<void *>(out), &node, sizeof(node));
        return drawn;
    }
};
static_assert(sizeof(PlaneCollider) == 12);

} // namespace fx
