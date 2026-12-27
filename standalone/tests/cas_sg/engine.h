#pragma once
// golden_cas_sg: what the engine's classes ask of the program around them. The framework, the settings, the event
// system, the resource manager, the string pool, the render groups, the vertex formats and the skin catalogue are the
// engine's own; the stand-ins are the scene-graph system (which would bring the renderer), its material and texture
// managers, the graphics system (which would bring Direct3D) and the persist system's first face.
#include "core/harness.h"

#include "lot_world_load.h"

#include "cas/cTSSkinCatalog.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cVertexFormat.h"
#include "sg/cMaterialManager.h"
#include "sg/cRenderGroupManager.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cStringPool.h"
#include "sg/cTextureManager.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace golden {

// Eight hexadecimal digits, for the values that read best so.
inline std::string Word(uint32_t value)
{
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", value);
    return text;
}
inline std::string KeyWords(const cGZPersistResourceKey &key)
{
    uint32_t words[4];
    static_assert(sizeof words == sizeof key);
    std::memcpy(words, &key, sizeof key);
    return Word(words[0]) + " " + Word(words[1]) + " " + Word(words[2]) + " " + Word(words[3]);
}

// The persist system, of which the CAS entries ask for the resource manager and then do not use it.
class PersistSystem final : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9af5e924;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    virtual void *GetResourceManager() { return nullptr; } // slot 3
};

// What the renderer's managers are to a resource: a number per name, with the count of those who hold it.
class NameTable {
public:
    uint32_t NumberOf(const char *name)
    {
        for (size_t i = 0; i < mEntries.size(); ++i)
            if (mEntries[i].name == name) return static_cast<uint32_t>(i);
        mEntries.push_back({name, 0});
        return static_cast<uint32_t>(mEntries.size() - 1);
    }
    void Count(uint32_t number, int32_t by)
    {
        if (number < mEntries.size()) mEntries[number].references += by;
    }
    const char *NameOf(uint32_t number) const
    {
        return number < mEntries.size() ? mEntries[number].name.c_str() : nullptr;
    }
    int32_t References(const std::string &name) const
    {
        for (const Entry &entry : mEntries)
            if (entry.name == name) return entry.references;
        return 0;
    }

private:
    struct Entry {
        std::string name;
        int32_t references;
    };
    std::vector<Entry> mEntries;
};
// Neither manager sends or gets an event here; the cell is where the template keeps the event system.
template <class Traits> struct ManagerTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell()
    {
        static nGZEvent::cIConnectionManager *cell = nullptr;
        return cell;
    }
    static nGZEvent::cEventAttributeMap *Registry() { return Traits::Registry(); }
};

class Textures final
    : public nGZEvent::cAbstractBehaviorTypeST<nGZSceneGraph::cITextureManager,
                                               ManagerTraits<nGZSceneGraph::cTextureManagerBehaviorTraits>> {
public:
    int32_t References(const std::string &name) const { return mNames.References(name); }

    uint32_t FindOrLoad(const char *name) override { return mNames.NumberOf(name); }
    void AddRefId(uint32_t id) override { mNames.Count(id, 1); }
    void ReleaseId(uint32_t id) override { mNames.Count(id, -1); }
    nGZSceneGraph::TextureInfo GetInfo(uint32_t id) override
    {
        nGZSceneGraph::TextureInfo info{};
        info.name = mNames.NameOf(id);
        return info;
    }

    void Start() override {}
    void Shutdown() override {}
    uint32_t Add(cIGZUnknown *, const char *, uint32_t) override { lotworld::Unexpected("Add"); }
    void ReloadStale() override { lotworld::Unexpected("ReloadStale"); }
    void SetFilterParams(uint32_t, uint32_t, float) override { lotworld::Unexpected("SetFilterParams"); }
    cIGZUnknown *GetTexture(uint32_t) override { lotworld::Unexpected("GetTexture"); }
    bool Has(const char *) override { lotworld::Unexpected("Has"); }
    nGZSceneGraph::TextureFilterParams GetFilterParams() override { lotworld::Unexpected("GetFilterParams"); }
    void SamplerStates(void *, void *, cIGZUnknown *) override { lotworld::Unexpected("SamplerStates"); }
    nGZSceneGraph::TextureRange Range() override { lotworld::Unexpected("Range"); }

private:
    NameTable mNames;
};

