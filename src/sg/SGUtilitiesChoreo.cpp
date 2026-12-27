// nGZSceneGraph's free helpers, part 2 (lane 261111c): the choreography queue helpers. See the header.
#include "sg/SGUtilities.h"

#include "compgeom/ConvexMath.h" // the SSE operations in operand order
#include "gz/cIGZCOM.h"
#include "game/vtable.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResourceConst.h" // cIAnimResource
#include "sg/cBlendFunction2.h"
#include "sg/cChoreoHandler.h" // cIChoreoHandler
#include "sg/cIAnimManager.h"  // cIAnimManager, cIChoreoQueue
#include "sg/cIAnimTarget.h"
#include "sg/cIChoreoRequestAnim.h"
#include "ifaces/cIBlendFunction2.h"

namespace nGZSceneGraph {

namespace {

// A face's virtual base number `index`, the vbptr at `vbptrOffset` (the queue: +4; the handlers: +0).
void *VirtualBaseAt(void *face, int vbptrOffset, int index)
{
    char *p = static_cast<char *>(face) + vbptrOffset;
    return p + (*reinterpret_cast<int32_t **>(p))[index];
}
// The animated face is a cIChoreoQueue (sg/cIChoreoQueue.h); its cIExtension a virtual base.
nGZSceneDBAnim::cIChoreoQueue *Queue(void *queue) { return static_cast<nGZSceneDBAnim::cIChoreoQueue *>(queue); }
cIExtension *QueueExtension(void *queue) { return Queue(queue); }
cIExtension *HandlerExtension(void *handler) { return static_cast<cIExtension *>(VirtualBaseAt(handler, 0, 1)); }
// A handler interface's cIChoreoHandler (its virtual base 2).
nGZSceneDBAnim::cIChoreoHandler *HandlerFace(void *handler)
{
    return handler ? static_cast<nGZSceneDBAnim::cIChoreoHandler *>(VirtualBaseAt(handler, 0, 2)) : nullptr;
}

constexpr uint32_t kQueueClass = 0xdaff3bda, kQueueIid = 0x1aff3bd4;
constexpr uint32_t kAnimHandlerClass = 0xa9de6c9c, kAnimHandlerIid = 0xa9de6c97;
constexpr uint32_t kEventHandlerClass = 0xc8ebf859, kEventHandlerIid = 0xc8ebf854;
constexpr uint32_t kCameraNodeIid = 0x5ca76db6;


bool Create(uint32_t classId, uint32_t iid, void **out)
{
    cIGZCOM *framework = GZCOM();
    // receiver: the framework (cIGZFrameworkW32's slot 3, CreateInstance).
    return static_cast<uint8_t>(framework->GetClassObject(classId, iid, out)) != 0;
}

bool FindHandler(void *queue, uint32_t iid, void **out) { return Queue(queue)->FindHandler(iid, out, 0); }

void AddHandler(void *queue, void *handler) { Queue(queue)->AddHandler(HandlerFace(handler)); }

nGZSceneDBAnim::cIAnimManager *Manager(void *animManager)
{
    return static_cast<nGZSceneDBAnim::cIAnimManager *>(animManager);
}

} // namespace

// 0xae2dc0
void *CreateChoreoQueue(cICompositionTreeNode *node)
{
    void *queue = nullptr;
    Create(kQueueClass, kQueueIid, &queue);
    node->AddExtension(queue ? QueueExtension(queue) : nullptr);
    if (queue) QueueExtension(queue)->Release();
    return queue;
}

// 0xae39c0
void *AttachChoreoQueue(cICompositionTreeNode *node, void *animManager)
{
    cIGZUnknown *camera = nullptr;
    if (node->QueryInterface(kCameraNodeIid, reinterpret_cast<void **>(&camera))) SetNodeTag(node, "cinecam");
    void *queue = AnimatedFaceOf(node);
    if (queue) QueueExtension(queue)->AddRef();
    if (queue) {
        Queue(queue)->Stop(true);
    } else {
        void *made = CreateChoreoQueue(node);
        if (made) {
            QueueExtension(made)->AddRef();
            queue = made;
        }
        // The anim manager the cTSSGSystem holds takes the new queue.
        // ORIGINAL-BUG: a failed creation is handed on and then called through null (0xae3a69, 0xae3a78), as here.
        Manager(animManager)->AddQueue(Queue(queue));
    }
    Queue(queue)->CollectIKTargets(true);

    void *anim = nullptr;
    if (!FindHandler(queue, kAnimHandlerIid, &anim)) {
        cIGZCOM *framework = GZCOM();
        if (anim) { // a miss that wrote one: dropped before the creation writes the same word
            void *old = anim;
            anim = nullptr;
            HandlerExtension(old)->Release();
        }
        // receiver: the framework (slot 3, CreateInstance).
        framework->GetClassObject(kAnimHandlerClass, kAnimHandlerIid, &anim);
        AddHandler(queue, anim);
    }

    void *event = nullptr;
    if (!FindHandler(queue, kEventHandlerIid, &event)) {
        void *made = nullptr;
        Create(kEventHandlerClass, kEventHandlerIid, &made);
        AddHandler(queue, made);
        if (made) HandlerExtension(made)->Release();
    }

    if (event) HandlerExtension(event)->Release();
    if (anim) HandlerExtension(anim)->Release();
    if (queue) QueueExtension(queue)->Release();
    if (camera) camera->Release();
    return queue;
}

// 0xae3c00
void DetachChoreoQueue(cICompositionTreeNode *node)
{
    void *queue = AnimatedFaceOf(node);
    if (!queue) return;
    QueueExtension(queue)->AddRef();
    Queue(queue)->Stop(true);
    if (QueueExtension(queue)->GetOwner()) {
        cIExtension *extension = QueueExtension(queue);
        extension->GetOwner()->RemoveExtension(extension);
    }
    nGZSceneDBAnim::cIAnimManager *const manager = Queue(queue)->GetManager();
    if (manager && manager->IndexOfQueue(Queue(queue)) >= 0) manager->RemoveQueue(Queue(queue));
    QueueExtension(queue)->Release();
}

// ---- animations --------------------------------------------------------------------------------------------------

namespace {

using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::DivS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::Negated;
using nGZCompGeom::convex::SubS;

constexpr uint32_t kBlendClass = 0x8b969d64, kBlendIid = 0x8b969d59;
constexpr uint32_t kAnimationClass = 0xc9de69b6, kAnimationIid = 0xc9de69ad;
constexpr uint32_t kRotationChannel = 0xfb5b3383, kFirstMovingName = 0xe6e97a71, kSecondMovingName = 0x7af75043;

using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIChoreoRequestAnim;

// An unsigned count as a float, as the original converts it (int to double, 2^32 added when negative, rounded once).
float CountAsFloat(uint32_t count) { return float(double(count)); }

// The instance's reference, released on the way out (normal or not), as the original's frame does.
struct InstanceRef {
    void *instance = nullptr; // class 0xc9de69b6, a cIChoreoRequestAnim
    cIChoreoRequestAnim *Request() const { return static_cast<cIChoreoRequestAnim *>(instance); }
    ~InstanceRef()
    {
        if (instance) Request()->Release();
    }
};

} // namespace

// 0xae4ef0
bool MakeAnimationBlend(void **out, void *animation, float speed, int32_t loops, float start, float end, int32_t mode,
                        float blendIn, float blendOut, float a9, float a10, float a11)
{
    *out = nullptr;
    Create(kBlendClass, kBlendIid, out);
    float length = 2147483392.0f; // the largest float under 2^31
    if (loops != -1) {
        const float duration = static_cast<cIAnimResource *>(animation)->Word0AsFloat();
        // SSE, in the original's operand order (the first operand's NaN wins).
        if (duration == 0.0f) {
            length = CountAsFloat(uint32_t(loops));
            if (start > end - 1e-6f) length = length - 1.0f;
        } else {
            const float sum = AddS(MulS(SubS(end, start), duration), MulS(CountAsFloat(uint32_t(loops) - 1u), duration));
            length = 0.0f > sum ? 0.0f : sum; // maxss 0, sum
        }
        length = DivS(length, speed);
        if (0.0f > length) length = Negated(length);
    }
    float total = 0.0f;
    if (mode == 0)
        total = AddS(blendIn, blendOut);
    else if (mode == 1)
        total = MulS(AddS(blendIn, blendOut), 0.5f);
    bool fits = true;
    if (total > length + 1e-6f) {
        const float scale = MulS(DivS(length, total), 0.9999f);
        fits = !(total > length + 1e-5f);
        blendOut = MulS(blendOut, scale);
        blendIn = MulS(blendIn, scale);
    }
    if (1.0f > blendIn) blendIn = 0.0f;
    if (1.0f > blendOut) blendOut = 0.0f;
    // ORIGINAL-BUG: a failed creation is called through null.
    static_cast<nGZSceneDBAnim::cIBlendFunction2 *>(*out)->Build(1u, mode, a9, a10, a11, blendIn, blendOut, length,
                                                                false, 0.0f, 0.0f, 0.0f, 0.0f);
    return fits;
}

// 0xae1f50
bool AttachAnimation(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now,
                     int32_t start, float a7, float a8, uint32_t a9, uint32_t a10, float a11, void *blend, uint32_t a13,
                     uint32_t a14, float a15, float a16, const nGZCompGeom::RigidTransform3 *a17, cIGZUnknown *a18,
                     void *a19, uint32_t a20, uint32_t a21)
{
    InstanceRef ref;
    // ORIGINAL-BUG: a failed creation is not tested; the instance is then used through null.
    Create(kAnimationClass, kAnimationIid, &ref.instance);
    cIChoreoRequestAnim *const request = ref.Request();
    auto *const resource = static_cast<cIAnimResource *>(animation);
    const float duration = resource->Word0AsFloat();
    float rate = MulS(duration, a7);
    if (0.0f > a15) rate = MulS(SubS(1.0f, a7), duration);
    if (blend && now != int32_t(0x80000100))
        // receiver: the blend (its slot 19 (elapsed)).
        a11 = As<ifaces::cIBlendFunction2>(blend)->Evaluate(float(now - start));
    if (scene)
        request->AddTarget(static_cast<cIGZUnknown *>(scene),
                           static_cast<const nGZCompGeom::RigidTransform3 *>(placement));
    cIChoreoRequest *const settings = request;
    settings->SetAnimation(animation);
    settings->SetStartTick(start);
    settings->SetProgress(a7);
    settings->SetProgressEnd(a8);
    settings->SetEndMode(static_cast<int32_t>(a9));
    settings->SetRank(a10);
    settings->SetWeight(a11);
    settings->SetBlend(static_cast<nGZSceneDBAnim::cIBlendFunction2 *>(blend));
    settings->SetMirrored(LowByteFlag(a13));
    settings->SetLoopCount(static_cast<int32_t>(a14));
    settings->SetRate(a15);
    settings->SetAngle(a16);
    settings->SetEventHandler(a19);
    request->SetLocoRequest(a20);
    settings->SetTopLevel(LowByteFlag(a21));
    settings->SetAnimTime(rate);
    if (a17) {
        // Asked of the animation's first valid target: a channel of either name, of the rotation type.
        auto *const animTarget = As<nGZSceneDBAnim::cIAnimTarget>(resource->FindValidTarget(0));
        if (animTarget && (animTarget->FindChannel(kFirstMovingName, kRotationChannel) ||
                           animTarget->FindChannel(kSecondMovingName, kRotationChannel)))
            settings->SetAttachment(a17, a18);
    }
    if (target) static_cast<nGZSceneDBAnim::cIChoreoQueue *>(target)->AddRequest(request);
    *out = ref.instance;
    request->AddRef();
    return true;
}

} // namespace nGZSceneGraph
