// nGZSceneGraph's free helpers: controller blends, controller instances and skeleton scaling (lane 261111j). See the
// header's "controller blends" section.
#include "sg/SGUtilities.h"

#include "compgeom/ConvexMath.h" // the SSE operations in operand order, the x87 helpers
#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "sg/cBlendFunction2.h"
#include "sg/cAnimResourceConst.h" // cIAnimResource
#include "sg/cBoneDataExtension.h"  // cIBoneDataExtension
#include "sg/cFindBonesTraversal.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestLoco.h"
#include "sg/cIChoreoRequestLookAt.h"
#include "misc/X87.h"
#include "rz/StaticGetters.h" // GZCOM

#include <bit>
#include <cmath>
#include <cstring>

namespace nGZSceneGraph {

namespace {

using nGZCompGeom::convex::Add87;
using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::BitsOf;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::FloatOf;
using nGZCompGeom::convex::Mul87;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::Stored;
using nGZCompGeom::convex::SubS;
using nGZCompGeom::convex::X87Pick;

constexpr uint32_t kBlendClass = 0x8b969d64, kBlendIid = 0x8b969d59;
constexpr uint32_t kInstanceClass = 0x2a6f2e97, kInstanceIid = 0x0a6f2e8d;
constexpr uint32_t kTraversalClass = 0x5ca10ca7, kTraversalIid = 0x5ca10ca0;
constexpr uint32_t kQueuedBlendIid = 0xdc1d0085; // asked of the controller's cIGZUnknown
constexpr uint32_t kModelIid = 0x4512dd13;       // asked of the skeleton's owner
constexpr uint32_t kBoneScaleIid = 0xe9075bbe;   // the extension a node scales by
constexpr uint32_t kNoTick = 0x80000100;
constexpr float kForever = std::bit_cast<float>(0x4efffffeu); // 2147483392, the largest float under 2^31
constexpr float kFitSlack = 1e-6f, kOverSlack = 1e-5f;        // 0x358637bd, 0x3727c5ac
constexpr float kShrink = std::bit_cast<float>(0x3f7ff972u);  // 0.9999
constexpr float kPhaseShrink = std::bit_cast<float>(0x3f7ae148u); // 0.98
constexpr float kMilli = std::bit_cast<float>(0x3a83126fu);   // 0.001
constexpr float kHoldPad = std::bit_cast<float>(0x3c23d70au); // 0.01

using nGZSceneDBAnim::cIBlendFunction2;
using nGZSceneDBAnim::cIBlendInterval;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequestLoco;
using nGZSceneDBAnim::cIChoreoRequestLookAt;
using nGZSceneDBAnim::cIChoreoRequest;

// The blend (a cIBlendFunction2 face) and the controller (a cIChoreoRequest: its callers pass the request) as typed.
cIBlendFunction2 *BlendFace(void *blend) { return static_cast<cIBlendFunction2 *>(blend); }
cIChoreoRequest *Controller(void *controller) { return static_cast<cIChoreoRequest *>(controller); }

bool Create(uint32_t classId, uint32_t iid, void **out)
{
    // receiver: the COM registry (its slot 3: the class object, created, for the class id)
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out)) != 0;
}

float CountAsFloat(uint32_t count) { return float(double(count)); } // unsigned, through a double
float MaxZero(float x) { return 0.0f > x ? 0.0f : x; }              // maxss 0, x: a NaN x stays
float Half(float x) { return float(double(x) * 0.5); }              // cvtps2pd, mulsd 0.5, cvtpd2ps
float Magnitude(float x) { return FloatOf(BitsOf(x) & 0x7fffffffu); }

