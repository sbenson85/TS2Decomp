// The application's free helpers (lane MB): ts/cTSAppFWHelpers.h.
#include "ts/cTSAppFWHelpers.h"

#include "app/AppInit.h"
#include "game/import_slots.h"
#include "gz/cIGZString.h"
#include "rz/PathFileOps.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <process.h>
#include <psapi.h>

namespace appfw {

namespace {

// Imports, called through the game's import table (the tests point these slots at fakes).
constexpr IatSlot kIatGetVersion = &ts2_rva_d9a11c;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatGetCurrentProcess = &ts2_rva_d9a1b8;
constexpr IatSlot kIatGetCurrentThread = &ts2_rva_d9a190;
constexpr IatSlot kIatGetLastError = &ts2_rva_d9a118;
constexpr IatSlot kIatOpenThreadToken = &ts2_rva_d9a04c;
constexpr IatSlot kIatOpenProcessToken = &ts2_rva_d9a05c;
constexpr IatSlot kIatDuplicateToken = &ts2_rva_d9a014;
constexpr IatSlot kIatAllocateAndInitializeSid = &ts2_rva_d9a018;
constexpr IatSlot kIatLocalAlloc = &ts2_rva_d9a3e8;
constexpr IatSlot kIatLocalFree = &ts2_rva_d9a130;
constexpr IatSlot kIatInitializeSecurityDescriptor = &ts2_rva_d9a004;
constexpr IatSlot kIatGetLengthSid = &ts2_rva_d9a00c;
constexpr IatSlot kIatInitializeAcl = &ts2_rva_d9a008;
constexpr IatSlot kIatAddAccessAllowedAce = &ts2_rva_d9a01c;
constexpr IatSlot kIatSetSecurityDescriptorDacl = &ts2_rva_d9a050;
constexpr IatSlot kIatSetSecurityDescriptorGroup = &ts2_rva_d9a038;
constexpr IatSlot kIatSetSecurityDescriptorOwner = &ts2_rva_d9a034;
constexpr IatSlot kIatIsValidSecurityDescriptor = &ts2_rva_d9a060;
constexpr IatSlot kIatAccessCheck = &ts2_rva_d9a020;
constexpr IatSlot kIatFreeSid = &ts2_rva_d9a010;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c;

inline const cRZString *BodyShopNames() { return ts2_rva_10fb08c; }

// The Body Shop name globals' index for a language id: 3..11 and 14..20 in order after the first, then 26, 28, 35;
// every other id has the first one.
uint32_t BodyShopNameIndex(uint32_t language)
{
    if (language >= 3 && language <= 11) return language - 2;
    if (language >= 14 && language <= 20) return language - 4;
    if (language == 26) return 17;
    if (language == 28) return 18;
    if (language == 35) return 19;
    return 0;
}

const char *EditionSuffix(uint32_t language)
{
    switch (language) {
    case 3: return " H\xe9ritage";
    case 4: return " Verm\xe4" "chtnis";
    case 6:
    case 14: return " Legado";
    case 7: return " Erfenis";
    case 10: return " Arv";
    case 16: return " Dziedzictwo";
    case 17:
    case 18: return " ??";
    case 19: return " ????";
    default: return " Legacy";
    }
}

// What IsUserAdministrator holds; everything still held is given back on every way out (the original's __finally,
// 0xc28b39).
struct AccessCheckResources {
    HANDLE token = nullptr;
    HANDLE impersonation = nullptr;
    PSID administrators = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    PACL acl = nullptr;

