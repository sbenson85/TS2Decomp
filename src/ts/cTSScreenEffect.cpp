#include "ts/cTSScreenEffect.h"

#include "gz/cFloatEvents.h"
#include "gz/cIGZCOM.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cGeometryNode.h"
#include "sg/cIDisplayList.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cTextureManager.h"
#include "ts/EffectsTransform.h"
#include "ts/ParticleCurve.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSEffectsManager.h"

#include <bit>
#include <new>

using fx::Add;
using fx::Mul;
using fx::Sub;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIMaterialManager;

namespace {

// The material each mode draws its quad in (0xe915f8), indexed by the description's mode.
constexpr const char *kModeMaterials[] = {
    "screenEffectAdditiveQuad", "screenEffectBlendQuad",      "screenEffectTintQuad",
    "screenEffectBrightenQuad", "screenEffectCameraViewQuad", "screenEffectSkyboxQuad",
};

// The subset the quad's material is bound to, and the material property the texture goes in.
constexpr const char *kQuadSubset = "layer";
constexpr const char *kTextureProperty = "screenEffectTexture";
constexpr uint32_t kMaterialCopyFlags = 2; // AddMaterial's flags for the per-texture copy

cIMaterialManager *MaterialManager() { return static_cast<cIMaterialManager *>(GetCachedQueriedObject()); }

} // namespace

cTSScreenEffect::cTSScreenEffect(const cTSScreenDescription *description) : mDescription(description)
{
    // The picture changes over the phase when there is a phase to run (a positive length; not NaN) and more than one colour
    // or a strength that is not a single constant.
    mAnimated = description->mLength > 0.0f &&
                (description->mColors.size() > 1 || description->mStrength.mKind != cTSEffectCurve::kList ||
                 description->mStrength.mValues.size() != 1);
}

cITSComponentEffect *__cdecl cTSScreenEffect::Create(const cTSScreenDescription *description)
{
    return new (std::nothrow) cTSScreenEffect(description);
}

void cTSScreenEffect::Attach(cIGZUnknown *owner)
{
    mOwner.Assign(owner);
    const cTSScreenDescription *const d = mDescription;
    if (d->mMode == kCameraView) {
        const int32_t view = static_cast<cITSEffectsManager *>(owner)->GetDebugValue();
        if (view == -1) return;
        // The description's texture is overwritten with the view's name (the description is shared by every effect it
        // makes; the original writes through its pointer).
        const nGZSceneGraph::TextureInfo info = nGZSceneGraph::TextureManager()->GetInfo(static_cast<uint32_t>(view));
        const_cast<cTSScreenDescription *>(d)->mTexture = info.name;
    }
    // ORIGINAL-BUG: 0xc09820 indexes the table unchecked; a mode past 5 reads past it (the reader keeps a whole byte).
    const char *const material = kModeMaterials[d->mMode];

    // The quad's material: the mode's own, or its copy named "<material>_<texture>" with the texture as the property,
    // added to the manager the first time that texture is used. The copy's handle keeps it counted while it is bound.
    cRZString name;
    nGZSceneGraph::ShapeMaterialHandle copy;
    if (!d->mTexture.empty()) {
        cIMaterialManager *const materials = MaterialManager();
        name.Sprintf("%s_%s", material, d->mTexture.c_str());
        if (!materials->IsLoaded(name.ToChar())) {
            const nGZSceneGraph::ShapeMaterialHandle base(material);
            if (base.mIndex == -1) {
                name.mString.clear(); // no such material: the quad is drawn in the mode's name, unloaded
            } else {
                auto *const source = static_cast<nGZSceneGraph::cIMaterialDefinition *>(materials->GetInfo(base.mIndex).material);
                nGZSceneGraph::cIMaterialDefinition *const clone = source->Clone();
                if (clone) clone->AddRef();
                // ORIGINAL-BUG: a failed copy (null) is used unchecked.
                clone->SetMaterialName(name.ToChar());
                clone->SetProperty(kTextureProperty, d->mTexture.c_str());
                copy.Assign(nGZSceneGraph::ShapeMaterialHandle(static_cast<int32_t>(materials->AddMaterial(clone, kMaterialCopyFlags))));
                if (clone) clone->Release();
            }
        }
    }

    // A 2 x 2 quad about the origin (the whole screen in clip space) as the shape's one part.
    const float center[3] = {0.0f, 0.0f, 0.0f};
    const float size[2] = {2.0f, 2.0f};
    nGZSceneGraph::cIGeometryNode *mesh = nullptr;
    nGZSceneGraph::MakePlainQuadMesh(&mesh, center, size, true);

    cIGZCOM *const com = GZCOM();
    mShape.Reset();
    com->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mShape.Address());
    mShape->AddPart(mesh, 0);
    mShape->BindMaterial(name.Strlen() ? name.ToChar() : material, kQuadSubset);

    mNode.Assign(new cScreenShapeRef);
    mNode->AddShape(mShape.Get());
    mNode->SetShapeFlags(mNode->GetShapeFlags() | nGZSceneGraph::cShapeRefNodeImpl::kEverywhere);
    mInScene = false;
    mColorIndex = -1;
    mAlphaIndex = -1;

    // The colour and alpha attributes of the material bound first, when it has them in the widths the events carry.
    nGZSceneGraph::SubsetBindingRange range;
    mShape->GetSubsetBindings(&range, nullptr);
    if (!range.mCursor->IsEqual(range.mEnd)) {
        cIMaterialManager *const materials = MaterialManager();
        nGZSceneGraph::cSubsetBinding binding;
        range.mCursor->Get(&binding);
        auto *const attributes =
            static_cast<nGZSceneGraph::cIMaterialAttributes *>(materials->GetInfo(static_cast<int32_t>(binding.mMaterial)).parsed);
        if (attributes && !attributes->IsEmpty()) {
            nGZSceneGraph::AttributeRef found;
            attributes->FindAttribute(&found, "color", nGZEvent::cVector3fEvent::kType);
            if (found.mName && found.mWidth == sizeof(float) * 3) mColorIndex = static_cast<int32_t>(found.mIndex);
            attributes->FindAttribute(&found, "alpha", nGZEvent::cFloatEvent::kType);
            if (found.mName && found.mWidth == sizeof(float)) mAlphaIndex = static_cast<int32_t>(found.mIndex);
        }
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCursor) range.mCursor->Release();
    if (mesh) mesh->Release();
}

