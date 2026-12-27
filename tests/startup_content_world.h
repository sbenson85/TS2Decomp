#pragma once
// A small world for the start-up controller's content steps (tests/ts_startup_content.cpp, ts_startup_manifest.cpp): one text
// log both sides write through the same fakes, the options, the files of the sandbox, and a persist system of scripted packages.
#include "code_patch.h"
#include "difftest.h"
#include "impfx.h"

#include "app/AppInit.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/PersistResourceManagerStub.h"
#include "ifaces/cIGZPersistDBSegmentStub.h"
#include "ifaces/cITSObjectDefinitionStub.h"
#include "ifaces/cITSPersistSystemStub.h"
#include "ifaces/cITSStringSetStub.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace startup_content {

using Lines = std::vector<std::string>;
inline Lines gLog;

inline void Log(const char *format, ...)
{
    char text[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.push_back(text);
}

[[noreturn]] inline void Unscripted(const char *iface, const char *slot)
{
    std::fprintf(stderr, "startup_content: unexpected call of %s::%s\n", iface, slot);
    std::abort();
}

inline void Compare(difftest::Context &ctx, const std::string &label, const Lines &original, const Lines &ours)
{
    const size_t count = (std::max)(original.size(), ours.size());
    for (size_t i = 0; i < count; ++i) {
        const char *a = i < original.size() ? original[i].c_str() : "<end>";
        const char *b = i < ours.size() ? ours[i].c_str() : "<end>";
        if (std::strcmp(a, b) == 0) continue;
        ctx.Fail("%s: line %u: original \"%s\", ours \"%s\"", label.c_str(), unsigned(i), a, b);
        return;
    }
}
inline bool Has(const Lines &log, const std::string &text)
{
    return std::any_of(log.begin(), log.end(), [&](const std::string &line) { return line.find(text) != std::string::npos; });
}

// ---- files: paths are relative to the sandbox and written with '\'; the log shows the sandbox as "<box>" ----

inline std::string Box(const std::string &relative)
{
    std::string path;
    for (wchar_t c : difftest::SandboxPath(std::wstring(relative.begin(), relative.end()))) path += static_cast<char>(c);
    return path;
}
inline std::string Shown(std::string text)
{
    const std::string box = Box("");
    for (size_t at; (at = text.find(box)) != std::string::npos;) text.replace(at, box.size(), "<box>");
    return text;
}
inline void MakeFile(const std::string &relative, const std::string &contents)
{
    const std::filesystem::path path = Box(relative);
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << contents;
}
inline void LogFiles()
{
    Lines files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(Box(""))) {
        std::string line = "file " + Shown(entry.path().string());
        if (entry.is_directory()) {
            line += "\\";
        } else {
            std::ifstream in(entry.path(), std::ios::binary);
            line += " = " + std::string(std::istreambuf_iterator<char>(in), {});
        }
        files.push_back(line);
    }
    std::sort(files.begin(), files.end());
    gLog.insert(gLog.end(), files.begin(), files.end());
}

// ---- options ----

inline std::map<uint32_t, std::string> gOptions;

inline bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("option %x %u %u %d", id, a, b, mask);
    const auto option = gOptions.find(id);
    if (option == gOptions.end()) return false;
    static_cast<cRZString *>(out)->mString = option->second;
    return true;
}

// One of the image's cells (a service cache, an import slot) for the scope of a test.
struct CellPatch {
    void **mCell, *mSaved;
    CellPatch(uint32_t rva, void *value) : mCell(GameAddress<void *>(rva)), mSaved(*mCell) { *mCell = value; }
    ~CellPatch() { *mCell = mSaved; }
    CellPatch(const CellPatch &) = delete;
    CellPatch &operator=(const CellPatch &) = delete;
};

// Looking for a directory asks for its parents too, which the harness's sandbox refuses: searches, the current directory,
// the drives' types and full paths are the real, read-only functions. Everything that writes stays in the sandbox.
struct ReadOnlySearches {
    CellPatch mFindFirst{impfx::FindImport("FindFirstFileA"), reinterpret_cast<void *>(&::FindFirstFileA)};
    CellPatch mFindNext{impfx::FindImport("FindNextFileA"), reinterpret_cast<void *>(&::FindNextFileA)};
    CellPatch mFindClose{impfx::FindImport("FindClose"), reinterpret_cast<void *>(&::FindClose)};
    CellPatch mCurrentDirectory{impfx::FindImport("GetCurrentDirectoryW"), reinterpret_cast<void *>(&::GetCurrentDirectoryW)};
    CellPatch mDriveType{impfx::FindImport("GetDriveTypeW"), reinterpret_cast<void *>(&::GetDriveTypeW)};
    CellPatch mFullPath{impfx::FindImport("GetFullPathNameW"), reinterpret_cast<void *>(&::GetFullPathNameW)};
};

struct OptionScope {
    ReadOnlySearches mSearches;
    shape::StandIn mText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    ~OptionScope() { gOptions.clear(); }
};

