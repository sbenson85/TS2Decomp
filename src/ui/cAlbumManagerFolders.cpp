// nTSUI::cAlbumManager's storytelling folders: moving albums from the user's folder to their neighbourhood's, and renaming
// them after the neighbourhood's number.
#include "ui/cAlbumManager.h"

#include "app/cTSWinCheatConsole.h" // WriteTextFileLine
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZTextFile.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cAlbumManagerHelpers.h"

#include <list>
#include <map>
#include <string>
#include <vector>

namespace nTSUI {
using namespace album;
namespace {

// Moves a file the scan found into `directory`.
void MoveInto(const cRZString &directory, const ScannedFile &file)
{
    cRZFile::CopyPath(file.path, Joined(directory, file.name), 1);
    PathSetAttributes(&file.path, 2, true); // writable
    PathDelete(&file.path);
}

} // namespace

// ---- the storytelling folders ----

void cAlbumManager::CollectAlbumIds(std::set<uint32_t> *ids)
{
    ids->clear();
    cITSNeighborhoodInfo *const neighborhood = GameState()->GetNeighborhoodInfo();
    if (!neighborhood) return;
    ids->insert(uint32_t(neighborhood->GetNumber()));

    auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    if (!families) return;
    std::vector<int16_t, GZServiceAllocator<int16_t>> familyIds;
    families->GetFamilyIds(&familyIds);
    for (const int16_t familyId : familyIds) {
        cITSFamily *const family = families->GetFamily(familyId);
        if (!family) continue;
        if (const uint32_t id = family->GetUniqueId(0)) ids->insert(id);
    }
}

void cAlbumManager::MoveAlbumsToNeighborhood()
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighborhood || neighborhood->GetFlag0()) return; // moved before
    cITSNeighborhoodInfo *const info = GameState()->GetNeighborhoodInfo();
    if (!info) return;
    std::set<uint32_t> ids;
    CollectAlbumIds(&ids);

    cRZString directory;
    const cRZString filePrefix(*info->GetFilePrefix());
    if (!BuildNeighborhoodStorytellingPath(&filePrefix, &directory, true, -1)) return;
    DirectoryScan scan(&mUserDirectory, false, false, false);

    const cRZString pictures("*.jpg");
    scan.SetPattern(&pictures, true);
    for (uint32_t i = 0, count = scan.mCount; i < count; ++i) {
        const dscan::Entry &entry = *scan.EntryAt(i);
        if (!(entry.mKind & dscan::kFile)) continue;
        const ScannedFile file(entry);
        uint32_t id = 0;
        uint32_t index = 0;
        if (ParseImageFilename(&file.name, &id, &index) && ids.count(id)) MoveInto(directory, file);
    }
    const cRZString albums("*.xml");
    scan.SetPattern(&albums, true);
    for (uint32_t i = 0, count = scan.mCount; i < count; ++i) {
        const dscan::Entry &entry = *scan.EntryAt(i);
        if (!(entry.mKind & dscan::kFile)) continue;
        const ScannedFile file(entry);
        const uint32_t id = AlbumIdFromFilename(&file.name);
        if (id && ids.count(id)) MoveInto(directory, file);
    }
    neighborhood->SetFlag0();
}

void cAlbumManager::RenumberAlbums()
{
    auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    if (!neighborhoods) return;
    for (void *each = neighborhoods->First(); each; each = neighborhoods->Next()) {
        auto *const info = static_cast<cITSNeighborhoodInfo *>(each);
        if (info->GetKind() == 1) RenumberAlbum(info);
    }
}

void cAlbumManager::RenumberAlbum(cITSNeighborhoodInfo *info)
{
    if (!info) return;
    const cRZString filePrefix(*info->GetFilePrefix());
    if (filePrefix.IsEqual("Tutorial", false)) return;
    cRZString directory;
    BuildNeighborhoodStorytellingPath(&filePrefix, &directory, true, -1);
    DirectoryScan scan(&directory, false, false, false);
    const cRZString albums("*.album");
    scan.SetPattern(&albums, true);
    if (!scan.mCount) return;

    cRZString path;
    scan.EntryAt(0)->FullPath(&path);
    const uint32_t oldId = AlbumIdFromFilename(&path);
    if (!oldId) return;
    cRZFileName name(path);
    const uint32_t newId = uint32_t(info->GetNumber());
    const cRZString from = BuiltString([&](cRZString *out) { name.GetFullPath(out); });
    const cRZString newName = AlbumFilename(newId);
    name.SetFileName(&newName, false);
    const cRZString to = BuiltString([&](cRZString *out) { name.GetFullPath(out); });
    cRZFile::MovePath(from, to);
    RenameAlbumPictures(&filePrefix, oldId, newId);
}

void cAlbumManager::RenameAlbumPictures(const cIGZString *filePrefix, uint32_t oldId, uint32_t newId)
{
    if (oldId == newId) return;
    cRZString directory;
    BuildNeighborhoodStorytellingPath(filePrefix, &directory, true, -1);
    cRZFileName album(Joined(directory, AlbumFilename(newId)));
    if (!album.Exists()) return;

    std::map<std::string, cRZString> renames;
    DirectoryScan scan(&directory, false, false, false);
    const cRZString pictures("*.jpg");
    scan.SetPattern(&pictures, true);
    for (uint32_t i = 0, count = scan.mCount; i < count; ++i) {
        const ScannedFile file(*scan.EntryAt(i));
        uint32_t id = 0;
        uint32_t index = 0;
        if (!ParseImageFilename(&file.name, &id, &index) || id != oldId) continue;
        cRZString newName;
        const bool isSnapshot = file.name.StartsWith(cRZString("snapshot"), true);
        if (!(isSnapshot ? FormatSnapshotFilename : FormatThumbnailFilename)(newId, index, &newName, false)) continue;
        renames[file.name.mString].mString = newName.mString;
        cRZFile::MovePath(file.path, Joined(directory, newName));
    }
    renames[IdTag(oldId).mString].mString = IdTag(newId).mString;

    cRZTextFile text(BuiltString([&](cRZString *out) { album.GetFullPath(out); }));
    if (!text.Open(3, 2, 1)) return;
    std::list<cRZString> lines;
    cRZString line;
    while (text.ReadLine(line)) lines.push_back(line);
    text.SetLength(0);
    for (cRZString &each : lines) {
        ApplyRenames(each, renames);
        appdebugger::WriteTextFileLine(&text, each);
    }
    text.Close();
}

} // namespace nTSUI
