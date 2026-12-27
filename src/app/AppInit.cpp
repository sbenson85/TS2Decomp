#include "app/AppInit.h"

#include "game/import_slots.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZFrameWork.h"
#include "misc/ClassesRound4.h" // BitMask (0xb39370)

namespace appinit {

namespace {

// The app common globals once looked up, and the processor mask as first read.
inline cITSAppCommon *&AppCommonCache() { return ts2_rva_10cc040; }
inline uint32_t &OptionMaskCell() { return ts2_rva_10faf94; }
inline SteamContext *SteamAppsContext() { return &ts2_rva_1081a88; }

struct LanguageName {
    const char *name;
    int32_t id;
};

// In the order the original compares them (the names are distinct, so the order is not observable).
constexpr LanguageName kLanguages[] = {
    {"english", 1},      {"french", 3},     {"brazilian", 0x23}, {"czech", 0x1a},     {"russian", 0xd},    {"hungarian", 0x1c},
    {"german", 4},       {"italian", 5},    {"spanish", 6},      {"dutch", 7},        {"danish", 8},       {"swedish", 9},
    {"norwegian", 0xa},  {"finnish", 0xb},  {"portuguese", 0xe}, {"japanese", 0xf},   {"polish", 0x10},    {"tchinese", 0x12},
    {"schinese", 0x11},  {"thai", 0x13},    {"koreana", 0x14},
};

// The part of Steam's ISteamApps the game uses (the SDK's slot order).
class ISteamApps {
public:
    virtual bool BIsSubscribed() = 0;
    virtual bool BIsLowViolence() = 0;
    virtual bool BIsCybercafe() = 0;
    virtual bool BIsVACBanned() = 0;
    virtual const char *GetCurrentGameLanguage() = 0; // slot 4
};

// The import at 0xd9a700 (SteamInternal_ContextInit, __cdecl): given the address of the game's static
// ISteamApps context (0x1081a88), it returns the context, whose first word is the interface.
ISteamApps *SteamApps()
{
    using ContextInit = ISteamApps **(__cdecl *)(void *context);
    return *ImportSlot<ContextInit, &ts2_rva_d9a700>()(SteamAppsContext());
}

} // namespace

int32_t LanguageIdFromName(const std::string &name)
{
    for (const LanguageName &l : kLanguages)
        if (name == l.name) return l.id;
    return -1;
}

void InitLanguage()
{
    uint32_t language = 1;

    cRZCmdLine commandLine(RZFramework()->CommandLine());

    cRZString value;
    bool present = commandLine.IsSwitchPresent(cRZString("l"), value, true);
    if (!present || !LanguageManager()->LanguageFromName(&value, &language)) {
        language = static_cast<uint32_t>(LanguageIdFromName(SteamApps()->GetCurrentGameLanguage()));
    }
    LanguageManager()->SetLanguage(language);
}

cITSAppCommon *GetCachedCommonImpl()
{
    cITSAppCommon *&cache = AppCommonCache();
    if (cache == nullptr) {
        RZFramework()->Application()->QueryInterface(kCommonImplInterfaceId, reinterpret_cast<void **>(&cache));
        cache->Release();
    }
    return cache;
}

bool __cdecl AddAppOption(uint32_t group, uint32_t id, const char *text, uint32_t flag, int32_t length)
{
    return GetCachedCommonImpl()->AddOption(group, id, text, flag, length);
}

bool __cdecl GetAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    return GetCachedCommonImpl()->GetOptionText(id, out, a, b, mask);
}

bool __cdecl GetAppOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    return GetCachedCommonImpl()->GetOptionList(id, list, a, b, mask);
}

// ---- option flags ----

uint32_t __cdecl GetOptionMask()
{
    uint32_t &mask = OptionMaskCell();
    if (mask == 0) {
        cRZString text;
        uint32_t bit = 1;
        for (int i = 0; i < 32; ++i) {
            if (GetAppOptionText(kOptionQueryId, &text, 1, 0, static_cast<int32_t>(bit))) mask |= bit;
            bit = (bit << 1) | (bit >> 31);
        }
        mask |= 0x1000;
    }
    return mask;
}

uint32_t __cdecl HighestOptionBit()
{
    uint32_t value = GetOptionMask() >> 1;
    uint32_t count = 0;
    while (value != 0) {
        ++count;
        value >>= 1;
    }
    return count;
}

uint32_t __cdecl HasOptionBits(uint32_t bits)
{
    const uint32_t common = GetOptionMask() & bits;
    return (common & ~0xffu) | static_cast<uint32_t>(common == bits);
}

uint32_t __cdecl IsOptionSet(uint32_t index)
{
    return HasOptionBits(BitMask(index));
}

void ReadApplicationOptions()
{
    cRZString commandText;
    RZFramework()->CommandLine()->GetCommandLineText(commandText);

    cRZString optionA;
    GetAppOptionText(0x2bcfce83, &optionA, 1, 0, -1);
    cRZString optionB;
    GetAppOptionText(0xebcfce8e, &optionB, 1, 0, -1);
    cRZString optionC;
    GetAppOptionText(0x6bcfce93, &optionC, 1, 0, -1);

    cRZString flagText;
    uint32_t top = HighestOptionBit();
    for (uint32_t bit = 0; bit <= top; ++bit) GetAppOptionText(kOptionQueryId, &flagText, 1, 0, static_cast<int32_t>(1u << bit));
}

void __fastcall AppInitAdapters::InitLanguage(void *, void *)
{
    appinit::InitLanguage();
}

void __fastcall AppInitAdapters::ReadApplicationOptions(void *, void *)
{
    appinit::ReadApplicationOptions();
}

} // namespace appinit
