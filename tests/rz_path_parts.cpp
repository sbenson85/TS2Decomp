// Differential tests for the path parts (lane 261203q): ExtensionOf (0x1c1e0e), FileNameOf (0x1c1ea9), MakePathText
// (0x1c27d2) and JoinPath (0x1c2732). The originals' strings allocate through the image's operator new/delete, stood in
// by the host heap on the original's side; each side splits with its own SplitPath (0x1c3a97).
#include "difftest.h"
#include "code_patch.h"
#include "game/game.h"
#include "rz/PathFileOps.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

void *__cdecl HostNew(size_t n) { return ::operator new(n); }
void __cdecl HostDelete(void *p, size_t) { ::operator delete(p); }

struct HostHeap {
    shape::CodePatch imageNew{0x824632, reinterpret_cast<const void *>(&HostNew)};
    shape::CodePatch imageDelete{0x824624, reinterpret_cast<const void *>(&HostDelete)};
};

struct Str {
    alignas(8) unsigned char raw[sizeof(cRZString)];
    cRZString *s;
    explicit Str(const char *text)
    {
        s = reinterpret_cast<cRZString *>(raw);
        s->Construct(text);
    }
    ~Str() { s->Destruct(); }
    Str(const Str &) = delete;
    Str &operator=(const Str &) = delete;
};

// The paths both split tests take: separators of both kinds, drives, dots in directories, no name, no extension, several
// dots, and parts past the 255-character limit SplitPath cuts at.
std::vector<std::string> SamplePaths()
{
    std::vector<std::string> paths = {
        "",
        "a",
        "a.b",
        ".hidden",
        "name.",
        "..",
        "dir\\file.ext",
        "C:\\dir/sub\\name.tar.gz",
        "D:file.package",
        "x:",
        "dir.d\\noext",
        "dir.d/",
        "\\\\server\\share\\f.txt",
        "a/b/c.d/e",
        "Downloads\\Hair_Long_Name_With_Many_Words.package",
    };
    paths.push_back(std::string(300, 'n') + ".ext");
    paths.push_back("dir\\short." + std::string(300, 'e'));
    paths.push_back(std::string(280, 'd') + "\\file.txt");
    return paths;
}

using ExtensionFn = uint32_t(__cdecl *)(const cIGZString *, cIGZString *);
using FileNameFn = uint32_t(__cdecl *)(const cIGZString *, cIGZString *, uint32_t);
using MakePathFn = void(__cdecl *)(char *, const char *, const char *, const char *, const char *);
using JoinFn = void(__cdecl *)(cRZString *, const cRZString *, const cRZString *, const cRZString *, const cRZString *);

} // namespace

DIFF_TEST(PathParts_Extension, 0x1c1e0e)
{
    auto orig = ctx.Original<ExtensionFn>(0x1c1e0e);
    HostHeap heap;
    int found = 0, none = 0;
    for (const std::string &p : SamplePaths()) {
        Str path(p.c_str());
        Str a("untouched"), b("untouched");
        const bool ra = (orig(path.s->AsInterface(), a.s->AsInterface()) & 0xff) != 0;
        const bool rb = ExtensionOf(path.s->AsInterface(), b.s->AsInterface());
        if (ra != rb) ctx.Fail("'%.40s': original %d, ours %d", p.c_str(), ra, rb);
        if (a.s->mString != b.s->mString) ctx.Fail("'%.40s': original '%.40s', ours '%.40s'", p.c_str(), a.s->mString.c_str(), b.s->mString.c_str());
        if (path.s->mString != p) ctx.Fail("'%.40s': the path changed", p.c_str());
        (ra ? found : none)++;
    }
    if (found < 8 || none < 4) ctx.Fail("setup reaches too little (%d found, %d none)", found, none);
}

DIFF_TEST(PathParts_FileName, 0x1c1ea9)
{
    auto orig = ctx.Original<FileNameFn>(0x1c1ea9);
    auto ours = reinterpret_cast<FileNameFn>(&FileNameOf);
    HostHeap heap;
    int found = 0, none = 0;
    // The flag is a bool: only its low byte counts (the junk above it must not turn it on).
    for (uint32_t flag : {0u, 1u, 0x100u, 0xffffff01u, 0xabcd00u}) {
        for (const std::string &p : SamplePaths()) {
            Str path(p.c_str());
            Str a("untouched"), b("untouched");
            const bool ra = (orig(path.s->AsInterface(), a.s->AsInterface(), flag) & 0xff) != 0;
            const bool rb = (ours(path.s->AsInterface(), b.s->AsInterface(), flag) & 0xff) != 0;
            if (ra != rb) ctx.Fail("'%.40s' flag %x: original %d, ours %d", p.c_str(), flag, ra, rb);
            if (a.s->mString != b.s->mString)
                ctx.Fail("'%.40s' flag %x: original '%.40s', ours '%.40s'", p.c_str(), flag, a.s->mString.c_str(), b.s->mString.c_str());
            (ra ? found : none)++;
        }
    }
    if (found < 40 || none < 5) ctx.Fail("setup reaches too little (%d found, %d none)", found, none);
}