// One x87 operation between the register `reg` and the float in memory `mem` (whichever side it is on): a NaN in the
// register beats a signalling memory NaN, two NaNs otherwise go by X87Pick; else `plain`.
double WithNaNs87(double reg, float mem, double plain)
{
    if (reg != reg && mem != mem)
        return (BitsOf(mem) & 0x00400000u) ? X87Pick(reg, static_cast<double>(mem)) : reg;
    return x87::Rounded(plain);
}
double SubMem87(double reg, float mem) { return WithNaNs87(reg, mem, reg - mem); }  // fsub m32
double SubRMem87(float mem, double reg) { return WithNaNs87(reg, mem, mem - reg); } // fsubr m32
double DivMem87(double reg, float mem) { return WithNaNs87(reg, mem, reg / mem); }  // fdiv m32
double DivRMem87(float mem, double reg) { return WithNaNs87(reg, mem, mem / reg); } // fdivr m32

// The controller's ticks since its start, as a float not under 0 (the difference converted as an int).
float ElapsedTicks(void *controller)
{
    const uint32_t now = Controller(controller)->CurrentTick();
    const uint32_t start = Controller(controller)->StartTick();
    return MaxZero(static_cast<float>(static_cast<int32_t>(now - start)));
}

// A blend's slot 2 with the fade words read from it in the original's order (16, 15, 22, 21, 20).
bool SetupFromOwn(void *blend, uint32_t a, uint32_t b, float length)
{
    cIBlendFunction2 *const face = BlendFace(blend);
    const float fadeOut = face->FadeOut();
    const float fadeIn = face->FadeIn();
    const float lastEnd = face->LastEnd();
    const float peak = face->Peak();
    const float firstStart = face->FirstStart();
    return face->Build(a, static_cast<int32_t>(b), firstStart, peak, lastEnd, fadeIn, fadeOut, length, false, 0.0f, 0.0f,
                       0.0f, 0.0f);
}

} // namespace

// 0xae50e0
int32_t BlendOverlapMode(void *blend)
{
    const float time = BlendFace(blend)->GetStart();
    cIBlendInterval *const curve = BlendFace(blend)->FindMode(0);
    if (!curve || !(-kFitSlack > time)) return 0;
    // fsubr: 1e-6 minus the curve's duration, on the x87.
    const float lead = Stored(x87::Rounded(static_cast<double>(kFitSlack) - curve->Duration()));
    return lead > time ? 2 : 1;
}

// 0xae4d10
bool MakeBlendForSource(void **out, float rate, void *source, float a4, float a5, int32_t loops, float start,
                        float end, int32_t mode, float blendIn, float blendOut, float a12, float a13, float a14)
{
    *out = nullptr;
    Create(kBlendClass, kBlendIid, out);
    float length = kForever;
    if (loops != -1 && rate > 0.0f) {
        if (source) {
            length = BlendFace(source)->Length(); // the source is a blend
        } else {
            const float sum =
                AddS(MulS(SubS(end, start), rate), MulS(CountAsFloat(static_cast<uint32_t>(loops) - 1u), rate));
            length = DivS(MaxZero(sum), MulS(MulS(a4, a5), kMilli));
            if (0.0f > length) length = Negated(length);
        }
    }
    const float total = AddS(blendIn, blendOut);
    bool fits = true;
    if (mode == 0) {
        if (total > AddS(length, kFitSlack)) {
            const float scale = MulS(DivS(length, total), kShrink);
            fits = !(total > AddS(length, kOverSlack));
            blendOut = MulS(blendOut, scale);
            blendIn = MulS(blendIn, scale);
        }
    } else if (mode == 1) {
        const float half = MulS(total, 0.5f);
        if (half > AddS(length, kFitSlack)) {
            fits = !(half > AddS(length, kOverSlack));
            mode = 2;
        }
    }
    // ORIGINAL-BUG: a failed creation is called through null.
    BlendFace(*out)->Build(1u, mode, a12, a13, a14, blendIn, blendOut, length, false, 0.0f, 0.0f, 0.0f, 0.0f);
    return fits;
}