void cTSScreenEffect::Start(uint32_t)
{
    if (mRunning || !mNode.Get()) return;
    mRunning = true;
    const float length = mDescription->mLength;
    const float rate = length > 0.0f ? 1.0f / length : 0.0f;
    mRate = rate;
    mPhase = Mul(-mDescription->mDelay, rate);
}

void cTSScreenEffect::Stop(uint32_t)
{
    if (!mRunning) return;
    mRunning = false;
    if (mInScene && mNode.Get() && mNode->GetParent()) {
        mNode->GetParent()->RemoveChild(mNode.Get());
        mInScene = false;
    }
}

void cTSScreenEffect::AddToScene(void *step, void *)
{
    const cTSScreenDescription *const d = mDescription;
    bool changed = mAnimated;
    float t = Add(Mul(std::bit_cast<float>(step), mRate), mPhase);
    mPhase = t;
    if (t > 1.0f) {
        if (d->mFlags & kLoop) {
            t = Sub(t, 1.0f);
            mPhase = t;
        } else if (d->mFlags & kHold) {
            mPhase = 1.0f;
            t = 1.0f;
            changed = false;
        } else {
            Stop(0);
            return;
        }
    }
    if (0.0f > t) return; // still in the delay (NaN goes on)

    if (!mInScene) {
        auto *const manager = static_cast<cITSEffectsManager *>(mOwner.Get());
        static_cast<cICompositionTreeNode *>(manager->GetScene())->AddChild(mNode.Get());
        mInScene = true;
        changed = true;
    }

    // The colour at the phase, between the two nearest of the list's colours.
    // ORIGINAL-BUG: an empty colour list reads before the vector's start (the last index is -1). And a loop takes one
    // length off once: a phase still past 1 (a step longer than the length, or a negative delay past one) or NaN reads
    // past the list's end.
    const fxdesc::Color *const colors = d->mColors.data();
    const int32_t last = static_cast<int32_t>(d->mColors.size()) - 1;
    float r, g, b;
    if (last == 0) {
        r = colors[0].r;
        g = colors[0].g;
        b = colors[0].b;
    } else {
        const fx::KeyPosition key = fx::FindKey(Mul(fx::FromUnsigned(static_cast<uint32_t>(last)), t));
        const fxdesc::Color &at = colors[key.mIndex];
        if (key.mFraction > 0.0f) {
            const fxdesc::Color &next = colors[key.mIndex + 1];
            r = Add(Mul(Sub(next.r, at.r), key.mFraction), at.r);
            g = Add(Mul(Sub(next.g, at.g), key.mFraction), at.g);
            b = Add(Mul(Sub(next.b, at.b), key.mFraction), at.b);
        } else {
            r = at.r;
            g = at.g;
            b = at.b;
        }
    }
    const float strength = fx::EvaluateCurve(d->mStrength, t);

    if (mColorIndex >= 0) {
        const nGZEvent::cVector3fEvent value(r, g, b);
        mNode->SetAttribute(kColorAttribute, static_cast<uint32_t>(mColorIndex), nGZEvent::AsAttributeValue(&value));
    }
    if (mAlphaIndex >= 0) {
        const nGZEvent::cFloatEvent value(strength);
        mNode->SetAttribute(kAlphaAttribute, static_cast<uint32_t>(mAlphaIndex), nGZEvent::AsAttributeValue(&value));
    }
    if (!changed) return;

    // The picture changed: the detail list's render strategy (the game's, when it has one) draws again.
    nGZSceneGraph::cIDisplayListRenderStrategy *strategy = nullptr;
    if (auto *const list = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject()))
        strategy = list->GetRenderStrategy();
    void *redrawObj = nullptr;
    if (strategy && strategy->QueryInterface(nTSSG::cITSDisplayListRenderStrategy::kIid, &redrawObj))
        static_cast<nTSSG::cITSDisplayListRenderStrategy *>(redrawObj)->Invalidate();
    if (redrawObj) static_cast<nTSSG::cITSDisplayListRenderStrategy *>(redrawObj)->Release();
}