    AccessCheckResources() = default;
    AccessCheckResources(const AccessCheckResources &) = delete;
    AccessCheckResources &operator=(const AccessCheckResources &) = delete;
    ~AccessCheckResources()
    {
        if (acl) ImportSlot<HLOCAL(WINAPI *)(HLOCAL), kIatLocalFree>()(acl);
        if (descriptor) ImportSlot<HLOCAL(WINAPI *)(HLOCAL), kIatLocalFree>()(descriptor);
        if (administrators) ImportSlot<PVOID(WINAPI *)(PSID), kIatFreeSid>()(administrators);
        if (impersonation) ImportSlot<BOOL(WINAPI *)(HANDLE), kIatCloseHandle>()(impersonation);
        if (token) ImportSlot<BOOL(WINAPI *)(HANDLE), kIatCloseHandle>()(token);
    }
};

constexpr DWORD kTokenAccess = TOKEN_DUPLICATE | TOKEN_QUERY;
constexpr DWORD kCheckedAccess = 1;
constexpr DWORD kGrantedAccess = 3;
constexpr DWORD kPrivilegeSetSize = 0x14;

} // namespace

// ---- 0xc27961

void __cdecl AppendEditionSuffix(const cIGZString *source, cIGZString *out, uint32_t language)
{
    const int32_t two = source->Find("2", 0, true);
    out->Copy(*source);
    out->Resize(static_cast<uint32_t>(two + 1));
    out->Append(EditionSuffix(language));
}

// ---- 0xb417c0

bool __cdecl BodyShopProductName(cIGZString *out)
{
    const uint32_t language = appinit::LanguageManager()->GetLanguage();
    const cRZString &name = BodyShopNames()[BodyShopNameIndex(language)];
    cRZString copy(name);
    *out = *copy.AsInterface();
    return true;
}

// ---- 0xc27b49

uint32_t __cdecl ProcessPagefileUsage()
{
    using GetProcessMemoryInfoFn = BOOL(WINAPI *)(HANDLE, PROCESS_MEMORY_COUNTERS *, DWORD);
    static const HMODULE psapi = static_cast<int32_t>(ImportSlot<DWORD(WINAPI *)(), kIatGetVersion>()()) < 0
                                     ? nullptr
                                     : ImportSlot<HMODULE(WINAPI *)(const char *), kIatLoadLibraryA>()("psapi.dll");
    static const auto getProcessMemoryInfo =
        psapi ? reinterpret_cast<GetProcessMemoryInfoFn>(
                    ImportSlot<FARPROC(WINAPI *)(HMODULE, const char *), kIatGetProcAddress>()(psapi, "GetProcessMemoryInfo"))
              : nullptr;
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    if (!getProcessMemoryInfo) return 0;
    HANDLE process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();
    if (!getProcessMemoryInfo(process, &counters, counters.cb)) return 0;
    return static_cast<uint32_t>(counters.PagefileUsage);
}

// ---- 0x1b1a3f

intptr_t __cdecl SpawnAndWait(const char *path, const char *const *argv)
{
    return _spawnv(_P_WAIT, path, argv);
}

// ---- 0xc2896d

uint32_t __cdecl IsUserAdministrator()
{
    BOOL status = FALSE;
    if (static_cast<int32_t>(ImportSlot<DWORD(WINAPI *)(), kIatGetVersion>()()) < 0) return TRUE;

    AccessCheckResources held;
    HANDLE thread = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentThread>()();
    if (!ImportSlot<BOOL(WINAPI *)(HANDLE, DWORD, BOOL, PHANDLE), kIatOpenThreadToken>()(thread, kTokenAccess, TRUE, &held.token)) {
        if (ImportSlot<DWORD(WINAPI *)(), kIatGetLastError>()() != ERROR_NO_TOKEN) return status;
        HANDLE process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();
        if (!ImportSlot<BOOL(WINAPI *)(HANDLE, DWORD, PHANDLE), kIatOpenProcessToken>()(process, kTokenAccess, &held.token)) return status;
    }
    if (!ImportSlot<BOOL(WINAPI *)(HANDLE, SECURITY_IMPERSONATION_LEVEL, PHANDLE), kIatDuplicateToken>()(
            held.token, SecurityImpersonation, &held.impersonation))
        return status;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    using AllocateSidFn = BOOL(WINAPI *)(PSID_IDENTIFIER_AUTHORITY, BYTE, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, PSID *);
    if (!ImportSlot<AllocateSidFn, kIatAllocateAndInitializeSid>()(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0,
                                                                  0, 0, 0, 0, 0, &held.administrators))
        return status;

    using LocalAllocFn = HLOCAL(WINAPI *)(UINT, SIZE_T);
    held.descriptor = ImportSlot<LocalAllocFn, kIatLocalAlloc>()(LPTR, SECURITY_DESCRIPTOR_MIN_LENGTH);
    if (!held.descriptor) return status;
    if (!ImportSlot<BOOL(WINAPI *)(PSECURITY_DESCRIPTOR, DWORD), kIatInitializeSecurityDescriptor>()(held.descriptor,
                                                                                                    SECURITY_DESCRIPTOR_REVISION))
        return status;

    const DWORD aclSize = ImportSlot<DWORD(WINAPI *)(PSID), kIatGetLengthSid>()(held.administrators) + sizeof(ACL) +
                          sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD);
    held.acl = static_cast<PACL>(ImportSlot<LocalAllocFn, kIatLocalAlloc>()(LPTR, aclSize));
    if (!held.acl) return status;
    if (!ImportSlot<BOOL(WINAPI *)(PACL, DWORD, DWORD), kIatInitializeAcl>()(held.acl, aclSize, ACL_REVISION2)) return status;
    if (!ImportSlot<BOOL(WINAPI *)(PACL, DWORD, DWORD, PSID), kIatAddAccessAllowedAce>()(held.acl, ACL_REVISION2, kGrantedAccess,
                                                                                         held.administrators))
        return status;
    if (!ImportSlot<BOOL(WINAPI *)(PSECURITY_DESCRIPTOR, BOOL, PACL, BOOL), kIatSetSecurityDescriptorDacl>()(held.descriptor, TRUE, held.acl,
                                                                                                             FALSE))
        return status;
    // The group and the owner: their answers are not looked at.
    ImportSlot<BOOL(WINAPI *)(PSECURITY_DESCRIPTOR, PSID, BOOL), kIatSetSecurityDescriptorGroup>()(held.descriptor, held.administrators, FALSE);
    ImportSlot<BOOL(WINAPI *)(PSECURITY_DESCRIPTOR, PSID, BOOL), kIatSetSecurityDescriptorOwner>()(held.descriptor, held.administrators, FALSE);
    if (!ImportSlot<BOOL(WINAPI *)(PSECURITY_DESCRIPTOR), kIatIsValidSecurityDescriptor>()(held.descriptor)) return status;

    GENERIC_MAPPING mapping{};
    mapping.GenericRead = 1;
    mapping.GenericWrite = 2;
    mapping.GenericExecute = 0;
    mapping.GenericAll = 3;
    alignas(PRIVILEGE_SET) uint8_t privileges[kPrivilegeSetSize];
    DWORD privilegesSize = kPrivilegeSetSize;
    DWORD granted = 0;
    using AccessCheckFn = BOOL(WINAPI *)(PSECURITY_DESCRIPTOR, HANDLE, DWORD, PGENERIC_MAPPING, PPRIVILEGE_SET, LPDWORD, LPDWORD, LPBOOL);
    if (!ImportSlot<AccessCheckFn, kIatAccessCheck>()(held.descriptor, held.impersonation, kCheckedAccess, &mapping,
                                                      reinterpret_cast<PPRIVILEGE_SET>(privileges), &privilegesSize, &granted, &status))
        status = FALSE;
    return status;
}

} // namespace appfw
