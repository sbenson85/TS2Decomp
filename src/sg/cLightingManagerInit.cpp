// nTSSG::cLightingManager's Init (lane 261110v; slot 3) and Shutdown (lane 261110u; slot 4), scenegraph LG3g. See
// sg/cLightingManager.h.
//
// Library code the members' types bring (not ours, never hooked): the sky samples' vector destroy (0x2c90d0, std::vector's)
// and the strings' freeing (0x152b80, the temporary keys').
//
// The world database's cached getter 0x20e0b2 is ours (rz/StaticGetters.h, lane 261113b).
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h" // SampleKey, kLightRefNodeClass

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/cIGZFrameWork.h"
#include "gz/cFileParser.h"
#include "misc/UtilitiesC.h"     // MessageIdSet
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/cDiffusionManager.h"
#include "sg/cLerpLightSet.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightingParserState.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cTextureManager.h"
#include "world/cPartitionManager.h"

#include <cstdint>
#include <new>
#include "ifaces/cIDiffusionManager.h"

namespace nTSSG {

namespace {

constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x6bb22f38;
constexpr uint32_t kFirstOption = 0x2bf18d56; // the lightingEnabled switch's message

// The director's classes Init makes.
constexpr uint32_t kFileParserClass = 0x5cf9459a, kFileParserIid = 0x1cf94583;     // nGZCommandParser::cFileParser
constexpr uint32_t kShadeTextureClass = 0x2a956dad, kShadeTextureIid = 0x2a956da8; // the shade texture's image
constexpr uint32_t kFogLightClass = 0xac06a66f, kFogLightIid = 0x0c069ed0;         // cLinearFogLight, cILinearFogLight
constexpr const char *kShadeTextureName = "nhoodLightMap"; // the name the texture manager files the shade texture under

// The render groups' names (in the order Init asks the registry for them).
constexpr const char *kPortalGroupNames[3] = {"Sims", "Props", "Portals"};
constexpr const char *kOtherGroupNames[2] = {"Roof", "LotSkirt"};
constexpr const char *kShadeGroupName = "Shade";
constexpr const char *kEnvironmentGroupNames[3] = {"Walls", "Floors", "Ground"};

// A director's class made into a member: the director asked for first, the old one let go of (nulled, slot 2), then
// the director's slot 3 asked for the class into the member (its answer not read).
template <class T> void Remake(T *&member, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const com = GZCOM();
    Drop(member);
    com->GetClassObject(classId, iid, reinterpret_cast<void **>(&member)); // receiver: cIGZCOM
}

// A render group's bit, as the registry's slot 3 answers it (bts: the low five bits).
uint32_t GroupBit(nGZSceneGraph::cIRenderGroupRegistry *registry, const char *name)
{
    return 1u << (registry->BitOfName(name) & 31); // receiver: nGZSceneGraph::cIRenderGroupRegistry
}

} // namespace

bool cLightingManager::Init()
{
    if (mInitialised) return true;
    mInitialised = 1;
    cIGZMessageTarget2 *const target = static_cast<cIGZMessageTarget2 *>(this);
    mMessageTypes.AddNotifications(target, nullptr);

    if (DiffusionLighting()) {
        void *const memory = ::operator new(0x94);
        cDiffusionManager *const made = memory ? cDiffusionManager::Construct(memory, nullptr) : nullptr;
        Assign(mLitObject, made);
        mLitObject->Init(); // re-read, not checked
    }
    Assign(mTerrain, static_cast<nTSWorld::cIWorldDB *>(GetWorldDB()));

    {
        cLightingParserState *const made = new cLightingParserState();
        cLightingParserState *const old = mParserState;
        if (made != old) {
            if (made) static_cast<cIGZUnknown *>(made)->AddRef();
            mParserState = made;
            if (old) static_cast<cIGZUnknown *>(old)->Release();
        }
    }

    Remake(mFileParser, kFileParserClass, kFileParserIid);
    mFileParser->Init();                          // receiver: nGZCommandParser::cIFileParser (not null-checked)
    nGZCommandParser::cIBaseParser *const parser = mParserState; // null for null
    mFileParser->SetParser(parser, 0);            // receiver: nGZCommandParser::cIFileParser

    cIGZUnknown *image = nullptr;
    GZCOM()
        ->GetClassObject(kShadeTextureClass, kShadeTextureIid, reinterpret_cast<void **>(&image)); // receiver: cIGZCOM
    {
        // receiver: nGZSceneGraph::cITextureManager
        const nGZSceneGraph::cTextureHandle made(
            nGZSceneGraph::TextureManager()->Add(image, kShadeTextureName, 1));
        mShadeTexture = made;
    }

    Remake(mFogNode, kLightRefNodeClass, nGZSceneGraph::cILightRefNode::kIid);
    Remake(mFogLight, kFogLightClass, kFogLightIid);
    // receiver: nGZSceneGraph::cILightRefNode (not null-checked)
    static_cast<nGZSceneGraph::cILightRefNode *>(mFogNode)->SetLight(static_cast<nGZSceneGraph::cILight *>(mFogLight));

    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject); // receiver: ifaces::cIGZFrameWork
    if (auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject)) {
        for (uint32_t i = 0; i < LightingOption::kCount; ++i) {
            const uint32_t id = i == 0 ? kFirstOption : kFirstOption + 1 + i;
            LightingOption &option = LightingSwitch(static_cast<LightingOption::Row>(i));
            GZServiceString name(option.mName);
            manager->AddNotification(target, id, &name, &option.mValue); // the row's value as the default
        }
    }

    mPortalGroups[0] = mPortalGroups[1] = mPortalGroups[2] = 0;
    mOtherGroup = 0;
    mShadeGroup = 0;
    mEnvironmentGroup = 0;
    nGZSceneGraph::cIRenderGroupRegistry *const registry = nGZSceneGraph::RenderGroupRegistry();
    // Each member is read after its call (a registry that wrote it would be seen).
    for (int i = 0; i < 3; ++i) {
        const uint32_t bit = GroupBit(registry, kPortalGroupNames[i]);
        mPortalGroups[i] |= bit;
    }
    for (const char *const name : kOtherGroupNames) {
        const uint32_t bit = GroupBit(registry, name);
        mOtherGroup |= bit;
    }
    {
        const uint32_t shade = GroupBit(registry, kShadeGroupName);
        const uint32_t shadeGroup = mShadeGroup | shade;
        // The groups so far, as they are in memory then, go to the environment's too.
        mEnvironmentGroup |= mPortalGroups[2] | mOtherGroup | mPortalGroups[1] | mPortalGroups[0];
        mShadeGroup = shadeGroup;
    }
    for (const char *const name : kEnvironmentGroupNames) {
        const uint32_t bit = GroupBit(registry, name);
        mEnvironmentGroup |= bit;
    }

    Assign(mOutdoorFlatLerp, NewLerpSet());
    mOutdoorFlatLerp->SetKeys(SampleKey(0), 0);  // the member re-read
    Assign(mIndoorFlatLerp, NewLerpSet());
    mIndoorFlatLerp->SetKeys(SampleKey(0), 1);

    settings.ReleaseObject();
    if (image) image->Release(); // receiver: cIGZUnknown (the shade texture's image; not nulled)
    return true;
}

