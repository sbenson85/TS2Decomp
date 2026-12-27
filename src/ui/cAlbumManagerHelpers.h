#pragma once
// What nTSUI::cAlbumManager's source files share (cAlbumManager*.cpp):
// the game state, the paths of the storytelling folders and the texts of the string tables.
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/DirectoryScan.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSString.h"
#include "ui/cTSAlbumLoader.h" // FormatAlbumFilename
#include "ui/cTSMainToolbar.h"

#include <cstdint>

namespace nTSUI::album {

constexpr uint32_t kStringGroup = 0x7fa7dc7c;

// Game modes (cITSGameStateController::GetModeId).
constexpr uint32_t kLotMode = 0x0bea28c2;
constexpr uint32_t kNeighborhoodMode = 0xabea28c7;

inline cITSGameStateController *GameState() { return As<cITSGameStateController>(GetGameStateController()); }

inline cITSGameStateController *GlobalGameState()
{
    return As<cITSGameStateController>(TSGlobals()->GetGameStateController());
}

inline cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// A string that `build` constructs in the raw memory it is given, as the shared file name helpers do.
template <class Build> cRZString BuiltString(Build build)
{
    cRZString text;
    text.Destruct();
    build(&text);
    return text;
}

inline cRZString AlbumFilename(uint32_t id)
{
    return BuiltString([id](cRZString *out) { FormatAlbumFilename(out, id); });
}

inline cRZString Joined(const cRZString &directory, const cRZString &name)
{
    return cRZString(directory.mString + name.mString);
}

inline cRZString Joined(const cRZString &directory, const char *name) { return cRZString(directory.mString + name); }

// The path of a file a directory scan found, and its name without the directory.
struct ScannedFile {
    cRZString path;
    cRZString name;

    explicit ScannedFile(const dscan::Entry &file)
    {
        file.FullPath(&path);
        cRZFileName parts(path);
        name.mString = BuiltString([&](cRZString *out) { parts.GetFileName(out); }).mString;
    }
};

// A text of the game's string tables.
struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry) { Construct(table, entry, kStringGroup, kStringTableType); }
    const char *ToChar() const { return mString.ToChar(); }
};

// Replaces each key of `renames` (a map from text to the text it becomes) in `line`, whatever its case. The replacement
// overwrites as many bytes as it has: the names and tags the game writes keep their length.
template <class RenameMap> void ApplyRenames(cRZString &line, const RenameMap &renames)
{
    for (const auto &[key, replacement] : renames) {
        const cRZString from(key);
        if (from.IsEqual(replacement, false)) continue;
        const uint32_t length = replacement.Strlen();
        for (int32_t at = 0; (at = line.Find(from, uint32_t(at), false)) != -1; at += int32_t(length)) {
            line.Replace(uint32_t(at), replacement.ToChar(), length);
        }
    }
}

// The album's id as its file has it.
inline cRZString IdTag(uint32_t id)
{
    cRZString tag;
    tag.Sprintf("<%s>0x%08lx</%s>", "ID", id, "ID");
    return tag;
}

} // namespace nTSUI::album
