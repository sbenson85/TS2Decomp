#include "gz/FrameworkStartup.h"

#include "gz/FrameworkShape.h"
#include "gz/GZCOM.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZSystemService.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StringKeyParser.h"

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

#pragma warning(disable : 4996) // strncpy, as the game calls it

namespace fw_startup {
namespace {

// 0x14205a: assign through (data, size), and not at all to itself.
void AssignString(std::string &dst, const std::string &src)
{
    if (&dst != &src) dst.assign(src.c_str(), src.size());
}

gz::cGZFramework *Framework()
{
    return static_cast<gz::cGZFramework *>(static_cast<cIGZFrameWork *>(GlobalFrameworkFace()));
}

cIGZApp *Application()
{
    return GlobalApplication();
}

int32_t &ExitCode()
{
    return GlobalExitCode();
}

// The directory separators and the drive colon (the string at 0xda26d8), and the extension dot (0xd9f880).
constexpr char kSeparators[] = "\\/:";
constexpr char kDot[] = ".";

// What the parser compares: the file's name without directory and extension, lowercased.
// `source` is copied into `out` first (0x14205a), then the part up to the last separator and from the
// last dot are cut, then it is lowercased. The cuts compare the position against the size as unsigned
// values, so "not found" (npos) skips them.
void ReduceToName(cRZString &out, const std::string &source)
{
    AssignString(out.mString, source);
    size_t at = out.mString.find_last_of(kSeparators, std::string::npos);
    if (at < out.mString.size()) out.mString.erase(0, at + 1);
    at = out.mString.find_last_of(kDot, std::string::npos);
    if (at < out.mString.size()) out.mString.erase(at);
    rzstring::LowerCase(out);
}

} // namespace

// ---- 0x1420af / 0x14155c ----

void CopyArguments(cRZStringVector &dst, const cRZStringVector &src)
{
    if (&dst == &src) return;
    uint32_t count = static_cast<uint32_t>(src.Count());
    uint32_t capacity = static_cast<uint32_t>(dst.mEnd - dst.mFirst);
    cRZString *newLast;
    if (count > capacity) {
        // 0x143a4d: clear and reserve geometrically (the growth is worked out before anything is freed).
        if (count > cRZStringVector::kMaxElements) throw std::length_error("vector too long");
        uint32_t newCapacity = dst.CalculateGrowth(count);
        dst.Tidy();
        cRZString *block = std::allocator<cRZString>().allocate(newCapacity);
        dst.mFirst = block;
        dst.mLast = block;
        dst.mEnd = block + newCapacity;
        newLast = cRZStringVector::UninitializedCopy(src.mFirst, src.mFirst + count, dst.mFirst, nullptr);
    } else {
        uint32_t size = static_cast<uint32_t>(dst.Count());
        if (count > size) {
            const cRZString *from = src.mFirst;
            for (cRZString *p = dst.mFirst; p != dst.mLast; ++p, ++from) AssignString(p->mString, from->mString);
            newLast = cRZStringVector::UninitializedCopy(src.mFirst + size, src.mFirst + count, dst.mLast, nullptr);
        } else {
            cRZStringVector::CopyForward(src.mFirst, src.mFirst + count, dst.mFirst);
            newLast = dst.mFirst + count;
            cRZStringVector::DestroyRange(newLast, dst.mLast, nullptr);
        }
    }
    dst.mLast = newLast;
}

// ---- 0x1420d2 ----

cRZCmdLine *__fastcall FrameworkStartupAdapters::AssignCmdLine(cRZCmdLine *self, void *, const cRZCmdLine *other)
{
    self->mRefCount = other->mRefCount;
    CopyArguments(self->mArgs, other->mArgs);
    AssignString(self->mText.mString, other->mText.mString);
    AssignString(self->mEmpty.mString, other->mEmpty.mString);
    return self;
}

// ---- 0x1aeb57 ----

void __cdecl ParseCommandLine(cIGZCmdLine *cmd, cIGZString *text)
{
    int32_t argc = cmd->ArgC();
    bool hasArguments = argc > 0;
    cRZString path;
    cRZString program;
    if (argc > 0) program.mString.append(cmd->ArgV(0));

    char buffer[0x200];
    std::memset(buffer, 0, sizeof(buffer));
    const char *data;
    uint32_t length;
    if (text) {
        length = text->Strlen();
        data = text->Data();
    } else {
        GetModulePath(path.AsInterface());
        data = path.mString.c_str();
        length = static_cast<uint32_t>(path.mString.size());
    }
    // Narrowed (valid paths are < 512 chars): cap copy to leave room for null termination.
    const uint32_t copied = length < sizeof(buffer) ? length : sizeof(buffer) - 1;
    std::strncpy(buffer, data, copied);

    if (argc > 0) {
        cRZString pathName;
        cRZString programName;
        if (path.mString.empty()) path.mString.assign(buffer, std::strlen(buffer));
        ReduceToName(pathName, path.mString);
        ReduceToName(programName, program.mString);
        if (pathName.mString == programName.mString) {
            cmd->EraseArgument(0);
            cmd->InsertArgument(*path.AsInterface(), 0);
        } else {
            hasArguments = false;
        }
    }
    if (!hasArguments) {
        path.mString.assign(buffer, std::strlen(buffer));
        if (!path.mString.empty()) cmd->InsertArgument(*path.AsInterface(), 0);
    }
}

// ---- 0x144514 ----

// On g_Framework as gz::cGZFramework (lane EX): its members called directly where the original calls them directly
// (SetCommandLine 0x143660, CommitCommandLine 0x1427a7, SetInstallFlag, the hook runners), its slots through the object's
// vtable (the live object's are the game's, which lead to the hooks' adapters). g_Framework is read again at every step.
bool __cdecl GZFrameWork_Startup(cRZCmdLine *commandLine, uint32_t installFlag)
{
    Framework()->mState = 0;
    Framework()->SetCommandLine(*commandLine);
    gz::cGZFramework::CommitCommandLine(&Framework()->mCmdLine);
    Framework()->SetInstallFlag(installFlag);

    auto *com = static_cast<cIGZCOM *>(Framework()->GetCOMObject());
    if (com->RealInit()) com->SetServiceRunning(true);
    void *service = nullptr;
    if (com->QueryInterface(cIGZSystemService::kIID, &service)) {
        auto *sysService = static_cast<cIGZSystemService *>(service);
        Framework()->AddSystemService(sysService);
        sysService->Release();
        service = nullptr;
    }

    if (!Application()->AddApplicationServicesHere()) {
        ExitCode() = -1;
        return false;
    }
    Application()->AddCOMDirectorsHere();
    Application()->AddDynamicLibrariesHere();
    Framework()->mState = 1;
    if (!Application()->PreFrameworkInit()) {
        com->RealShutdown();
        ExitCode() = -1;
        return false;
    }
    Framework()->RunPreFrameWorkInitHooks();
    Framework()->mState = 2;
    Framework()->mState = 3;
    Framework()->InitHighPriorityServices();
    Framework()->RunPreAppInitHooks();
    Framework()->mState = 4;
    if (!Framework()->InitAppBandServices()) {
        ExitCode() = -1;
        return false;
    }
    Framework()->ToggleTick(1);
    Framework()->mState = 5;
    Framework()->InitLowPriorityServices();
    Framework()->mState = 6;
    Application()->PostFrameworkInit();
    Framework()->RunPostAppInitHooks();
    return ExitCode() == 0;
}

} // namespace fw_startup