// 0xae4900
bool MakeTransitionBlend(void **out, float rate, int32_t loops, float start, float end, float a6, float a7, float a8,
                         float a9, float a10, float a11, uint32_t a12, float a13, float a14, float a15, float a16)
{
    a9 = MulS(a9, kMilli);
    a10 = MulS(a10, kMilli);
    a11 = MulS(a11, kMilli);
    a15 = MulS(a15, kMilli);
    a16 = MulS(a16, kMilli);
    *out = nullptr;
    Create(kBlendClass, kBlendIid, out);
    float length = kForever;
    if (loops != -1 && rate > 0.0f)
        length = MaxZero(
            AddS(MulS(SubS(end, start), rate), MulS(CountAsFloat(static_cast<uint32_t>(loops) - 1u), rate)));

    const bool split = (a12 & 0xff) != 0;
    float p1, p2, p3, p4;
    auto phases = [&] {
        if (split) {
            p1 = MulS(a9, a7);
            p2 = MulS(a11, a8);
            p3 = Half(MulS(AddS(a15, a10), a13));
            p4 = Half(MulS(AddS(a16, a10), a14));
        } else {
            p1 = Half(MulS(AddS(a10, a9), a7));
            p2 = Half(MulS(AddS(a11, a10), a8));
            p3 = 0.0f;
            p4 = 0.0f;
        }
    };
    phases();
    const float total = AddS(AddS(AddS(p2, p1), p3), p4);
    bool fits = true;
    if (total > AddS(length, kFitSlack)) {
        fits = !(total > AddS(length, kOverSlack));
        const float s = static_cast<float>(std::sqrt(static_cast<double>(DivS(length, total))));
        a13 = MulS(s, a13);
        a7 = MulS(s, a7);
        a9 = MulS(s, a9);
        a11 = MulS(s, a11);
        a10 = MulS(MulS(s, a10), kPhaseShrink);
        a8 = MulS(s, a8);
        a14 = MulS(s, a14);
        a16 = MulS(MulS(s, a16), kPhaseShrink);
        a15 = MulS(MulS(s, a15), kPhaseShrink);
        phases();
    }
    a6 = Magnitude(a6);
    float hold = kForever;
    if (!(length == kForever)) {
        const float rest = SubS(SubS(SubS(SubS(length, p1), p2), p3), p4);
        hold = DivS(AddS(AddS(AddS(AddS(Magnitude(DivS(AddS(rest, kHoldPad), a10)), a7), a8), a13), a14), a6);
    }
    // ORIGINAL-BUG: a failed creation is called through null.
    BlendFace(*out)->Build(2u, 0, a9, a10, a11, DivS(a7, a6), DivS(a8, a6), hold, a12, DivS(a13, a6),
                           DivS(a14, a6), a15, a16);
    return fits;
}

// 0xae5140
bool StartControllerBlend(uint32_t a1, void *controller, int32_t mode, float a4, uint32_t a5, float a6)
{
    cIChoreoRequest *const request = Controller(controller);
    if (request->IsDone()) return false;
    if (request->IsRunning()) {
        request->SetState(static_cast<int32_t>(a1), request->State(), true);
        return false;
    }
    const bool linkedFirst = request->Repeats();
    request->SetLoopCount(1);
    const bool counted = (a5 & 0xff) != 0;
    if (!counted && 0.0f >= a6) {
        if (!request->HasStarted() || kMilli >= request->Weight()) {
            request->SetEndMode(2);
            request->SetWeight(kMilli);
            request->SetBlend(nullptr);
            request->SetState(static_cast<int32_t>(a1), 3, true);
            return true;
        }
    }
    void *blend = request->Blend();
    if (blend)
        BlendFace(blend)->AddRef();
    else
        Create(kBlendClass, kBlendIid, &blend);
    const float elapsed = ElapsedTicks(controller);
    float lead;
    if (counted) {
        request->SetEndMode(5);
        lead = AddS(a6, static_cast<float>(request->DurationTicks(true)));
    } else {
        request->SetEndMode(4);
        lead = a6;
    }
    if (mode == 0)
        lead = SubS(lead, a4);
    else if (mode == 1)
        lead = SubS(lead, MulS(a4, 0.5f));
    float fade = a4;
    if (0.0f > lead) {
        fade = MaxZero(AddS(lead, a4));
        lead = 0.0f;
    }
    lead = AddS(lead, elapsed);
    float width = fade;
    if (linkedFirst && request->Animation()) {
        auto *const animation = static_cast<nGZSceneDBAnim::cIAnimResource *>(request->Animation());
        if (0.0f >= animation->Word0AsFloat()) width = a4;
    }
    const float first = request->Weight();
    const float second = request->Weight();
    // ORIGINAL-BUG: a failed creation is called through null.
    BlendFace(blend)->Build(1u, 2, second, first, kMilli, 0.0f, width, lead, false, 0.0f, 0.0f, 0.0f, 0.0f);
    request->SetBlend(BlendFace(blend));
    request->SetState(static_cast<int32_t>(a1), request->State(), true);
    if (blend) BlendFace(blend)->Release();
    return true;
}

