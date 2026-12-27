// Differential test for PrepareTreeForDelete (0x1c628f), lane 261216l.
// Exercises empty directories, flat files, nested subdirectories, separator normalisation, and
// non-short-circuiting AND of PathSetAttributes results across every entry. CopyDirectoryTree (0x1c4a73) is below it.
#include "difftest.h"
#include "code_patch.h"
#include "startup_content_world.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

using PrepareFn = uint8_t(__cdecl *)(const cRZString *, uint32_t, bool);

std::vector<std::string> gLog;
std::string gFailMatch;

bool __cdecl FakePathSetAttributes(const cIGZString *path, uint32_t mask, bool enable)
{
    const std::string text = path ? std::string(path->Data(), path->Strlen()) : std::string("<null>");
    gLog.push_back(text + "|" + std::to_string(mask) + "|" + (enable ? "1" : "0"));
    if (!gFailMatch.empty() && text.find(gFailMatch) != std::string::npos) return false;
    return true;
}

void CreateEmptyFile(const std::wstring &relPath)
{
    void *h = difftest::SandboxCreateFile(relPath, 0x40000000, 2);
    difftest::SandboxCloseFile(h);
}

std::string Narrow(const std::wstring &w)
{
    std::string out;
    out.reserve(w.size());
    for (wchar_t ch : w) out.push_back(static_cast<char>(ch));
    return out;
}

void RunCase(difftest::Context &ctx, const char *label, const cRZString &dir, uint32_t mask, bool enable,
             const char *failMatch, bool expectOk)
{
    auto orig = ctx.Original<PrepareFn>(0x1c628f);

    gLog.clear();
    gFailMatch = failMatch ? failMatch : "";
    const bool origOk = orig(&dir, mask, enable) != 0;
    const auto origLog = gLog;

    gLog.clear();
    gFailMatch = failMatch ? failMatch : "";
    const bool oursOk = PrepareTreeForDelete(&dir, mask, enable);
    const auto oursLog = gLog;

    if (origOk != oursOk) ctx.Fail("%s: return mismatch (orig=%d ours=%d)", label, origOk, oursOk);
    if (oursOk != expectOk) ctx.Fail("%s: unexpected return value (%d)", label, oursOk);
    if (origLog != oursLog) ctx.Fail("%s: PathSetAttributes log mismatch", label);
}

} // namespace

DIFF_TEST(PrepareTreeForDelete_MatchesOriginal, 0x1c628f)
{
    // Stand in PathSetAttributes on both sides so we observe exact paths, masks, flags, and call order
    // without touching host read-only attributes or hitting trapped imports in the original image.
    shape::StandIn setAttr(0x1c3505, &PathSetAttributes, &FakePathSetAttributes);

    difftest::EmptySandbox();
    const std::wstring rootW = difftest::SandboxPath(L"tree");
    CreateDirectoryW(difftest::SandboxPath(L"tree").c_str(), nullptr);

    // 1. Empty directory.
    cRZString root(Narrow(rootW).c_str());
    RunCase(ctx, "empty", root, 0x2u, true, nullptr, true);

    // 2. Files + nested subdirectory, invoked with forward slashes to exercise NormaliseSeparators.
    CreateEmptyFile(L"tree\\a.txt");
    CreateDirectoryW(difftest::SandboxPath(L"tree\\sub").c_str(), nullptr);
    CreateEmptyFile(L"tree\\sub\\b.txt");
    CreateDirectoryW(difftest::SandboxPath(L"tree\\sub\\deep").c_str(), nullptr);
    CreateEmptyFile(L"tree\\sub\\deep\\c.txt");

    std::string slashPath = Narrow(rootW);
    for (char &ch : slashPath) {
        if (ch == '\\') ch = '/';
    }
    slashPath.push_back('/');
    cRZString rootSlash(slashPath.c_str());
    RunCase(ctx, "nested_ok", rootSlash, 0x20u, false, nullptr, true);
    if (gLog.size() != 3) ctx.Fail("nested_ok: expected 3 file calls");

    // 3. Failure on first file must still process remaining files and subdirectories, returning false.
    RunCase(ctx, "nested_fail_first", rootSlash, 0x2u, true, "a.txt", false);
    if (gLog.size() != 3) ctx.Fail("nested_fail_first: short-circuited instead of visiting all entries");

    // 4. Failure in nested subdirectory must propagate out as false.
    RunCase(ctx, "nested_fail_deep", rootSlash, 0x40u, true, "c.txt", false);
    if (gLog.size() != 3) ctx.Fail("nested_fail_deep: did not visit all entries");
}
// CopyDirectoryTree (0x1c4a73, lane 261222ze): the copied tree and the answer, with real files; and with CopyPath stood in for,
// the exact paths, the overwrite flag and that a failure doesn't stop the copy.
namespace {

using CopyFn = uint8_t(__cdecl *)(const cRZString *, const cRZString *, bool);

bool __cdecl FakeCopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    gLog.push_back(std::string(from.ToChar()) + " -> " + to.ToChar() + (overwrite ? " 1" : " 0"));
    return gFailMatch.empty() || gLog.back().find(gFailMatch) == std::string::npos;
}