DIFF_TEST(PathParts_MakePathText, 0x1c27d2)
{
    auto orig = ctx.Original<MakePathFn>(0x1c27d2);
    const char *drives[] = {nullptr, "", "C", "dz"};
    const char *directories[] = {nullptr, "", "dir", "dir\\", "a/b/", "x\\y"};
    const char *names[] = {nullptr, "", "file"};
    const char *extensions[] = {nullptr, "", "txt", ".txt", "..", "a.b"};
    constexpr size_t kRoom = 64;
    int cases = 0;
    for (const char *drive : drives)
        for (const char *directory : directories)
            for (const char *name : names)
                for (const char *extension : extensions) {
                    char a[kRoom], b[kRoom];
                    std::memset(a, 0xcc, kRoom);
                    std::memset(b, 0xcc, kRoom);
                    orig(a, drive, directory, name, extension);
                    MakePathText(b, drive, directory, name, extension);
                    if (std::memcmp(a, b, kRoom) != 0)
                        ctx.Fail("drive %s dir %s name %s ext %s: original '%s', ours '%s'", drive ? drive : "(null)",
                                 directory ? directory : "(null)", name ? name : "(null)", extension ? extension : "(null)", a, b);
                    ++cases;
                }
    if (cases != 4 * 6 * 3 * 6) ctx.Fail("setup reaches too little (%d cases)", cases);
}

DIFF_TEST(PathParts_Join, 0x1c2732)
{
    auto orig = ctx.Original<JoinFn>(0x1c2732);
    HostHeap heap;
    const char *drives[] = {nullptr, "", "E"};
    const char *directories[] = {nullptr, "", "Saves\\Neighborhoods/", "a_directory_long_enough_for_the_heap"};
    const char *names[] = {nullptr, "", "N001_Neighborhood"};
    const char *extensions[] = {nullptr, "", "package", ".bak"};
    int cases = 0;
    for (const char *drive : drives)
        for (const char *directory : directories)
            for (const char *name : names)
                for (const char *extension : extensions) {
                    auto make = [](const char *text) { return text ? new Str(text) : nullptr; };
                    Str *parts[4] = {make(drive), make(directory), make(name), make(extension)};
                    auto at = [&](int i) { return parts[i] ? parts[i]->s : nullptr; };
                    for (const char *start : {"", "an earlier text, long enough to be on the heap"}) {
                        Str a(start), b(start);
                        orig(a.s, at(0), at(1), at(2), at(3));
                        JoinPath(b.s, at(0), at(1), at(2), at(3));
                        if (a.s->mString != b.s->mString) ctx.Fail("case %d: original '%s', ours '%s'", cases, a.s->mString.c_str(), b.s->mString.c_str());
                        ++cases;
                    }
                    for (Str *part : parts) delete part;
                }
    if (cases != 2 * 3 * 4 * 3 * 4) ctx.Fail("setup reaches too little (%d cases)", cases);

    // Past the original's 264-byte buffer (an ORIGINAL-BUG ours does not repeat; the original is not called here): the
    // downloads folder under a 255-character directory, and every part long.
    const std::string longDirectory(255, 'd'), longName(255, 'n'), longExtension(255, 'e');
    Str drive("C"), directory(longDirectory.c_str()), leaf("TS2Downloads");
    Str name(longName.c_str()), ext(longExtension.c_str());
    Str downloads(""), everything("");
    JoinPath(downloads.s, drive.s, directory.s, leaf.s, nullptr);
    if (downloads.s->mString != "C:" + longDirectory + "\\TS2Downloads")
        ctx.Fail("long directory: %u chars", static_cast<unsigned>(downloads.s->mString.size()));
    JoinPath(everything.s, drive.s, directory.s, name.s, ext.s);
    if (everything.s->mString != "C:" + longDirectory + "\\" + longName + "." + longExtension)
        ctx.Fail("long parts: %u chars", static_cast<unsigned>(everything.s->mString.size()));
}