class Materials final
    : public nGZEvent::cAbstractBehaviorTypeST<nGZSceneGraph::cIMaterialManager,
                                               ManagerTraits<nGZSceneGraph::cMaterialManagerBehaviorTraits>> {
public:
    int32_t References(const std::string &name) const { return mNames.References(name); }

    uint32_t FindOrLoad(const char *name) override { return mNames.NumberOf(name); }
    void AddRefIndex(int32_t index) override { mNames.Count(static_cast<uint32_t>(index), 1); }
    void ReleaseIndex(int32_t index) override { mNames.Count(static_cast<uint32_t>(index), -1); }
    nGZSceneGraph::MaterialInfo GetInfo(int32_t index) override
    {
        nGZSceneGraph::MaterialInfo info{};
        info.name = mNames.NameOf(static_cast<uint32_t>(index));
        return info;
    }

    void Start() override {}
    void Shutdown() override {}
    void OnTick() override {}
    void FlushPending() override {}
    cIGZUnknown *GetVariant(uint32_t, const uint32_t *, uint32_t, uint32_t, uint32_t) override
    {
        lotworld::Unexpected("GetVariant");
    }
    uint32_t AddMaterial(cIGZUnknown *, uint32_t) override { lotworld::Unexpected("AddMaterial"); }
    void ReloadAll(const char *, uint32_t) override { lotworld::Unexpected("ReloadAll"); }
    void Reset(const char *, uint32_t) override { lotworld::Unexpected("Reset"); }
    uint32_t Register(cIGZUnknown *, uint32_t, void **) override { lotworld::Unexpected("Register"); }
    void Unregister(cIGZUnknown *) override { lotworld::Unexpected("Unregister"); }
    void MarkAllStale() override { lotworld::Unexpected("MarkAllStale"); }
    void LoadStale() override { lotworld::Unexpected("LoadStale"); }
    void ReloadMaterialType(const char *) override { lotworld::Unexpected("ReloadMaterialType"); }
    bool IsLoaded(const char *) override { lotworld::Unexpected("IsLoaded"); }
    bool IsAvailable(const char *) override { lotworld::Unexpected("IsAvailable"); }
    nGZSceneGraph::MaterialRange EntryRange() override { lotworld::Unexpected("EntryRange"); }
    nGZSceneGraph::MaterialRange VariantRange(uint32_t) override { lotworld::Unexpected("VariantRange"); }
    nGZSceneGraph::MaterialRange ListenerRange() override { lotworld::Unexpected("ListenerRange"); }
    nGZSceneGraph::MaterialInfo GetInfoByName(const char *) override { lotworld::Unexpected("GetInfoByName"); }

private:
    NameTable mNames;
};

class SceneGraph final : public nGZSceneGraph::cISceneGraphSystem {
public:
    SceneGraph() : mRenderGroups(new nGZSceneGraph::cRenderGroupManager)
    {
        mRenderGroups->AddRef();
        mMaterials.AddRef();
        mTextures.AddRef();
    }

