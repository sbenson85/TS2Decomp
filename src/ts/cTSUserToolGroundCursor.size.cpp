// The ground tools' cursor effect (src/ts/cTSUserToolGroundCursor.h). Built for size, as the original is.
#include "ts/cTSUserToolGroundCursor.h"

#include "game/vtable.h"
#include "ifaces/cITSVisualEffect.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSEffectsManager.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"
#include "world/cWorldPool.h"

#include <new>

namespace {

constexpr double kFloorThickness = 0.25;   // between a basement's ceiling and the ground
constexpr float kFoundationHeight = 0.75f; // of a deck, over the ground

} // namespace

// 0x79b883
cTSUserToolGroundCursor::cTSUserToolGroundCursor() : mCursorEffect(nullptr) {}

// 0x79b8b2
cTSUserToolGroundCursor::~cTSUserToolGroundCursor()
{
    if (mCursorEffect) mCursorEffect->Release();
}

// 0x79ba72
bool cTSUserToolGroundCursor::Shutdown()
{
    if (mCursorEffect) {
        if (mCursorEffect->IsEffectRunning()) mCursorEffect->StopEffect(0);
        cITSVisualEffect *const effect = mCursorEffect;
        mCursorEffect = nullptr;
        effect->Release();
    }
    return cTSUserToolGroundBased::Shutdown();
}

// 0x79ba03
void cTSUserToolGroundCursor::ReplaceCursorEffect(const char *name) { ReplaceEffect(name, &mCursorEffect); }

// 0x79ba55
void cTSUserToolGroundCursor::ShowCursorEffect()
{
    if (!mCursorEffect) return;
    mCursorEffect->SetHidden(false);
    mCursorEffect->SetSuspended(false);
}

// 0x79b90d
void cTSUserToolGroundCursor::HideCursorEffect()
{
    if (!mCursorEffect) return;
    mCursorEffect->SetSuspended(true);
    mCursorEffect->SetHidden(true);
}

// 0x79b92a
bool cTSUserToolGroundCursor::IsCursorEffectHidden()
{
    return !mCursorEffect || As<ifaces::cITSVisualEffect>(mCursorEffect)->IsHidden();
}

// 0x79b948
void cTSUserToolGroundCursor::SetCursorEffectPosition(const fx::Vector3 *position)
{
    SetEffectPosition(position, mCursorEffect);
}

// 0x79b939
void cTSUserToolGroundCursor::SetCursorEffectRotation(const float *quaternion)
{
    SetEffectRotation(quaternion, mCursorEffect);
}

// 0x79ba13
void cTSUserToolGroundCursor::SetCursorEffectScale(float scale)
{
    if (!mCursorEffect) return;
    fx::EffectsTransform transform;
    transform.Reset();
    static_cast<nTSSG::cITSVisualEffectFull *>(mCursorEffect)->GetBlockB(&transform);
    // ORIGINAL-BUG: 0x79ba13 leaves kScaled unset, unlike every other change of a scale.
    ++transform.Version();
    transform.scale = scale;
    mCursorEffect->UpdateFrom(&transform);
}

// 0x79b957
void cTSUserToolGroundCursor::PlaceCursorEffect(const GroundCursorPos *position)
{
    fx::Vector3 place;
    worldmath::WithGroundHeight(&place.x, &position->x);
    if (position->level < 0) {
        nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
        auto *const pools = static_cast<nTSWorld::cIWorldPool *>(world->GetPools());
        worldmath::TileQuadrant quarter;
        if (pools && worldheights::IsDeckFoundationTile(worldmath::PositionToTileQuadrant(&quarter, &position->x)))
            place.z += pools->DepthAt(&position->x);
        else
            place.z = static_cast<float>(world->GetWallHeight() - kFloorThickness + place.z);
    }
    int32_t corner[3];
    if (worldheights::VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(corner, &position->x)))
        place.z += kFoundationHeight;
    SetCursorEffectPosition(&place);
}

// ---- hook entry points ----

using Adapters = cTSUserToolGroundCursorAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *) { return new (self) Self; }

void __fastcall Adapters::Destruct(Self *self, void *) { self->Self::~Self(); }

bool __fastcall Adapters::Shutdown(Self *self, void *) { return self->Self::Shutdown(); }
