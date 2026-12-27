#include "app/AppInit.h" // IsOptionSet (0xb394b0)
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceB.h"
#include "ifaces/cIAlbumManager.h"
#include "ifaces/cIGZFile.h"
#include "ifaces/cIObject.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cITSUIThumbnailService.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "sg/SGUtilities.h" // MakeTextureFromBuffer
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cITSSGSystem.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSeasonManager.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "sg/cVideoBroadcastManager.h"
#include "simantics/PrimAACommon.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUIServiceManager.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace primAA;

// SimAntics opcode 0x6d, MaterialChange (0x5827e0). The handler reads the target object (operand 1: scope byte +9, id
// word +10; error 0x17) and, for the flag byte at param +0x11, one of five jobs:
//   bit 1 or 5   a TV/paintings job through the file and UI services: the cached state singleton must not report 10,
//                then (frame slot 18 == 0) the album manager is told a mode from this's data words 2/3 and the
//                primitive yields with 2; otherwise the captured file is opened and loaded through the Gimex factory,
//                bit 5 ending with AddSnapshot and data word 2 set from its result
//   bit 2        a thumbnail request: ids from data words 0/1, an optional property set from word 2, and the thumbnail
//                service's GetSimThumbnail / GetSimPortrait / GetObjectThumbnail
//   bit 3        a "painting_%08lx" name made from data words 4/5 resolved against the lot's group id
//   bit 4        a property set from data words 0..3 handed to the thumbnail service (GetCustomThumbnail)
// Two string-table texts are loaded first (table 0x88 into D, 0x87 into E; entries and groups from the flags in the
// bytes +6 and +0x11), then the material is bound: a new texture/material name from a fresh guid (data words 4/5), the
// cloned material's properties ("stdMatBaseTextureName" ...), or the TV station's screen. Every path ends with the
// target model's ApplyMaterialOverride (D, E, 1) and SetPhaseState (1), returning 1; some yield with 2 early.

namespace {

#pragma pack(push, 1)
struct Prim6DParam {
    uint32_t mHeader;        // +0x00
    uint16_t mMaterialIndex; // +0x04
    uint8_t mTextFlags;      // +0x06
    uint16_t mSubsetIndex;   // +0x07
    uint8_t mTargetScope;    // +0x09
    uint16_t mTargetId;      // +0x0a
    uint8_t mSourceScope;    // +0x0c
    uint16_t mSourceId;      // +0x0d
    uint8_t mReserved[2];    // +0x0f..+0x10
    uint8_t mJobFlags;       // +0x11

    bool TextFlag(int bit) const { return ((mTextFlags >> bit) & 1u) != 0u; }
    bool JobFlag(int bit) const { return ((mJobFlags >> bit) & 1u) != 0u; }
};
#pragma pack(pop)
static_assert(offsetof(Prim6DParam, mMaterialIndex) == 0x04, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mTextFlags) == 0x06, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mSubsetIndex) == 0x07, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mTargetScope) == 0x09, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mTargetId) == 0x0a, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mSourceScope) == 0x0c, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mSourceId) == 0x0d, "Prim6DParam layout");
static_assert(offsetof(Prim6DParam, mJobFlags) == 0x11, "Prim6DParam layout");

constexpr uint32_t kMaterialNameTable = 0x88;
constexpr uint32_t kMaterialSubsetTable = 0x87;
constexpr uint32_t kGimexFactoryClassId = 0xa2ffb5d3u;

