// nTSSG::cTSSGSystem: setting up the cinematic (slot 27, lane JD). See src/sg/cTSSGSystem.h.
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrPersistService.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/cCinematicScene.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemRefs.h"

#include <cstring>

namespace {

using nGZSceneDBAnim::cICinematicScene;

// Game text: the cinematic resource suffix (five characters), the part-name format, mViewService's animated entry and the
// cinematic name that also sets the hiding flags.
constexpr char kCinematicSuffix[] = "_cine";
constexpr uint32_t kSuffixLength = 5;
constexpr char kPartFormat[] = "%s-%1d";
constexpr char kAnimatedEntry[] = "Animated";
constexpr char kHidingName[] = "movein_cine";
// The app's feature query that must answer, the key preset, the service and the resource type of the cinematic.
constexpr uint32_t kFeature = 0x2d;
constexpr uint32_t kCinematicKey = 0x4d51f042;
constexpr uint32_t kServiceClass = 0x056b906e;
constexpr uint32_t kServiceIid = 0x9af5e924;
constexpr uint32_t kCinematicType = 0x2d51f03a;
// Interfaces: an object's owner, the actor interface (class and iid), the lot's selected-object query, mViewService's entry.
constexpr uint32_t kOwnerIid = 0x5a6216f6;
constexpr uint32_t kActorClass = 0xfa1c39f7;
constexpr uint32_t kActorIid = 0xfa1c39ed;
constexpr uint32_t kSelectedQuery = 0xcd87f642;
constexpr uint32_t kAnimatedIid = 0xad374e09;
// The error codes written to *error.
enum : int32_t {
    kNoCinematic = 0x87,
    kNoPart = 0x88,
    kNoActorId = 0x89,
    kNoObject = 0x8a,
    kNoActor = 0x8b,
    kBadSelection = 0x8c,
    kNoSelected = 0x8d,
    kIdAndRestore = 0x8e,
    kActorRejected = 0x8f,
    kNotHeld = 0x97,
};
} // namespace