    Materials &GetMaterials() { return mMaterials; }
    Textures &GetTextures() { return mTextures; }
    nGZSceneGraph::cRenderGroupManager &Groups() { return *mRenderGroups; }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    nGZSceneGraph::cSceneNodeRange GetSceneNodes() override { lotworld::Unexpected("GetSceneNodes"); }
    nGZSceneGraph::cISceneGraphFactory *GetFactory() override { lotworld::Unexpected("GetFactory"); }
    // The callers know all three by their interfaces only.
    nGZSceneGraph::cMaterialManager *GetMaterialManager() override
    {
        return reinterpret_cast<nGZSceneGraph::cMaterialManager *>(
            static_cast<nGZSceneGraph::cIMaterialManager *>(&mMaterials));
    }
    nGZSceneGraph::cTextureManager *GetTextureManager() override
    {
        return reinterpret_cast<nGZSceneGraph::cTextureManager *>(
            static_cast<nGZSceneGraph::cITextureManager *>(&mTextures));
    }
    nGZSceneGraph::cIRenderGroupManager *GetRenderGroups() override
    {
        return reinterpret_cast<nGZSceneGraph::cIRenderGroupManager *>(
            static_cast<nGZSceneGraph::cIRenderGroupRegistry *>(mRenderGroups));
    }
    nGZSceneGraph::cStringPool *GetStringPool() override { return nGZSceneGraph::cStringPool::Instance(); }
    nGZSceneGraph::cIDisplayList *GetDisplayList() override { lotworld::Unexpected("GetDisplayList"); }
    nGZCommandParser::cIFileParser *GetFileParser() override { lotworld::Unexpected("GetFileParser"); }
    nGZSceneGraph::cIMaterialParser *GetMaterialParser() override { lotworld::Unexpected("GetMaterialParser"); }
    nGZSceneGraph::cILODLevelsStore *GetLODLevels() override { lotworld::Unexpected("GetLODLevels"); }

private:
    Materials mMaterials;
    Textures mTextures;
    nGZSceneGraph::cRenderGroupManager *const mRenderGroups;
};

// The graphics system of a machine that has no device.
class Graphics final
    : public nGZEvent::cAbstractBehaviorTypeST<nGZGraphic4::cIGraphicSystemDX,
                                               ManagerTraits<nGZGraphic4::cGraphicSystemDXBehaviorTraits>> {
public:
    Graphics() { AddRef(); } // the framework has it, not whoever holds it last

    int32_t GetCurrentDevice() override { return -1; }
    void *GetVertexFormatsManager() override { return static_cast<nGZGraphic4::cIVertexFormatsManager *>(&mFormats); }

    void SetCurrentDevice(int32_t) override { lotworld::Unexpected("SetCurrentDevice"); }
    void *GetPixelFormatsManager() override { lotworld::Unexpected("GetPixelFormatsManager"); }
    void *GetVertexDeclarationsManager() override { lotworld::Unexpected("GetVertexDeclarationsManager"); }
    void *GetShaderProgramsManager() override { lotworld::Unexpected("GetShaderProgramsManager"); }
    void *GetImageManip() override { lotworld::Unexpected("GetImageManip"); }
    int32_t FindWindowDevice() override { lotworld::Unexpected("FindWindowDevice"); }
    uint32_t GetDeviceCount() override { lotworld::Unexpected("GetDeviceCount"); }
    nGZGraphic4::cDeviceDX *GetDevice(uint32_t) override { lotworld::Unexpected("GetDevice"); }
    IDirect3D9 *GetDirect3D(uint32_t) override { lotworld::Unexpected("GetDirect3D"); }
    bool HasDirect3D(uint32_t) override { lotworld::Unexpected("HasDirect3D"); }
    void *UnidentifiedDeclarationsManagerGetter() override
    {
        lotworld::Unexpected("UnidentifiedDeclarationsManagerGetter");
    }
    nGZGraphic4::cPaletteEntry *GetPalette() override { lotworld::Unexpected("GetPalette"); }
    IDirect3DDevice9 *GetNullDevice() override { lotworld::Unexpected("GetNullDevice"); }
    const char *GetErrorString(long) override { lotworld::Unexpected("GetErrorString"); }
    long CreateMeshFVF(uint32_t, uint32_t, uint32_t, uint32_t, IDirect3DDevice9 *, void **) override
    {
        lotworld::Unexpected("CreateMeshFVF");
    }
    long OptimizeFaces(const void *, uint32_t, uint32_t, int32_t, uint32_t *) override
    {
        lotworld::Unexpected("OptimizeFaces");
    }
    long OptimizeVertices(const void *, uint32_t, uint32_t, int32_t, uint32_t *) override
    {
        lotworld::Unexpected("OptimizeVertices");
    }

private:
    nGZGraphic4::cVertexFormatsManager mFormats;
};

class EngineFramework final : public lotworld::Framework {
public:
    static constexpr uint32_t kGraphicSystemId = nGZSceneGraph::cMaterialManager::kGraphicSystemId;

