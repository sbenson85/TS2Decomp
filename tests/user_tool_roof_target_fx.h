#pragma once
// Roofs under the mouse (over tests/user_tool_eyedropper_fx.h), for the two tools that take them: the lot's roofs with their
// types and pitches, and a window that finds one of them at some distance.
#include "user_tool_eyedropper_fx.h"

#include "misc/ClassesRound3.h" // tRoofObject

#include <cstdint>
#include <cstring>

namespace rooffx {

using namespace eyefx;
using nTSWorld::tRoofObject;

constexpr int kRoofs = 8; // the ids 0 to 7

struct RoofWorld {
    Plain roofs;
    tRoofObject roof[kRoofs];
    int32_t pickedId; // -1: there is none under the mouse
    float distance;
    uint64_t picked, hidden; // for RequireOccurred, over a whole test
};
inline RoofWorld gRoof;

// The eyedropper's tables, to change. After EyeServices::Reset, which completes those they are made from.
inline const EyeTables &EyeT()
{
    static const EyeTables tables;
    return tables;
}

struct RoofTables {
    Table database = EyeT().database, window = EyeT().window, roofs;

    RoofTables()
    {
        database.On(36, [](Plain *, void *) -> void * { return &gRoof.roofs; });
        window.On(34, [](Plain *, void *, int32_t x, int32_t y, float *point, float *distance) -> int32_t {
            Log("pick a roof at %d %d, nearer than %08x", x, y, Bits(*distance));
            if (gRoof.pickedId < 0) return gRoof.pickedId;
            const float at[3] = {float(x) / 64.0f, float(y) / 64.0f, float(x % 3) + 0.25f};
            std::memcpy(point, at, sizeof(at));
            *distance = gRoof.distance;
            return gRoof.pickedId;
        });
        roofs
            .On(18, [](Plain *, void *, int32_t id, float pitch) -> void { Log("roof %d gets pitch %08x", id, Bits(pitch)); })
            .On(25, [](Plain *, void *, int32_t id) -> void * {
            if (id < 0 || id >= kRoofs) Die("roof", std::to_string(id).c_str());
            return &gRoof.roof[id];
        });
    }
};

inline RoofTables &RoofT()
{
    static RoofTables tables;
    return tables;
}
inline void PointAtRoofs(Rng &rng)
{
    static constexpr float kDistances[] = {1.0f, 4.0f, 4.5f, 5.0f, 9.0f}; // other things are 4.5 away
    gRoof.pickedId = rng.Chance(12) ? -1 : int32_t(rng.Below(kRoofs));
    gRoof.distance = rng.Pick(kDistances);
}
inline void ResetRoofs(Rng &rng)
{
    W().worldDb.vt = RoofT().database.Slots();
    W().window.vt = RoofT().window.Slots();
    Place(gRoof.roofs, RoofT().roofs, "roofs");
    for (int i = 0; i < kRoofs; ++i) {
        tRoofObject &roof = gRoof.roof[i];
        roof.mRoofId = uint32_t(i);
        roof.mType = rng.Chance(75) ? 1 + int32_t(rng.Below(22)) : 9;
        roof.mPitch = rng.Quarter(0, 9);
        roof.mLevel = roof.mLevel1 = rng.Below(3);
    }
    PointAtRoofs(rng);
}

// Slot 58 of either tool, on a tool with apartment settings: `tool` with its table, the roof's id and the point on it.
template <class Tool, class Made> void RunPickOther(Made &tool, Rng &rng)
{
    EyeServices::Point(rng, true);
    PointAtRoofs(rng);
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    const float distance = rng.Chance(80) ? 4.5f : 1.0f;
    uint32_t kind = 77;
    cITSWinSceneGraph *const window = tool->mSceneGraphWin;
    if (rng.Chance(6)) tool->mSceneGraphWin = nullptr;
    const bool found = tool.template Slot<bool>(58, static_cast<const int32_t *>(at), distance, &kind);
    tool->mSceneGraphWin = window;
    Log("other: %d, kind %u, roof %d at %s", found, kind, tool->mRoofId, Words(&tool->mRoofPoint, 3).c_str());
    if (found) ++(kind == Tool::kNothing ? gRoof.hidden : gRoof.picked);
}
template <class Made> void AnyApartment(Made &tool, Rng &rng, uint32_t percent)
{
    tool->mAptBaseLotToolsDisabled = rng.Chance(percent);
    tool->mAptSubLotToolsDisabled = rng.Chance(percent);
    tool->mAptToolsDisabled = tool->mAptBaseLotToolsDisabled || tool->mAptSubLotToolsDisabled;
}

} // namespace rooffx
