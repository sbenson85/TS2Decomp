#include "sg/cActiveAnimSkeletalStep.h"

#include "game/vtable.h"
#include "misc/X87.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZStringSub.h"
#include "sg/AnimChannels.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelFunction.h"
#include "sg/cChannelType.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelFunctionHair.h"
#include "gz/cIGZUnknown.h"

#include <cstring>
#include <string>
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIChoreoRequest.h"

// cActiveAnimSkeletal::Step (0x9f8610, lane 261121h): the name, the first node and the loop over nodes. The phases of
// one node are in cActiveAnimSkeletalStepOutlet.cpp and cActiveAnimSkeletalStepTail.cpp.
namespace nGZSceneDBAnim {

namespace skeletal_step {

// The queue argument is the request's cIChoreoQueue face.
cIChoreoQueue *Queue(void *queue) { return static_cast<cIChoreoQueue *>(queue); }

namespace {
constexpr char kFk[] = "_fk";
constexpr uint32_t kFkLength = 3, kOrientLength = 7;
constexpr char kOrient[] = "_orient";

constexpr uint32_t kIidSharedFunction = 0xac1eb603; // the channel's shared function face (cSharedChannelFunction*)
constexpr uint32_t kIidSharedInstance = 0x4c1e66e9; // what the framework makes from the face's class id
constexpr uint32_t kIdBaseBone = 0xe6e97a71;        // the IK base bone's id, an XYZ channel's
constexpr uint32_t kIdBaseBoneQ = 0x6c918d88;       // the same for a Q channel
constexpr uint32_t kKindIKTarget = 0xe9c7f1a6;      // the target's kind for IK target channels (slot 16)
constexpr uint32_t kKindFive = 5;                   // animation target kind whose base bone is checked/redirected

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
int32_t VbWord(const void *vbptr, int index) { return (*static_cast<const int32_t *const *>(vbptr))[index]; }

// Whether the channel is a rotation: the Q singleton's cIChannelType face (asked first) is the channel's type, or the
// type answers the same component count and handler (the type asked first in each pair).
bool IsTypeQ(void *channel)
{
    ifaces::cIChannelType *const q = cChannelTypeQ::Type();
    ifaces::cIChannelType *const type = static_cast<cISharedChannel *>(channel)->GetTarget();
    if (type == q) return true;
    const uint32_t count = type->ComponentCount();
    if (count != q->ComponentCount()) return false;
    ifaces::cIChannelHandler *const handler = type->GetHandler();
    return handler == q->GetHandler();
}

// A cRZString built by a callee into raw storage (Left), destroyed (0x141193) when the scope leaves.
struct BuiltString {
    alignas(cRZString) unsigned char raw[sizeof(cRZString)];
    cRZString *s = nullptr;
    ~BuiltString()
    {
        if (s) s->Destruct();
    }
};

// The name and its id from the channel; "_fk" stripped from a Q channel's name (the id then its NameCrc), "_orient"
// noted. False when the step stops: a Q channel whose queue already has the "_fk" name (slot 52).
bool ReadName(Frame &f, nTSSG::SGLocalString &name)
{
    const Args &a = *f.a;
    void *const channel = a.channel;
    // receiver: the channel
    if (a.alt) {
        static_cast<cISharedChannel *>(channel)->CopySwappedNameTo(&name.value);
        f.id = static_cast<cISharedChannel *>(channel)->GetSwappedNameCrc();
    } else {
        name.value.mString.assign(static_cast<cISharedChannel *>(channel)->GetName()); // 0x1ad827's work
        f.id = static_cast<cISharedChannel *>(channel)->GetNameCrc();
    }
    f.stripped = false;
    f.orient = false;
    if (name.Helpers()->EndsWith(kFk, kFkLength, 1)) {
        if (f.isQ) {
            BuiltString left;
            left.s = Sub(name.value).Left(reinterpret_cast<cRZString *>(left.raw),
                                          uint32_t(name.value.mString.size()) - kFkLength);
            name.value.Copy(*left.s);
            left.s->Destruct();
            left.s = nullptr;
            f.id = nGZSceneGraph::NameCrc(name.value.ToChar());
            f.stripped = true;
        }
    } else if (name.Helpers()->EndsWith(kOrient, kOrientLength, 1)) {
        f.orient = true;
    } else if (f.isQ && static_cast<uint8_t>(static_cast<cISharedChannel *>(channel)->GetFlag())) {
        nTSSG::SGLocalString fk;
        {
            const std::string joined = name.value.mString + kFk;
            fk.value.mString = joined;
        }
        if (Queue(a.queue)->IKTargetNode(int32_t(nGZSceneGraph::NameCrc(fk.Text())))) return false;
    }
    return true;
}
} // namespace

void PlainRef::Release(void *object) { As<cIGZUnknown>(object)->Release(); }
void BaseRef::Release(void *object) // Release; receiver: cIGZUnknown (the object's)
{
    As<cIGZUnknown>(Bytes(object) + 4 + VbWord(Bytes(object) + 4, 1))->Release();
}
void *BaseRef::Face(void *object) { return Bytes(object) + 4 + VbWord(Bytes(object) + 4, 2); }
void SetUberInstance(void *uber, void *instance)
{
    static_cast<cChannelUber *>(uber)->SetFunction(static_cast<cIChannelFunction *>(instance));
}

PlainRef::~PlainRef()
{
    if (p) Release(p);
}
BaseRef::~BaseRef()
{
    if (p) Release(p);
}

} // namespace skeletal_step

using namespace skeletal_step;

// 0x9f8610.
void cActiveAnimSkeletal::Step(void *node, void *queue, void *rig, void *resource, void *target, void *channel,
                               void *second, void *channelOf, void *ikChannel, uint32_t alt, uint32_t ik, void *word1,
                               void *word2, uint32_t root, uint32_t event)
{
    const Args a{node,          queue,   rig,   resource,     target,      channel,          second,
                 channelOf,     ikChannel, uint8_t(alt), uint8_t(ik), word1, word2, uint8_t(root), uint8_t(event)};
    Frame f{};
    f.self = this;
    f.a = &a;
    f.isQ = IsTypeQ(channel);
    nTSSG::SGLocalString name;
    f.name = &name.value;
    if (!ReadName(f, name)) return;

    // receivers: the rig's word-2 face (slot 50), the resource (slot 37)
    const float rigAngle = As<ifaces::cIChoreoRequest>(BaseRef::Face(rig))->Float50();
    f.sum = x87::AddStored(As<ifaces::cIAnimResourceConst>(resource)->RecordFloat1C(), rigAngle); // `fadd dword [rigAngle]`, `fstp dword`
    f.outWord = 0;
    // The queue's slot 50 always writes the bone data (null on a miss); the original leaves its local unset before the
    // call, ours starts null.
    nGZSceneGraph::cIBoneDataExtension *boneData = nullptr;
    void *const first = Queue(queue)->IKTargetFull(int32_t(f.id), &boneData, &f.outWord); // the id's node
    f.outPtr = boneData;
    if (first) As<cIGZUnknown>(first)->AddRef();
    PlainRef cur{first};
    f.blocked = false;
    f.b27 = static_cast<uint8_t>(static_cast<cISharedChannel *>(channel)->ReplacesBase()) != 0; // receiver: the channel
    if (!cur.p) return;

    f.restValue = -1.0f;
    PlainRef held;
    f.mode = uint32_t(a.ik) * 2 + 4;
    f.local7c = nullptr;
    BaseRef sharedInst, shared;
    if (static_cast<cISharedChannel *>(channel)->QueryInterface(kIidSharedFunction, &shared.p)) {
        f.mode = 9;
        cIGZCOM *const fw = GZCOM();
        const uint32_t clsid = static_cast<cISharedChannelFunction *>(shared.p)->FunctionId();
        fw->GetClassObject(clsid, kIidSharedInstance, &sharedInst.p);
        if (!static_cast<cIChannelFunction *>(sharedInst.p)->Init(queue, shared.p)) {
            // Original's AddRef-then-Release sequence on Init failure (0x9f8610).
            As<cIGZUnknown>(sharedInst.p)->AddRef();
            if (void *const old = sharedInst.p) {
                sharedInst.p = nullptr;
                BaseRef::Release(old);
            }
        }
    } else if (f.b27 && Queue(queue)->HasSkeleton()) {
        if (f.isQ ? f.id == kIdBaseBoneQ : f.id == kIdBaseBone) {
            if (As<ifaces::cIAnimTarget>(target)->Kind() == kKindFive) { // receiver: the target
                f.blocked = true;
            } else {
                // The base bone: the animation's node first, then (held) the id's node.
                f.mode = 7;
                if (cur.p) {
                    As<cIGZUnknown>(cur.p)->AddRef();
                    held.p = cur.p;
                }
                if (node != cur.p) {
                    void *const old = cur.p;
                    if (node) As<cIGZUnknown>(node)->AddRef();
                    cur.p = node;
                    if (old) PlainRef::Release(old);
                }
                f.local7c = As<ifaces::cIAnimTarget>(target)->FindChannel(kIdBaseBone, kKindIKTarget);
                f.restValue = As<ifaces::cIAnimResourceConst>(resource)->RecordFloat3C();                     // receiver: the resource
            }
        }
    }
    if (!cur.p) return;
    f.sharedInst = sharedInst.p;
    do {
        Node n;
        FindOutlet(f, n, cur.p);
        MakeUber(f, n);
        SetRotation(f, n);
        Finish(f, n, cur, held);
    } while (cur.p);
}

} // namespace nGZSceneDBAnim
