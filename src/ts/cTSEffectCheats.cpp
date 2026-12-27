#include "ts/cTSEffectCheats.h"

#include "gz/CommandParser.h"
#include "gz/PadSlots.h"
#include "gz/cArguments.h"
#include "gz/cFileParser.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/EditorLaunch.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsParser.h"
#include "ts/cTSEffectsResource.h"
#include "ts/cTSOverlayManager.h"
#include "ts/cTSVisualEffect.h"

#include <new>
#include <string>
#include <utility>

// The effects cheats (lane YB). The option parser is ts/CheatOptionSpec.h, the editor helpers the `-edit` option calls are
// ts/EditorLaunch.h. Calls follow the originals' order,
// including their re-reads of the effect slot before each call.

using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;

namespace {

// A named value of an option type (`:managerState`, `:overlayType`): the parser keeps the table, so it is static.
struct EnumValue {
    const char *name;
    int32_t value;
};
const EnumValue kManagerStates[] = {{"active", 0}, {"inactive", 1}, {"pause", 2}, {"hidden", 3}, {nullptr, 0}};
const EnumValue kOverlayTypes[] = {{"terrain", 0}, {"water", 1}, {nullptr, 0}};

// The visual effect's slots past cITSVisualEffect's that the effect cheat calls (cTSVisualEffect's 11-14).
class cITSVisualEffectControls : public cITSVisualEffect {
public:
    virtual void SetParameters(uint32_t a, uint32_t b) = 0;                         // 11
    virtual bool EventAlias(uint32_t kind, const float *values, uint32_t count) = 0; // 12 (count of vec3s)
    virtual bool Event(uint32_t kind, const float *values, uint32_t count) = 0;      // 13
    virtual bool SetResource(uint32_t kind, cIGZUnknown *resource) = 0;             // 14
};

cITSVisualEffectControls *Controls(cITSVisualEffect *effect)
{
    return static_cast<cITSVisualEffectControls *>(effect);
}

// Minimal typed views for interfaces whose full headers are not defined yet.
class BccTerrainView : public padslots::PadAfter<cIGZUnknown, 4> {
public:
    virtual cITSEffectMap *GetTerrain(uint32_t kind) = 0; // slot 7
};

class OverlayOwnerView : public padslots::PadAfter<cIGZUnknown, 23> {
public:
    virtual cITSOverlayManager *GetOverlayManager(int32_t type) = 0; // slot 26
};

class OverlayServiceView : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual OverlayOwnerView *GetOverlayOwner() = 0; // slot 4
};

// A framework service (the service object's slot 5) held for a scope: released once, explicitly or at the end of the scope
// (an exception on the way: the originals release it in their unwind).
template <class Holder> struct HeldService {
    Holder ref{nullptr};
    bool released = false;
    HeldService(uint32_t classId, uint32_t interfaceId)
    {
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(classId, interfaceId, &ref.mObject);
    }
    void Release()
    {
        released = true;
        ref.ReleaseObject();
    }
    ~HeldService()
    {
        if (!released) ref.ReleaseObject();
    }
    HeldService(const HeldService &) = delete;
    HeldService &operator=(const HeldService &) = delete;
};

constexpr uint32_t kResourceClass = 0x056b906e;     // the resource manager service
constexpr uint32_t kResourceInterface = 0x656b8efc;
constexpr uint32_t kOverlayClass = 0x8af76dc8;      // the overlay managers' owner
constexpr uint32_t kOverlayInterface = 0x4af76d8c;

} // namespace

// ---- effect ----

