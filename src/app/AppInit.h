#pragma once
#include "app/AppBase.h"
#include "game/owned.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZString.h"
#include "ts/cITSAppFW.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

namespace appinit {
// Steamworks' static context cell passed to SteamInternal_ContextInit (0x1081a88: {initFn, counter, interfacePtr}).
struct SteamContext {
    void(__cdecl *init)(void **out);
    uintptr_t counter;
    void *iface;
};
static_assert(sizeof(SteamContext) == 12, "SteamContext layout");
} // namespace appinit

TS2_OWNED_STATIC(cITSAppCommon *, 10cc040);      // GetCachedCommonImpl's cache
TS2_OWNED_STATIC(uint32_t, 10faf94);             // OptionFlagMask's mask
TS2_OWNED_STATIC(appinit::SteamContext, 1081a7c); // ISteamUser context (SteamInternal_ContextInit)
TS2_OWNED_STATIC(appinit::SteamContext, 1081a88); // ISteamApps context (SteamInternal_ContextInit)

// Startup helpers of the application object (cTSAppFW's PreFrameworkInit / AddCOMDirectorsHere /
// AddApplicationServicesHere and what they call). RVAs are 1.18.0.187; docs/startup-map.md 4.3-4.5.
namespace appinit {

// ---- the language service (0x9c5a5d) ----
//
// A cached service getter (cache global 0x10f51c8, service ids 0x441e5070 / 0x54b7d5): the same shape as
// the eight getters of rz/ServiceGetters.h, so it is that template. 0x9c5a5d is `__cdecl, no
// arguments`; the object is the language manager (cIGZLanguageManager: startup uses its SetLanguage
// and LanguageFromName).
constexpr uint32_t kLanguageServiceCacheRva = 0x10f51c8;
constexpr uint32_t kLanguageServiceFirstId = 0x441e5070;
constexpr uint32_t kLanguageServiceSecondId = 0x54b7d5;

inline void *GetLanguageService()
{
    return CachedServiceGetter<ts2_rva_10f51c8, kLanguageServiceFirstId, kLanguageServiceSecondId>();
}

// The same cell for callers that use the service as the language manager.
inline cIGZLanguageManager *LanguageManager()
{
    return CachedService<cIGZLanguageManager, ts2_rva_10f51c8, kLanguageServiceFirstId, kLanguageServiceSecondId>();
}

// ---- 0xc29a0b: choose the game language (called by AddCOMDirectorsHere) ----
//
// Copies the process command line (framework slot 21) into a cRZCmdLine and looks for the switch "l"
// with a value (quotes trimmed). If it is present and the language manager recognises the value, that
// id is used. Otherwise the language name from Steam (ISteamApps::GetCurrentGameLanguage, reached
// through the import SteamInternal_ContextInit at 0xd9a700) is mapped to an id, -1 when unknown. The
// id goes to the language manager's SetLanguage.
//
// Names and ids (case sensitive): english 1, french 3, german 4, italian 5, spanish 6, dutch 7,
// danish 8, swedish 9, norwegian 10, finnish 11, russian 13, portuguese 14, japanese 15, polish 16,
// schinese 17, tchinese 18, thai 19, koreana 20, czech 26, hungarian 28, brazilian 35.
void InitLanguage();

// The language id for a Steam language name, -1 for a name that is not listed.
int32_t LanguageIdFromName(const std::string &name);

// ---- 0x1d0c00 / 0x1d0c60 / 0x1d0d10: the application's option store (cITSAppCommon) ----
//
// The interface is cached in the game global at 0x10cc040: when it is null, the framework's
// application is asked for it (QueryInterface 0xebabd35c into the cache), and the reference that adds
// is dropped at once (no null checks anywhere). Each function forwards its five arguments to the
// interface's AddOption (0x1d0d10), GetOptionText (0x1d0c00) or GetOptionList (0x1d0c60).
constexpr uint32_t kCommonImplCacheRva = 0x10cc040;
constexpr uint32_t kCommonImplInterfaceId = 0xebabd35c;

cITSAppCommon *GetCachedCommonImpl();
bool __cdecl AddAppOption(uint32_t group, uint32_t id, const char *text, uint32_t flag, int32_t length); // 0x1d0d10
bool __cdecl GetAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask);       // 0x1d0c00
bool __cdecl GetAppOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask);            // 0x1d0c60