// 0xae5470
bool RetimeControllerBlends(void *controller, float a2)
{
    cIChoreoRequest *const request = Controller(controller);
    if (static_cast<uint32_t>(request->CurrentTick()) == kNoTick) return false;
    void *queued = nullptr;
    request->QueryInterface(kQueuedBlendIid, &queued);
    const float elapsed = ElapsedTicks(controller);
    auto *const loco = static_cast<cIChoreoRequestLoco *>(queued);
    if (loco) {
        cIBlendFunction2 *const queuedBlend = loco->SpeedBlend();
        if (queuedBlend && static_cast<cIChoreoRequest *>(loco)->LoopCount() != -1) {
            const float before = queuedBlend->Integral(0.0f, elapsed);
            const float length = queuedBlend->Length();
            const float after = queuedBlend->Integral(elapsed, length);
            float span = after;
            if (request->Rate() != 0.0f && a2 != 0.0f) span = Stored(DivMem87(Mul87(request->Rate(), after), a2));
            if (!SetupFromOwn(queuedBlend, 2u, 0u, AddS(span, before))) loco->SetSpeedBlend(nullptr);
        }
    }
    cIBlendFunction2 *const own = request->Blend();
    if (own && request->LoopCount() != -1) {
        const float fadeOut = own->FadeOut();
        const float fades = Stored(Add87(own->FadeIn(), fadeOut));
        float left = Stored(SubMem87(static_cast<float>(own->End()), elapsed));
        int32_t overlap = BlendOverlapMode(own);
        if (overlap == 1)
            left = Stored(SubRMem87(left, Mul87(own->FadeOut(), 0.5f)));
        else if (overlap == 2)
            left = Stored(SubRMem87(left, own->FadeOut()));
        float at = elapsed;
        if (request->Rate() != 0.0f && a2 != 0.0f) at = AddS(elapsed, DivS(MulS(request->Rate(), left), a2));
        if (overlap == 0) {
            if (fades > AddS(at, kFitSlack)) {
                overlap = 1;
                if (MulS(fades, 0.5f) > AddS(at, kFitSlack)) overlap = 2;
            }
        } else if (overlap == 1) {
            if (MulS(fades, 0.5f) > AddS(at, kFitSlack)) overlap = 2;
        }
        SetupFromOwn(own, 1u, static_cast<uint32_t>(overlap), at);
    }
    request->SetRate(a2);
    if (loco) loco->Release();
    return true;
}

