// nTSSG::cLightingManager, the lighting files' loading (lane 261110r, scenegraph LG3c rest): ReadLightingResources
// 0x2d0ae0 and slot 5 LoadLightingFiles 0x2df8a0. See sg/cLightingManager.h.
//
// Still the game's: nothing (the mask getter 0xb39360 is the constant 0x20000; the lists' and the allocator service's
// helpers are ours).
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>
#include <vector>
#include "ifaces/cITSPersistSystem.h"

namespace nTSSG {

namespace {

constexpr uint32_t kLightingPaths = 0x6c9f7a1f;  // the app option listing the lighting script directories
constexpr uint32_t kScriptType = 0xadee8d84;     // the resource type of the lighting scripts
constexpr uint32_t kPathMask = 0x20000;          // 0xb39360's answer: the option's mask word
constexpr uint32_t kRequired = 5;                // the flags every script file is added with (required, watched)

// A node of the app option's list of strings (see cLightingManagerLife.cpp's).
struct PathNode {
    PathNode *mNext;
    PathNode *mPrev;
    GZString mText;
};
static_assert(sizeof(PathNode) == 0x20, "PathNode: a std::list<std::string> node");

// The persist system's resource manager (the cached service 0xb390c0). The generated interface only knows the result as
// an opaque class, hence the cast.
cIGZPersistResourceManager *ResourceManager()
{
    auto *const system = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    return reinterpret_cast<cIGZPersistResourceManager *>(system->GetResourceManager());
}

// The existing paths of the list go to the file parser as required files, last path first (the loop stops once the first
// node has been read). The manager's file parser word is read again for every file (the existence check may run code that
// changes it), so it is passed as the word's address.
void AddExistingFiles(nGZCommandParser::cIFileParser *const *parserSlot, PathNode *sentinel)
{
    if (sentinel->mNext == sentinel) return;
    PathNode *cursor = sentinel;
    do {
        PathNode *const node = cursor->mPrev;
        cRZString path(node->mText.c_str());
        if (cRZFile::PathExists(*path.AsInterface())) (*parserSlot)->AddFile(path.mString.c_str(), kRequired);
        cursor = node;
    } while (cursor != sentinel->mNext);
}

} // namespace

void cLightingManager::ReadLightingResources(cLightingKeyList *keys)
{
    cIGZPersistResourceManager *const manager = ResourceManager();
    nGZCommandParser::cIBaseParser *const parser = mFileParser->GetParser(); // receiver: nGZCommandParser::cIFileParser
    if (parser) parser->AddRef(); // the parser's cIGZUnknown, its virtual base
    if (parser) {
        std::vector<char> buffer;
        const uint32_t count = static_cast<uint32_t>(keys->size());
        for (uint32_t i = 0; i < count; ++i) {
            const cLightingKey &key = (*keys)[i];
            if (key.type != kScriptType) continue;
            ::cIGZPersistDBRecord *resource = nullptr;
            if (manager->OpenRecord(key, &resource, 0)) {
                const uint32_t size = resource->GetSize();
                buffer.resize(size + 1);
                if (static_cast<uint8_t>(resource->ReadBytes(buffer.data(), size))) { // the low byte is tested
                    ::cIGZPersistDBSegment *segment = nullptr;
                    manager->FindSegmentWithKey(key, &segment); // the answer is not used
                    if (segment) {
                        cRZString text;
                        segment->GetPath(*text.AsInterface());
                        parser->RunText(buffer.data(), size, text.mString.c_str());
                    }
                    if (segment) segment->Release();
                }
                resource->Close();
                buffer.clear();
            }
            if (resource) resource->Release();
        }
    }
    if (parser) parser->Release();
}

void cLightingManager::LoadLightingFiles()
{
    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<PathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kLightingPaths, &list, 1, 0, ~kPathMask);
    AddExistingFiles(&mFileParser, sentinel);
    appinit::GetAppOptionList(kLightingPaths, &list, 1, 0, kPathMask);
    AddExistingFiles(&mFileParser, sentinel);
    mFileParser->RunFiles(); // receiver: nGZCommandParser::cIFileParser
    {
        cLightingKeyList keys; // freed before the path list
        ResourceManager()->GetResourceKeyListOfType(&keys, kScriptType);
        ReadLightingResources(&keys);
    }
    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

} // namespace nTSSG