cTSEffectCheat::cTSEffectCheat(cITSEffectsManager *manager)
    : mManager(static_cast<cTSEffectsManager *>(manager)), mSpec(true)
{
    // ORIGINAL-BUG: -texture is declared `string` (type 6: the parser std::string-assigns through the pointer, 0xafb8c7)
    // on mTexture, a const char *. The assignment treats +0xac..+0xc3 as a std::string: "reggrid2" as its pointer, the
    // slot (+0xbc) as its size and the frame (+0xc0) as its capacity. A capacity above 15 copies the text into the
    // "reggrid2" literal (read-only: the game faults); text no longer than a smaller capacity lands in the bytes at +0xac
    // (the pointer becomes characters); otherwise it grows on the heap (leaked), the slot becomes the text's length and the
    // frame the new capacity. Kept: the parser is the game's, and the declaration is what the game passes it.
    // DEVIATION(prose): 0xbc46d0 our wording
    mSpec.Define(
        "Runs an effect by name; a bare command stops the current one.",
        "[<effectName:cstring>]", &mName,
        "Picks and starts an effect; with neither a name nor options, stops the current one.",
        "-pos^ <x:float> <y:float> [<z:float>^]", kPos, &mPosition[0], &mPosition[1], &mPosition[2], kPosZ,
        "Position for the new or current effect",
        "-id <n:int>", &mId,
        "Act on effect slot n (0 unless given), so that several effects "
        "can run at once.",
        "-start^", kStart, "Play the current effect from the start.",
        "-stop^", kStop, "End the current effect.",
        "-hard^", kHard, "Changes how -start and -stop act.",
        "-soft^", kSoft, "Soft mode for -start and -stop.",
        "-clear^", kClear, "Let go of the current effect (a testing aid).",
        "-edit^", kEdit, "Edit the effect's source, when locations are tracked",
        "-texture^ <name:string>", kTexture, &mTexture, "Replace the current effect's texture.",
        "-frame^ <n:int>", kFrame, &mFrame, "Show one frame of the particle texture.",
        "-state^ <n:int>", kState, &mState, "Switch to a state (the 'states' command lists them).",
        "-attract^ <strength:float> [<position:vector3>^]", kAttract, &mAttractStrength, &mAttractPosition,
        kAttractPosition, "Pull the current effect toward a point with a strength.",
        "-paused^ <bool>", kPaused, &mPaused, "Pause or resume the current effect.",
        "-hidden^ <bool>", kHidden, &mHidden, "Hide or show the current effect.",
        0);
}

cTSEffectCheat::~cTSEffectCheat() = default;

const char *cTSEffectCheat::GetName()
{
    return "effect";
}

const char *cTSEffectCheat::GetHelp(uint32_t index)
{
    return mSpec.Help(GetName(), index);
}

void cTSEffectCheat::Execute(cIArguments *args)
{
    mName = nullptr;
    mTexture = "reggrid2";
    mPosition[0] = 0.0f;
    mPosition[1] = 0.0f;
    mPosition[2] = 0.0f;
    mId = 0;
    mSpec.Parse(args, static_cast<cIBaseParser *>(mParser));

    cITSEffectsManager *manager = mManager;
    // The terrain (the BCC's slot 7 with 0): its bounds centre a new effect, its height places one.
    cITSEffectMap *terrain = static_cast<BccTerrainView *>(manager->GetBCC())->GetTerrain(0u);

    if (mName) {
        if (mId < mEffects.size()) {
            if (mEffects[mId].Get()) {
                mEffects[mId]->SetSuspended(false);
                mEffects.data()[mId]->Slot4(0);
                mEffects[mId].Reset();
            }
        } else {
            mEffects.resize(mId + 1);
        }
        if (!manager->HasEffect(mName)) {
            cTSEffectsManager::SendText("No such effect");
        } else {
            mEffects[mId].Reset();
            if (manager->CreateVisualEffect(mName, reinterpret_cast<void **>(mEffects[mId].Address()))) {
                if (!mSpec.Has(kPos) && terrain) {
                    float left, top, right, bottom;
                    terrain->GetBounds(&left, &top, &right, &bottom);
                    mPosition[0] = (left + right) * 0.5f;
                    mPosition[1] = (top + bottom) * 0.5f;
                    mSpec.mBits |= 1u << kPos;
                }
                cTSEffectsManager::SendText(nullptr);
            }
        }
    }

    // ORIGINAL-BUG: the slot is read without checking it exists, so `effect -pos x y` before any effect was started (or
    // with an `-id` past the slots) reads past the vector (an empty one: a null read).
    if (mSpec.Has(kPos) && mEffects.data()[mId].Get()) {
        if (!mSpec.Has(kPosZ)) {
            if (terrain && terrain->Contains(mPosition[0], mPosition[1]))
                mPosition[2] = terrain->GetHeight(mPosition[0], mPosition[1]);
            // The up axis (the manager's +0xaf8): the height goes to y for 1, to x for 0.
            if (mManager->mUnidentifiedAF8 == 1)
                std::swap(mPosition[1], mPosition[2]);
            else if (mManager->mUnidentifiedAF8 == 0)
                std::swap(mPosition[0], mPosition[2]);
        }
        fx::EffectsTransform placement;
        placement.flags = fx::EffectsTransform::kTranslated;
        placement.pad[0] = 0; // the original leaves this byte as the stack had it
        placement.Version() = 1;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column) placement.m[row][column] = row == column ? 1.0f : 0.0f;
        placement.scale = 1.0f;
        placement.translation = {mPosition[0], mPosition[1], mPosition[2]};
        Controls(mEffects.data()[mId].Get())->UpdateFrom(&placement);
    }

    if (mSpec.Has(kEdit) && mName) {
        cITSEffectsParser *renderer = mManager->mRenderer.mObject;
        if (const char *location = renderer->FindLocation(mName, 1)) {
            // "file:line": the file opened in the editor at the line, else the file shown.
            cRZString file(location);
            cRZString line;
            const size_t colon = file.mString.rfind(':');
            if (colon != std::string::npos) {
                line.mString.assign(file.mString, colon + 1, std::string::npos);
                file.mString.resize(colon);
            }
            if (!editor::OpenInEditor(file.Data(), line.Data()))
                editor::ShowFile(file.Data());
        }
    }

    if (mId < mEffects.size() && mEffects[mId].Get()) {
        if (mSpec.Has(kTexture)) {
            void *memory = ::operator new(sizeof(cRZString));
            cRZString *texture = memory ? static_cast<cRZString *>(memory)->Construct(mTexture) : nullptr;
            Controls(mEffects.data()[mId].Get())->SetResource(0, texture);
        }
        if (mSpec.Has(kFrame)) {
            const float frame = static_cast<float>(mFrame);
            Controls(mEffects.data()[mId].Get())->Event(0xd, &frame, 1);
        }
        if (mSpec.Has(kState)) {
            const float state = static_cast<float>(mState);
            Controls(mEffects.data()[mId].Get())->Event(0xf, &state, 1);
        }
        if (mSpec.Has(kAttract)) Controls(mEffects.data()[mId].Get())->Event(8, &mAttractStrength, 1);
        if (mSpec.Has(kAttractPosition)) Controls(mEffects.data()[mId].Get())->EventAlias(7, mAttractPosition, 1);
        if (mSpec.Has(kHidden)) mEffects.data()[mId]->SetHidden(mHidden);
        if (mSpec.Has(kPaused)) mEffects.data()[mId]->SetSuspended(mPaused);
        if (mName || mSpec.Has(kStart)) mEffects.data()[mId]->Slot3(mSpec.Has(kHard) ? 1 : 0);
        if (args->Count() <= 1 || mSpec.Has(kStop)) mEffects.data()[mId]->Slot4(mSpec.Has(kHard) ? 1 : 0);
        if (mSpec.Has(kClear)) mEffects[mId].Reset();
    }
}