constexpr const char kFormatPainting[] = "painting_%08lx";
constexpr const char kKeyType[] = "type";
constexpr const char kKeySuccess[] = "successCase";
constexpr const char kKeySimA[] = "simA";
constexpr const char kKeySimB[] = "simB";
constexpr const char kSuffixTexture[] = "_txtr";
constexpr const char kSuffixMaterial[] = "_txmt";
constexpr const char kTextTrue[] = "true";
constexpr const char kTextFalse[] = "false";
constexpr const char kPropBaseTexture[] = "stdMatBaseTextureName";
constexpr const char kPropBaseTextureOn[] = "stdMatBaseTextureEnabled";
constexpr const char kPropRemove[] = "kRemoveFromSegmentWhenUnused";
constexpr const char kTvScreen[] = "tvscreenanimations_screen_simscommercial";
constexpr const char kPropEachFrame[] = "modifiedEachFrame";
constexpr const char kPropNotify[] = "shaderNotifyString";
constexpr const char kTextVideo[] = "video";
constexpr const char kPropAnimMode[] = "stdMatTextureCoordAnimMode";
constexpr const char kPropLighting[] = "stdMatLightingEnabled";
constexpr const char kTvNone[] = "tvstation_none";

// The 12-byte counted-segment vector GetSegmentsForGroup populates (storage freed through the allocator service).
struct SegmentRefVector {
    cIGZUnknown **mFirst = nullptr;
    cIGZUnknown **mLast = nullptr;
    cIGZUnknown **mEnd = nullptr;

    SegmentRefVector() = default;
    SegmentRefVector(const SegmentRefVector &) = delete;
    SegmentRefVector &operator=(const SegmentRefVector &) = delete;

    size_t Size() const { return static_cast<size_t>(mLast - mFirst); }

    ~SegmentRefVector() noexcept
    {
        if (mFirst != nullptr) {
            for (cIGZUnknown **it = mFirst; it != mLast; ++it) {
                if (*it != nullptr) (*it)->Release();
            }
            FreeThroughAllocatorService(mFirst, 0);
        }
    }
};
static_assert(sizeof(SegmentRefVector) == 12, "SegmentRefVector layout");

// A counted material-manager handle (0xae8900): FindOrLoad (slot 19), AddRefIndex (slot 20), ReleaseIndex (slot 21).
struct MaterialHandle {
    int32_t v;
    explicit MaterialHandle(int32_t handle) : v(handle) { Service()->AddRefIndex(handle); }
    explicit MaterialHandle(const char *name)
    {
        v = static_cast<int32_t>(Service()->FindOrLoad(name));
        Service()->AddRefIndex(v);
    }
    MaterialHandle() : v(-1) {} // 0x18bf80: the invalid handle
    MaterialHandle(const MaterialHandle &) = delete;
    MaterialHandle &operator=(const MaterialHandle &) = delete;
    void Assign(const MaterialHandle &src) // 0xae88a0
    {
        Service()->AddRefIndex(src.v);
        Service()->ReleaseIndex(v);
        v = src.v;
    }
    ~MaterialHandle() noexcept(false)
    {
        if (v != -1) {
            Service()->ReleaseIndex(v);
            v = -1;
        }
    }
    static nGZSceneGraph::cIMaterialManager *Service()
    {
        return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    }
};

inline cITSUIServiceManager *UIServiceManager()
{
    return static_cast<cITSUIServiceManager *>(GetUIServiceManager());
}

inline nGZSceneGraph::cISceneGraphSystem *SceneGraphSystem()
{
    return GetCachedSceneGraphSystem();
}

inline cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

inline nTSSG::cITSSGSystem *SGStateService()
{
    return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
}

// 0xae7340 (__cdecl: output string, text, groupId, key): turns a "##" text or a keyed name into the final text of `out`.
inline void ResolveKey(cRZString *out, const char *text, uint32_t groupId, const char *key)
{
    nGZSceneGraph::ResolveResourceName(out->AsInterface(), text, groupId, key);
}

// 0xaece50 (nGZSceneGraph::MakeTextureFromBuffer): creates a texture from `buffer`'s pixels named `name`.
inline void MakeTexture(void *buffer, void **result, const char *name, uint32_t addToManager)
{
    nGZSceneGraph::MakeTextureFromBuffer(static_cast<cIGZBuffer *>(buffer), result, name, static_cast<uint8_t>(addToManager));
}

