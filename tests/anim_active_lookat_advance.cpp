// Differential test of cActiveAnimLookAt's Advance (the cIActiveAnim face's slot 0, body 0xa021b0 behind the thunk
// 0xa021a3; ours Advance in src/sg/cActiveAnimLookAtAdvance.cpp, lane 261124d) and cActiveAnimLookAtDog's (0xa063c0
// behind 0xa063b3: the same body along the pet's axes, and its repeat check; lane 261124h), the whole body: the request list
// brought up to date, the latest request found and the others ended, the request's scene nodes looked up (or the look
// ended and reset), the target's parent compared, the box parent's and neck's transforms read, the target rotation taken
// (no target yet) or the target's fade time asked, a new target set, its start tick and speeds read; then the head frame
// (the base's world transform and the head's local one), the body's turn, the target point and its angles held to the
// limits, the state cases (looking, held, the two returns, the two endings) with their blends, the goal held to the
// limits, the weight and fraction (and the ending they lead to), and the debug channels and boxes.
// Fixture: tests/anim_active_lookat_fx.h (the object on gBuf, its face word 2 leading to kFace, word 5 to kLook).
//
// The fakes this file sets, each from the real object it stands for:
//   kFace        the object's cIActiveAnim face: 13 OwnerList answers kIK (cActiveAnim::OwnerList, +0xc: the owner's
//                animation list); 16 ChannelCount the drawn count, 6 ChannelAtConst(i) channel i (gMore kChan + i:
//                cActiveAnim's channel getters, the channels the look's constructor made).
//   kIK / kIKUnk the animation list (the owner list's face, its vbptr word 1 leading to its cIGZUnknown kIKUnk): kIKUnk's
//                0 QueryInterface writes kIK and counts kIKUnk (as a COM QueryInterface does), or fails (drawn).
//   kLook        the object's cIActiveAnimLookAt face (cActiveAnimLookAt's): 6 RequestCount answers the drawn count, 4
//                RequestAt(i) a fixed request per index, 1 RemoveRequestAt logged, 2 SetState(request, state, now, delta,
//                key time) logged and done as cActiveAnimLookAt::SetState (src/sg/cActiveAnimLookAt.cpp) does it to
//                the request and the look: the same-or-back guard, the blend dropped and a fade of one when leaving the
//                looking states, the request's state set, mState when it is the look's target, the turn started for the
//                looking and returning states (mLookSpeedScale / mReturnSpeedScale one, the start rotation the goal,
//                mTurnSpeed 0.3 of the speed), the
//                fraction and the word 0x120 cleared (the event handler part is not reached: these requests have none).
//                After that SetState may move mTarget (+0x98) as a ResetLook or SetTarget through it would: left, nulled,
//                or one of the requests (drawn per seed; a request made the target takes mState from its state).
//   kTarget+i    the look-at request's cIChoreoRequestLookAt face (cChoreoRequestLookAt): 14 LookState answers value[6] (the
//                getter of +0x11c, 0x262980). 10 / 11 LookSpeed / ReturnSpeed answer the speeds (x87), 2 SetReturnSpeed stores the
//                second (the setter of +0x110), 15 Word120 / 6 SetWord120 the word +0x120, 13 Flag118, 16 Flag124, 17
//                Flag125 its bytes (the getters 0xa22c80, 0xa22ce0, 0xa22ac0; the words above drawn). Its vbptr (+4) word
//                1 leads to kTargetUnk + i (counted), word 2 to its cIChoreoRequest face kTargetFace + i, word 3 to its
//                animation part kIK + 1 + i.
//   kTargetFace+i  the request's cIChoreoRequest face (cChoreoRequest): 28 Node answers kNode (the getter of +0x0c), 2
//                Update(now) logged, 56 CanFade answers value[0] (a byte: the getter of +0xb0, the words above drawn), 35
//                StartTick value[3], 13 SetMode logged, 60 IsBusy value[4], 44 FadeTime / 15 SetFadeTime the float +0x3c,
//                45 Blend / 16 SetBlend the blend +0x40 (the setter counts: the new one AddRef'd, the old one
//                released; the getter does not), 11 SetFloat2C logged.
//   kIK+1+i      the request's animation part (its word-3 face): 5 the target's node (arg 0) answers value[5] (kParent or
//                kNode), 6 the point on it (arg 0) answers gPoint[i], 7 has-a-target answers value[7] (a byte, the words
//                above drawn).
//   kNode        the request's scene node (cICompositionTreeNode of the sim): 73 / 81 answer bytes (whether it is shown
//                / bound, upper words drawn), 75 its owner (kHandler or null: counted by the caller), 52(kHeadEnd) the head
//                joint (kKey or null), 32 GetFromParent32 a drawn word, 54 its world transform, 66 a drawn word (the
//                flag bit the debug boxes get). Its vbptr (+4) word 1 leads to kIKUnk + 1, whose slot 18 answers
//                kIKUnk + 2 (the scene object); kIKUnk + 2's 0 QueryInterface(cITransformNode) writes kParent (counted)
//                or fails.
//   kParent      the box parent (cITransformNode): 32 GetFromParent32 a drawn word, 54 GetWorldTransform fills the caller's
//                buffer (the hidden first argument) with drawn words and answers it, 45 AddChild / 46 RemoveChild logged.
//                kNode's 76 answers the node's own transform (drawn; its rotation at +0xc read when there is no target
//                yet).
//   kKey         the head joint (cICompositionTreeNode): 34 GetParent answers kChannel or null, 53 GetLocalTransform.
//   kChannel     the neck: 0 QueryInterface(cITransformNode) writes kNodeA (counted) or fails.
//   kNodeA       the neck's transform node: 34 GetParent answers kNodeB or null, 53 GetLocalTransform.
//   kNodeB       the neck's parent: 0 QueryInterface writes kSpare (counted) or fails.
//   kSpare       the base's transform node: 54 GetWorldTransform.
//   kHandler     the node's owner (counted): 54 GetWorldTransform.
//   kFramework   3 GetClassObject(clsid, iid, out): a new blend (gMore kBlend + 1), a box node (kBox + 2, then + 3) or a
//                box shape (kShape, then + 1), counted, as the framework's factories make them.
//   gMore        the test's own fakes (svcfx::Obj, registered per side): kBlend + j the blend functions (cBlendFunction2's
//                face: 2 Build(13 words, ret 0x34) logged, 14 Length and 19 Evaluate(t) answer drawn floats in st0; its
//                vbptr word 1 leads to kBlendUnk + j, counted); kChan + i the debug channels (slot 4 for the first,
//                5 for the others, answering the block whose +0xc8 floats the look writes); kBox + k the box nodes
//                (cITransformNode: 34 GetParent kParent or null, 29 SetFlag, 94 SetShape, 64 SetTranslation logged);
//                kShape + k the box shapes (41 SetGeometry, 34 SetMaterial with its two strings logged); kGeometry + k
//                the meshes MakeBoxMesh (0xaef5b0, stood in on both sides) makes; kSkeleton the animation list's
//                skeleton (kIK's slot 10 answers it, cIChoreoHandler::Owner: a cIChoreoQueue): 84 Tick answers a drawn tick (the dog's
//                repeat check reads it; tentatively the tick the skeleton was last posed at).
// The transforms (cRigidTransform: translation, then rotation at +0xc) the nodes answer from slots 53 / 54 are returned by
// value (0x1c bytes): the caller's buffer is the hidden first argument, filled and answered.
//
// Narrowings (written down in the status entry):
//   - RequestAt never answers null, and a request's Node is never null. The image calls both unchecked (a null crashes
//     it); the list only holds the requests AddRequest was given, and UpdateRequests (run first) takes out every request
//     without a node.
//   - mState is one of the six states past idle, and the target's request is in the state mState says. With the idle
//     state (or any other word) the image's state loop never ends (the ORIGINAL-BUG note in the body); SetTarget and
//     SetState keep the two equal for the target, and a look whose target is null is idle only before its first frame
//     (and that frame makes the latest request the target, in the looking state). So the default case is not reached.
//   - A request with a target (slot 7) has a target node (slot 5): the image reads the node's transform unchecked.
//   - The floats are bounded (the game's default float mode only): rotations are unit quaternions (as the scene graph
//     keeps them), translations within a few units, speeds positive (radians per second; the look speed, and half the
//     time the return speed, also 0 in DrawWorld's aligned draw, which reaches angle == step == 0 and NaN steps), fades in [0, 1], the members
//     the frame reads in the ranges the class itself keeps them (mBodyTurn within 90 degrees, mTurnSpeed a
//     speed, mRampTicks within [25, 300] ticks, the speed scales within [0.3, 1], the angles within two radians), and the blends' lengths and values
//     ordinary.
#include "anim_active_lookat_fx.h"
#include "code_patch.h"
#include "sg/SGUtilities.h"

