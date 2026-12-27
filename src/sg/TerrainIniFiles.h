#pragma once
// The terrain ini framework nTSSG::cTerrain's parameter readers share (internal to src/sg/cTerrain*.cpp): the ini reader,
// the path list from the app option 0x0c4f28ba (the terrain ini paths), the walk from the last path to the first that
// points the ini at every existing file, and the read of one key's text. Used by ReadWaterRenderParameters 0x3b7c40
// (src/sg/cTerrainWater.cpp) and ReadCliffTunables 0x3b4380 (src/sg/cTerrainCliff.cpp): both build the same locals in
// the same order (the value string, the ini, the path string, the list) and destroy them in reverse.
#include "app/AppDebugger.h" // AllocateListNodes, ListHeader, DestroyStringListNodes
#include "app/AppInit.h"     // GetAppOptionList
#include "game/game.h"
#include "gz/cGZAny.h"              // GZString
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstdint>

namespace nTSSG {
namespace terrainini {

constexpr uint32_t kIniDirectories = 0x0c4f28ba; // the app option whose directory list holds the terrain ini paths

// A node of the list the app's option fills (a std::list<std::string> node, 0x20 bytes).
struct PathNode {
    PathNode *mNext;
    PathNode *mPrev;
    GZString mText;
};
static_assert(sizeof(PathNode) == 0x20, "PathNode: a std::list<std::string> node");

// The key's value as text in `value`: true (al) when the section has it. The key's string is built before the
// section's and destroyed after it.
inline bool ReadText(cRZIniFile *ini, const char *sectionName, const char *key, cRZString &value)
{
    cRZString keyText(key);
    cRZString section(sectionName);
    // Called directly (the reader is the caller's own cRZIniFile), like the original.
    const bool found = ini->cRZIniFile::GetString(*section.AsInterface(), *keyText.AsInterface(), value.AsInterface());
    return found;
}

// Points the ini at every existing path of the option's list, last to first, and calls readFile(ini, value) for each
// (so the first path's values win); `value` is the one string every key read lands in.
template <class ReadFile> void ForEachIniFile(ReadFile readFile)
{
    cRZString value;
    cRZIniFile ini;
    cRZString path;

    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<PathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kIniDirectories, &list, 1, 0,
                             0xffffffffu);
    if (sentinel->mNext != sentinel) {
        PathNode *cursor = sentinel;
        do {
            PathNode *const node = cursor->mPrev;
            path.mString.assign(node->mText.c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                ini.SetPath(*path.AsInterface());
                readFile(&ini, value);
            }
            cursor = node;
        } while (cursor != sentinel->mNext);
    }
    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

} // namespace terrainini
} // namespace nTSSG
