// nTSSG::cAnimatable's animation-start primitives (lane 261126ae). See sg/AnimatableStartAnimation.h.
#include "sg/AnimatableStartAnimation.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/PrimS.h"
#include "sg/AnimPathsCommon.h"
#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cEventKey.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cLocoCycle.h"
#include "ts/cTSString.h"
#include "world/WorldTileMath.h"

#include <cstring>
#include "ifaces/cAnimDefSource.h"
#include "ifaces/cIStringPool.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cModeSingleton.h"
#include "ifaces/cTSBehavior.h"

namespace nTSSG {
namespace {

using nGZSceneDBAnim::paths::AddRefThrough;
using nGZSceneDBAnim::paths::Bytes;
using nGZSceneDBAnim::paths::ReleaseThrough;
using nGZSceneDBAnim::paths::ThroughVbTable;
using nGZSceneGraph::cICompositionTreeNode;
// Shared with the other playback slots (sg/AnimatablePlaybackCommon.h): the references, the owner side and its sim
// object (slot 239 of which takes the error report), the stack shorts and the track list.
using playback::FaceRef;
using playback::Fail;
using playback::kIidAnimated;
using playback::kIidSimObject; // an object's sim object (attributes, slot 121's word, its tables)
using playback::Load16;
using playback::PlainRef;
using Op = StartAnimationOperands;

constexpr uint32_t kIidModel = 0xfa1c39f7, kIidModelNode = 0x5d4f2bc3;
constexpr uint32_t kClsTrack = 0x9d0ce69, kIidTrack = 0x9d0ce60;
constexpr uint32_t kClsController = 0x6c9eaf29, kIidController = 0x6c9eaf21;

constexpr uint32_t kKindNamed = 0x20000000; // the track kinds the two primitives name their animations with
constexpr uint32_t kKindKeyed = 0x60000000;
constexpr uint16_t kFallbackTable = 0x86;   // the string table tried when the definition's own has no text
constexpr int32_t kNoTick = 0x7fffff00;
constexpr int32_t kTickWindow = 0x8c;       // a start tick further from now than this is ignored
constexpr int32_t kNoPriority = INT32_MIN;

// The attribute the table texts can depend on, and the range its texts exist for (slot 29's retry).
constexpr uint32_t kAttrGate = 0xba, kAttrRanged = 0x3a;
constexpr int16_t kRangedLow = 0x13, kRangedHigh = 0x32;

using playback::FaceRef;
using playback::TripleOf;
using playback::FrameTriple;
using ifaces::TokenObjectInfo;
using nGZSceneDBAnim::cIAnimTimer;

uint8_t *Inner(void *face) { return ThroughVbTable(Bytes(face) + 4, 2); }
// A model's scene node (its virtual-base word 2).
cICompositionTreeNode *NodeOf(void *face) { return As<cICompositionTreeNode>(Inner(face)); }
ifaces::cTSTreeStackElem *Frame(void *sim) { return As<ifaces::cTSTreeStackElem>(sim); }
ifaces::cITSPerson *Person(void *person) { return As<ifaces::cITSPerson>(person); }

// The tree owner's slot 38 word (the sim's guid; raw: the tree owner has no slot 38 declared).
uint32_t OwnerGuid(void *sim) { return As<ifaces::cTSBehavior>(Frame(sim)->GetOwner())->GetOwner(); }

// The sim's own definition: the definition table asked for the sim's guid.
TokenObjectInfo *SimDefinition(ifaces::GscObjectDefTable *definitions, void *sim)
{
    return As<TokenObjectInfo>(definitions->FindRecord(OwnerGuid(sim)));
}

bool Empty(const SGLocalString &s) { return s.value.mString.empty(); }

// A string-table text into `name`: a cTSString loaded for the key, its text taken over, the loader destroyed as the
// cRZString it is.
void LoadText(SGLocalString &name, uint32_t table, uint32_t entry, uint32_t group)
{
    alignas(4) uint8_t bytes[sizeof(cTSString)];
    cTSString *const loader = reinterpret_cast<cTSString *>(bytes);
    loader->Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, 1,
                      cTSString::kStringTableType);
    reinterpret_cast<SString *>(&name.value)->AssignText(reinterpret_cast<const SString *>(&loader->mString));
    loader->Destruct();
}

// A text from the definition's table (its slot 15 for `tableObject`) in the group `groupSource` names.
void LoadDefinitionText(SGLocalString &name, TokenObjectInfo *definition, ifaces::TokenStringOwner *groupSource,
                        void *tableObject, uint32_t entry)
{
    const uint32_t group = groupSource->GetPrivateGroup();
    const uint32_t table = definition->GetAnimTableFor(tableObject);
    LoadText(name, table, entry, group);
}

// The fallback table's text in the group `groupSource` names.
void LoadFallbackText(SGLocalString &name, ifaces::TokenStringOwner *groupSource, uint32_t entry)
{
    LoadText(name, kFallbackTable, entry, groupSource->GetPrivateGroup());
}

// Slot 29's name: the definition's tables (the target's, or the sim's own), with a retry with the ranged attribute at
// its top value when the gate attribute is set, the definition's semi-global group, then the fallback table.
void LoadNamedText(SGLocalString &name, TokenObjectInfo *def, void *tableObject, uint32_t entry)
{
    LoadDefinitionText(name, def, def->GetStringOwner(), tableObject, entry);
    uint32_t gate = 0xffffffff, ranged = 0xffffffff;
    if (tableObject) {
        gate = Person(tableObject)->GetPersonData(kAttrGate, 1u);
        ranged = Person(tableObject)->GetPersonData(kAttrRanged, 1u);
    }
    if (!Empty(name)) return;
    const int16_t r = static_cast<int16_t>(ranged);
    const bool outside = r > kRangedHigh || r < kRangedLow;
    if (tableObject && static_cast<int16_t>(gate) != 0 && outside) {
        Person(tableObject)->SetPersonData(kAttrRanged, static_cast<uint32_t>(kRangedHigh), 1u);
        LoadDefinitionText(name, def, def->GetStringOwner(), tableObject, entry);
        Person(tableObject)->SetPersonData(kAttrRanged, ranged, 1u);
        if (!Empty(name)) return;
    }
    if (def->GetSemiGlobalOwner()) LoadDefinitionText(name, def, def->GetSemiGlobalOwner(), tableObject, entry);
    if (!Empty(name)) return;
    if (def->GetSemiGlobalOwner() && tableObject && static_cast<int16_t>(gate) != 0 && outside) {
        Person(tableObject)->SetPersonData(kAttrRanged, static_cast<uint32_t>(kRangedHigh), 1u);
        LoadDefinitionText(name, def, def->GetSemiGlobalOwner(), tableObject, entry);
        Person(tableObject)->SetPersonData(kAttrRanged, ranged, 1u);
    }
    if (!Empty(name)) return;
    LoadFallbackText(name, def->GetStringOwner(), entry);
    if (Empty(name) && def->GetSemiGlobalOwner()) LoadFallbackText(name, def->GetSemiGlobalOwner(), entry);
}

// Slot 31's name for a target without a sim object: the definition's tables, the fallback table, then both again in the
// definition's semi-global group.
void LoadKeyedTextFromTables(SGLocalString &name, TokenObjectInfo *def, void *tableObject, uint32_t entry)
{
    LoadDefinitionText(name, def, def->GetStringOwner(), tableObject, entry);
    if (!Empty(name)) return;
    LoadFallbackText(name, def->GetStringOwner(), entry);
    if (!Empty(name) || !def->GetSemiGlobalOwner()) return;
    LoadDefinitionText(name, def, def->GetSemiGlobalOwner(), tableObject, entry);
    if (Empty(name)) LoadFallbackText(name, def->GetSemiGlobalOwner(), entry);
}

// The debug dump made when a name is already playing (when the singleton's trace switch is on): the node's tag, cleaned,
// as the record and system-track reports' filter, then the face's channels.
void DumpPlaying(void *node, void *animated)
{
    if (!TSGlobals()->TestingCheatsEnabled()) return;
    const char *const tag = nGZSceneGraph::GetNodeTag(node ? NodeOf(node) : nullptr);
    if (tag) {
        SGLocalString clean;
        CleanTrackObjectName(tag, reinterpret_cast<cIGZString *>(&clean.value));
        DumpTrackRecords(clean.Text(), false);
        DumpSystemTracks(clean.Text());
    }
    nGZSceneGraph::DumpAnimationChannels(animated);
}

} // namespace

