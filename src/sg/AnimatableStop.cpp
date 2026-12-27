// nTSSG::cAnimatable's stop slots (lane 261126ac): slot 36 StopTrack and slot 32 StopAnimations. See
// sg/AnimatablePlayback.h.
#include "sg/AnimatablePlayback.h"

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/cTSSGSystem.h"
#include "ts/cTSString.h"

#include <cstring>
#include <string.h>
#include <vector>
#include "ifaces/cTSBehavior.h"

namespace nTSSG {
namespace {

using namespace playback;
using Op = StopAnimationsOperands;

// Interface ids.
constexpr uint32_t kIidModel = 0xfa1c39f7, kIidModelNode = 0x5d4f2bc3;

// The long fade (ticks), image constant 0xdb13f8 (the short one is 0xdb13fc).
constexpr float kLongFade = 70.0f;

// Track kinds never stopped.
constexpr uint32_t kKindHeld = 7, kKindHeld2 = 9;
constexpr uint32_t kGroupMask = 0x1fffffff;

// The thrown shorts.
constexpr int16_t kErrorNoObject = 0x17, kErrorNoModel = 0x41, kErrorNoSecondSimObject = 0x1c,
                  kErrorListIndex = 8, kErrorNoSimObject = 0x4a;

// Name kinds with their own lookups.
constexpr uint8_t kKindSimList = 0x80, kKindSimObject = 0x86;

// The track's kind.
uint32_t Kind(void *track) { return static_cast<uint32_t>(cAnimatable::Track(track)->GetRequestKind()); }
bool Held(uint32_t kind) { return kind == kKindHeld || kind == kKindHeld2; }

// The controller's channel, as the even key channel*2-2 (an odd answer counts as the one below).
int32_t ChannelKey(nGZSceneDBAnim::cIChoreoRequest *controller)
{
    const int32_t v = static_cast<int32_t>(controller->Rank());
    return (v & 1) ? v - 1 : v;
}

// Loads a string-table text into `name` (the loader's temporary is destroyed again); true when it is empty.
bool LoadName(cRZString &name, uint32_t table, uint32_t entry, uint32_t group)
{
    Unconstructed<cTSString> loader;
    cTSString &text = loader.mValue;
    text.Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, 1, cTSString::kStringTableType);
    const std::string &loaded = text.mString.mString;
    if (&name.mString != &loaded) name.mString.assign(loaded.data(), loaded.size());
    text.Destruct();
    return name.mString.empty();
}

// Adds `track` to the list the way the game does: a counted temporary copied in.
void Keep(std::vector<SGVirtualRef> &list, void *track)
{
    SGVirtualRef temporary;
    temporary.mObject = track;
    AddRefThrough(track);
    list.push_back(temporary);
}

} // namespace

// The track name the operand picks (stop kind 0): into `name`, through this's slots and the string tables.
void cAnimatable::ChooseStopName(void *sim, const uint8_t *op, ifaces::GscObjectDefTable *tables,
                                 ifaces::cTSObject *target, void *simObject, void *secondSimObject, cRZString &name,
                                 cRZString &aux)
{
    ifaces::cTSTreeStackElem *const frame = As<ifaces::cTSTreeStackElem>(sim);
    cAnimatableOwnVirtuals *const self = OwnFace();
    uint32_t index = Load16(op + Op::kNameIndex);
    if (op[Op::kFlags] & 4) {
        const uint8_t count = frame->GetArgCount();
        if (static_cast<uint16_t>(index) >= count) Fail(kErrorListIndex);
        index = frame->GetArg(static_cast<int32_t>(index));
    }
    const uint8_t kind = op[Op::kTrackKind];
    if (kind == kKindSimList) {
        if (!simObject) Fail(kErrorNoSimObject);
        self->LookUpSimAnimation(name.AsInterface(), index);
        return;
    }
    if (simObject) {
        uint32_t table = TableWordFor(simObject, kind, aux.AsInterface(), 0u, 0u);
        void *const source = tables->FindRecord(As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner());
        if (LookUpByTableWord(index, name.AsInterface(), aux.AsInterface(), table, source)) return;
        // Again with each of the two flags, then both (that answer is not looked at).
        static constexpr uint32_t kTries[3][2] = {{1, 0}, {0, 1}, {1, 1}};
        for (const auto &t : kTries) {
            table = TableWordFor(simObject, kind, aux.AsInterface(), t[0], t[1]);
            if (LookUpByTableWord(index, name.AsInterface(), aux.AsInterface(), table, source)) return;
        }
        return;
    }
    // From the target's definition (GetObjectInfo) string tables: its own group (GetStringOwner), then the
    // catalogue's.
    const uint32_t entry = index + 1;
    ifaces::TokenObjectInfo *const definition = target->GetObjectInfo();
    ifaces::TokenStringOwner *const group = definition->GetStringOwner();
    bool empty;
    if (kind == kKindSimObject) {
        const uint32_t g = group->GetPrivateGroup();
        empty = LoadName(name, definition->GetAnimTableFor(secondSimObject), entry, g);
        if (empty) empty = LoadName(name, kKindSimObject, entry, definition->GetStringOwner()->GetPrivateGroup());
    } else {
        empty = LoadName(name, kind, entry, group->GetPrivateGroup());
    }
    if (!empty) return;
    ifaces::TokenObjectInfo *const catalogue = tables->FindCatalogEntry(target->GetObjectInfo()->GetCatalogKey());
    if (kind == kKindSimObject) {
        ifaces::TokenObjectInfo *const def = target->GetObjectInfo();
        if (!def->GetSemiGlobalOwner()) return;
        const uint32_t g = def->GetSemiGlobalOwner()->GetPrivateGroup();
        if (LoadName(name, def->GetAnimTableFor(secondSimObject), entry, g))
            LoadName(name, kKindSimObject, entry, def->GetSemiGlobalOwner()->GetPrivateGroup());
    } else {
        LoadName(name, kind, entry, catalogue->GetSemiGlobalOwner()->GetPrivateGroup());
    }
}

