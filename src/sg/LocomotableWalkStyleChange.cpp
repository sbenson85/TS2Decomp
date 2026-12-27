// nTSSG::cLocomotable's walk style change (lane 261127r): see sg/LocomotableWalkStyleChange.h.
#include "sg/LocomotableWalkStyleChange.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/LocomotableWalkStyle.h"
#include "sg/SgSystemService.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILocomotable.h"
#include "sg/cLocoSet.h"
#include "sg/cObject.h"
#include "simantics/PrimS.h"
#include "ts/cTSString.h"

#include <cstring>
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/WalkStyleDefinition.h"
#include "ifaces/WalkStyleGroupSource.h"
#include "ifaces/WalkStyleObjectInfo.h"
#include "ifaces/WalkStyleOwner.h"
#include "ifaces/WalkStyleSim.h"
#include "ifaces/WalkStyleStackObject.h"
#include "ifaces/cITSGlobals.h"

namespace nTSSG {
namespace {

using namespace playback;
using nGZSceneDBAnim::ChoreoFace;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cILocoSet;
using nGZSceneDBAnim::cLocoSet;
using Op = WalkStyleChangeOperands;
using Self = cLocomotableMembers;

// The SimAntics error codes thrown (`short`, as the primitive handlers do: simantics/PrimHandlers.h).
constexpr short kNoOwner = 0x17, kNoQueue = 0x41, kNoHandler = 0x5f, kNothingToPop = 0x60, kTooManyEntries = 0x61;

constexpr uint32_t kBaseEntries = 2;  // the walker's own walk and run sets, never popped
constexpr uint32_t kMaxEntries = 20;  // a push may not take the handler past this
constexpr uint32_t kMarked = 0x80000000u;

// The style specs: string table 0x84 (type 0x2026960b, loaded with flag 1), six per style (three per gait).
constexpr uint16_t kStyleTable = 0x84;
constexpr uint32_t kFixedGroup = 0x7fd46cd0;
constexpr int32_t kStylesPerGait = 3, kGaits = 2, kFirstPushedStyle = 2;
constexpr char kNoScalePrefix = 'p';

// A string-table text copied into `spec` (SString::AssignText), the loader destroyed.
void LoadSpec(cRZString &spec, uint16_t entry, uint32_t group)
{
    Unconstructed<cTSString> loaded;
    loaded.mValue.Construct(kStyleTable, entry, group, 1, cTSString::kStringTableType);
    reinterpret_cast<SString *>(&spec)->AssignText(reinterpret_cast<const SString *>(&loaded.mValue.mString));
    loaded.mValue.Destruct();
}

void PopTwice(cIChoreoHandlerLoco *loco, uint32_t &count)
{
    for (int i = 0; i < 2; ++i) {
        loco->RemoveEntryAt(count - 1);
        count = static_cast<uint32_t>(loco->EntryCount());
    }
}

} // namespace

// 0x288120
uint8_t __fastcall cLocomotableWalkStyleChangeBodies::ChangeWalkStyle(Self *self, void *, void *sim,
                                                                      const uint8_t *operands)
{
    void *const owner = self->mAnimatable.Object()->GetOwner();
    if (!owner) throw kNoOwner;
    FaceRef queue;
    if (!self->mAnimatable.Object()->FindExtension(kIidAnimated, &queue.p, nullptr)) throw kNoQueue;
    FaceRef handler;
    if (!static_cast<cIChoreoQueue *>(queue.p)->FindHandler(cIChoreoHandlerLoco::kIid, handler.Out(), 0))
        throw kNoHandler;
    auto *const loco = static_cast<cIChoreoHandlerLoco *>(handler.p);
    uint32_t count = static_cast<uint32_t>(loco->EntryCount());
    uint32_t index = count - 1;

    // (The original passes the operands through the identity helper 0x141120 first.)
    uint16_t mode;
    std::memcpy(&mode, operands + Op::kMode, sizeof mode);
    const bool marked = (operands[Op::kFlags] & Op::kFlagMarked) != 0;

    if (mode == 0) {
        while (count > kBaseEntries) PopTwice(loco, count);
        return 1;
    }
    if (mode == 1) {
        if (count <= kBaseEntries) throw kNothingToPop;
        PopTwice(loco, count);
        return 1;
    }
    if (count + 2 > kMaxEntries) throw kTooManyEntries;

    // The object definition table (the app globals') gives the definition for the stack object's guid; the definition's two
    // group sources answer the string group. The Walk* interfaces' classes are not established.
    ifaces::GscObjectDefTable *const definitions = As<ifaces::cITSGlobals>(TSGlobals())->GetObjectDefTable();
    auto *const definition = static_cast<ifaces::WalkStyleDefinition *>(
        definitions->FindRecord(As<ifaces::WalkStyleSim>(sim)->StackObject()->Guid()));
    // Leftovers of the original: slots 19 (with the owner's catalogue key) and 18 are asked and both answers dropped.
    definitions->FindCatalogEntry(As<ifaces::WalkStyleOwner>(owner)->ObjectInfo()->CatalogueKey()); // answer unused
    definitions->Unidentified18();                                                               // answer unused
    const uint8_t flags = operands[Op::kFlags];
    const int32_t base = (static_cast<int32_t>(mode) - kFirstPushedStyle) * (kStylesPerGait * kGaits);

    cRZString prefix, gender, age;
    self->mAnimatable.Primary()->AnimNameParts(prefix.AsInterface(), gender.AsInterface(),
                                               age.AsInterface());
    cRZString gait;
    for (int32_t k = 0; k < kGaits; ++k) {
        // The raw buffer's first byte: '\0' for an empty prefix.
        if (prefix.mString.data()[0] == kNoScalePrefix) gait.mString.assign(k ? "run" : "walk");
        FaceRef set;
        cIGZCOM *const framework = GZCOM(); // fetched first, then the holder emptied
        framework->GetClassObject(cLocoSet::kClassId, cILocoSet::kIid, set.Out());
        auto *const loco_set = static_cast<cILocoSet *>(set.p);
        ++index;
        loco_set->SetId(marked ? index | kMarked : index);
        loco->PushEntry(static_cast<ChoreoFace *>(set.p));
        loco->SetLocoSet(loco_set);

        for (int32_t j = 0; j < kStylesPerGait; ++j) {
            const uint16_t entry = static_cast<uint16_t>(base + k * kStylesPerGait + j + 1);
            cRZString spec;
            if (flags & Op::kFlagSecondGroup) {
                // Asked twice, as the original does.
                if (definition->SecondGroupSource())
                    LoadSpec(spec, entry, definition->SecondGroupSource()->Group());
            } else if (flags & Op::kFlagFixedGroup) {
                LoadSpec(spec, entry, kFixedGroup);
            } else {
                LoadSpec(spec, entry, definition->GroupSource()->Group());
            }
            if (!spec.mString.size() || !loco->LocoSet()) continue;
            void *const system = GetCachedStateService();
            cILocoSet *const sink = loco->LocoSet(); // asked again
            cLocomotableWalkStyleBodies::ParseWalkStyle(system, sink, spec.ToChar(), prefix.ToChar(),
                                                        gender.ToChar(), age.ToChar(),
                                                        gait.ToChar(), nullptr);
        }
    }
    return 1;
}

} // namespace nTSSG
