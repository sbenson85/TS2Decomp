// nTSSG::cTSSGSystem::PreloadConfigAssets (0x252490, lane 261213o): first-time lot load asset preloader.
#include "sg/cTSSGSystem.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSSimOutfitData.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/SGUtilities.h"
#include "sg/cConfigParserState.h"
#include "sg/cResourceNode.h"
#include "ts/cTSObjectFileRef.h"

#include <cstring>
#include <string>

namespace nTSSG {

namespace {

constexpr uint32_t kCresResourceType = 0xe519c933u;
constexpr uint32_t kCresResourceIid = 0xe519c92cu;
constexpr uint32_t kSimOutfitResourceType = 0xac598eacu;
constexpr uint32_t kSimOutfitIid = 0xac598ea8u;

bool StartsWith(const std::string &text, const char *prefix, size_t len)
{
    return text.size() >= len && text.compare(0, len, prefix, len) == 0;
}

bool EndsWith(const std::string &text, const char *suffix, size_t len)
{
    return text.size() >= len && text.compare(text.size() - len, len, suffix, len) == 0;
}

std::string SplitFirst(std::string &text, char delimiter)
{
    const size_t pos = text.find(delimiter);
    if (pos == std::string::npos) {
        std::string out = std::move(text);
        text.clear();
        return out;
    }
    std::string out = text.substr(0, pos);
    text.erase(0, pos + 1);
    return out;
}

template <class T> struct ScopedComRef {
    T *ptr = nullptr;
    ScopedComRef() = default;
    ScopedComRef(const ScopedComRef &) = delete;
    ScopedComRef &operator=(const ScopedComRef &) = delete;
    ~ScopedComRef() { Reset(); }
    void Reset()
    {
        if (T *old = ptr) {
            ptr = nullptr;
            old->Release();
        }
    }
};

} // namespace

void cTSSGSystem::PreloadConfigAssets()
{
    if (!mParserTarget) return;

    RZFramework()->CommandLine();

    for (const cRZString *it = mParserTarget->mPreloadTextures.mFirst; it != mParserTarget->mPreloadTextures.mLast;
         ++it) {
        nGZSceneGraph::cTextureHandle handle;
        handle.InitFromName(it->ToChar());
        mEntryHandles.push_back(handle);
    }

    ScopedComRef<nGZSceneGraph::cIResourceNode> loadedNode;

    for (const cRZString *it = mParserTarget->mPreloadSkins.mFirst; it != mParserTarget->mPreloadSkins.mLast; ++it) {
        std::string spec(it->ToChar());
        if (StartsWith(spec, "skin=", 5)) spec.erase(0, 5);

        std::string skinName = SplitFirst(spec, ',');
        if (!EndsWith(skinName, "_cres", 5)) skinName += "_cres";

        StringKeyParser::Result key{};
        StringKeyParser::ParseKey(&key, skinName.c_str(), kCresResourceType, nullptr);

        auto *resMgr = static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
        loadedNode.Reset();
        void *rawLoaded = nullptr;
        if (resMgr->GetResource(&key, kCresResourceIid, &rawLoaded, 0, 0) != 0) {
            loadedNode.ptr = static_cast<nGZSceneGraph::cIResourceNode *>(rawLoaded);
            ScopedComRef<nGZSceneGraph::cIResourceNode> clonedNode;
            void *rawCloned = nullptr;
            loadedNode.ptr->Clone(1, kCresResourceIid, &rawCloned, nullptr);
            clonedNode.ptr = static_cast<nGZSceneGraph::cIResourceNode *>(rawCloned);

            std::string baseName = skinName;
            if (EndsWith(baseName, "_cres", 5)) baseName.resize(baseName.size() - 5);

            const uint32_t word = clonedNode.ptr->UnidentifiedSlot64();
            nGZSceneGraph::cISkinExtension *skin =
                nGZSceneGraph::AddSkinExtension(clonedNode.ptr, baseName.c_str(), word, -1);

            if (skin) {
                while (!spec.empty()) {
                    std::string token = SplitFirst(spec, ',');
                    if (_strnicmp(token.c_str(), "mat-", 4) == 0 || _strnicmp(token.c_str(), "mat=", 4) == 0) {
                        token.erase(0, 4);
                        std::string subset;
                        const char *subsetName = nullptr;
                        if (token.find('=') != std::string::npos) {
                            subset = SplitFirst(token, '=');
                            subsetName = subset.c_str();
                        }
                        nGZSceneGraph::RebindSkin(skin, token.c_str(), subsetName);
                    }
                }
            }

            nGZSceneGraph::cISGResource *resource = clonedNode.ptr->GetResource();
            if (resource) resource->AddRef();
            mHeldObjects.push_back(resource);
        }
    }

    for (cRZString *it = mParserTarget->mPrecompositeUsers.mFirst; it != mParserTarget->mPrecompositeUsers.mLast;
         ++it) {
        ScopedComRef<cITSObjectFileRef> fileRef;
        void *rawFileRef = nullptr;
        GZCOM()->GetClassObject(cTSObjectFileRef::kClassId, cITSObjectFileRef::kIid, &rawFileRef);
        fileRef.ptr = static_cast<cITSObjectFileRef *>(rawFileRef);
        fileRef.ptr->BindFile(it, 4);

        const StringKeyParser::Result outfitKey{kSimOutfitResourceType, fileRef.ptr->GetGroup(), 1, 0};
        ScopedComRef<ifaces::cITSSimOutfitData> outfit;
        auto *persist = static_cast<ifaces::cITSPersistSystem *>(mPersistService.mObject);
        void *rawOutfit = nullptr;
        if (persist->GetResource(reinterpret_cast<const Key16 *>(&outfitKey), kSimOutfitIid, &rawOutfit, 0, 0) != 0) {
            outfit.ptr = static_cast<ifaces::cITSSimOutfitData *>(rawOutfit);
            ScopedComRef<cIGZUnknown> context;
            void *rawContext = nullptr;
            outfit.ptr->CreatePrecompositeContext(&rawContext);
            context.ptr = static_cast<cIGZUnknown *>(rawContext);
            for (uint32_t i = 0, bit = 1u; i < 13; ++i, bit <<= 1) {
                if (bit != 0x80u && bit != 0x800u) outfit.ptr->PrecompositeLayer(context.ptr, bit, 0, 1, 0);
            }
        }
        fileRef.ptr->Close(false);
    }
}

} // namespace nTSSG