#include <cmath>
#include <cstring>

namespace {

using namespace lookfx;

constexpr unsigned kMaxList = 4;
constexpr int32_t kIdle = cActiveAnimLookAt::kIdleState;
constexpr uint32_t kHoldWord = 0x7fffff00;
constexpr uint32_t kClsidBlend = 0x8b969d64, kClsidBoxNode = 0x65245517, kClsidBoxShape = 0xfc6eb1f7;
constexpr uint32_t evBuild = 0xfa, evFloat2 = 0xfc, evBoxMesh = 0xfd, evText = 0xfe, evFloats = 0xff;

float AsFloat(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
uint32_t gFade[kTargets]; // the requests' fade times (+0x3c, bits)

template <unsigned V> uint32_t AnswerWord(svcfx::Obj *self, uint32_t *) { return self->value[V]; }

// ---- the test's own fakes ----
enum : unsigned { kBlend = 0, kBlendUnk = 2, kChan = 4, kBox = 7, kShape = 11, kGeometry = 13, kSkeleton = 15, kMore = 16 };
svcfx::Obj gMore[kMore];
svcfx::Obj &M(unsigned i) { return gMore[i]; }
int32_t gBlendVbt[2][2];
alignas(16) float gChanOut[3][0x40];
alignas(16) float gPoint[kTargets][4];
unsigned gNextBox, gNextShape, gNextGeometry;

// A COM QueryInterface (args iid, out): writes value[V]'s object and counts it, answering true; or fails (value[V] null),
// leaving the out pointer.
template <unsigned V> uint32_t Query(svcfx::Obj *self, uint32_t *a)
{
    if (!self->value[V]) return 0;
    auto *const found = reinterpret_cast<svcfx::Obj *>(uintptr_t(self->value[V]));
    ++found->refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), found);
    return 1;
}
// The animation list's QueryInterface: the list's face, counted on its unknown.
uint32_t ListQuery(svcfx::Obj *self, uint32_t *a)
{
    if (!self->value[0]) return 0;
    ++F(kIKUnk).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), &F(kIK));
    return 1;
}

int gAt[kMaxList];
uint32_t ListAt(svcfx::Obj *, uint32_t *a) { return P(TargetPtr(gAt[a[0] % kMaxList])); }

int32_t MState()
{
    int32_t s;
    std::memcpy(&s, gBuf + 0xa0, 4);
    return s;
}
unsigned StateIndex()
{
    const int32_t s = MState() - kIdle;
    return s >= 0 && s <= 6 ? unsigned(s) : 7u;
}

// What the original side did (the paths): the counts of phase 1's paths, and a token per event of the frame's state
// loop and what follows it (kind << 24 | mState's index << 16 | detail).
enum : uint32_t { tAsk = 1, tSet, tClose, tWord, tNew, tLength, tNull, tPhase };
struct Seen {
    unsigned resets, node73, compared, latest, rotation;
    bool end2, return2, looking;
    unsigned head, turn, flag124, channels, made, translated, detachAsked;
    uint32_t phaseWord, phaseBlend;
    unsigned tokens;
    uint32_t token[256];
} gSeen;
void Token(uint32_t kind, uint32_t detail = 0)
{
    if (gSeen.tokens < std::size(gSeen.token)) gSeen.token[gSeen.tokens++] = kind << 24 | StateIndex() << 16 | detail;
}