namespace nTSSG {

SGVirtualRef::SGVirtualRef(const SGVirtualRef &other) : mObject(other.mObject)
{
    if (mObject) CountedBase(mObject, 4)->AddRef();
}

uint8_t cTSSGSystem::SetUpCinematic(const char *name, const std::vector<int16_t> *ids, uint8_t mirrored,
                                    uint8_t playNow, uint8_t objectHiding, uint8_t cinematicHiding, int32_t *error)
{
    *error = -1;
    cITSGlobals *app = TSGlobals();
    if (!app || !app->GetSimulator()) return 0;
    if (!As<ifaces::cTSSimulator>(app->GetSimulator())->GetGlobal(kFeature)) return 0;
    if (mCinematic) return 0;
    mCinematicHeld = 0;

    // Every error from here on ends the half-built cinematic (slot 29, abort).
    auto fail = [&](int32_t code) -> uint8_t {
        EndCinematic(1);
        *error = code;
        return 0;
    };

    SGLocalString text(name);
    rzini::TrimBoth(text.value);
    if (!text.value.mString.empty()) {
        if (!rzstring::EndsWith(text.value, kCinematicSuffix, kSuffixLength, true))
            text.value.mString.append(kCinematicSuffix);
        StringKeyParser::Result key{};
        StringKeyParser::ParseKey(&key, text.value.ToChar(), kCinematicKey, nullptr);
        void *resources = nullptr;
        if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(kServiceClass, kServiceIid, &resources);
        if (void *old = mCinematic) {
            mCinematic = nullptr;
            ReleaseVirtual(old, 4);
        }
        // The original asks without testing the service's answer.
        As<ifaces::NbrPersistService>(resources)->GetResource(&key, kCinematicType, &mCinematic, 0u, 0u);
        if (resources) As<cIGZUnknown>(resources)->Release();
    }
    if (!mCinematic) {
        *error = kNoCinematic;
        return 0;
    }

    // The parts: the cinematic's name, numbered from 1 when there are several, each an animation.
    const uint32_t parts = As<cICinematicScene>(mCinematic)->GetUnidentified2c();
    for (uint32_t i = 1; i <= parts; ++i) {
        SGLocalString part(As<cICinematicScene>(mCinematic)->GetSceneName());
        if (parts > 1) part.value.Sprintf(kPartFormat, As<cICinematicScene>(mCinematic)->GetSceneName(), i);
        SGVirtualRef animation;
        if (!FindAnimation(part.Text(), &animation.mObject, 0u)) return fail(kNoPart);
        mCinematicRefs.push_back(animation);
    }

    // The actors: an object of the lot each, by the caller's id or the selected one, or an empty entry.
    auto *lot = app->GetObjectTable();
    const uint32_t actors = As<cICinematicScene>(mCinematic)->Count();
    const int16_t *next = ids->data();
    const int16_t *const last = next + ids->size();
    for (uint32_t i = 0; i < actors; ++i) {
        const uint8_t restore = As<cICinematicScene>(mCinematic)->IsAutoCreate(i);
        const uint8_t required = As<cICinematicScene>(mCinematic)->IsRequired(i);
        int16_t id = next != last ? *next++ : 0;
        if (id > 0) {
            if (restore) return fail(kIdAndRestore);
        } else if (restore) {
            auto *objectDefTable = app->GetObjectDefTable();
            if (void *selected = objectDefTable->FindRecord(kSelectedQuery))
                id = lot->CreateObject(selected, 0u, 0u, 0u);
        } else {
            if (required) return fail(kNoActorId);
            mCinematicActors.push_back(cTSSGCinematicActor{});
            continue;
        }

        auto *object = As<ifaces::cTSObject>(lot->FindObject(id));
        if (!object) {
            if (required || restore) return fail(kNoObject);
            mCinematicActors.push_back(cTSSGCinematicActor{});
            continue;
        }
        if (object->ForwardsPrimitives()) {
            void *owner = nullptr;
            object->QueryInterface(kOwnerIid, &owner);
            object = As<ifaces::ObjectTracker>(owner)->GetHost()->GetMainObject();
            if (owner) As<ifaces::ObjectTracker>(owner)->Release();
        }
        SGVirtualRef actor;
        if (!object->FindModelInterface(kActorClass, kActorIid, &actor.mObject)) {
            if (required) return fail(kNoActor);
            cTSSGCinematicActor entry{};
            entry.mRestore = restore;
            mCinematicActors.push_back(entry);
            continue;
        }
        const char *requirement = As<cICinematicScene>(mCinematic)->GetAutoAnimList(i);
        if (*requirement && !nGZSceneGraph::AnimatedFaceOf(As<cIObject>(actor.mObject))) return fail(kActorRejected);
        const uint32_t value = As<cICinematicScene>(mCinematic)->GetRenderGroups(i);
        {
            const cTSSGCinematicActor entry{actor, value, restore};
            mCinematicActors.push_back(entry);
        }
        const uint32_t pieces = object->GetSlotCount();
        for (uint32_t j = 0; j < pieces; ++j) {
            auto *piece = object->GetSlotObject(j);
            if (!piece) continue;
            SGVirtualRef extra;
            if (piece->FindModelInterface(kActorClass, kActorIid, &extra.mObject)) {
                const cTSSGCinematicActor entry{extra, value, 0};
                mCinematicExtras.push_back(entry);
            }
        }
    }

    // The selected actor holds the camera.
    const uint32_t selected = As<cICinematicScene>(mCinematic)->GetCameraActor();
    if (selected >= mCinematicActors.size()) return fail(kBadSelection);
    void *chosen = mCinematicActors[selected].mObject.mObject;
    if (chosen != mCinematicSelection) {
        if (chosen) CountedBase(chosen, 4)->AddRef();
        void *old = mCinematicSelection;
        mCinematicSelection = chosen;
        if (old) ReleaseVirtual(old, 4);
    }
    if (!mCinematicSelection) return fail(kNoSelected);

    // Held when the animated entry answers and the camera passes the check.
    if (mViewService.mObject) {
        auto *controllers = As<cITSCameraControllerManager>(mViewService.mObject);
        const int32_t index = controllers->FindController(kAnimatedEntry);
        if (index != -1) {
            auto *entry = controllers->GetController(index);
            void *animated = nullptr;
            if (entry->QueryInterface(kAnimatedIid, &animated) &&
                As<cISceneManager>(mSceneManager.mObject)->GetViewer() &&
                nGZSceneGraph::AnimatedFaceOf(As<cISceneManager>(mSceneManager.mObject)->GetViewer())) {
                mCinematicMirrored = mirrored;
                mObjectHiding = objectHiding;
                mCinematicHiding = cinematicHiding;
                mCinematicHeld = 1;
                mObjectHiding |= _stricmp(As<cICinematicScene>(mCinematic)->GetName(), kHidingName) == 0;
                mCinematicHiding |= _stricmp(As<cICinematicScene>(mCinematic)->GetName(), kHidingName) == 0;
                for (cTSSGCinematicActor &it : mCinematicActors)
                    if (it.mObject.mObject) As<cIObject>(it.mObject.mObject)->ResetState(true);
            }
            if (animated) ReleaseVirtual(animated, 0);
        }
    }

    if (mCinematicHeld && playNow) return PlayCinematic(0, error);
    if (!mCinematicHeld) EndCinematic(1);
    if (!mCinematicHeld && *error == -1) *error = kNotHeld;
    return mCinematicHeld;
}

} // namespace nTSSG
