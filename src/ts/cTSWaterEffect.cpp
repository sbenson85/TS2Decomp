#include "ts/cTSWaterEffect.h"

#include "gz/cIGZCOM.h"
#include "gz/cGZMessageServer2.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCommonPoolWater.h"
#include "ts/EffectsPosition.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSEffectsManager.h"

#include <bit>
#include <new>

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cITransformNode;

namespace {

// A float in hundredths rounded to the nearest whole number the way the original does it: adding 1.5 * 2^23 in single
// precision and taking the low bits.
int32_t Hundredths(float value)
{
    const float shifted = value * 100.0f + 12582912.0f;
    return std::bit_cast<int32_t>(shifted) - 0x4b400000;
}

} // namespace

cTSWaterEffect::cTSWaterEffect(const cTSWaterDescription *description)
    : cTSEffectBase(description), mElapsed(0)
{
}

cTSWaterEffect::~cTSWaterEffect()
{
    if (mBody.Get()) TakeBodyDown();
}

cITSComponentEffect *__cdecl cTSWaterEffect::Create(const cTSWaterDescription *description)
{
    return new (std::nothrow) cTSWaterEffect(description);
}

void cTSWaterEffect::Attach(cIGZUnknown *owner) { mOwner.Assign(owner); }

void cTSWaterEffect::Start(uint32_t)
{
    if (mRunning) return;
    mRunning = true;
    mElapsed = 0;
    if (static_cast<const cTSWaterDescription *>(mDescription)->mFlags & 1) MakeBody();
}

void cTSWaterEffect::Stop(uint32_t)
{
    if (!mRunning) return;
    mRunning = false;
    if (mBody.Get()) TakeBodyDown();
}

void cTSWaterEffect::MakeBody()
{
    // ORIGINAL-BUG: an effect with the body flag started before Attach has no owner, and this call crashes on null.
    auto *tree = static_cast<cICompositionTreeNode *>(static_cast<cITSEffectsManager *>(mOwner.Get())->GetScene());
    if (!tree || mBody.Get()) return;
    cIGZCOM *com = GZCOM();
    mBody.Reset();
    com->GetClassObject(kBodyClass, kBodyIid, reinterpret_cast<void **>(mBody.Address()));
    auto *body = static_cast<cITSCommonPoolWater *>(mBody.Get());
    if (!body) return;
    const auto *d = static_cast<const cTSWaterDescription *>(mDescription);
    body->Init();
    body->SetParams(d->mParams);
    body->SetMode(d->mMode);
    body->SetSize(d->mCols, d->mRows);
    body->Build();
    body->GetNode()->SetTranslation(mPosition);
    tree->AddChild(body->GetNode());
}

void cTSWaterEffect::TakeBodyDown()
{
    auto *body = static_cast<cITSCommonPoolWater *>(mBody.Get());
    if (!body) return;
    if (body->GetNode()->GetParent()) {
        auto *again = static_cast<cITSCommonPoolWater *>(mBody.Get());
        cICompositionTreeNode *parent = again->GetNode()->GetParent();
        parent->RemoveChild(again->GetNode());
    }
    static_cast<cITSCommonPoolWater *>(mBody.Get())->Shutdown();
    mBody.Reset();
}

void cTSWaterEffect::Splash(float a, float b)
{
    // ORIGINAL-BUG: a failed allocation is not checked, so the calls below go through a null message and crash.
    auto *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(kSplashMessage);
    message->SetData1(static_cast<uint32_t>(Hundredths(mPosition[0])));
    message->SetData2(static_cast<uint32_t>(Hundredths(mPosition[1])));
    message->SetData3(static_cast<uint32_t>(Hundredths(a)));
    message->SetData4(static_cast<uint32_t>(Hundredths(b)));
    auto *server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    server->MessagePost(message, false);
    message->Release();
}

void cTSWaterEffect::AddToScene(void *step, void *)
{
    if (!mRunning) return;
    const auto *d = static_cast<const cTSWaterDescription *>(mDescription);
    if (d->mFlags & 1) {
        if (mBody.Get()) static_cast<cITSCommonPoolWater *>(mBody.Get())->Update(std::bit_cast<float>(step));
        return;
    }
    if (d->mSplashInterval == 0.0f) {
        Splash(d->mSplashStrength, d->mSplashSize);
        mRunning = false;
        return;
    }
    const float dt = std::bit_cast<float>(step);
    mElapsed = fx::Add(dt, mElapsed);
    // ORIGINAL-BUG: a negative splash interval never brings mElapsed below it, so this loop splashes forever.
    if (mElapsed >= d->mSplashInterval) {
        do {
            Splash(d->mSplashStrength, d->mSplashSize);
            d = static_cast<const cTSWaterDescription *>(mDescription);
            mElapsed = mElapsed - d->mSplashInterval;
        } while (mElapsed >= d->mSplashInterval);
    }
}

void cTSWaterEffect::Update(const fx::EffectsTransform *local, const fx::EffectsTransform *parent)
{
    fx::EffectPosition(local, parent, mPosition);
}