// ---- effectsManager ----

cTSEffectsManagerCheat::cTSEffectsManagerCheat(cITSEffectsManager *manager)
    : mManager(static_cast<cTSEffectsManager *>(manager)), mSpec(true)
{
    mBoundsSchema = -1;
    // DEVIATION(prose): 0xbc4fb0 our wording
    mSpec.Define(
        "Manages the effects system and its global settings.",
        ":managerState", kManagerStates,
        "", "Query or steer the effects manager.",
        "-stats^", kStats, "Print effect system figures",
        "-listActive^ [<pattern:cstring>]", kListActive, &mPattern, "Show the running effects",
        "-list^ [<pattern:cstring>]", kList, &mPattern, "Show effects, all or matching",
        "-where^ [<pattern:cstring>]", kWhere, &mPattern,
        "Show matching effects with the script lines defining them",
        "-locationInfo^", kLocationInfo, "Start recording where effects are defined",
        "-kill^ [<pattern:cstring>]", kKill, &mPattern, "End orphaned effects, or those matching the pattern",
        "-showBounds^ <on:bool>", kShowBounds, &mShowBounds, "Draw the bounds of particle systems",
        "-boundsSchema^ <id:int>", kBoundsSchema, &mBoundsSchema, "Choose the particle box scheme",
        "-showColliders^ <on:bool>", kShowColliders, &mShowColliders, "Draw what particles collide with",
        "-noAlpha^ <on:bool>", kNoAlpha, &mNoAlpha, "Draw particles opaque, to make overdraw visible",
        "-appFlag^ <flag:int> <setting:bool>", kAppFlag, &mAppFlag, &mAppFlagSetting, "Change one application flag",
        "-memStats^", kMemStats, "Print memory use figures",
        "-version^", kVersion, "Show the effects script version",
        "-v^", kVersion, "Same as -version",
        "-save^", kSave, "Write out resource sections",
        "-load^", kLoad, "Read effects back from resource 1",
        "-state^ <managerState>", kState, &mManagerState, "Change the manager's state",
        0);
}