uint32_t NodeTransform(svcfx::Obj *, uint32_t *)
{
    ++gSeen.rotation;
    return P(gTransform);
}
unsigned RequestIndex(const void *request) { return request == &F(kTarget) ? 0 : 1; }
svcfx::Obj *BlendUnknown(uint32_t blend) { return blend == P(&M(kBlend)) ? &M(kBlendUnk) : &M(kBlendUnk + 1); }
// The request's counted blend store (cChoreoRequest +0x40).
void StoreBlend(unsigned t, uint32_t blend)
{
    svcfx::Obj &request = F(kTargetFace + t);
    if (blend) ++BlendUnknown(blend)->refs;
    if (const uint32_t old = request.value[5]) --BlendUnknown(old)->refs;
    request.value[5] = blend;
}
unsigned gMode; // SetState's change to mTarget: 0 none, 1 null, 2 / 3 request 0 / 1
uint32_t SetStateFake(svcfx::Obj *, uint32_t *a)
{
    void *const request = reinterpret_cast<void *>(uintptr_t(a[0]));
    const int32_t state = int32_t(a[1]);
    if (state == cActiveAnimLookAt::kEndingState2) gSeen.end2 = true;
    if (state == cActiveAnimLookAt::kReturnState2) gSeen.return2 = true;
    if (state == cActiveAnimLookAt::kLookingState) gSeen.looking = true;
    const unsigned t = RequestIndex(request);
    svcfx::Obj &look = F(kTarget + t);
    const int32_t current = int32_t(look.value[6]);
    const bool applied = !(state == current || (state > cActiveAnimLookAt::kLookingState && state < current));
    Token(tSet, uint32_t(state - kIdle) & 0xff | (applied ? 0x100u : 0u));
    if (applied) {
        if (current <= cActiveAnimLookAt::kHeldState && state > cActiveAnimLookAt::kHeldState) {
            StoreBlend(t, 0);
            gFade[t] = Bits(1.0f);
        }
        look.value[6] = uint32_t(state);
        float fraction = 1.0f;
        if (P(request) == P(*reinterpret_cast<void **>(gBuf + 0x98))) {
            Put(gBuf + 0xa0, uint32_t(state));
            float weight;
            std::memcpy(&weight, gBuf + 0xc4, 4);
            if (weight == 2147483392.0f) {
                fraction = 0.0f;
            } else if (weight != 0.0f && state < cActiveAnimLookAt::kEndingState) {
                const float elapsed = float(int32_t(a[2]) - int32_t(F(kTargetFace + t).value[3]));
                fraction = elapsed / (elapsed + weight);
            }
        }
        const bool looking = state == cActiveAnimLookAt::kLookingState;
        if (looking || state == cActiveAnimLookAt::kReturnState || state == cActiveAnimLookAt::kReturnState2) {
            Put(gBuf + (looking ? 0xe8 : 0xec), Bits(1.0f));
            std::memmove(gBuf + 0xd8, gBuf + 0xa4, 16);
            Put(gBuf + 0xd0, Bits(AsFloat(gLookFloat[t][looking ? 0 : 1]) * 0.3f));
        }
        if (state >= cActiveAnimLookAt::kEndingState) fraction = 1.0f;
        if (fraction >= 1.0f || state >= cActiveAnimLookAt::kReturnState) look.value[1] = 0;
    }
    if (gMode == 1) {
        PutP(gBuf + 0x98, nullptr);
    } else if (gMode >= 2) {
        svcfx::Obj &made = F(kTarget + gMode - 2);
        PutP(gBuf + 0x98, &made);
        const int32_t s = int32_t(made.value[6]);
        if (s <= kIdle || s > cActiveAnimLookAt::kEndingState2) made.value[6] = uint32_t(cActiveAnimLookAt::kLookingState);
        Put(gBuf + 0xa0, made.value[6]);
    }
    return 0;
}
uint32_t HasTarget(svcfx::Obj *self, uint32_t *)
{
    gSeen.latest = self == &F(kIK + 1) ? 0 : 1;
    return self->value[7];
}
uint32_t Shown(svcfx::Obj *self, uint32_t *)
{
    ++gSeen.node73;
    return self->value[1];
}
uint32_t Compared(svcfx::Obj *self, uint32_t *)
{
    ++gSeen.compared;
    return self->value[0];
}
// The transforms the nodes answer: 0 the box parent's world, 1 the neck's local, 2 the base's world, 3 the head's local,
// 4 the owner's world, 5 the request node's world.
alignas(16) float gTransforms[6][8];
template <unsigned K> uint32_t TransformOut(svcfx::Obj *, uint32_t *a)
{
    if (K == 2) ++gSeen.head;
    if (K == 4) ++gSeen.turn;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTransforms[K], 0x1c);
    return a[0];
}
float __fastcall FadeTime(svcfx::Obj *self, void *)
{
    const unsigned t = self == &F(kTargetFace) ? 0 : 1;
    Ev(0xfb), Ev(200 + kTargetFace + t);
    return AsFloat(gFade[t]);
}
uint32_t SetFadeTime(svcfx::Obj *self, uint32_t *a)
{
    gFade[self == &F(kTargetFace) ? 0 : 1] = a[0];
    return 0;
}
uint32_t SetBlend(svcfx::Obj *self, uint32_t *a)
{
    if (!a[0]) Token(tNull);
    StoreBlend(self == &F(kTargetFace) ? 0 : 1, a[0]);
    return 0;
}
uint32_t BlendAsked(svcfx::Obj *self, uint32_t *)
{
    Token(tAsk);
    return self->value[5];
}
uint32_t SetFraction(svcfx::Obj *self, uint32_t *)
{
    Token(tPhase);
    const unsigned t = self == &F(kTargetFace) ? 0 : 1;
    gSeen.phaseWord = F(kTarget + t).value[1], gSeen.phaseBlend = self->value[5];
    return 0;
}
uint32_t SetReturnSpeed(svcfx::Obj *self, uint32_t *a)
{
    Token(tClose);
    gLookFloat[self == &F(kTarget) ? 0 : 1][1] = a[0];
    return 0;
}
uint32_t SetWord120(svcfx::Obj *self, uint32_t *a)
{
    Token(tWord, a[0] != 0);
    self->value[1] = a[0];
    return 0;
}
uint32_t Flag124(svcfx::Obj *self, uint32_t *)
{
    if (self->value[2] & 0xff) ++gSeen.flag124;
    return self->value[2];
}
uint32_t Flag125(svcfx::Obj *self, uint32_t *)
{
    if (!(self->value[3] & 0xff)) ++gSeen.detachAsked;
    return self->value[3];
}
uint32_t RecordChannelCount(svcfx::Obj *self, uint32_t *)
{
    ++gSeen.channels;
    return self->value[1];
}
uint32_t ChannelAt(svcfx::Obj *, uint32_t *a) { return P(&M(kChan + a[0] % 3)); }
uint32_t __fastcall RecordReset(void *self, void *)
{
    ++gSeen.resets;
    Ev(evPrimary), Ev(18), Ev(Norm(P(self)));
    return 0x5a5a0012u;
}

// The blend functions' slots (x87 returns, and Build's thirteen words popped by the callee).
uint32_t gLength[2], gValue[2];
unsigned BlendIndex(const svcfx::Obj *self) { return self == &M(kBlend) ? 0 : 1; }
uint32_t __fastcall BlendBuild(svcfx::Obj *self, void *, uint32_t word, int32_t kind, float a, float b, float c, float in,
                               float out, float total, uint32_t hold, float inLength, float outLength, float inValue,
                               float outValue)
{
    Ev(evBuild), Ev(BlendIndex(self)), Ev(word), Ev(uint32_t(kind)), Ev(Bits(a)), Ev(Bits(b)), Ev(Bits(c)), Ev(Bits(in));
    Ev(Bits(out)), Ev(Bits(total)), Ev(hold & 0xff), Ev(Bits(inLength)), Ev(Bits(outLength)), Ev(Bits(inValue));
    Ev(Bits(outValue));
    return 1;
}
float __fastcall BlendLength(svcfx::Obj *self, void *)
{
    Token(tLength);
    Ev(evFloat2), Ev(BlendIndex(self)), Ev(14);
    return AsFloat(gLength[BlendIndex(self)]);
}
float __fastcall BlendEvaluate(svcfx::Obj *self, void *, float t)
{
    Ev(evFloat2), Ev(BlendIndex(self)), Ev(19), Ev(Bits(t));
    return AsFloat(gValue[BlendIndex(self)]);
}