void __fastcall cAnimatablePlaybackBodies::StopTrack(void *, void *, void *track, uint32_t tick, float blend)
{
    nGZSceneDBAnim::cIChoreoRequest *const controller = cAnimatable::Controller(track);
    if (cAnimatable::Stopping(controller)) return;
    if (Kind(track) == kKindHeld) return;
    if (Kind(track) == kKindHeld2) return;
    if (0.0f < blend)
        nGZSceneGraph::StartControllerBlend(tick, controller, 2, blend, 0, 0.0f);
    else
        controller->SetState(static_cast<int32_t>(tick), 3, true);
}

uint32_t __fastcall cAnimatablePlaybackBodies::StopAnimations(void *object, void *, void *sim, const uint8_t *op)
{
    cAnimatable *const self = static_cast<cAnimatable *>(object);
    cITSGlobals *const singleton = TSGlobals();
    ifaces::GscObjectDefTable *const tables = singleton->GetObjectDefTable();
    ifaces::GscObjectTable *const objects = singleton->GetObjectTable();

    // The target: the operand's object, resolved through the owner's stack.
    ifaces::cTSTreeSim *const resolver = self->OwnerSim()->GetTreeSim();
    const int16_t id = static_cast<int16_t>(resolver->ReadOperand(
        uint32_t(op[Op::kTargetScope]), uint32_t(Load16(op + Op::kTargetId)), nullptr, nullptr, nullptr, 0u, 0u));
    ifaces::cTSObject *const target = As<ifaces::cTSObject>(objects->FindObject(int32_t(id)));
    if (!target) Fail(kErrorNoObject);
    FaceRef model;
    if (!target->FindModelInterface(kIidModel, kIidModelNode, &model.p)) Fail(kErrorNoModel);
    FaceRef animated;
    if (!As<cIObject>(ThroughVbTable(Bytes(model.p) + 4, 2))->FindExtension(kIidAnimated, &animated.p, nullptr))
        Fail(kErrorNoModel);
    nGZSceneDBAnim::cIChoreoQueue *const queue = As<nGZSceneDBAnim::cIChoreoQueue>(animated.p);
    PlainRef simObject;
    target->QueryInterface(kIidSimObject, &simObject.p);

    const int32_t channel = static_cast<int8_t>(op[Op::kChannel]);
    const int32_t key = channel > 0 ? channel * 2 - 2 : 0;
    const uint8_t stopKind = op[Op::kStopKind];
    float blend = 0.0f;
    if (op[Op::kFlags] & 0x20)
        blend = kLongFade;
    else if (op[Op::kFlags] & 2)
        blend = kShortFade;
    const bool side = (op[Op::kFlags] & 8) ? self->StackShort(3) != 0 : (op[Op::kFlags] & 1) != 0;
    const uint8_t flags = op[Op::kFlags];

    const uint32_t tick = static_cast<uint32_t>(queue->GetManager()->Timer()->GetTicks());
    queue->Update(static_cast<int32_t>(tick), 0, false, false, 2u);

    PlainRef secondSimObject;
    if (flags & 0x10) {
        ifaces::GscObjectTable *const objects2 = TSGlobals()->GetObjectTable();
        const int32_t which = self->StackShort(5);
        PlainRef holder;
        holder.p = objects2->FindObject(which);
        if (holder.p) As<ifaces::cTSObject>(holder.p)->AddRef();
        if (!holder.p) Fail(kErrorNoObject);
        As<ifaces::cTSObject>(holder.p)->QueryInterface(kIidSimObject, secondSimObject.Out());
        if (!secondSimObject.p) Fail(kErrorNoSecondSimObject);
    }

    std::vector<SGVirtualRef> list;
    cIAnimatable *const modelObject = As<cIAnimatable>(model.p);
    if (stopKind != 0) {
        // Every track of the side wanted (or both), then those of the kind.
        const uint32_t count = static_cast<uint32_t>(modelObject->Count());
        for (uint32_t i = 0; i < count; ++i) {
            void *const track = modelObject->RequestAt(static_cast<int32_t>(i));
            const uint32_t kind = Kind(track);
            if (cAnimatable::Stopping(cAnimatable::Controller(track))) continue;
            if (Held(kind)) continue;
            if (!(flags & 0x40) && cAnimatable::Controller(track)->IsMirrored() != side) continue;
            Keep(list, track);
        }
        uint32_t want = 2;
        if (static_cast<uint8_t>(stopKind - 4) <= 3)
            want = stopKind - 1u;
        else if (stopKind >= 9)
            want = stopKind - 2u;
        const size_t n = list.size();
        for (size_t i = 0; i < n; ++i) {
            void *const track = list[i].mObject;
            const uint32_t kind = Kind(track);
            bool accept;
            switch (stopKind) {
            case 1: accept = kind == 4 || kind == 6; break;
            case 2: accept = kind == 3 || kind == 5; break;
            case 3: accept = true; break;
            case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11:
                accept = static_cast<uint32_t>(cAnimatable::Track(track)->GetAnimType()) == want;
                break;
            default: accept = false; break;
            }
            if (!accept) continue;
            nGZSceneDBAnim::cIChoreoRequest *const controller = cAnimatable::Controller(track);
            if (channel > 0 && ChannelKey(controller) != key) continue;
            if (cAnimatable::Stopping(controller)) continue;
            self->StopTrack(cAnimatable::Track(track), tick, blend);
        }
    } else {
        cRZString name, aux;
        self->ChooseStopName(sim, op, tables, target, simObject.p, secondSimObject.p, name, aux);
        self->OwnFace()->ParseAnimSpec(name.ToChar(), name.AsInterface());
        const uint32_t want1 = side;
        const uint32_t want2 = (flags & 0x40) ? side ^ 1u : side;
        const uint32_t count = modelObject->Count();
        for (uint32_t i = 0; i < count; ++i) {
            void *const track = modelObject->RequestAt(static_cast<int32_t>(i));
            const uint32_t kind = Kind(track);
            const uint32_t group = cAnimatable::Track(track)->GetFlags() & kGroupMask;
            if (group != want1 && group != want2) continue;
            if (Held(kind)) continue;
            if (cAnimatable::Stopping(cAnimatable::Controller(track))) continue;
            if (_stricmp(name.ToChar(), cAnimatable::Track(track)->GetAnimName()) != 0) continue;
            Keep(list, track);
        }
        const size_t n = list.size();
        for (size_t i = 0; i < n; ++i) {
            void *const track = list[i].mObject;
            if (channel > 0 && ChannelKey(cAnimatable::Controller(track)) != key) continue;
            self->StopTrack(cAnimatable::Track(track), tick, blend);
        }
    }

    // Without a fade, the stopped tracks go at once: reported, flushed, then removed from the model (last first).
    const size_t n = list.size();
    if (blend <= 0.0f && n != 0) {
        queue->Update(static_cast<int32_t>(tick), 0, true, false, 2u);
        queue->CancelDone();
        for (size_t i = n; i-- > 0;) {
            void *const track = list[i].mObject;
            if (cAnimatable::Controller(track)->StateWasSet() && cAnimatable::Stopping(cAnimatable::Controller(track)))
                modelObject->Remove(cAnimatable::Track(track));
        }
    }
    return 1;
}

} // namespace nTSSG