cTSEffectsManagerCheat::~cTSEffectsManagerCheat() = default;

const char *cTSEffectsManagerCheat::GetName()
{
    return "effectsManager";
}

const char *cTSEffectsManagerCheat::GetHelp(uint32_t index)
{
    return mSpec.Help(GetName(), index);
}

void cTSEffectsManagerCheat::Execute(cIArguments *args)
{
    mPattern = nullptr;
    mSpec.Parse(args, static_cast<cIBaseParser *>(mParser));
    cITSEffectsManager *manager = mManager;

    if (mSpec.Has(kStats)) {
        cRZString text;
        manager->PrintStats(&text);
        cTSEffectsManager::SendText(text.Data());
    }

    if (mSpec.Has(kListActive)) {
        // Each active effect added to a scratch scene (its component face's slot 5 with no time and zeroed counters) and
        // asked its two flags; the answers are not used.
        std::vector<fx::EffectListEntry> list;
        manager->ListActive(&list, mPattern);
        for (size_t i = 0; i < list.size(); ++i) {
            const auto effect = [&list, i] {
                return static_cast<cTSVisualEffect *>(static_cast<cITSVisualEffect *>(list[i].mObject));
            };
            uint8_t counters[0x30] = {};
            static_cast<cITSComponentEffect *>(effect())->AddToScene(nullptr, counters);
            effect()->IsFlag0();
            effect()->IsFlag1();
        }
    }

    if (mSpec.Has(kWhere) || mSpec.Has(kLocationInfo)) {
        // Location gathering (flag 1), and the parser told (its slot 8).
        if (!manager->GetFlag(1)) {
            manager->SetFlag(1, true);
            static_cast<nGZCommandParser::cIFileParser *>(mManager->mParser.Get())->SetDirty(true);
        }
    }

    if (mSpec.Has(kList) || mSpec.Has(kWhere)) {
        std::vector<fx::EffectListEntry> list;
        manager->ListEffects(&list, mPattern);
    }

    if (mSpec.Has(kKill)) {
        if (!mPattern) {
            mManager->KillOrphans();
        } else {
            std::vector<fx::EffectListEntry> list;
            manager->ListActive(&list, mPattern);
            for (size_t i = 0; i < list.size(); ++i) static_cast<cITSVisualEffect *>(list[i].mObject)->Slot4(1);
        }
    }

    if (mSpec.Has(kShowBounds)) mManager->mShowBounds = mShowBounds;
    // kBoundsSchema: the original hands mBoundsSchema to an empty function (0x140fe0); nothing happens.
    if (mSpec.Has(kShowColliders)) mManager->mShowColliders = mShowColliders;
    if (mSpec.Has(kNoAlpha)) mManager->mNoAlpha = mNoAlpha;

    if (mSpec.Has(kState)) manager->SetState(mManagerState);

    if (mSpec.Has(kAppFlag)) {
        if (static_cast<uint32_t>(mAppFlag) > 0x1f) throw nGZCommandParser::cError("invalid flag");
        manager->SetDebugBit(static_cast<uint32_t>(mAppFlag), mAppFlagSetting);
    }

    if (mSpec.Has(kMemStats)) {
        // Every description of the thirteen tables asked its size; nothing is printed.
        cTSEffectsCollection *collection = mManager;
        for (int table = 0; table < 13; ++table) {
            const uint32_t count = static_cast<uint32_t>(collection->mTables.data()[table].mDescriptions.size());
            for (uint32_t i = 0; i < count; ++i)
                static_cast<cTSEffectsCollection *>(mManager)->mTables.data()[table].mDescriptions.data()[i].Get()->GetSize();
        }
    }

    if (mSpec.Has(kVersion)) {
        cRZString text;
        text.Sprintf("Manager: %d\nScript: %d\nBrushes: %d\nCameras: %d\nDecals: %d\nGame: %d\nLights: %d\n"
                       "MetaParticles: %d\nModels: %d\nParticles: %d\nScreens: %d\nScrubbers: %d\nSequences: %d\n"
                       "Sounds: %d\nWater: %d\n",
                       2, 0x16, 1, 1, 1, 1, 1, 4, 1, 0xb, 1, 1, 1, 1, 1);
        cTSEffectsManager::SendText(text.Data());
    }

    if (mSpec.Has(kSave)) {
        // The renderer given the resource manager (its slot 2), the parser's answer shown, the renderer's manager cleared.
        cITSEffectsParser *renderer = mManager->mRenderer.mObject;
        {
            HeldService<RZAutoRef> resources(kResourceClass, kResourceInterface);
            renderer->SetResourceManager(static_cast<cIGZUnknown *>(resources.ref.mObject));
            resources.Release();
        }
        auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mManager->mParser.Get());
        const char *text = nullptr;
        if (!parser->RunFiles()) {
            cIBaseParser *state = parser->GetParser();
            text = state->GetText();
        }
        cTSEffectsManager::SendText(text);
        mManager->mRenderer.mObject->SetResourceManager(nullptr);
    }

    if (mSpec.Has(kLoad)) {
        // The main effects resource (its key, of type 0xca51189b) loaded into the collection, cleared first.
        HeldService<RZAutoRef> resources(kResourceClass, kResourceInterface);
        const cGZPersistResourceKey key{0xea5118b0, 0xea5118b1, 1, 0};
        fx::CountedRef<cIGZUnknown> resource;
        if (static_cast<cIGZPersistResourceManager *>(resources.ref.mObject)->GetPrivateResource(
                key, 0xca51189bu, reinterpret_cast<void **>(resource.Address()), 0u, 0u)) {
            static_cast<cITSEffectsCollection *>(mManager)->Clear();
            static_cast<cITSEffectsResource *>(resource.Get())->MergeInto(static_cast<cTSEffectsCollection *>(mManager));
            static_cast<cITSEffectsCollection *>(mManager)->Link();
        } else {
            cTSEffectsManager::SendText("Couldn't load main effect resource");
        }
    }
}

