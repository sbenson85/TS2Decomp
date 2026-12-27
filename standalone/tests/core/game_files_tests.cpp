// Tests on an installed game's own packages (--game-dir): everything is read, nothing is written there. They check the
// classes against files the game's makers wrote, and hold none of those files' contents.
#include "harness.h"
#include "package.h"
#include "tree_bytes.h"

namespace golden {
namespace {

std::filesystem::path gGameDir;

// The base game's objects: TSData is in the folder itself, or in the base game's folder next to the expansions'.
std::filesystem::path ObjectsPackage()
{
    const std::filesystem::path inside = std::filesystem::path("TSData") / "Res" / "Objects" / "objects.package";
    for (const char *const base : {"", "Base"}) {
        const std::filesystem::path path = gGameDir / base / inside;
        if (std::filesystem::exists(path)) return path;
    }
    return {};
}

// Every behavior tree of the game reads, and what we write of it reads back to the same bytes.
void BehaviorTrees(Test &t)
{
    constexpr uint32_t kTreeType = 0x42484156;
    constexpr uint32_t kFewestTrees = 17000; // the base game has 17274
    const std::filesystem::path path = ObjectsPackage();
    if (!t.True("objects.package is in the folder", !path.empty())) return;
    const Package package(path.string(), Package::Access::kRead);
    if (!t.True("open objects.package", package.IsOpen())) return;

    cIGZPersistResourceKeyList keys;
    package.Segment().GetResourceKeyList(&keys, nullptr);
    uint32_t trees = 0, unread = 0, changed = 0;
    for (const cGZPersistResourceKey &key : keys) {
        if (key.type != kTreeType) continue;
        ++trees;
        const TreePointer tree = NewTree(), again = NewTree();
        if (!ReadTree(*tree, package.Read(key))) {
            ++unread;
            continue;
        }
        const std::vector<uint8_t> written = TreeBytes(*tree);
        if (!ReadTree(*again, written) || TreeBytes(*again) != written) ++changed;
    }
    t.True("the package has the base game's trees", trees >= kFewestTrees);
    t.Equal("trees that do not read", unread, 0);
    t.Equal("trees that change when written and read again", changed, 0);
}

} // namespace

Area GameFilesTests(const std::filesystem::path &gameDir)
{
    gGameDir = gameDir;
    return {"The game's files", {{"every behavior tree of objects.package", &BehaviorTrees}}};
}

} // namespace golden