// ---- the persist system ----

inline int gLiveReferences = 0; // over all fakes: 0 again when a side is done
inline uint32_t Counted(int change)
{
    gLiveReferences += change;
    return 1;
}

struct FakeResource : ifaces::cITSObjectDefinitionStub<FakeResource> {
    std::string mName;
    bool mIsPersistResource = true;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unscripted(iface, slot); }
    bool QueryInterface(uint32_t riid, void *out) override
    {
        Log("%s query %x", mName.c_str(), riid);
        if (!mIsPersistResource) return false;
        *static_cast<void **>(out) = this;
        Counted(1);
        return true;
    }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    bool SetField(uint32_t index, int32_t value) override
    {
        Log("%s field %x = %x", mName.c_str(), index, value);
        return true;
    }
};

struct FakeTexts : ifaces::cITSStringSetStub<FakeTexts> {
    std::string mName;
    std::map<std::pair<uint32_t, int32_t>, std::string> mTexts; // by index and language

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unscripted(iface, slot); }
    bool QueryInterface(uint32_t riid, void *) override
    {
        Log("%s query %x", mName.c_str(), riid);
        return false;
    }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    bool GetStringInto(void *out, uint32_t index, int32_t language) override
    {
        Log("%s get %u %d", mName.c_str(), index, language);
        static_cast<cRZString *>(out)->mString = mTexts[{index, language}];
        return true;
    }
    void SetString(void *text, uint32_t index, int32_t language) override
    {
        Log("%s set %u %d = %s", mName.c_str(), index, language, static_cast<cRZString *>(text)->ToChar());
    }
    uint32_t Commit() override
    {
        Log("%s commit", mName.c_str());
        return 1;
    }
};

struct FakeRecord {
    cGZPersistResourceKey key;
    std::string data;
    uint32_t size; // what the size query answers
    bool readable = true;
};

struct FakeSegment : ifaces::cIGZPersistDBSegmentStub<FakeSegment> {
    std::string mName;
    std::vector<FakeRecord> mRecords;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unscripted(iface, slot); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    uint8_t Shutdown() override { return LogCall("shutdown"); }
    uint8_t Close() override { return LogCall("close"); }
    uint8_t Flush() override { return LogCall("flush"); }
    uint32_t GetResourceKeyList(void *list, ifaces::cIGZPersistResourceKeyFilter *filter) override
    {
        Log("%s list %d", mName.c_str(), filter != nullptr);
        for (const FakeRecord &record : mRecords) static_cast<cIGZPersistResourceKeyList *>(list)->push_back(record.key);
        return static_cast<uint32_t>(mRecords.size());
    }
    uint32_t ReadRecord(const cGZPersistResourceKey *key, void *out, uint32_t *size) override
    {
        Log("%s read %x-%x-%x %s size %u", mName.c_str(), key->type, key->group, key->instance, out ? "data" : "size", *size);
        for (const FakeRecord &record : mRecords) {
            if (std::memcmp(&record.key, key, sizeof *key) != 0) continue;
            if (out == nullptr) return record.size;
            if (!record.readable) return 0;
            std::memcpy(out, record.data.data(), (std::min)(static_cast<size_t>(*size), record.data.size()));
            return 1;
        }
        return 0;
    }

private:
    uint8_t LogCall(const char *what) const
    {
        Log("%s %s", mName.c_str(), what);
        return 1;
    }
};

struct FakePackage : cITSPersistDBSegment {
    FakeSegment mSegment;
    uint32_t mGroup = 0;

    explicit FakePackage(const std::string &name) { mSegment.mName = name; }
    void Add(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource = 0, const std::string &data = "")
    {
        mSegment.mRecords.push_back({{type, group, instance, resource}, data, static_cast<uint32_t>(data.size())});
    }
    bool QueryInterface(uint32_t, void **) override { Unscripted("package", "QueryInterface"); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    void *GetPersistDBSegment() override { return static_cast<ifaces::cIGZPersistDBSegment *>(&mSegment); }
    uint32_t GetSegmentGroup() override { return mGroup; }
    void SetSegmentGroup(uint32_t group) override { Log("%s group = %x", mSegment.mName.c_str(), group); }
    uint32_t GetKind() override { Unscripted("package", "GetKind"); }
    void SetKind(uint32_t) override { Unscripted("package", "SetKind"); }
    void AddOnLoadKeyTranslation(cITSPersistKeyTranslation *) override { Unscripted("package", "AddOnLoad"); }
    void AddForSaveKeyTranslation(cITSPersistKeyTranslation *) override { Unscripted("package", "AddForSave"); }
    bool MapKeyForSave(const cGZPersistResourceKey *, cGZPersistResourceKey *) override { Unscripted("package", "MapKey"); }
    bool MapKeyOnLoad(const cGZPersistResourceKey *, cGZPersistResourceKey *) override { Unscripted("package", "MapKey"); }
    bool SetKeyStatus(uint32_t, uint32_t) override { Unscripted("package", "SetKeyStatus"); }
    uint32_t GetKeyStatus(uint32_t) override { Unscripted("package", "GetKeyStatus"); }
};

struct FakeManager : ifaces::PersistResourceManagerStub<FakeManager> {
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unscripted(iface, slot); }
    bool RemoveSegment(void *segment) override
    {
        Log("remove %s", static_cast<FakeSegment *>(static_cast<ifaces::cIGZPersistDBSegment *>(segment))->mName.c_str());
        return true;
    }
};