// The framework's GetClassObject (clsid, iid, out): the factories' new objects, counted.
uint32_t MakeClass(svcfx::Obj *, uint32_t *a)
{
    svcfx::Obj *made = nullptr, *counted = nullptr;
    if (a[0] == kClsidBlend) {
        Token(tNew);
        made = &M(kBlend + 1), counted = &M(kBlendUnk + 1);
    } else if (a[0] == kClsidBoxNode && gNextBox < 2) {
        ++gSeen.made;
        made = counted = &M(kBox + 2 + gNextBox++);
    } else if (a[0] == kClsidBoxShape && gNextShape < 2) {
        made = counted = &M(kShape + gNextShape++);
    }
    if (!made) return 0;
    ++counted->refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[2])), made);
    return 1;
}
// MakeBoxMesh (0xaef5b0, cdecl): the box's corners logged, a new mesh written (counted).
nGZSceneGraph::cIGeometryNode **__cdecl StandBoxMesh(nGZSceneGraph::cIGeometryNode **out, const float *low, const float *high)
{
    Ev(evBoxMesh);
    for (int i = 0; i < 3; ++i) Ev(Bits(low[i]));
    for (int i = 0; i < 3; ++i) Ev(Bits(high[i]));
    if (gNextGeometry < 2) {
        svcfx::Obj &made = M(kGeometry + gNextGeometry++);
        ++made.refs;
        *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&made);
    }
    return out;
}
uint32_t LogFlag(svcfx::Obj *, uint32_t *a)
{
    Ev(evText), Ev(a[1] & 0xff);
    return 0;
}
uint32_t LogMaterial(svcfx::Obj *, uint32_t *a)
{
    Ev(evText);
    LogString(reinterpret_cast<const char *>(uintptr_t(a[0])));
    LogString(reinterpret_cast<const char *>(uintptr_t(a[1])));
    // (the strings are each side's own: compared as characters, the first 15)
    return 0;
}
uint32_t LogTranslation(svcfx::Obj *, uint32_t *a)
{
    ++gSeen.translated;
    const float *const at = reinterpret_cast<const float *>(uintptr_t(a[0]));
    Ev(evFloats), Ev(Bits(at[0])), Ev(Bits(at[1])), Ev(Bits(at[2]));
    return 0;
}

struct World {
    bool listFound;
    int32_t count;
    int at[kMaxList];
    uint32_t canFade[kTargets], state[kTargets], startTick[kTargets], busy[kTargets], hasTarget[kTargets];
    unsigned part[kTargets]; // the target's node: 1 kParent, 2 kNode
    uint32_t shown, bound;
    bool owner, object, head, neck, neckNode, base, baseNode;
    uint32_t parentWord, nodeWord;
    unsigned mode;
    int32_t now;
    uint32_t transforms[7][7], fade[kTargets], speeds[kTargets][2];
    // the frame's own
    bool timed;
    int32_t lookTime, mState;
    uint32_t members[0x58 / 4]; // +0xa4 .. +0xfb
    bool boxA, boxB, boxParentA, boxParentB;
    uint32_t flags[kTargets][4]; // Flag118, Word120, Flag124, Flag125
    unsigned blend[kTargets];    // the request's blend: 0 none, 1 gMore kBlend
    uint32_t length[2], value[2];
    uint32_t channels, nodeBit;
    uint32_t point[kTargets][3];
    bool aligned;     // at the goal already, at no speed (DrawWorld's last draw)
    bool stillReturn; // aligned, and the return speed 0 too
    // the dog's own (drawn last, so the sim's draws are the same): a repeat call (now the last frame's tick) and the
    // skeleton's tick (its slot 84)
    bool pet, repeat;
    int32_t posed;
};

uint32_t DrawByte(std::mt19937 &rng, unsigned falseIn)
{
    const uint32_t low = rng() % falseIn ? (rng() % 4 ? 1u : rng() & 0xffu) : 0u;
    return (rng() % 3 ? 0u : rng() & 0xffffff00u) | low;
}
float Between(std::mt19937 &rng, float lo, float hi) { return lo + (hi - lo) * float(rng() % 10001) / 10000.0f; }
void DrawRotation(std::mt19937 &rng, uint32_t *out)
{
    float q[4], n = 0.0f;
    do {
        n = 0.0f;
        for (float &v : q) v = Between(rng, -1.0f, 1.0f), n += v * v;
    } while (n < 0.01f);
    const float r = 1.0f / std::sqrt(n);
    for (int i = 0; i < 4; ++i) out[i] = Bits(q[i] * r);
    if (rng() % 8 == 0) out[0] = out[1] = out[2] = Bits(0.0f), out[3] = Bits(1.0f);
}