inline bool OptionSet(uint32_t index) // appinit::IsOptionSet (0xb394b0): bit `index` of the option mask; the answer is al
{
    return static_cast<uint8_t>(appinit::IsOptionSet(index)) != 0;
}

// 0x54a380: current lot's group id from the cached game state controller (0 without one).
inline uint32_t CurrentLotGroupId()
{
    void *cached = GetGameStateController();
    return cached ? As<ifaces::cITSGameStateController>(cached)->GetCurrentLotGroupId() : 0u;
}

} // namespace

// 0x54a410 (__cdecl, 463 B): resolves the single database segment of the current lot's group.
__declspec(noinline) bool __cdecl GetCurrentLotSegment(void **outSegment)
{
    auto *persistSystem = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    void *gameState = GetGameStateController();
    const uint32_t groupId = gameState ? As<ifaces::cITSGameStateController>(gameState)->GetCurrentLotGroupId() : 0u;
    if (persistSystem == nullptr || groupId == 0u) return false;

    SegmentRefVector segments;
    persistSystem->GetSegmentsForGroup(groupId, &segments);
    if (segments.Size() != 1) return false;

    cIGZUnknown *segment = segments.mFirst[0];
    *outSegment = segment;
    segment->AddRef();
    return true;
}

uint32_t PrimAAObject::Prim6D(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim6DParam *>(param);
    auto *selfObj = As<ifaces::cTSObject>(this);
    auto *globals = As<ifaces::cITSGlobals>(mContext);
    auto *stackFrame = As<ifaces::cTSTreeStackElem>(frame);

    ifaces::GscObjectTable *byId = globals->GetObjectTable();
    const int16_t targetId = Read(this, p->mTargetScope, p->mTargetId);
    void *target = byId->FindObject(static_cast<int32_t>(targetId));
    if (!target) Raise(0x17);
    auto *targetObj = As<ifaces::cTSObject>(target);
    ifaces::GscObjectDefTable *lists = globals->GetObjectDefTable();

    const bool isCaptureJob = p->JobFlag(1) || p->JobFlag(5);
    const bool isThumbnailJob = p->JobFlag(2);
    Text text; // D: the main text

    if (!isCaptureJob && !isThumbnailJob) {
        const int32_t entryIndex = p->TextFlag(4) ? static_cast<int32_t>(DataWord(this, 0)) : static_cast<int32_t>(p->mMaterialIndex);
        cITSObjectSelector *locale = nullptr;
        UnkRef holder(this);
        if (p->TextFlag(3)) {
            const int16_t id = Read(this, p->mSourceScope, p->mSourceId);
            void *object = byId->FindObject(static_cast<int32_t>(id));
            if (!object) Raise(0x17);
            locale = As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo());
            holder.Assign(object);
        } else {
            auto *owner = As<ifaces::cTSBehavior>(stackFrame->GetOwner());
            locale = static_cast<cITSObjectSelector *>(lists->FindRecord(owner->GetOwner()));
            if (target) holder.Assign(target);
        }
        const uint32_t entry = static_cast<uint32_t>(entryIndex + 1);
        if (p->TextFlag(1)) {
            LoadInto(text, kMaterialNameTable, entry, kDefaultGroup);
        } else if (p->TextFlag(2)) {
            if (locale->GetFileRef() != nullptr) {
                cITSObjectFileRef *group = locale->GetFileRef();
                LoadInto(text, kMaterialNameTable, entry, group->GetGroup());
            }
        } else {
            ifaces::cITSStringSet *source = static_cast<PrimAAObject *>(holder.p)->mMaterialStrings;
            void *found = source->GetString(entry, 0);
            *text.mText.AsInterface() = *static_cast<const cIGZString *>(found);
            if (text.str().empty()) {
                auto *lang = As<ifaces::cTSBehavior>(locale->GetBehavior());
                LoadInto(text, kMaterialNameTable, entry, lang->GetPrivateGroup());
            }
        }
        if (text.str().empty()) Raise(0x46);
    }

    const int32_t groupIndex = p->TextFlag(5) ? static_cast<int32_t>(DataWord(this, 1)) : static_cast<int32_t>(p->mSubsetIndex);
    cITSObjectSelector *locale2 = nullptr;
    if (p->TextFlag(0)) {
        const int16_t id = Read(this, p->mSourceScope, p->mSourceId);
        void *object = byId->FindObject(static_cast<int32_t>(id));
        if (!object) Raise(0x17);
        locale2 = As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo());
    } else {
        auto *owner = As<ifaces::cTSBehavior>(stackFrame->GetOwner());
        locale2 = static_cast<cITSObjectSelector *>(lists->FindRecord(owner->GetOwner()));
    }
    Text extra; // E: the second text
    if (groupIndex != -1) {
        const uint32_t entry = static_cast<uint32_t>(groupIndex + 1);
        if (p->TextFlag(6)) {
            LoadInto(extra, kMaterialSubsetTable, entry, kDefaultGroup);
        } else if (p->TextFlag(7)) {
            if (locale2->GetFileRef() != nullptr) {
                cITSObjectFileRef *group = locale2->GetFileRef();
                LoadInto(extra, kMaterialSubsetTable, entry, group->GetGroup());
            }
        } else {
            auto *lang = As<ifaces::cTSBehavior>(locale2->GetBehavior());
            LoadInto(extra, kMaterialSubsetTable, entry, lang->GetPrivateGroup());
        }
    }

    VBRef component;
    component.r.ResetVirtualBase();
    targetObj->FindModelInterface(kIidA, kIidB, component.out());
    if (component.get() == nullptr) Raise(0x45);

    nGZSceneGraph::cISceneGraphSystem *service = SceneGraphSystem();
    if (service == nullptr) return 1;

    const bool isPaintingIdJob = p->JobFlag(3);
    const bool isCustomThumbJob = p->JobFlag(4);
    const bool isSnapshotJob = p->JobFlag(5);
    OutRef current; // the buffer the thumbnail/file services fill in

    if (isCaptureJob) {
        auto *state = As<ifaces::SimServiceB>(GetCachedSingletonB());
        if (state->GetState() == 10) return 2;
        if (stackFrame->GetResumeState() == 0) {
            UnkRef holder(UIServiceManager()->GetService5());
            auto *album = As<ifaces::cIAlbumManager>(holder.p);
            const int32_t selector = DataWord(this, 2);
            if (selector == 1) {
                album->StartCapture(0u, static_cast<int32_t>(DataWord(this, 3)));
            } else if (selector == 2) {
                album->StartCapture(1u, static_cast<int32_t>(DataWord(this, 3)));
            } else if (selector == 3) {
                album->StartCapture(2u, static_cast<int32_t>(DataWord(this, 3)));
            } else {
                album->StartCapture(0u, static_cast<int32_t>(DataWord(this, 3)));
            }
            stackFrame->SetResumeState(1);
            return 2;
        }
        UnkRef panel(UIServiceManager()->GetService5());
        auto *album = As<ifaces::cIAlbumManager>(panel.p);
        if (!album->HasCapturedFile()) {
            album->GetCaptureState(); // the answer is not used
            if (!album->IsCaptureActive()) {
                selfObj->SetArgument(2u, 0u);
                return 1;
            }
            return 2;
        }
        OutRef factory;
        cIGZCOM *director = GZCOM();
        if (static_cast<uint8_t>(director->GetClassObject(kGimexFactoryClassId, cIGZGimexFactory::kIid, &factory.p)) == 0) {
            selfObj->SetArgument(2u, 0u);
            return 1;
        }
        cRZFile *file = new cRZFile;
        UnkRef fileRef(file);
        Text path;
        album->GetCapturedFilePath(&path.mText);
        file->SetPath(*path.mText.AsInterface());
        if (!file->Open(1u, 2u, 1u)) {
            selfObj->SetArgument(2u, 0u);
            return 1;
        }
        auto *gimex = static_cast<cIGZGimexFactory *>(factory.p);
        current.Reset();
        struct BufferOut {
            cIGZBuffer *p = nullptr;
            ~BufferOut()
            {
                if (p) p->Release();
            }
        } loadedBuf;
        const bool loaded = gimex->NewFromStream(As<ifaces::cIGZFile>(file), 5u, &loadedBuf.p, 8u);
        current.p = loadedBuf.p;
        loadedBuf.p = nullptr;
        if (loaded && isSnapshotJob) {
            const cGZRect *bounds = static_cast<cIGZBuffer *>(current.p)->GetBoundsPtr();
            if (!album->AddSnapshot(path.c_str(), bounds, 0x5au)) {
                selfObj->SetArgument(2u, 0u);
            } else {
                selfObj->SetArgument(2u, 1u);
            }
            return 1;
        }
    } else if (isThumbnailJob) {
        cIGZUnknown *thumbObj = UIServiceManager()->GetService3();
        if (thumbObj != nullptr) {
            auto *thumbnails = As<ifaces::cITSUIThumbnailService>(thumbObj);
            uint32_t id = 0;
            UnkRef person;
            if (DataWord(this, 1) == 0) {
                const int16_t word = DataWord(this, 0);
                ifaces::cITSNeighborManager *registry = globals->GetNeighborManager();
                ifaces::cITSNeighbor *found = registry->GetNeighbor(static_cast<int32_t>(word), 1u);
                if (found != nullptr) id = found->GetPersonDataId();
            } else {
                const uint32_t low = static_cast<uint16_t>(DataWord(this, 0));
                const int32_t high = DataWord(this, 1);
                id = low | static_cast<uint32_t>(high << 16);
            }
            if (id != 0) {
                person.Assign(lists->FindRecord(id));
                if (person.p != nullptr) {
                    if (static_cast<cITSObjectSelector *>(person.p)->IsPortalType()) {
                        if (DataWord(this, 2) == 1) {
                            UnkRef properties(NewPropertySet());
                            auto *propSet = static_cast<cIGZPropertySetString *>(properties.p);
                            {
                                GZServiceString key(kKeyType);
                                PropInt value(DataWord(this, 2));
                                propSet->SetProperty(&key, &value);
                            }
                            current.Reset();
                            thumbnails->GetSimPortrait(id, 0x100u, 0x100u, kIidDialog, &current.p, 0u, properties.p);
                        } else {
                            current.Reset();
                            thumbnails->GetSimThumbnail(id, kIidDialog, &current.p);
                        }
                    } else {
                        ifaces::cTSObject *object = byId->FindObjectWithGuid(id);
                        if (object != nullptr) {
                            current.Reset();
                            thumbnails->GetObjectThumbnail(object, kIidDialog, &current.p);
                        }
                    }
                }
            }
        }
    } else if (isPaintingIdJob) {
        auto *persistSystem = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
        ifaces::cITSLotInfo *lotInfo = globals->GetGameStateController()->GetCurrentLotInfo();
        const uint32_t group = persistSystem->GetGroupIdForPath(lotInfo->GetFileName());
        const uint32_t low = static_cast<uint16_t>(DataWord(this, 4));
        const int32_t high = DataWord(this, 5);
        text.mText.Sprintf(kFormatPainting, low | static_cast<uint32_t>(high << 16));
        Text resolved;
        ResolveKey(&resolved.mText, text.c_str(), group, nullptr);
        AssignText(text.mText, resolved.mText);
    } else if (isCustomThumbJob) {
        const int16_t typeWord = DataWord(this, 0);
        const bool success = DataWord(this, 1) == 1;
        const int16_t simA = DataWord(this, 2);
        const int16_t simB = DataWord(this, 3);
        UnkRef properties(NewPropertySet());
        auto *propSet = static_cast<cIGZPropertySetString *>(properties.p);
        {
            GZServiceString key(kKeyType);
            PropInt value(typeWord);
            propSet->SetProperty(&key, &value);
        }
        {
            GZServiceString key(kKeySuccess);
            PropBool value(success ? 1u : 0u);
            propSet->SetProperty(&key, &value);
        }
        {
            GZServiceString key(kKeySimA);
            PropInt value(simA);
            propSet->SetProperty(&key, &value);
        }
        {
            GZServiceString key(kKeySimB);
            PropInt value(simB);
            propSet->SetProperty(&key, &value);
        }
        cIGZUnknown *thumbObj = UIServiceManager()->GetService3();
        if (thumbObj != nullptr) {
            current.Reset();
            As<ifaces::cITSUIThumbnailService>(thumbObj)->GetCustomThumbnail(properties.p, kIidDialog, &current.p);
        }
    }

    MaterialHandle materialTag; // the material the code below registers (starts invalid)
    if (current.p != nullptr && (isCaptureJob || isThumbnailJob || isCustomThumbJob)) {
        const int16_t titleObject = Read(this, p->mSourceScope, p->mSourceId);
        void *object = byId->FindObject(static_cast<int32_t>(titleObject));
        if (!object) Raise(0x17);
        auto *selector = As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo());
        auto *lang = As<ifaces::cTSBehavior>(selector->GetBehavior());
        Loader title;
        title.Construct(kMaterialNameTable, 1, lang->GetPrivateGroup(), 1);
        if (title.empty()) Raise(0x46);

        OutRef resource;
        resource.Reset();
        GetCurrentLotSegment(&resource.p);
        const uint32_t lotGroupId = CurrentLotGroupId();
        uint32_t newId = 0;
        GZCOM()->CreateGuid(&newId);
        Text name;
        name.mText.Sprintf(kFormatPainting, newId);
        Text label;
        ResolveKey(&label.mText, name.c_str(), lotGroupId, nullptr);
        selfObj->SetArgument(5u, newId >> 16);
        selfObj->SetArgument(4u, newId & 0xffffu);
        OutRef texture;
        MakeTexture(current.p, texture.Reset(), label.c_str(), 1);
        UnkRef shader;
        OutRef iface;
        // ORIGINAL-BUG: when the texture object has no such interface the shader stays empty and the calls below
        // dereference it (the original faults the same way).
        if (static_cast<cIGZUnknown *>(texture.p)->QueryInterface(nGZSceneGraph::cITextureImage::kIid, &iface.p)) {
            shader.Assign(static_cast<nGZSceneGraph::cITextureImage *>(iface.p)->GetImage());
        }
        Text bound;
        {
            std::string joined = name.str() + kSuffixTexture;
            bound.str().assign(joined);
        }
        ResolveKey(&bound.mText, bound.c_str(), lotGroupId, nullptr);
        {
            nGZSceneGraph::cISGResource *texResource = static_cast<nGZSceneGraph::cIImageData *>(shader.p)->GetResource();
            texResource->AssignAndSubmit(bound.c_str(), static_cast<cIGZUnknown *>(resource.p));
        }
        cIGZPersistResourceManager *manager = ResourceManager();
        {
            nGZSceneGraph::cISGResource *texResource = static_cast<nGZSceneGraph::cIImageData *>(shader.p)->GetResource();
            cIGZPersistResource *persistRes = texResource->GetPersistResource();
            const cGZPersistResourceKey key = persistRes->GetKey();
            manager->SaveResourceTo(persistRes, key, static_cast<cIGZPersistDBSegment *>(resource.p));
        }
        MaterialHandle titleTag(title.c_str());
        nGZSceneGraph::cIMaterialManager *registry = service->GetMaterialManager();
        const nGZSceneGraph::MaterialInfo info = registry->GetInfo(titleTag.v);
        UnkRef material(static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone());
        auto *matDef = static_cast<nGZSceneGraph::cIMaterialDefinition *>(material.p);
        matDef->SetProperty(kPropBaseTexture, label.c_str());
        matDef->SetProperty(kPropBaseTextureOn, kTextTrue);
        matDef->SetProperty(kPropRemove, kTextTrue);
        matDef->SetMaterialName(name.c_str());
        {
            MaterialHandle registered(static_cast<int32_t>(registry->AddMaterial(static_cast<cIGZUnknown *>(material.p), 2u)));
            materialTag.Assign(registered);
        }
        {
            std::string joined = name.str() + kSuffixMaterial;
            bound.str().assign(joined);
        }
        ResolveKey(&bound.mText, bound.c_str(), lotGroupId, nullptr);
        {
            nGZSceneGraph::cISGResource *matResource = matDef->GetResource();
            matResource->AssignAndSubmit(bound.c_str(), static_cast<cIGZUnknown *>(resource.p));
        }
        {
            nGZSceneGraph::cISGResource *matResource = matDef->GetResource();
            cIGZPersistResource *persistRes = matResource->GetPersistResource();
            const cGZPersistResourceKey key = persistRes->GetKey();
            manager->SaveResourceTo(persistRes, key, static_cast<cIGZPersistDBSegment *>(resource.p));
        }
        AssignText(text.mText, label.mText);
        selfObj->SetArgument(2u, 1u);
    } else {
        auto *broadcast = static_cast<nTSSG::cIVideoBroadcastManager *>(SGStateService()->GetVideoBroadcastManager());
        if (p->JobFlag(0)) {
            if (broadcast != nullptr) {
                broadcast->DetachReceiver(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(stackFrame->GetStackObjectId()))));
                if (!text.mText.IsEqual(kTvNone, 0xffffffffu, false)) {
                    nGZSceneGraph::cIMaterialManager *tables = service->GetMaterialManager();
                    // (the original builds and drops a text here when IsAvailable says yes)
                    if (!tables->IsAvailable(text.c_str()) && broadcast->HasChannel(text.c_str())) {
                        MaterialHandle screenTag(kTvScreen);
                        const nGZSceneGraph::MaterialInfo info = tables->GetInfo(screenTag.v);
                        UnkRef screen(static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone());
                        auto *screenDef = static_cast<nGZSceneGraph::cIMaterialDefinition *>(screen.p);
                        screenDef->SetProperty(kPropEachFrame, kTextTrue);
                        screenDef->SetProperty(kPropNotify, text.c_str());
                        screenDef->SetProperty(kPropAnimMode, kTextVideo);
                        screenDef->SetProperty(kPropLighting, kTextFalse);
                        screenDef->SetProperty(kPropBaseTexture, text.c_str());
                        screenDef->SetProperty(kPropBaseTextureOn, kTextTrue);
                        screenDef->SetMaterialName(text.c_str());
                        MaterialHandle registered(static_cast<int32_t>(tables->AddMaterial(static_cast<cIGZUnknown *>(screen.p), 2u)));
                        materialTag.Assign(registered);
                    }
                    broadcast->TuneReceiver(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(stackFrame->GetStackObjectId()))),
                                            text.c_str());
                }
            }
        } else {
            if (broadcast != nullptr) {
                broadcast->DetachReceiver(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(stackFrame->GetStackObjectId()))));
            }
        }
    }

    if (OptionSet(7)) {
        auto *seasons = static_cast<nTSSG::cISeasonManager *>(SGStateService()->GetSeasonManager());
        Text replaced;
        if (seasons != nullptr && seasons->SelectMaterialVariant(text.mText.AsInterface(), replaced.mText.AsInterface(), nullptr)) {
            AssignText(text.mText, replaced.mText);
        }
    }
    As<ifaces::cIObject>(component.get())->ApplyMaterialOverride(const_cast<char *>(text.c_str()), const_cast<char *>(extra.c_str()), 1u);
    targetObj->SetPhaseState(1u);
    return 1;
}