// 0xae2b50
bool MakeControllerInstance(void **out, void *a2, const char *name, cIGZUnknown *target, const float *a5, float a6,
                            float a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *handler,
                            uint32_t a13, uint32_t a14, uint32_t a15)
{
    void *instance = nullptr;
    Create(kInstanceClass, kInstanceIid, &instance);
    // ORIGINAL-BUG: a failed creation is called through null.
    auto *const request = static_cast<cIChoreoRequestLookAt *>(instance);
    request->SetName(name);
    nGZCompGeom::RigidTransform3 frame; // a5's position, no rotation
    std::memcpy(&frame.translation, a5, sizeof frame.translation);
    frame.rotation[0] = frame.rotation[1] = frame.rotation[2] = 0.0f;
    frame.rotation[3] = 1.0f;
    request->AddTarget(target, &frame);
    request->SetLookSpeed(a6);
    request->SetReturnSpeed(a7);
    request->SetLookHoldTime(a8);
    request->SetLookHoldTimeLeft(a8);
    request->SetKeepLooking(static_cast<uint8_t>(a9));
    cIChoreoRequest *const settings = request;
    settings->SetStartTick(static_cast<int32_t>(a10));
    settings->SetProgress(0.0f);
    settings->SetProgressEnd(1.0f);
    settings->SetEndMode(static_cast<int32_t>(a11));
    settings->SetRank(8u);
    settings->SetWeight(1.0f);
    settings->SetMirrored(false);
    settings->SetLoopCount(1);
    settings->SetRate(1.0f);
    settings->SetEventHandler(handler);
    request->SetTurnBody(static_cast<uint8_t>(a13));
    request->SetShowBoxes(static_cast<uint8_t>(a14));
    settings->SetTopLevel(LowByteFlag(a15));
    if (a2) static_cast<cIChoreoQueue *>(a2)->AddRequest(settings);
    *out = instance;
    request->AddRef();
    request->Release();
    return true;
}

// 0xae3cd0
bool ScaleSkeleton(void *skeleton, float scale, uint32_t skipModel)
{
    auto *const queue = static_cast<cIChoreoQueue *>(skeleton);
    cIExtension *const extension = queue; // asked for its owner twice
    if (!extension->GetOwner()) return false;
    void *const owner = extension->GetOwner();
    void *model = nullptr;
    bool result = false;
    if (As<cIGZUnknown>(owner)->QueryInterface(kModelIid, &model)) {
        void *traversal = nullptr;
        Create(kTraversalClass, kTraversalIid, &traversal);
        // ORIGINAL-BUG: a failed creation is called through null.
        auto *const bones = static_cast<cIFindBonesTraversal *>(traversal);
        bones->SetFilter(queue->SkipFlag());
        bones->SetCollectUntagged(false);
        bones->Traverse(static_cast<cICompositionTreeNode *>(model));
        const uint32_t count = bones->Count();
        if (count) {
            const float ratio = Stored(DivRMem87(scale, queue->Scale()));
            for (uint32_t i = 0; i < count; ++i) {
                auto *const node = static_cast<cITransformNode *>(bones->At(i));
                if ((skipModel & 0xff) && node == model) continue;
                float factor = ratio;
                int32_t axis = 1;
                void *found = nullptr;
                const bool scaled = node->FindExtension(kBoneScaleIid, &found, nullptr);
                auto *const bone = static_cast<cIBoneDataExtension *>(found);
                if (scaled) {
                    axis = bone->GetAxisS();
                    const float weight = bone->GetScale();
                    const float numerator = AddS(MulS(SubS(scale, 1.0f), weight), 1.0f);
                    const float denominator = AddS(MulS(SubS(queue->Scale(), 1.0f), weight), 1.0f);
                    factor = DivS(numerator, denominator);
                }
                if (axis != 3) {
                    float position[3];
                    std::memcpy(position, node->GetLocalTransform().mValues, sizeof position);
                    if (axis == 4) {
                        for (float &p : position) p = MulS(p, factor);
                    } else if (axis >= 0 && axis < 3) {
                        position[axis] = MulS(factor, position[axis]);
                    }
                    // ORIGINAL-BUG: any other axis writes outside the three floats (the original's own frame); not
                    // reproduced.
                    node->SetTranslation(position);
                }
                if (bone) bone->Release();
            }
            queue->SetScale(scale);
            result = true;
        }
        if (traversal) As<cIGZUnknown>(traversal)->Release();
    }
    if (model) As<cIGZUnknown>(model)->Release();
    return result;
}

} // namespace nGZSceneGraph