World DrawWorld(std::mt19937 &rng, bool pet)
{
    World w{};
    w.listFound = rng() % 5 != 0;
    w.count = rng() % 12 == 0 ? -int32_t(rng() % 3) : int32_t(rng() % (kMaxList + 1));
    if (rng() % 3 == 0) w.count = 1; // one request is the common case
    for (int &a : w.at) a = int(rng() % kTargets);
    for (unsigned t = 0; t < kTargets; ++t) {
        w.canFade[t] = DrawByte(rng, 4);
        w.state[t] = rng() % 6 ? uint32_t(cActiveAnimLookAt::kIdleState + int32_t(rng() % 9) - 1) : rng();
        w.startTick[t] = rng() % 3 ? rng() % 4 : rng();
        w.busy[t] = rng() % 2 ? rng() : 0;
        w.hasTarget[t] = DrawByte(rng, 8);
        w.part[t] = 1 + rng() % 2;
    }
    w.shown = DrawByte(rng, 10), w.bound = DrawByte(rng, 10);
    w.owner = rng() % 10 != 0, w.object = rng() % 10 != 0, w.head = rng() % 10 != 0, w.neck = rng() % 10 != 0;
    w.neckNode = rng() % 10 != 0, w.base = rng() % 10 != 0, w.baseNode = rng() % 10 != 0;
    w.parentWord = rng() % 4 ? rng() % 2 : rng();
    w.nodeWord = rng() % 4 ? rng() % 2 : rng();
    w.mode = rng() % 3 ? 0 : rng() % 4;
    w.now = DrawTime(rng);
    // The transforms: translations within a few units (a tenth of that for a close target), rotations unit.
    const float reach = rng() % 4 ? 2.0f : 0.1f;
    for (auto &t : w.transforms) {
        for (int i = 0; i < 3; ++i) t[i] = Bits(Between(rng, -reach, reach));
        DrawRotation(rng, t + 3);
    }
    for (unsigned t = 0; t < kTargets; ++t) {
        w.fade[t] = Bits(Between(rng, 0.0f, 1.0f));
        for (uint32_t &v : w.speeds[t]) v = Bits(Between(rng, 0.2f, 10.0f));
    }
    // The frame's own: its times, the look's state and members, the requests' words, the blends, the debug channels.
    w.timed = rng() % 4 != 0;
    const int32_t base = 1000 + int32_t(rng() % 3000);
    if (w.timed) {
        w.lookTime = rng() % 8 ? base : kNever;
        for (uint32_t &s : w.startTick) s = uint32_t(rng() % 4 ? base - int32_t(rng() % 400) : base + int32_t(rng() % 50));
        w.now = base + (rng() % 10 ? 1 + int32_t(rng() % 150) : -int32_t(rng() % 5));
    }
    w.mState = kIdle + 1 + int32_t(rng() % 6);
    uint32_t *const m = w.members;
    auto at = [&](uint32_t off) -> uint32_t & { return m[(off - 0xa4) / 4]; };
    DrawRotation(rng, &at(0xa4));
    const float angles = rng() % 3 ? 0.6f : 2.0f;
    for (uint32_t off = 0xb4; off < 0xc0; off += 4) at(off) = Bits(Between(rng, -angles, angles));
    at(0xc0) = Bits(Between(rng, -1.5f, 1.5f));
    at(0xc4) = rng() % 5 ? Bits(float(rng() % 3000)) : Bits(2147483392.0f);
    at(0xc8) = (rng() & 0xffffff00u) | (rng() % 2);
    at(0xcc) = Bits(Between(rng, 0.0f, 1.0f));
    at(0xd0) = Bits(Between(rng, 0.0f, 10.0f));
    at(0xd4) = Bits(Between(rng, 25.0f, 300.0f));
    DrawRotation(rng, &at(0xd8));
    at(0xe8) = Bits(Between(rng, 0.3f, 1.0f));
    at(0xec) = Bits(Between(rng, 0.3f, 1.0f));
    DrawRotation(rng, &at(0xf0));
    w.boxA = rng() % 2, w.boxB = rng() % 2, w.boxParentA = rng() % 3 != 0, w.boxParentB = rng() % 3 != 0;
    for (auto &f : w.flags) {
        f[0] = DrawByte(rng, 3);
        // The word: the hold word, a run-out one, the ticks this frame is likely to take (so the held state's word runs
        // out exactly), or any.
        f[1] = rng() % 4 == 0   ? kHoldWord
               : rng() % 4 == 0 ? uint32_t(-int32_t(rng() % 100))
               : rng() % 3 == 0 ? uint32_t(w.now - base)
                                : rng() % 2000;
        f[2] = DrawByte(rng, 3);
        f[3] = DrawByte(rng, 3);
    }
    for (unsigned &b : w.blend) b = rng() % 3 == 0;
    for (unsigned j = 0; j < 2; ++j) {
        w.length[j] = Bits(float(rng() % 2 ? rng() % 300 : rng() % 2000));
        w.value[j] = Bits(Between(rng, 0.0f, 1.0f));
    }
    w.channels = rng() % 5 ? 3 : rng() % 5;
    w.nodeBit = rng() % 3 ? rng() % 32 : rng();
    for (auto &p : w.point)
        for (uint32_t &v : p) v = Bits(Between(rng, -reach, reach));
    // At the goal already, at no speed: every transform the identity (no translation), the goal and target rotations
    // the identity, the body unturned (mBodyTurn and mTurnSpeed 0), the target point straight ahead and the request's
    // look speed (LookSpeed) 0. The look and goal directions are then both exactly (0, 0, 1), so the angle left is 0, and the
    // speed 0 makes the step 0 when held (the speed itself): the case angle == step, where the original's `angle <=
    // step` reaches the turn (a `<` would slerp by 0 / 0). Looking, the ticks are 0 / 0 and the clamps keep the NaN
    // (comiss/jbe, minss), so the step is NaN and the turn slerps. Half the time the return speed (ReturnSpeed) is 0 too:
    // returning from the goal (angle left 0) the step is then NaN, and the original's comiss/jb slerps on it. The
    // speeds are the request's own (cChoreoRequestLookAt +0x10c / +0x110, stored as given by their setters 0xa0c430
    // and SetReturnSpeed), not values the look keeps positive. The pet's head looks along +y, so its target point is along +y.
    w.aligned = rng() % 16 == 0;
    w.stillReturn = false;
    if (w.aligned) {
        for (auto &t : w.transforms) {
            for (int i = 0; i < 3; ++i) t[i] = Bits(0.0f);
            t[3] = t[4] = t[5] = Bits(0.0f), t[6] = Bits(1.0f);
        }
        for (uint32_t off : {0xa4u, 0xf0u}) {
            at(off) = at(off + 4) = at(off + 8) = Bits(0.0f);
            at(off + 12) = Bits(1.0f);
        }
        at(0xc0) = at(0xd0) = Bits(0.0f);
        w.stillReturn = rng() % 2 == 0;
        for (unsigned t = 0; t < kTargets; ++t) {
            if (w.stillReturn) w.speeds[t][1] = Bits(0.0f);
            w.point[t][0] = w.point[t][1] = w.point[t][2] = Bits(0.0f);
            w.point[t][pet ? 1 : 2] = Bits(Between(rng, 0.5f, 2.0f));
            w.speeds[t][0] = Bits(0.0f);
        }
    }
    w.pet = pet;
    if (pet) {
        // A repeat call at the last frame's tick (a quarter of the timed frames), the skeleton's tick that one or another.
        w.repeat = w.timed && w.lookTime != kNever && rng() % 4 == 0;
        if (w.repeat) w.now = w.lookTime;
        w.posed = rng() % 2 ? w.now : w.now + (rng() % 2 ? 1 : -1) * int32_t(1 + rng() % 3);
    }
    return w;
}