// The owner's tree sim's result word (its slot 26), read as the signed tick it holds.
int32_t cAnimatable::CurrentStartTick() { return static_cast<int16_t>(OwnerSim()->GetTreeSim()->GetResult()); }

// The object the sim's stack word 5 names, as its sim object (into `out`): throws 0x17 without the object, 0x1c
// without its sim object.
void cAnimatable::TableObjectFromStack(ifaces::GscObjectTable *objects, cIGZUnknown *&out)
{
    PlainRef other;
    other.p = objects->FindObject(static_cast<int32_t>(static_cast<int16_t>(StackShort(5))));
    if (other.p) As<cIGZUnknown>(other.p)->AddRef();
    if (!other.p) Fail(0x17);
    if (out) {
        out->Release();
        out = nullptr;
    }
    void *queried = nullptr;
    As<ifaces::cTSObject>(other.p)->QueryInterface(kIidSimObject, &queried);
    out = static_cast<cIGZUnknown *>(queried);
    if (!out) Fail(0x1c);
}

// The tick the animation starts from: now, or the stored tick when it is set and within the window of the clock's.
int32_t cAnimatable::ResolveStartTick(nGZSceneDBAnim::cIAnimTimer *clock, int32_t ticks, int32_t stored)
{
    if (stored == kNoTick) return ticks;
    ticks = stored - clock->GetTicks();
    if (ticks < -kTickWindow || ticks > kTickWindow) ticks = CurrentStartTick();
    return ticks;
}