void WriteText(const std::wstring &relPath, const char *text)
{
    std::filesystem::create_directories(std::filesystem::path(difftest::SandboxPath(relPath)).parent_path());
    std::ofstream(std::filesystem::path(difftest::SandboxPath(relPath)), std::ios::binary) << text;
}

std::vector<std::string> ListTree(const std::wstring &relPath)
{
    std::vector<std::string> out;
    const std::filesystem::path root = difftest::SandboxPath(relPath);
    if (!std::filesystem::exists(root)) return {"none"};
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root)) {
        std::string line = std::filesystem::relative(entry.path(), root).string();
        if (!entry.is_directory()) {
            std::ifstream in(entry.path(), std::ios::binary);
            line += " = " + std::string(std::istreambuf_iterator<char>(in), {});
        }
        out.push_back(line);
    }
    std::sort(out.begin(), out.end());
    return out;
}

void MakeSource()
{
    difftest::EmptySandbox();
    WriteText(L"from\\a.txt", "a");
    WriteText(L"from\\sub\\b.txt", "b");
    WriteText(L"from\\sub\\deep\\c.txt", "c");
    WriteText(L"from\\z.txt", "z");
    std::filesystem::create_directories(difftest::SandboxPath(L"from\\nothing"));
}

} // namespace

DIFF_TEST(CopyDirectoryTree_Files, 0x1c4a73)
{
    startup_content::ReadOnlySearches searches;
    enum { kFresh, kOverwrite, kKeep, kEmptySource, kNoSource, kCases };
    for (int which = 0; which < kCases; ++which) {
        bool answers[2];
        std::vector<std::string> trees[2];
        for (int side = 0; side < 2; ++side) {
            MakeSource();
            if (which == kOverwrite || which == kKeep) WriteText(L"to\\sub\\b.txt", "old");
            const cRZString from(Narrow(difftest::SandboxPath(which == kEmptySource ? L"from\\nothing"
                                                              : which == kNoSource  ? L"missing"
                                                                                    : L"from")).c_str());
            const cRZString to(Narrow(difftest::SandboxPath(L"to")).c_str());
            answers[side] = side == 0 ? ctx.Original<CopyFn>(0x1c4a73)(&from, &to, which != kKeep) != 0
                                      : CopyDirectoryTree(&from, &to, which != kKeep);
            trees[side] = ListTree(L"to");
        }
        if (answers[0] != answers[1] || trees[0] != trees[1]) ctx.Fail("copy case %d differs", which);
        if (answers[1] != (which != kKeep)) ctx.Fail("copy case %d: answer %d", which, answers[1]);
        const size_t expected = which == kEmptySource || which == kNoSource ? 1 : 6; // "none", or 4 files and 2 directories
        if (trees[1].size() != expected) ctx.Fail("copy case %d: %u entries", which, unsigned(trees[1].size()));
    }
}

DIFF_TEST(CopyDirectoryTree_Calls, 0x1c4a73)
{
    startup_content::ReadOnlySearches searches;
    shape::StandIn copyPath(0x1c0ff8, &cRZFile::CopyPath, &FakeCopyPath);
    for (const char *fail : {"", "a.txt", "c.txt", "z.txt"}) {
        for (int overwrite = 0; overwrite < 2; ++overwrite) {
            bool answers[2];
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                MakeSource();
                gLog.clear();
                gFailMatch = fail;
                std::string fromText = Narrow(difftest::SandboxPath(L"from"));
                std::replace(fromText.begin(), fromText.end(), '\\', '/');
                std::string toText = Narrow(difftest::SandboxPath(L"to"));
                std::replace(toText.begin(), toText.end(), '\\', '/');
                const cRZString from(fromText.c_str()), to(toText.c_str());
                answers[side] = side == 0 ? ctx.Original<CopyFn>(0x1c4a73)(&from, &to, overwrite != 0) != 0
                                          : CopyDirectoryTree(&from, &to, overwrite != 0);
                logs[side] = gLog;
            }
            if (answers[0] != answers[1] || logs[0] != logs[1]) ctx.Fail("calls differ, failing \"%s\"", fail);
            if (logs[1].size() != 4 || answers[1] != (*fail == '\0')) ctx.Fail("failing \"%s\": wrong calls or answer", fail);
        }
    }
}
