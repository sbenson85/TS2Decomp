// Differential test for cGZDBSegmentDirectoryFiles::VolumeStamp (0x9a11c0, src/gz/cGZDBSegmentDirectoryFiles.cpp): the
// stamp BuildKeyList checks its cached key list against.
//
// GetVolumeInformationA is faked through the game's import slot (0xd9a220): it fails, or answers NTFS, FAT32, "NTFSX"
// or "ntfs" (the strncmp of 4 bytes takes "NTFSX" as NTFS and "ntfs" as not), and logs the root it was asked about and
// the arguments that are not out-buffers. PathFileTime (0x1c2068) is a stand-in on both sides logging the path and the
// time asked for. Compared: the result, the call log and the caller's path after.
#include "code_patch.h"
#include "difftest.h"
#include "app_debugger_fakes.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "rz/PathFileOps.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <cstring>
#include <string>

#include <windows.h>

namespace {

std::string gStampLog;
uint32_t gStampSeed;
uint32_t gVolumeAnswer; // 0 fails, 1 NTFS, 2 FAT32, 3 "NTFSX", 4 "ntfs"

void StampLog(const char *text)
{
    gStampLog += text;
    gStampLog += ';';
}

BOOL WINAPI FakeVolumeInformation(LPCSTR root, LPSTR name, DWORD nameSize, LPDWORD serial, LPDWORD maxComponent,
                                  LPDWORD flags, LPSTR fileSystem, DWORD fileSystemSize)
{
    char buf[400];
    std::snprintf(buf, sizeof(buf), "volume '%s' %p %u %p %d %d size %u", root ? root : "(null)",
                  static_cast<const void *>(name), nameSize, static_cast<const void *>(serial), maxComponent != nullptr, flags != nullptr, fileSystemSize);
    StampLog(buf);
    if (gVolumeAnswer == 0) return FALSE;
    *maxComponent = 255;
    *flags = 0x12345;
    const char *const kNames[] = {"", "NTFS", "FAT32", "NTFSX", "ntfs"};
    std::memset(fileSystem, 0x41, fileSystemSize);
    std::strcpy(fileSystem, kNames[gVolumeAnswer]);
    return TRUE;
}

uint32_t __cdecl StampFileTime(const cRZString *path, int32_t which)
{
    char buf[400];
    std::snprintf(buf, sizeof(buf), "filetime '%s' %d", path->mString.c_str(), which);
    StampLog(buf);
    return (gStampSeed * 0x9e3779b1u) | 1;
}

} // namespace

DIFF_TEST(cGZDBSegmentDirectoryFiles_VolumeStamp, 0x9a11c0)
{
    adt::GlobalOverride<void *> volume(ctx, 0xd9a220, reinterpret_cast<void *>(&FakeVolumeInformation));
    shape::StandIn fileTime(0x1c2068u, &PathFileTime, &StampFileTime);
    auto original = ctx.Original<uint32_t(__cdecl *)(const cRZString *)>(0x9a11c0);
    // Absolute paths below a drive's root only: cRZFileName completes a relative one with GetCurrentDirectoryW and asks
    // GetDriveTypeW about a bare root (imports the harness traps). Short and long (heap) strings, each separator, none,
    // two, and a UNC path (no drive: the volume is asked about null).
    const char *const paths[] = {"C:\\Games\\", "D:/x", "C:\\Games", "\\\\server\\share\\dir\\", "C:\\a\\\\",
                                 "E:\\a folder name that is longer than fifteen characters\\sub/", "c:/lower/case/",
                                 "C:\\Documents\\EA Games\\The Sims 2\\Downloads\\", "Z:\\x/"};
    constexpr uint32_t kCount = sizeof(paths) / sizeof(paths[0]);
    uint32_t zero = 0, timed = 0;
    for (uint32_t seed = 0; seed < 5 * kCount * 3; ++seed) {
        const std::string path = paths[seed % kCount];
        gVolumeAnswer = (seed / kCount) % 5;
        uint32_t results[2];
        std::string logs[2];
        for (int side = 0; side < 2; ++side) {
            gStampSeed = seed;
            gStampLog.clear();
            cRZString directory;
            directory.Construct(path.c_str());
            results[side] = side == 0 ? original(&directory) : cGZDBSegmentDirectoryFiles::VolumeStamp(directory);
            logs[side] = gStampLog + "|" + directory.mString;
            directory.Destruct();
        }
        ++ctx.cases;
        if (results[0] == 0) ++zero; else ++timed;
        if (results[0] != results[1]) ctx.Fail("seed %u '%s': stamp %08x vs %08x", seed, path.c_str(), results[0], results[1]);
        if (logs[0] != logs[1]) ctx.Fail("seed %u: calls differ\n  orig %s\n  ours %s", seed, logs[0].c_str(), logs[1].c_str());
    }
    if (zero < 10 || timed < 10) ctx.Fail("coverage: %u zero stamps, %u timed", zero, timed);
}