// ---- overlay ----

cOverlayCheat::cOverlayCheat(cITSEffectsManager *manager) : mSpec(true), mManager(manager)
{
    // DEVIATION(prose): 0xbd9da0 our wording
    mSpec.Define(
        "Drives one of the overlay managers",
        ":overlayType", kOverlayTypes,
        "<type:overlayType>", &mType, "Act on overlays of that type",
        "-status^", kStatus, "Print its state",
        "-decal^ <name:cstring> <location:vector3> <size:float> [<turns:float>]", kDecal, &mDecalName, &mDecalLocation,
        &mDecalSize, &mDecalTurns, "Add a decal",
        0);
}

cOverlayCheat::~cOverlayCheat() = default;

const char *cOverlayCheat::GetName()
{
    return "overlay";
}

const char *cOverlayCheat::GetHelp(uint32_t index)
{
    return mSpec.Help(GetName(), index);
}

void cOverlayCheat::Execute(cIArguments *args)
{
    mDecalSize = 32.0f;
    mDecalTurns = 0.0f;
    mUnidentifiedB8 = 0x20;
    mSpec.Parse(args, static_cast<cIBaseParser *>(mParser));

    // The overlay manager of the type: the service's slot 4 (not checked), then that object's slot 26.
    cITSOverlayManager *overlays;
    {
        HeldService<ScopedRef> service(kOverlayClass, kOverlayInterface);
        OverlayOwnerView *owner = static_cast<OverlayServiceView *>(service.ref.mObject)->GetOverlayOwner();
        overlays = owner->GetOverlayManager(mType);
        service.Release();
    }
    if (!overlays) throw nGZCommandParser::cError("no manager for this overlay type");

    if (mSpec.Has(kStatus)) {
        // The status text is made and dropped: nothing shows it.
        cRZString status;
        overlays->GetStatus(status.AsInterface());
    }
    if (mSpec.Has(kDecal))
        overlays->CreateDecal(mDecalName, reinterpret_cast<const fx::Vector3 *>(mDecalLocation), mDecalSize,
                              mDecalTurns);
}

// ---- the effects manager's KillOrphans (0xbc97f0) ----

// The active effects nobody else holds (count 1: the pool's) stopped at once, with flushing held off and the active count
// cleared. Not inlined into the manager cheat's Execute: the Execute tests stand in for it there.
__declspec(noinline) void cTSEffectsManager::KillOrphans()
{
    mActiveCount = 0;
    mNoFlush = true;
    for (auto it = mActive.begin(); it != mActive.end(); ++it) {
        cITSVisualEffect *effect = mPool[*it].Get();
        if (static_cast<cTSVisualEffect *>(effect)->mRefs == 1) effect->Slot4(1);
    }
    mNoFlush = false;
}