    explicit EngineFramework(const lotworld::ClassMaker &makeClass)
        : lotworld::Framework(makeClass), mCatalog(new nTSCASCore::cTSSkinCatalog)
    {
        mResources.AddRef();
        static_cast<nTSCASCore::cITSSkinCatalog *>(mCatalog)->AddRef();
    }

    SceneGraph &Graph() { return mSceneGraph; }
    cGZPersistResourceManager &Resources() { return mResources; }
    nTSCASCore::cTSSkinCatalog &Catalog() { return *mCatalog; }

    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        switch (serviceId) {
        case cGZPersistResourceManager::kServiceId:
            if (iid == PersistSystem::kIid) return *ppv = &mPersist, true;
            return mResources.QueryInterface(iid, ppv);
        case nGZSceneGraph::cSceneGraphSystem::kServiceId:
            if (iid != SceneGraph::kIid) return false;
            *ppv = static_cast<nGZSceneGraph::cISceneGraphSystem *>(&mSceneGraph);
            return true;
        case kGraphicSystemId:
            mGraphics.AddRef();
            *ppv = static_cast<nGZGraphic4::cIGraphicSystemDX *>(&mGraphics);
            return true;
        case nTSCASCore::cTSSkinCatalog::kServiceId:
            if (iid != nTSCASCore::cTSSkinCatalog::kIid) return false;
            static_cast<nTSCASCore::cITSSkinCatalog *>(mCatalog)->AddRef();
            *ppv = static_cast<nTSCASCore::cITSSkinCatalog *>(mCatalog);
            return true;
        default: return lotworld::Framework::GetSystemService(serviceId, iid, ppv);
        }
    }

private:
    cGZPersistResourceManager mResources;
    PersistSystem mPersist;
    SceneGraph mSceneGraph;
    nTSCASCore::cTSSkinCatalog *const mCatalog;
    Graphics mGraphics;
};

// The running engine, for the length of main.
class Engine {
public:
    static Engine &Get() { return *Current(); }

    explicit Engine(const lotworld::ClassMaker &makeClass) : mFramework(makeClass), mGlobals(mFramework)
    {
        Current() = this;
    }
    ~Engine() { Current() = nullptr; }
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    EngineFramework &GetFramework() { return mFramework; }

    bool Start()
    {
        mSettings = new cGZPropertyManagerString;
        if (!AddService(nGZEvent::cEventSystemService::Create()) || !AddService(cGZMessageServer2::Create()) ||
            !AddService(mSettings))
            return false;
        nGZSceneGraph::cStringPool::Instance()->Init();
        SetSetting("systemSpecifiedPreferredLOD", 0);
        SetSetting("imageDataSizeReductionOnLoad", 0);
        SetSwitch("ignoreImageDataSizeReductionOnLoad", false);
        SetSwitch("geomCheckGeomDataIntegrity", false);
        SetSwitch("skipTangentsInVertexData", false);
        return true;
    }

    void SetSetting(const char *name, uint32_t value)
    {
        const GZServiceString key(name);
        gz::AnyUint32 any(value);
        static_cast<cIGZPropertySetString *>(mSettings)->SetProperty(&key, &any);
    }
    void SetSwitch(const char *name, bool on)
    {
        const GZServiceString key(name);
        gz::AnyBoolean any(on);
        static_cast<cIGZPropertySetString *>(mSettings)->SetProperty(&key, &any);
    }

private:
    static Engine *&Current()
    {
        static Engine *engine = nullptr;
        return engine;
    }
    template <class Service> bool AddService(Service *object)
    {
        void *face = nullptr;
        if (!object->QueryInterface(cIGZSystemService::kIID, &face) || !face) return false;
        auto *const service = static_cast<cIGZSystemService *>(face);
        if (!mFramework.AddSystemService(service) || !service->Init()) return false;
        service->SetServiceRunning(true);
        return true;
    }

    EngineFramework mFramework;
    lotworld::FrameworkGlobals mGlobals;
    cGZPropertyManagerString *mSettings = nullptr;
};

} // namespace golden