// ---- 0xb39380 / 0xb39470 / 0xc274e3: the option flags read from cTSAppCommonImpl ----
//
// 0xb39380 (__cdecl, no arguments; EH frame): the flag mask in the game global 0x10faf94. While it is 0,
// bit i (i = 0..31) is set when GetAppOptionText(0x4bcfce5e, &emptyString, 1, 0, 1 << i) returns true
// (al); afterwards 0x1000 is set whether or not anything was, so a built mask is never 0. Returns the
// global. The string argument is a cRZString local, empty on every call.
constexpr uint32_t kOptionMaskRva = 0x10faf94;
constexpr uint32_t kOptionQueryId = 0x4bcfce5e;
uint32_t __cdecl GetOptionMask();
// 0xb39470 (__cdecl): the index of the highest bit of GetOptionMask() (0 when the mask is 0 or 1).
uint32_t __cdecl HighestOptionBit();
// 0xb39490 (__cdecl, one argument): whether GetOptionMask() has all the bits of `bits`. The result is a dword whose low byte is the
// answer (0 or 1) and whose upper 24 bits are those of (mask & bits): callers read only al.
uint32_t __cdecl HasOptionBits(uint32_t bits);
// 0xb394b0 (__cdecl, one argument): whether option bit `index` is set, HasOptionBits(BitMask(index)) (0xb39370's 1 << index,
// the count taken mod 32). Same dword as HasOptionBits: callers read only al.
uint32_t __cdecl IsOptionSet(uint32_t index);
// 0xc274e3: asks the framework's command line (slot 21) for its text (into a local cRZString), then reads the text options 0x2bcfce83,
// 0xebcfce8e and 0x6bcfce93 (GetAppOptionText with a local string, 1, 0, -1 each), then for every bit
// 0..HighestOptionBit() the flag 1 << bit (GetAppOptionText(0x4bcfce5e, &string, 1, 0, 1 << bit)); the
// results of all of them are not used. Called by AddApplicationServicesHere.
void ReadApplicationOptions();

// The RVA entries of the two cTSAppFW helpers: __thiscall on the application's face, which neither reads.
struct AppInitAdapters {
    static void __fastcall InitLanguage(void *app, void *);           // 0xc29a0b
    static void __fastcall ReadApplicationOptions(void *app, void *); // 0xc274e3
};

// ---- constructors of the services AddApplicationServicesHere creates (docs/startup-map.md 4.5) ----
//
// The std::map/std::set-shaped lists several of the classes below hold have a sentinel node made at
// construction (0x1ba147 for 0x34 bytes, 0x1a8666 for 0x30, inline for 0x1c in cWorldDB): a block whose
// first three dwords point to itself and whose word at +0xc is 0x101; the rest is not written. The two
// helper functions are the library's (head-node allocation of an empty std::map instantiation), so
// they are not reimplemented or hooked; the constructors below make the node the same way.

// The property sets' base constructor (0x1bec45) is cGZPropertySetStringAdapters::ConstructBase: src/gz/cGZPropertySet.h.

// cGZPropertyManagerT<string traits> (0xc26045, the property manager service) is a class of ours: src/gz/cGZPropertyManager.h.

// cRZNetSSLManager (0xc644aa, the SSL manager service) is a class of ours: src/rz/cRZNetSSLManager.h.

// nTSWorld::cWorldDB's constructor (0xd0b6c0) moved to src/world/cWorldDB.* (lane JC: the class in the standalone shape).

} // namespace appinit