void SetUpMore()
{
    for (unsigned i = 0; i < kMore; ++i) {
        M(i).Reset(300 + i);
        svcfx::AddRange(&M(i), sizeof(svcfx::Obj), 0x20000000u + (i << 20));
    }
    svcfx::AddRange(gChanOut, sizeof(gChanOut), 0x30000000u);
    svcfx::AddRange(gPoint, sizeof(gPoint), 0x31000000u);
    gNextBox = gNextShape = gNextGeometry = 0;
    for (unsigned j = 0; j < 2; ++j) {
        svcfx::Obj &blend = M(kBlend + j);
        gBlendVbt[j][0] = -4;
        gBlendVbt[j][1] = int32_t(P(&M(kBlendUnk + j)) - P(&blend.id));
        blend.id = P(gBlendVbt[j]);
        blend.table[2] = Code(&BlendBuild);
        blend.table[14] = Code(&BlendLength);
        blend.table[19] = Code(&BlendEvaluate);
    }
    std::memset(gChanOut, 0x3e, sizeof(gChanOut));
    for (unsigned i = 0; i < 3; ++i) {
        M(kChan + i).Set(i ? 5 : 4, "", P(gChanOut[i]));
    }
    for (unsigned k = 0; k < 4; ++k) {
        svcfx::Obj &box = M(kBox + k);
        box.Set(34, "", 0u, &AnswerWord<0>);
        box.Set(29, "dx", 0u, &LogFlag); // (the flag's bool: its low byte, logged by LogFlag)
        box.Set(94, "p");
        box.Set(64, "x", 0u, &LogTranslation); // (the point: its three floats, logged by LogTranslation)
    }
    for (unsigned k = 0; k < 2; ++k) {
        M(kShape + k).Set(41, "pd");
        M(kShape + k).Set(34, "xx", 0u, &LogMaterial); // (two strings, logged as characters by LogMaterial)
    }
}

void BuildWorld(const World &w)
{
    std::memcpy(gAt, w.at, sizeof(gAt));
    std::memcpy(gTransform, w.transforms[6], sizeof(w.transforms[6])); // the node's own (76): a real transform
    gMode = w.mode;
    gSeen = {};
    gSeen.latest = ~0u;
    SetUpMore();
    gPrimary[18] = Code(&RecordReset);
    F(kFace).value[5] = P(&F(kIK));
    F(kFace).Set(16, "", 0u, &RecordChannelCount);
    F(kFace).value[1] = w.channels;
    F(kFace).Set(6, "d", 0u, &ChannelAt);
    F(kIKUnk).Set(0, "dp", 0u, &ListQuery);
    F(kIKUnk).value[0] = w.listFound;
    F(kIK).Set(10, "", P(&M(kSkeleton))); // (the dog's repeat check)
    M(kSkeleton).Set(84, "", 0u, &AnswerWord<0>);
    M(kSkeleton).value[0] = uint32_t(w.posed);
    F(kLook).value[6] = uint32_t(w.count);
    F(kLook).Set(4, "d", 0u, &ListAt);
    F(kLook).Set(1, "d");
    F(kLook).Set(2, "pdddd", 0u, &SetStateFake);
    F(kFramework).Set(3, "ddp", 0u, &MakeClass);
    // The look's members (the frame's own; mNodeA / mNodeB the boxes).
    if (w.timed) Put(gBuf + 0x9c, uint32_t(w.lookTime));
    Put(gBuf + 0xa0, uint32_t(w.mState));
    std::memcpy(gBuf + 0xa4, w.members, sizeof(w.members));
    PutP(gBuf + 0x108, w.boxA ? &M(kBox) : nullptr), PutP(gBuf + 0x10c, w.boxB ? &M(kBox + 1) : nullptr);
    M(kBox).value[0] = w.boxParentA ? P(&F(kParent)) : 0;
    M(kBox + 1).value[0] = w.boxParentB ? P(&F(kParent)) : 0;
    int target = -1;
    if (void *const t = *reinterpret_cast<void **>(gBuf + 0x98)) target = t == &F(kTarget) ? 0 : 1;
    static int32_t requestVbt[kTargets][4];
    for (unsigned t = 0; t < kTargets; ++t) {
        svcfx::Obj &look = F(kTarget + t);
        requestVbt[t][0] = -4;
        requestVbt[t][1] = int32_t(P(&F(kTargetUnk + t)) - P(&look.id));
        requestVbt[t][2] = int32_t(P(&F(kTargetFace + t)) - P(&look.id));
        requestVbt[t][3] = int32_t(P(&F(kIK + 1 + t)) - P(&look.id));
        look.id = P(requestVbt[t]);
        look.Set(14, "", 0u, &AnswerWord<6>);
        look.value[6] = int(t) == target ? uint32_t(w.mState) : w.state[t];
        look.Set(2, "d", 0u, &SetReturnSpeed), look.Set(6, "d", 0u, &SetWord120);
        look.Set(13, "", 0u, &AnswerWord<0>), look.Set(15, "", 0u, &AnswerWord<1>);
        look.Set(16, "", 0u, &Flag124), look.Set(17, "", 0u, &Flag125);
        for (unsigned k = 0; k < 4; ++k) look.value[k] = w.flags[t][k];
        svcfx::Obj &request = F(kTargetFace + t);
        request.Set(2, "d"), request.Set(13, "d");
        request.Set(28, "", P(&F(kNode)));
        request.Set(56, "", 0u, &AnswerWord<0>), request.Set(35, "", 0u, &AnswerWord<3>);
        request.Set(60, "", 0u, &AnswerWord<4>);
        request.Set(11, "d", 0u, &SetFraction), request.Set(15, "d", 0u, &SetFadeTime);
        request.Set(16, "p", 0u, &SetBlend), request.Set(45, "", 0u, &BlendAsked);
        request.value[0] = w.canFade[t], request.value[3] = w.startTick[t], request.value[4] = w.busy[t];
        request.value[5] = 0;
        if (w.blend[t]) StoreBlend(t, P(&M(kBlend)));
        svcfx::Obj &part = F(kIK + 1 + t);
        part.Set(5, "d", 0u, &AnswerWord<5>), part.Set(7, "", 0u, &HasTarget);
        part.Set(6, "d", P(gPoint[t]));
        part.value[5] = w.part[t] == 1 ? P(&F(kParent)) : P(&F(kNode));
        part.value[7] = w.hasTarget[t];
        request.table[44] = Code(&FadeTime);
        gFade[t] = w.fade[t];
        look.table[10] = Code(&LookFloat<10>), look.table[11] = Code(&LookFloat<11>);
        gLookFloat[t][0] = w.speeds[t][0], gLookFloat[t][1] = w.speeds[t][1];
        for (unsigned i = 0; i < 3; ++i) std::memcpy(&gPoint[t][i], &w.point[t][i], 4);
        gPoint[t][3] = AsFloat(0x3d3d3d3du);
    }
    for (unsigned j = 0; j < 2; ++j) gLength[j] = w.length[j], gValue[j] = w.value[j];
    svcfx::AddRange(gTransforms, sizeof(gTransforms), kAnglesTag);
    for (unsigned k = 0; k < 6; ++k) {
        std::memset(gTransforms[k], 0x3d, sizeof(gTransforms[k]));
        std::memcpy(gTransforms[k], w.transforms[k], sizeof(w.transforms[k]));
    }
    static int32_t nodeVbt[2];
    svcfx::Obj &node = F(kNode);
    nodeVbt[0] = -4;
    nodeVbt[1] = int32_t(P(&F(kIKUnk + 1)) - P(&node.id));
    node.id = P(nodeVbt);
    node.Set(73, "", 0u, &Shown), node.Set(81, "", 0u, &AnswerWord<2>), node.Set(75, "", 0u, &AnswerWord<3>);
    node.Set(52, "d", 0u, &AnswerWord<4>), node.Set(32, "", 0u, &Compared), node.Set(76, "", 0u, &NodeTransform);
    node.Set(54, "p", 0u, &TransformOut<5>), node.Set(66, "", 0u, &AnswerWord<5>);
    node.value[1] = w.shown, node.value[2] = w.bound, node.value[0] = w.nodeWord;
    node.value[3] = w.owner ? P(&F(kHandler)) : 0;
    node.value[4] = w.head ? P(&F(kKey)) : 0;
    node.value[5] = w.nodeBit;
    F(kIKUnk + 1).Set(18, "", P(&F(kIKUnk + 2)));
    F(kIKUnk + 2).Set(0, "dp", 0u, &Query<0>);
    F(kIKUnk + 2).value[0] = w.object ? P(&F(kParent)) : 0;
    F(kParent).Set(32, "", 0u, &Compared), F(kParent).Set(54, "p", 0u, &TransformOut<0>);
    F(kParent).Set(45, "p");
    F(kNodeA).Set(53, "p", 0u, &TransformOut<1>);
    F(kSpare).Set(54, "p", 0u, &TransformOut<2>);
    F(kKey).Set(53, "p", 0u, &TransformOut<3>);
    F(kHandler).Set(54, "p", 0u, &TransformOut<4>);
    F(kParent).value[0] = w.parentWord;
    F(kKey).Set(34, "", 0u, &AnswerWord<2>);
    F(kKey).value[2] = w.neck ? P(&F(kChannel)) : 0;
    F(kChannel).Set(0, "dp", 0u, &Query<0>);
    F(kChannel).value[0] = w.neckNode ? P(&F(kNodeA)) : 0;
    F(kNodeA).value[2] = w.base ? P(&F(kNodeB)) : 0;
    F(kNodeB).Set(0, "dp", 0u, &Query<0>);
    F(kNodeB).value[0] = w.baseNode ? P(&F(kSpare)) : 0;
}