struct FakePersist : ifaces::cITSPersistSystemStub<FakePersist> {
    std::map<std::string, std::unique_ptr<FakePackage>> mPackages; // by name; opening any other fails
    std::vector<std::pair<cGZPersistResourceKey, void *>> mResources;
    std::vector<std::unique_ptr<FakeResource>> mOwnedResources;
    std::vector<std::unique_ptr<FakeTexts>> mOwnedTexts;
    FakeManager mManager;

    FakePackage &AddPackage(const std::string &name)
    {
        return *(mPackages[name] = std::make_unique<FakePackage>(name));
    }
    FakeResource &AddResource(const std::string &name, const cGZPersistResourceKey &key)
    {
        mOwnedResources.push_back(std::make_unique<FakeResource>());
        FakeResource &resource = *mOwnedResources.back();
        resource.mName = name;
        mResources.emplace_back(key, static_cast<ifaces::cITSObjectDefinition *>(&resource));
        return resource;
    }
    FakeTexts &AddTexts(const std::string &name, const cGZPersistResourceKey &key)
    {
        mOwnedTexts.push_back(std::make_unique<FakeTexts>());
        FakeTexts &texts = *mOwnedTexts.back();
        texts.mName = name;
        mResources.emplace_back(key, static_cast<ifaces::cITSStringSet *>(&texts));
        return texts;
    }

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unscripted(iface, slot); }
    ifaces::PersistResourceManager *GetResourceManager() override { return &mManager; }
    uint8_t OpenSegment(uint32_t iid, void **out, uint32_t mode, void *directory, void *name, uint32_t create,
                        uint32_t share) override
    {
        const char *package = static_cast<cRZString *>(name)->ToChar();
        Log("open %x mode %u %s | %s %u %u", iid, mode, Shown(static_cast<cRZString *>(directory)->ToChar()).c_str(), package,
            create, share);
        const auto found = mPackages.find(package);
        if (found == mPackages.end()) return 0;
        *out = static_cast<cITSPersistDBSegment *>(found->second.get());
        return static_cast<uint8_t>(Counted(1));
    }
    uint8_t GetResource(const Key16 *key, uint32_t iid, void **out, uint32_t a, uint32_t b) override
    {
        cGZPersistResourceKey wanted;
        std::memcpy(&wanted, key, sizeof wanted);
        Log("resource %x-%x-%x-%x as %x %u %u", wanted.type, wanted.group, wanted.instance, wanted.resource, iid, a, b);
        for (const auto &[known, object] : mResources) {
            if (std::memcmp(&known, &wanted, sizeof wanted) != 0) continue;
            *out = object;
            Counted(1);
            return 1;
        }
        return 0;
    }
    uint8_t SaveResource(ifaces::cIGZPersistResource *resource, void *segment) override
    {
        Log("save %s in %s", resource ? reinterpret_cast<FakeResource *>(resource)->mName.c_str() : "<null>", NameOf(segment));
        return 1;
    }
    void ReopenSegment(ifaces::cIGZPersistDBSegment *segment) override { Log("reopen %s", NameOf(segment)); }
    uint8_t CopyRecord(const void *from, ifaces::cIGZPersistDBSegment *source, const void *to,
                       ifaces::cIGZPersistDBSegment *target) override
    {
        const auto *key = static_cast<const uint32_t *>(from);
        Log("copy %x-%x-%x-%x %s -> %s same key %d", key[0], key[1], key[2], key[3], NameOf(source), NameOf(target),
            std::memcmp(from, to, sizeof(cGZPersistResourceKey)) == 0);
        return 1;
    }
    uint8_t FlushRollbackSegments(void *const *segments) override
    {
        LogSegments("rollback", segments);
        return 1;
    }
    uint8_t CommitSegmentsWithBackup(void *segments, uint32_t guardLowDiskSpace) override
    {
        LogSegments(guardLowDiskSpace ? "commit guarded" : "commit", segments);
        return 1;
    }

private:
    static const char *NameOf(void *segment)
    {
        return static_cast<FakeSegment *>(static_cast<ifaces::cIGZPersistDBSegment *>(segment))->mName.c_str();
    }
    // The argument is a vector of segment pointers: {begin, end, capacity}.
    static void LogSegments(const char *what, const void *vector)
    {
        void *const *const *range = static_cast<void *const *const *>(vector);
        std::string names;
        for (void *const *segment = range[0]; segment != range[1]; ++segment) names += std::string(" ") + NameOf(*segment);
        Log("%s%s", what, names.c_str());
    }
};

} // namespace startup_content