bool cLightingManager::Shutdown()
{
    if (!mInitialised) return true;
    mInitialised = 0;
    mSunShadows = 0;

    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    if (auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject)) {
        cIGZMessageTarget2 *const target = static_cast<cIGZMessageTarget2 *>(this);
        for (uint32_t i = 0; i < LightingOption::kCount; ++i) {
            // The message ids run on from 0x2bf18d58 after the first: 0x2bf18d57 is not one of them.
            const uint32_t id = i == 0 ? kFirstOption : kFirstOption + 1 + i;
            GZServiceString name(LightingSwitch(static_cast<LightingOption::Row>(i)).mName);
            manager->RemoveNotification(target, id, &name);
        }
    }
    mShadeTexture.Reset();
    mFileParser->Shutdown(); // receiver: nGZCommandParser::cIFileParser (not null-checked)
    Drop(mFileParser);
    if (mParserState) {
        cLightingParserState *const object = mParserState;
        mParserState = nullptr;
        static_cast<cIGZUnknown *>(object)->Release();
    }
    Drop(mTerrain);
    Drop(mWorld);
    Drop(mLightMaps);
    if (mLitObject) {
        mLitObject->Shutdown(); // nTSSG::cDiffusionManager's Shutdown 0x3c6050
        Drop(mLitObject);          // the member is read again after the call
    }
    mMessageTypes.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    if (mSceneManager) {
        RemoveSampleLights();
        RemoveBuiltLights();
        Drop(mSceneManager); // receiver: nTSSG::cSceneManager (Release; the member is read again)
    }
    Drop(mFogNode);
    Drop(mFogLight);
    mSkySamples.clear();
    mLightingPath.mString.clear();
    Drop(mOutdoorFlatLerp); // receiver: nTSSG::cLerpLightSet (cRZRefCount Release)
    Drop(mIndoorFlatLerp);
    settings.ReleaseObject();
    return true;
}

} // namespace nTSSG