// What the test's own fakes and blocks were left with.
void MoreOutcome(Blob &b)
{
    for (unsigned i = 0; i < kMore; ++i) b.push_back(uint32_t(M(i).refs));
    Words(b, gChanOut, sizeof(gChanOut));
    b.push_back(gNextBox), b.push_back(gNextShape), b.push_back(gNextGeometry);
    for (unsigned t = 0; t < kTargets; ++t) {
        b.push_back(gFade[t]), b.push_back(gLookFloat[t][1]);
        for (uint32_t v : F(kTarget + t).value) b.push_back(v);
        b.push_back(F(kTargetFace + t).value[5] ? (F(kTargetFace + t).value[5] == P(&M(kBlend)) ? 1u : 2u) : 0u);
    }
}

// The x87 tag word a side left (0xffff: its stack empty, as a call's return leaves it), then the stack emptied for the
// next run (a side that left values on it would make later loads NaN).
uint32_t X87Tags()
{
    uint32_t env[7];
    __asm {
        fnstenv env
        fldenv env
    }
    __asm emms
    return env[2] & 0xffff;
}

// An angle at one of the limits (the pet's angles are the limits' with x negated, y and z swapped).
bool AtLimit(uint32_t v, bool pet)
{
    const uint32_t x = pet ? 0x80000000u : 0u;
    return v == (0xbf63dec4u ^ x) || v == (0x3f20d97cu ^ x) || v == 0x3f9c61aau || v == 0xbf9c61aau ||
           v == 0x3f32b8c2u || v == 0xbf32b8c2u;
}