template <bool Keyed> uint32_t cAnimatable::RunStartAnimation(void *sim, const uint8_t *op)
{
    const uint8_t flags = op[Op::kFlags];
    const uint8_t extra = Keyed ? op[Op::kFlags31] : op[Op::kFlags29];
    cITSGlobals *const singleton = TSGlobals();
    ifaces::GscObjectTable *const objects = singleton->GetObjectTable();
    const int32_t id = static_cast<int16_t>(OwnerSim()->GetTreeSim()->ReadOperand(
        static_cast<uint32_t>(op[Op::kTargetSlot]), static_cast<uint32_t>(Load16(op + Op::kTargetSlot + 1)), nullptr,
        nullptr, nullptr, 0u, 0u));
    ifaces::cTSObject *const target = As<ifaces::cTSObject>(objects->FindObject(id));
    if (!target) Fail(0x17);
    FaceRef node; // the target's model (cIAnimatable)
    if (!target->FindModelInterface(kIidModel, kIidModelNode, &node.p)) Fail(0x41);
    FaceRef animated;
    if (!NodeOf(node.p)->FindExtension(kIidAnimated, &animated.p, nullptr)) Fail(0x41);
    PlainRef targetSim; // slot 31: the target's own sim object
    if constexpr (Keyed) target->QueryInterface(kIidSimObject, &targetSim.p);
    cIAnimatable *const model = As<cIAnimatable>(node.p);

    uint32_t index = Load16(op + Op::kIndex);
    if (flags & 4) {
        if (Frame(sim)->GetArgCount() <= static_cast<uint16_t>(index)) Fail(8);
        index = Frame(sim)->GetArg(static_cast<int32_t>(index & 0xffff));
    }
    // The definitions are fetched before the table object in slot 29 and after it in slot 31.
    ifaces::GscObjectDefTable *definitions = Keyed ? nullptr : singleton->GetObjectDefTable();
    PlainRef tableObject; // the sim object of the object stack word 5 names
    if (extra & (Keyed ? 4 : 2)) {
        cIGZUnknown *tbl = nullptr;
        TableObjectFromStack(objects, tbl);
        tableObject.p = tbl;
    }
    if constexpr (Keyed) definitions = singleton->GetObjectDefTable();

    SGLocalString name;
    SGLocalString tableName; // slot 31: the animation table's name the lookups fill
    const uint32_t entry = index + 1;
    if constexpr (!Keyed) {
        TokenObjectInfo *def = target->GetObjectInfo();
        if (extra & 0x20) def = SimDefinition(definitions, sim);
        LoadNamedText(name, def, tableObject.p, entry);
    } else {
        const uint32_t key = op[Op::kTableKey];
        if (key == 0x80) {
            if (!targetSim.p) Fail(0x4a);
            OwnFace()->LookUpSimAnimation(name.value.AsInterface(), index);
        } else if (targetSim.p) {
            void *def = SimDefinition(definitions, sim);
            auto *const targetPerson = Person(targetSim.p);
            if ((extra & 0x80) && targetPerson->GetAnimDefSource())
                def = As<ifaces::cAnimDefSource>(targetPerson->GetAnimDefSource())->GetSelector();
            uint32_t found = TableWordFor(targetSim.p, key, tableName.value.AsInterface(), 0u, 0u);
            if (!LookUpByTableWord(index, name.value.AsInterface(), tableName.value.AsInterface(), found, def)) {
                found = TableWordFor(targetSim.p, key, tableName.value.AsInterface(), 1u, 0u);
                if (!LookUpByTableWord(index, name.value.AsInterface(), tableName.value.AsInterface(), found, def))
                    OwnFace()->LookUpPersonAnimation(key, tableName.value.AsInterface(), targetPerson, index,
                                                     name.value.AsInterface(), As<ifaces::cITSObjectSelector>(def));
            }
        } else {
            TokenObjectInfo *def = target->GetObjectInfo();
            if (extra & 0x40) def = SimDefinition(definitions, sim);
            LoadKeyedTextFromTables(name, def, tableObject.p, entry);
        }
    }

    int32_t checked = OwnFace()->ParseAnimSpec(name.Text(), name.value.AsInterface());
    if (!checked) Fail(0x73);
    if (Empty(name)) Fail(0x43);

    const uint32_t channel = (extra & 1) ? uint32_t(StackShort(3) != 0) : uint32_t(flags & 1);
    const uint32_t kind = (Keyed ? kKindKeyed : kKindNamed) + channel;
    // A name the node already plays: the playing track, then the next one by that name; either refuses the start.
    FaceRef track;
    track.p = model->FindByName(name.Text(), kind, 0, 1, 0u);
    if (track.p) AddRefThrough(track.p);
    if (track.p) {
        const int32_t at = model->IndexOf(Track(track.p));
        track.Reset(model->FindByName(name.Text(), kind, 0, 1, static_cast<uint32_t>(at + 1)));
        if (track.p) {
            DumpPlaying(node.p, animated.p);
            Fail(0x4e);
        }
    }

    void *const service = As<ifaces::cITSSGSystem>(GetCachedStateService())->GetAnimTimer();
    cIAnimTimer *const clock = service ? As<cIAnimTimer>(Inner(service)) : nullptr;
    uint32_t layer = 0;
    float weight = 1.0f;
    if constexpr (Keyed) {
        int32_t l = static_cast<int8_t>(op[Op::kLayer]);
        if (l < 0)
            l = 0;
        else if (l > 4)
            l = 4;
        if (l != 4) layer = static_cast<uint32_t>(l * 2 + 1);
        weight = static_cast<float>(static_cast<int8_t>(op[Op::kWeight])) / 100.0f;
        if (weight < 0.0f || weight > 1.0f) weight = 1.0f;
    } else {
        layer = 2;
    }
    int32_t repeats = 1;
    if (flags & 0x20) {
        repeats = static_cast<int16_t>(StackShort(1));
        if (repeats == 0 || repeats < -1) Fail(0x70);
    }
    const int32_t blendCount = (flags & 2) ? static_cast<int16_t>(StackShort(2)) : static_cast<int8_t>(op[Op::kBlend]);
    const float blend = static_cast<float>(blendCount) * 0.03125f;
    float facing = 0.0f;
    int16_t simWord = 0; // slot 31: the sim object's slot 121 word (the animation may rewrite it)
    if constexpr (Keyed) {
        if (extra & 2) facing = worldmath::FacingAngle(StackShort(4));
        if (extra & 8) simWord = static_cast<int16_t>(StackShort(6));
    }
    int32_t priority = kNoPriority;
    if (flags & 0x10) priority = static_cast<int16_t>(StackShort(0));
    uint32_t result54 = 0;
    const uint32_t trackWord = Load16(op + Op::kTrackWord);
    const uint32_t notBit7 = (flags & 0x80) ? 0u : 1u;
    const uint32_t notBit6 = (flags & 0x40) ? 0u : 1u;
    const uint32_t mode = notBit6 * 2 + 3;
    int32_t ticks = CurrentStartTick();
    if (extra & (Keyed ? 0x10 : 4)) ticks = ResolveStartTick(clock, ticks, mLastEndTick);
    if (extra & (Keyed ? 0x20 : 8)) ticks = ResolveStartTick(clock, ticks, mLastSyncTick);

    PlainRef ownerSimObject; // slot 29: the owner's sim object, given the target's id
    if constexpr (!Keyed) {
        if (OwnerSim()->QueryInterface(kIidSimObject, ownerSimObject.Out()))
            Person(ownerSimObject.p)->SetUnidentified5B6(static_cast<uint32_t>(target->GetObjectId()));
    } else {
        if (targetSim.p && simWord != 0) Person(targetSim.p)->SetUnidentified5B6(static_cast<uint16_t>(simWord));
    }

    SGLocalString trackType;
    nGZSceneDBAnim::ChoreoFace *const tree = model->MakeRequest(
        Keyed ? 3u : 1u, static_cast<nGZSceneDBAnim::cIChoreoQueue *>(animated.p), As<ifaces::cTSTreeStackElem>(sim),
        target, Keyed ? &simWord : nullptr, name.Text(), nullptr, 0u, ticks, static_cast<int32_t>(mode),
        static_cast<int32_t>(layer), weight, channel, static_cast<uint32_t>(repeats), blend, &checked, facing,
        static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(trackWord))), static_cast<uint32_t>(priority),
        notBit7, notBit6, 0u, reinterpret_cast<int32_t *>(&result54), trackType.value.AsInterface(), 1u, 1u);
    uint8_t *const face = tree ? Inner(tree) : nullptr;
    if (!face) {
        OwnerSim()->ReportAnimError("missing animation tree", 0u);
        return 1;
    }
    nGZSceneDBAnim::cIChoreoRequest *const request = As<nGZSceneDBAnim::cIChoreoRequest>(face);

    uint8_t tickAfter = 0, useController = 0;
    PlainRef controller; // slot 29: a director controller for the owner
    if constexpr (!Keyed) {
        if (!target->GetLinkedObject()) {
            tickAfter = (extra >> 4) & 1;
            useController = (extra >> 6) & 1;
        }
        if (useController) {
            GZCOM()->GetClassObject(kClsController, kIidController, controller.Out());
            cIAnimEventCB *const callback = As<cIAnimEventCB>(controller.p);
            callback->SetEventId(static_cast<int16_t>(OwnerSim()->GetObjectId()));
            callback->SetFlags(1u);
        }
    }
    GZCOM()->GetClassObject(kClsTrack, kIidTrack, track.Out());
    cIAnimRequest *const t = cAnimatable::Track(track.p);
    t->SetFlags(kind);
    t->SetAnimName(name.Text());
    t->SetTag(trackType.Text());
    t->SetRequestKind(static_cast<int32_t>(result54));
    t->SetAnimType(checked);
    t->SetChoreoRequest(request);
    t->SetStackObjectId(static_cast<int16_t>(Frame(sim)->GetStackObjectId()));
    t->SetBehaviorGuid(static_cast<int32_t>(OwnerGuid(sim)));
    t->SetEventTree(static_cast<int16_t>(trackWord));
    if constexpr (!Keyed) t->SetEventCallback(static_cast<cIAnimEventCB *>(controller.p));
    t->SetInterruptible(((flags >> 3) & 1) != 0);
    const bool fullSpeed = Keyed ? !(op[Op::kSpeedFlags] & 1) : !(extra & 0x80);
    t->SetSpeedFactor(fullSpeed ? 1.0f : 0.0f);
    t->SetBlendIn(notBit7 != 0);
    t->SetBlendOut(notBit6 != 0);
    {
        const FrameTriple triple = TripleOf(sim);
        t->SetTreeFrame(triple.nodeIndex, triple.treeId, triple.callerFrame);
    }
    if (notBit6) {
        const float position = request->Progress();
        nGZSceneDBAnim::cIAnimResource *const animation = t->GetAnimation();
        if (nGZSceneDBAnim::cIEventKey *const event = model->FindActionEvent(animation, position, blend, 0))
            t->SetSyncTime(event->GetTime());
    }
    if constexpr (Keyed) t->SetTargetId(static_cast<int32_t>(simWord));
    if (ifaces::cTSObject *const lot = target->GetLinkedObject()) {
        const int32_t lotId = static_cast<int16_t>(lot->GetObjectId());
        if (lotId && NodeOf(node.p)->GetParent()) {
            cICompositionTreeNode *const parent = NodeOf(node.p)->GetParent();
            if (const uint32_t entryFor = As<ifaces::cIStringPool>(GetCachedObjectB())->GetCrc(parent->GetTagHandle()))
                t->SetAnchor(lotId, entryFor);
        }
    }
    model->PushBack(t);
    if constexpr (!Keyed) {
        if (tickAfter) target->MarkPlacementDirty();
    }
    uint32_t added[2];
    Tracks()->AnimationKeyFor(added, t);
    if (added[0]) Tracks()->PreloadAnimation(added);
    void *const mode2 = GetCachedSingletonB();
    bool restart = false;
    if (mode2) {
        const int32_t m = As<ifaces::cModeSingleton>(mode2)->GetMode();
        restart = m == 4 || m == 3 || m == 0xb;
    }
    nGZSceneDBAnim::cIChoreoQueue *const queue = static_cast<nGZSceneDBAnim::cIChoreoQueue *>(animated.p);
    if (restart || !clock->IsRunning()) {
        queue->Update(clock->GetTicks(), 0, true, false, 2u);
        queue->CancelDone();
    }
    return 1;
}

uint32_t __fastcall cAnimatableStartAnimationBodies::StartNamedAnimation(void *object, void *, void *sim,
                                                                        const uint8_t *operands)
{
    return static_cast<cAnimatable *>(object)->RunStartAnimation<false>(sim, operands);
}

uint32_t __fastcall cAnimatableStartAnimationBodies::StartKeyedAnimation(void *object, void *, void *sim,
                                                                        const uint8_t *operands)
{
    return static_cast<cAnimatable *>(object)->RunStartAnimation<true>(sim, operands);
}

} // namespace nTSSG