// The sim's Advance (pet false: 0xa021b0 behind 0xa021a3) or the dog's (0xa063c0 behind 0xa063b3), the same world.
void TestAdvance(difftest::Context &ctx, bool pet)
{
    using Fn = uint32_t(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {
        ctx.Original<Fn>(pet ? 0xa063b3 : 0xa021a3),
        reinterpret_cast<Fn>(pet ? DogOurs(Code(&cActiveAnimLookAtDogAdapters::Advance), kDogFaceTable, 0)
                                 : Ours(Code(&cActiveAnimLookAtAdapters::Advance), kFaceTable, 0))};
    Scope scope;
    Stands stands;
    shape::StandIn boxMesh{0xaef5b0, &nGZSceneGraph::MakeBoxMesh, &StandBoxMesh};
    static const char *const names[] = {
        "no requests", "no latest request", "no target", "no owner", "no transform node", "no head", "no neck",
        "neck not a transform", "no base", "base not a transform", "the target's parent the same",
        "returned from, goes on", "returned from, leaves", "the head frame reached", "no target yet (the node's rotation)",
        "a target already (its fade time)", "a new target", "a new target, then left",
        // the state cases
        "looking: too close", "held: too close", "looking: a new blend", "looking: the turn reached",
        "looking: turning (slerp)", "held: reached, held at a limit (return2)", "held: the word counted down",
        "held: the word ran out (return)", "return: a new blend", "return: the blend ran out", "return: at rest",
        "return2: a new blend", "return2: the blend ran out", "return2: at rest", "ending: the blend dropped",
        "ending2: the blend dropped",
        // after the loop
        "the fade: held word", "the fade: no blend", "the fade: a blend", "the fade: ended", "the limits held",
        "the body's turn", "the body's turn (flag 124)", "the debug channels", "the boxes detached", "the boxes made",
        "the boxes there already",
        // DrawWorld's aligned draw: the looking or held case run (its blend asked) with angle == step == 0
        "at the goal, no speed (angle == step)",
        // and returning from the goal at no return speed: the NaN step slerps
        "return at the goal, no speed (NaN step)"};
    Paths<std::size(names)> paths{names};
    // The dog's own: its repeat check.
    static const char *const petNames[] = {"a repeat, the skeleton at another tick (nothing done)",
                                           "a repeat, the skeleton at this tick (goes on)"};
    Paths<std::size(petNames)> petPaths{petNames};
    X87Tags();
    // The dog's repeat draws end some seeds early, so it draws more to reach every path as often.
    const uint32_t seeds = pet ? 60000 : 40000;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed + 70000);
        const Scene s = DrawScene(rng);
        const World w = DrawWorld(rng, pet);
        if (w.repeat) petPaths.Hit(w.posed == w.now ? 1 : 0);
        Blob outcome[2];
        Seen seen{};
        static Seen sides[2];
        bool limited = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            BuildWorld(w);
            Blob &b = outcome[side];
            const int how = Ended([&] { fns[side](gBuf + 0x11c, w.now); });
            b.push_back(uint32_t(how));
            b.push_back(X87Tags());
            Outcome(b);
            MoreOutcome(b);
            EndSide(b);
            sides[side] = gSeen;
            if (!side) {
                seen = gSeen;
                uint32_t angles[3];
                std::memcpy(angles, gBuf + 0xb4, 12);
                limited = (gBuf[0xc8] & 0xff) &&
                          (AtLimit(angles[0], pet) || AtLimit(angles[1], pet) || AtLimit(angles[2], pet));
            }
        }
        const bool head = seen.head != 0;
        if (w.count == 0) {
            paths.Hit(0);
        } else if (!seen.node73 && seen.resets) {
            paths.Hit(1);
        } else if (seen.node73 && seen.resets && !head) {
            const unsigned t = seen.latest < kTargets ? seen.latest : 0;
            if (!(w.hasTarget[t] & 0xff) || !(w.shown & 0xff) || !(w.bound & 0xff)) paths.Hit(2);
            else if (!w.owner) paths.Hit(3);
            else if (!w.object) paths.Hit(4);
            else if (!w.head) paths.Hit(5);
            else if (!w.neck) paths.Hit(6);
            else if (!w.neckNode) paths.Hit(7);
            else if (!w.base) paths.Hit(8);
            else if (!w.baseNode) paths.Hit(9);
        } else if (seen.compared) {
            if (!seen.return2) paths.Hit(10);
            else paths.Hit(head ? 11 : 12);
        }
        if (head) paths.Hit(13);
        if (seen.rotation) paths.Hit(14);
        else if (head || seen.looking) paths.Hit(15);
        if (seen.looking) paths.Hit(head ? 16 : 17);
        // The state cases, from the tokens (each with mState at the time).
        bool phase = false;
        for (unsigned i = 0; i < seen.tokens; ++i) {
            const uint32_t kind = seen.token[i] >> 24, state = seen.token[i] >> 16 & 0xff, detail = seen.token[i] & 0xffff;
            const uint32_t before = i ? seen.token[i - 1] >> 24 : 0;
            if (kind == tPhase) phase = true;
            if (phase) {
                if (kind == tSet) paths.Hit(37);
                continue;
            }
            if (w.aligned && kind == tAsk && (state == 1 || state == 2)) paths.Hit(45);
            if (w.stillReturn && (kind == tNew || kind == tLength) && (state == 3 || state == 4)) paths.Hit(46);
            if (kind == tClose && state == 1) paths.Hit(18);
            if (kind == tClose && state == 2) paths.Hit(19);
            if (kind == tNew && state == 1) paths.Hit(20);
            if (kind == tSet && state == 1 && before != tClose) paths.Hit(21);
            if (kind == tAsk && state == 1) {
                unsigned j = i + 1;
                while (j < seen.token[0] * 0 + seen.tokens && (seen.token[j] >> 24 == tNew)) ++j;
                if (j >= seen.tokens || seen.token[j] >> 24 != tSet) paths.Hit(22);
            }
            if (kind == tSet && state == 2 && (detail & 0xff) == 4 && before != tClose) paths.Hit(23);
            if (kind == tWord && state == 2 && detail) paths.Hit(24);
            if (kind == tSet && state == 2 && (detail & 0xff) == 3) paths.Hit(25);
            if (kind == tNew && (state == 3 || state == 4)) paths.Hit(state == 3 ? 26 : 29);
            if (kind == tSet && (state == 3 || state == 4) && before == tLength) paths.Hit(state == 3 ? 27 : 30);
            if (kind == tSet && (state == 3 || state == 4) && before == tAsk) paths.Hit(state == 3 ? 28 : 31);
            if (kind == tNull && (state == 5 || state == 6)) paths.Hit(state == 5 ? 32 : 33);
        }
        if (phase) {
            if (seen.phaseWord == kHoldWord) paths.Hit(34);
            else paths.Hit(seen.phaseBlend ? 36 : 35);
        }
        if (limited && phase) paths.Hit(38);
        if (seen.turn) paths.Hit(39);
        if (seen.flag124) paths.Hit(40);
        if (seen.channels && w.channels == 3 && phase) {
            paths.Hit(41);
            if (seen.detachAsked) paths.Hit(42);
            else if (seen.made) paths.Hit(43);
            else if (seen.translated) paths.Hit(44);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "advance", seed)) {
            for (int side = 0; side < 2; ++side) { // what each side's frame did, for the failure's reader
                char text[1200];
                int n = std::snprintf(text, sizeof(text), "  %s state %x:", side ? "ours" : "orig", unsigned(w.mState));
                for (unsigned i = 0; i < sides[side].tokens && n < 1100; ++i)
                    n += std::snprintf(text + n, sizeof(text) - size_t(n), " %x", sides[side].token[i]);
                ctx.Fail("%s", text);
                n = std::snprintf(text, sizeof(text), "  %s +0x98..:", side ? "ours" : "orig");
                unsigned from = 110;
                while (from < outcome[0].size() && from < outcome[1].size() && outcome[0][from] == outcome[1][from]) ++from;
                from = from > 8 ? from - 8 : 0;
                n += std::snprintf(text + n, sizeof(text) - size_t(n), " ... log from %u:", from);
                for (unsigned i = from; i < from + 16 && i < outcome[side].size(); ++i)
                    n += std::snprintf(text + n, sizeof(text) - size_t(n), " %x", outcome[side][i]);
                for (unsigned i = 40; i < 74 && i < outcome[side].size(); ++i)
                    n += std::snprintf(text + n, sizeof(text) - size_t(n), " %x", outcome[side][i]);
                ctx.Fail("%s", text);
            }
            return;
        }
    }
    paths.Check(ctx, "advance", 30);
    if (pet) petPaths.Check(ctx, "advance (dog)", 30);
}

} // namespace

DIFF_TEST(ActiveAnimLookAt_Advance, 0xa021b0) { TestAdvance(ctx, false); }

// The same test with our side through face slot 0 of our compiler's own table: our compiler's vtordisp thunk against the
// image's thunk 0xa021a3 (not hooked: the body 0xa021b0 is).
DIFF_TEST(ActiveAnimLookAt_AdvanceSlots, 0xa021a3)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    TestAdvance(ctx, false);
}

// cActiveAnimLookAtDog's Advance (src/sg/cActiveAnimLookAtAdvance.cpp, PetAxes; lane 261124h): the same world, the pet's
// target point along +y in the aligned draw, and the dog's repeat draws (a repeat call, the skeleton's tick).
DIFF_TEST(ActiveAnimLookAtDog_Advance, 0xa063c0) { TestAdvance(ctx, true); }

// Through face slot 0 of our compiler's own dog table: its vtordisp thunk against the image's 0xa063b3.
DIFF_TEST(ActiveAnimLookAtDog_AdvanceSlots, 0xa063b3)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    TestAdvance(ctx, true);
}
