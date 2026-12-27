#include "rz/cRZLanguageManager.h"

#include "game/game.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "ifaces/DNAOwnedString.h"
#include "rz/RZTextConvert.h"

#include <windows.h>

#include <clocale>
#include <cstdint>
#include <mbctype.h>
#include <iterator>

namespace {

constexpr char kEmptyText[] = "";
constexpr IatSlot kIatGetUserDefaultLCID = &ts2_rva_d9a34c;

// A cRZString in the frame (the original's locals carry the game's string vtable, as these do).
struct LocalText {
    union {
        cRZString s;
    };
    LocalText() { s.Construct(); }
    explicit LocalText(const cIGZString &other) { s.Construct(other); }
    ~LocalText() { s.Destruct(); }
    LocalText(const LocalText &) = delete;
    LocalText &operator=(const LocalText &) = delete;
    cIGZString *I() { return s.AsInterface(); }
};

struct LcidLanguage {
    uint16_t lcid;
    uint8_t language;
};

// The tables, read from the original's jump tables (entry i is id i + 1 unless said otherwise). Codes and
// locale names are internal tokens; the names shown to the player are owned statics (cRZLanguageManager.h).

// Slot 11: each language's LCID (language 1 first).
constexpr uint32_t kLanguageLcid[0x2c] = {
    0x409, // 0x1
    0x809, // 0x2
    0x40c, // 0x3
    0x407, // 0x4
    0x410, // 0x5
    0x40a, // 0x6
    0x413, // 0x7
    0x406, // 0x8
    0x41d, // 0x9
    0x414, // 0xa
    0x40b, // 0xb
    0x40d, // 0xc
    0x419, // 0xd
    0x816, // 0xe
    0x411, // 0xf
    0x415, // 0x10
    0x804, // 0x11
    0x404, // 0x12
    0x41e, // 0x13
    0x412, // 0x14
    0x439, // 0x15
    0x401, // 0x16
    0x402, // 0x17
    0x1, // 0x18
    0x422, // 0x19
    0x405, // 0x1a
    0x408, // 0x1b
    0x40e, // 0x1c
    0x40f, // 0x1d
    0x418, // 0x1e
    0x1, // 0x1f
    0x41b, // 0x20
    0x41c, // 0x21
    0x41f, // 0x22
    0x416, // 0x23
    0x1, // 0x24
    0x1, // 0x25
    0x1, // 0x26
    0x1, // 0x27
    0x1, // 0x28
    0x1, // 0x29
    0x80a, // 0x2a
    0x1, // 0x2b
    0x42a, // 0x2c
};

// Slot 13: each language's CRT locale name.
constexpr const char *kLocaleNames[0x2c] = {
    "enu", // 0x1
    "eng", // 0x2
    "fra", // 0x3
    "deu", // 0x4
    "ita", // 0x5
    "esn", // 0x6
    "nld", // 0x7
    "dan", // 0x8
    "sve", // 0x9
    "norwegian", // 0xa
    "fin", // 0xb
    "hebrew", // 0xc
    "rus", // 0xd
    "ptg", // 0xe
    "jpn", // 0xf
    "plk", // 0x10
    "chs", // 0x11
    "cht", // 0x12
    "thai", // 0x13
    "kor", // 0x14
    "hindi", // 0x15
    "arabic", // 0x16
    "rus", // 0x17
    "rus", // 0x18
    "rus", // 0x19
    "csy", // 0x1a
    "ell", // 0x1b
    "hun", // 0x1c
    "isl", // 0x1d
    "romanian", // 0x1e
    "latin", // 0x1f
    "sky", // 0x20
    "albanian", // 0x21
    "trk", // 0x22
    "ptb", // 0x23
    "frs", // 0x24
    "frc", // 0x25
    "frb", // 0x26
    "des", // 0x27
    "its", // 0x28
    "nlb", // 0x29
    "esm", // 0x2a
    "tagalog", // 0x2b
    "vietnamese", // 0x2c
};

// Slot 16: each language's English name.
constexpr const char *kLanguageNames[0x2c] = {
    ts2_rva_e9f278, // 0x1
    ts2_rva_e9f280, // 0x2
    ts2_rva_e9f28c, // 0x3
    ts2_rva_e9f294, // 0x4
    ts2_rva_e9f29c, // 0x5
    ts2_rva_e9f2a4, // 0x6
    ts2_rva_e9f2d4, // 0x7
    ts2_rva_e9f2ac, // 0x8
    ts2_rva_e9f2b4, // 0x9
    ts2_rva_e9f2dc, // 0xa
    ts2_rva_e9f2e8, // 0xb
    ts2_rva_e9f2bc, // 0xc
    ts2_rva_e9f2c4, // 0xd
    ts2_rva_e9f2fc, // 0xe
    ts2_rva_e9f2f0, // 0xf
    ts2_rva_e9f2cc, // 0x10
    ts2_rva_e9f320, // 0x11
    ts2_rva_e9f334, // 0x12
    ts2_rva_e9f348, // 0x13
    ts2_rva_e9f350, // 0x14
    ts2_rva_e9f358, // 0x15
    ts2_rva_e9f360, // 0x16
    ts2_rva_e9f368, // 0x17
    ts2_rva_e9f374, // 0x18
    ts2_rva_e9f380, // 0x19
    ts2_rva_e9f38c, // 0x1a
    ts2_rva_e9f394, // 0x1b
    ts2_rva_e9f39c, // 0x1c
    ts2_rva_e9f3a8, // 0x1d
    ts2_rva_e9f3b4, // 0x1e
    ts2_rva_e9f3c0, // 0x1f
    ts2_rva_e9f3c8, // 0x20
    ts2_rva_e9f3d0, // 0x21
    ts2_rva_e9f3dc, // 0x22
    ts2_rva_e9f308, // 0x23
    ts2_rva_e9f3e4, // 0x24
    ts2_rva_e9f3f4, // 0x25
    ts2_rva_e9f404, // 0x26
    ts2_rva_e9f414, // 0x27
    ts2_rva_e9f424, // 0x28
    ts2_rva_e9f434, // 0x29
    ts2_rva_e9f444, // 0x2a
    ts2_rva_e9f454, // 0x2b
    ts2_rva_e9f45c, // 0x2c
};

// Slot 24: each language's two-letter code.
constexpr const char *kLanguageCodes[0x2c] = {
    "en", // 0x1
    "uk", // 0x2
    "fr", // 0x3
    "de", // 0x4
    "it", // 0x5
    "es", // 0x6
    "nl", // 0x7
    "da", // 0x8
    "sv", // 0x9
    "no", // 0xa
    "fi", // 0xb
    "iw", // 0xc
    "ru", // 0xd
    "pt", // 0xe
    "ja", // 0xf
    "pl", // 0x10
    "zh", // 0x11
    "zh", // 0x12
    "th", // 0x13
    "ko", // 0x14
    "hi", // 0x15
    "ar", // 0x16
    "bg", // 0x17
    "ru", // 0x18
    "uk", // 0x19
    "cs", // 0x1a
    "el", // 0x1b
    "hu", // 0x1c
    "is", // 0x1d
    "ro", // 0x1e
    "la", // 0x1f
    "sk", // 0x20
    "al", // 0x21
    "tr", // 0x22
    "pt", // 0x23
    "fr", // 0x24
    "fr", // 0x25
    "fr", // 0x26
    "gr", // 0x27
    "it", // 0x28
    "nl", // 0x29
    "sp", // 0x2a
    "tl", // 0x2b
    "vi", // 0x2c
};

// Slot 26: each country's code (0: none, the default case).
constexpr const char *kCountryCodes[0x38] = {
    "al", // 0x1
    "ar", // 0x2
    "au", // 0x3
    "at", // 0x4
    "be", // 0x5
    "br", // 0x6
    "bg", // 0x7
    "ca", // 0x8
    "cl", // 0x9
    "cn", // 0xa
    "co", // 0xb
    "cu", // 0xc
    "cz", // 0xd
    "dk", // 0xe
    "eg", // 0xf
    "fi", // 0x10
    "fr", // 0x11
    "ge", // 0x12
    "de", // 0x13
    "gr", // 0x14
    nullptr, // 0x15
    "hk", // 0x16
    "hu", // 0x17
    "is", // 0x18
    "in", // 0x19
    "ir", // 0x1a
    "iq", // 0x1b
    "ie", // 0x1c
    "il", // 0x1d
    "it", // 0x1e
    "jp", // 0x1f
    "kr", // 0x20
    "mx", // 0x21
    "nl", // 0x22
    "nz", // 0x23
    "no", // 0x24
    "ph", // 0x25
    "pl", // 0x26
    "pt", // 0x27
    "ro", // 0x28
    "ru", // 0x29
    "sg", // 0x2a
    "sk", // 0x2b
    "si", // 0x2c
    "es", // 0x2d
    "se", // 0x2e
    "ch", // 0x2f
    "sy", // 0x30
    "tw", // 0x31
    "th", // 0x32
    "tr", // 0x33
    "ua", // 0x34
    "gb", // 0x35
    "us", // 0x36
    "vn", // 0x37
    "yu", // 0x38
};

// Slot 30: each country's language, countries 2 to 0x38 (0: none, as the default).
constexpr uint32_t kCountryLanguage[0x37] = {
    0x6, // 0x2
    0x2, // 0x3
    0x4, // 0x4
    0x26, // 0x5
    0x23, // 0x6
    0x17, // 0x7
    0x1, // 0x8
    0x6, // 0x9
    0x11, // 0xa
    0x6, // 0xb
    0x6, // 0xc
    0x1a, // 0xd
    0x8, // 0xe
    0x1, // 0xf
    0xb, // 0x10
    0x0, // 0x11
    0xd, // 0x12
    0x4, // 0x13
    0x1b, // 0x14
    0x0, // 0x15
    0x12, // 0x16
    0x1c, // 0x17
    0x1d, // 0x18
    0x1, // 0x19
    0x16, // 0x1a
    0x16, // 0x1b
    0x2, // 0x1c
    0xc, // 0x1d
    0x5, // 0x1e
    0xf, // 0x1f
    0x14, // 0x20
    0x2a, // 0x21
    0x7, // 0x22
    0x2, // 0x23
    0xa, // 0x24
    0x2b, // 0x25
    0x10, // 0x26
    0xe, // 0x27
    0x1e, // 0x28
    0xd, // 0x29
    0x11, // 0x2a
    0x20, // 0x2b
    0x1, // 0x2c
    0x6, // 0x2d
    0x9, // 0x2e
    0x2, // 0x2f
    0x1, // 0x30
    0x12, // 0x31
    0x13, // 0x32
    0x0, // 0x33
    0x19, // 0x34
    0x2, // 0x35
    0x1, // 0x36
    0x2c, // 0x37
    0x20, // 0x38
};

// Slot 31: each language's country.
constexpr uint32_t kLanguageCountry[0x2c] = {
    0x36, // 0x1
    0x35, // 0x2
    0x11, // 0x3
    0x13, // 0x4
    0x1e, // 0x5
    0x2d, // 0x6
    0x22, // 0x7
    0xe, // 0x8
    0x2e, // 0x9
    0x24, // 0xa
    0x10, // 0xb
    0x1d, // 0xc
    0x29, // 0xd
    0x27, // 0xe
    0x1f, // 0xf
    0x26, // 0x10
    0xa, // 0x11
    0x16, // 0x12
    0x32, // 0x13
    0x20, // 0x14
    0x19, // 0x15
    0x1a, // 0x16
    0x7, // 0x17
    0x29, // 0x18
    0x34, // 0x19
    0xd, // 0x1a
    0x14, // 0x1b
    0x17, // 0x1c
    0x18, // 0x1d
    0x28, // 0x1e
    0x1e, // 0x1f
    0x2b, // 0x20
    0x1, // 0x21
    0x33, // 0x22
    0x6, // 0x23
    0x2f, // 0x24
    0x8, // 0x25
    0x5, // 0x26
    0x2f, // 0x27
    0x2f, // 0x28
    0x5, // 0x29
    0x21, // 0x2a
    0x25, // 0x2b
    0x37, // 0x2c
};

// Slot 34: each country's English name.
constexpr const char *kCountryNames[0x38] = {
    ts2_rva_e9f5d4, // 0x1
    ts2_rva_e9f5dc, // 0x2
    ts2_rva_e9f5e8, // 0x3
    ts2_rva_e9f5f4, // 0x4
    ts2_rva_e9f5fc, // 0x5
    ts2_rva_e9f604, // 0x6
    ts2_rva_e9f60c, // 0x7
    ts2_rva_e9f618, // 0x8
    ts2_rva_e9f620, // 0x9
    ts2_rva_e9f628, // 0xa
    ts2_rva_e9f630, // 0xb
    ts2_rva_e9f63c, // 0xc
    ts2_rva_e9f644, // 0xd
    ts2_rva_e9f654, // 0xe
    ts2_rva_e9f65c, // 0xf
    ts2_rva_e9f664, // 0x10
    ts2_rva_e9f66c, // 0x11
    ts2_rva_e9f674, // 0x12
    ts2_rva_e9f67c, // 0x13
    ts2_rva_e9f684, // 0x14
    ts2_rva_e9f68c, // 0x15
    ts2_rva_e9f698, // 0x16
    ts2_rva_e9f6a4, // 0x17
    ts2_rva_e9f6ac, // 0x18
    ts2_rva_e9f6b4, // 0x19
    ts2_rva_e9f6bc, // 0x1a
    ts2_rva_e9f6c4, // 0x1b
    ts2_rva_e9f6cc, // 0x1c
    ts2_rva_e9f6d4, // 0x1d
    ts2_rva_e9f6dc, // 0x1e
    ts2_rva_e9f6e4, // 0x1f
    ts2_rva_e9f6ec, // 0x20
    ts2_rva_e9f6f4, // 0x21
    ts2_rva_e9f6fc, // 0x22
    ts2_rva_e9f708, // 0x23
    ts2_rva_e9f714, // 0x24
    ts2_rva_e9f71c, // 0x25
    ts2_rva_e9f728, // 0x26
    ts2_rva_e9f730, // 0x27
    ts2_rva_e9f73c, // 0x28
    ts2_rva_e9f744, // 0x29
    ts2_rva_e9f74c, // 0x2a
    ts2_rva_e9f758, // 0x2b
    ts2_rva_e9f764, // 0x2c
    ts2_rva_e9f770, // 0x2d
    ts2_rva_e9f778, // 0x2e
    ts2_rva_e9f780, // 0x2f
    ts2_rva_e9f78c, // 0x30
    ts2_rva_d9b9d0, // 0x31
    ts2_rva_e9f794, // 0x32
    ts2_rva_e9f7a0, // 0x33
    ts2_rva_e9f7a8, // 0x34
    ts2_rva_e9f7b0, // 0x35
    ts2_rva_e9f7c0, // 0x36
    ts2_rva_e9f7d0, // 0x37
    ts2_rva_e9f7d8, // 0x38
};

// Slot 12: the LCIDs (low word) that map to a language other than the default (1), in order.
constexpr LcidLanguage kLcidLanguages[] = {
    {0x0401, 0x16},
    {0x0402, 0x17},
    {0x0404, 0x12},
    {0x0405, 0x1a},
    {0x0406, 0x8},
    {0x0407, 0x4},
    {0x0408, 0x1b},
    {0x040a, 0x6},
    {0x040b, 0xb},
    {0x040c, 0x3},
    {0x040d, 0xc},
    {0x040e, 0x1c},
    {0x040f, 0x1d},
    {0x0410, 0x5},
    {0x0411, 0xf},
    {0x0412, 0x14},
    {0x0413, 0x7},
    {0x0414, 0xa},
    {0x0415, 0x10},
    {0x0416, 0x23},
    {0x0418, 0x1e},
    {0x0419, 0xd},
    {0x041b, 0x20},
    {0x041c, 0x21},
    {0x041d, 0x9},
    {0x041e, 0x13},
    {0x041f, 0x22},
    {0x0422, 0x19},
    {0x042a, 0x2c},
    {0x0439, 0x15},
    {0x0801, 0x16},
    {0x0804, 0x11},
    {0x0807, 0x4},
    {0x0809, 0x2},
    {0x080a, 0x2a},
    {0x080c, 0x3},
    {0x0810, 0x5},
    {0x0812, 0x14},
    {0x0813, 0x7},
    {0x0814, 0xa},
    {0x0816, 0xe},
    {0x081d, 0x9},
    {0x0c01, 0x16},
    {0x0c04, 0x12},
    {0x0c07, 0x4},
    {0x0c09, 0x2},
    {0x0c0a, 0x6},
    {0x0c0c, 0x3},
    {0x1001, 0x16},
    {0x1004, 0x11},
    {0x1007, 0x4},
    {0x100a, 0x6},
    {0x100c, 0x3},
    {0x1401, 0x16},
    {0x1404, 0x11},
    {0x1407, 0x4},
    {0x1409, 0x2},
    {0x140a, 0x6},
    {0x140c, 0x3},
    {0x1801, 0x16},
    {0x1809, 0x2},
    {0x180a, 0x6},
    {0x180c, 0x3},
    {0x1c01, 0x16},
    {0x1c09, 0x2},
    {0x1c0a, 0x6},
    {0x2001, 0x16},
    {0x2009, 0x2},
    {0x200a, 0x6},
    {0x2401, 0x16},
    {0x2409, 0x2},
    {0x240a, 0x6},
    {0x2801, 0x16},
    {0x2809, 0x2},
    {0x280a, 0x6},
    {0x2c01, 0x16},
    {0x2c09, 0x2},
    {0x2c0a, 0x6},
    {0x3001, 0x16},
    {0x3009, 0x2},
    {0x300a, 0x6},
    {0x3401, 0x16},
    {0x3409, 0x2},
    {0x340a, 0x6},
    {0x3801, 0x16},
    {0x380a, 0x6},
    {0x3c01, 0x16},
    {0x3c0a, 0x6},
    {0x4001, 0x16},
    {0x400a, 0x6},
    {0x440a, 0x6},
    {0x480a, 0x6},
    {0x4c0a, 0x6},
    {0x500a, 0x6},
};

// The text of `id` (1 to N) in `table`, or null (outside the table, or an empty entry).
template <size_t N> const char *TableText(const char *const (&table)[N], uint32_t id)
{
    if (id - 1 >= N) return nullptr;
    return table[id - 1];
}

} // namespace

// ---- the list element ----------------------------------------------------------------------------------------------

cRZLanguageNameEntry::cRZLanguageNameEntry(const cRZString &text)
{
    String()->Construct(text, 0, 0xffffffffu);
}

cRZLanguageNameEntry::cRZLanguageNameEntry(const cRZLanguageNameEntry &other)
{
    String()->Construct(*reinterpret_cast<const cRZString *>(other.raw), 0, 0xffffffffu);
}

cRZLanguageNameEntry::~cRZLanguageNameEntry()
{
    As<ifaces::DNAOwnedString>(String())->DeletingDestructor(0);
}

// ---- the CRT seam --------------------------------------------------------------------------------------------------

cRZLanguageManagerCrt &LanguageManagerCrt()
{
    static cRZLanguageManagerCrt crt = {&std::setlocale, &_setmbcp};
    return crt;
}

// ---- construction --------------------------------------------------------------------------------------------------

cRZLanguageManager::cRZLanguageManager()
    : rz::cRZSystemService(kServiceId, kPriority), mUnused20(0), mLanguage(kDefaultLanguage), mCountry(kDefaultCountry)
{
    mUtility.Init();
    mUtility.SetLanguage(kDefaultLanguage);
    mUtility.SetCountry(kDefaultCountry);
}

cRZLanguageManager::~cRZLanguageManager()
{
    mUtility.Shutdown();
}

cIGZSystemService *__cdecl cRZLanguageManager::Create()
{
    return new cRZLanguageManager;
}

// ---- cIGZUnknown ---------------------------------------------------------------------------------------------------

bool cRZLanguageManager::QueryInterface(uint32_t riid, void **ppv)
{
    // Only the two faces' ids (not cIGZUnknown's 1); no test of ppv.
    if (riid == cIGZLanguageManager::kIid) {
        *ppv = static_cast<cIGZLanguageManager *>(this);
    } else if (riid == cIGZSystemService::kIID) {
        *ppv = static_cast<cIGZSystemService *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cRZLanguageManager::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cRZLanguageManager::Release() { return rz::cRZSystemService::Release(); }

// ---- the language --------------------------------------------------------------------------------------------------

bool cRZLanguageManager::Init() { return true; }
bool cRZLanguageManager::Shutdown() { return true; }

void cRZLanguageManager::AllowLanguage(uint32_t language)
{
    if (language <= kLastLanguage) mAllowedLanguages.insert(language);
}

void cRZLanguageManager::DisallowLanguage(uint32_t language) { mAllowedLanguages.erase(language); }

uint32_t cRZLanguageManager::GetLanguage() { return mLanguage; }

bool cRZLanguageManager::SetLanguage(uint32_t language)
{
    if (language == 0) language = kDefaultLanguage;
    if (language == mLanguage) return true;
    if (!IsLanguageAllowed(language)) return false;
    mLanguage = language;
    mUtility.SetLanguage(language);
    return ApplyLocale(language);
}

bool cRZLanguageManager::IsLanguageAllowed(uint32_t language)
{
    return mAllowedLanguages.empty() || mAllowedLanguages.count(language) != 0;
}

uint32_t cRZLanguageManager::GetUserDefaultLanguage()
{
    const LCID lcid = ImportSlot<LCID(WINAPI *)(), kIatGetUserDefaultLCID>()();
    return LanguageFromLcid(static_cast<uint16_t>(lcid));
}

uint32_t cRZLanguageManager::GetLanguageLcid(uint32_t language)
{
    if (language == 0) language = mLanguage;
    if (language - 1 >= std::size(kLanguageLcid)) return 1;
    return kLanguageLcid[language - 1];
}

uint32_t cRZLanguageManager::LanguageFromLcid(uint32_t lcid)
{
    const uint16_t id = static_cast<uint16_t>(lcid);
    for (const LcidLanguage &row : kLcidLanguages)
        if (row.lcid == id) return row.language;
    return 1;
}

bool cRZLanguageManager::GetLocaleName(cIGZString *out, uint32_t language)
{
    if (language == 0) language = mLanguage;
    const char *name = TableText(kLocaleNames, language);
    if (!name) return false;
    out->FromChar(name);
    return true;
}

bool cRZLanguageManager::NextAllowedLanguage(uint32_t *language)
{
    // Each candidate is stored before slot 9 sees it; one past the last id when none is allowed (unsigned, as the
    // original's jbe).
    while (*language <= kLastLanguage) {
        ++*language;
        if (IsLanguageAllowed(*language)) return true;
    }
    ++*language;
    return false;
}

bool cRZLanguageManager::HasLanguageName(cIGZString *out, uint32_t language)
{
    if (language == 0) language = mLanguage;
    GetLanguageName(out, language);
    return out->Strlen() != 0;
}

bool cRZLanguageManager::GetLanguageName(cIGZString *out, uint32_t language)
{
    if (language == 0) language = mLanguage;
    const char *name = TableText(kLanguageNames, language);
    if (!name) {
        out->FromChar(kEmptyText);
        return false;
    }
    out->FromChar(name);
    return true;
}

bool cRZLanguageManager::GetNativeLanguageName(cIGZString *out, uint32_t language)
{
    if (language == 0) language = mLanguage;
    const char *text = nullptr;
    switch (language) {
    case 1:
    case 2:
        text = ts2_rva_e9f278;
        break;
    case 3:
        text = ts2_rva_e9f468;
        break;
    case 4:
        text = ts2_rva_e9f474;
        break;
    case 5:
        text = ts2_rva_e9f47c;
        break;
    case 6:
        text = ts2_rva_e9f488;
        break;
    case 7:
        text = ts2_rva_e9f4b4;
        break;
    case 8:
        text = ts2_rva_e9f494;
        break;
    case 9:
        text = ts2_rva_e9f49c;
        break;
    case 0xb:
        text = ts2_rva_e9f4c0;
        break;
    case 0xd:
        text = ts2_rva_e9f2c4;
        break;
    case 0xe:
    case 0x23:
        text = ts2_rva_e9f4c8;
        break;
    case 0xa:
    case 0xc:
    case 0xf:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
        text = ts2_rva_e9f4a4;
        break;
    default:
        break;
    }
    if (text) out->FromChar(text);
    bool result = true;
    // ORIGINAL-BUG: the test is inverted: a name just written (or text the string already held) is replaced by
    // "Untranslated" and the answer is false; only an unknown language with an empty string answers true.
    if (out->Strlen() != 0) {
        out->FromChar(ts2_rva_e9f4a4);
        result = false;
    }
    cRZLanguageUtility::ToDefaultEncoding(out);
    return result;
}

bool cRZLanguageManager::FindByName(NameGetter getName, uint32_t last, uint32_t none, const cIGZString *name,
                                    uint32_t *id)
{
    LocalText candidate;
    for (uint32_t i = 1; i <= last; ++i) {
        if (!(this->*getName)(candidate.I(), i)) continue;
        if (mUtility.Compare(name, candidate.I(), false) == 0) {
            *id = i;
            return true;
        }
    }
    *id = none;
    return false;
}

bool cRZLanguageManager::LanguageFromName(const cIGZString *name, uint32_t *language)
{
    return FindByName(&cIGZLanguageManager::GetLanguageName, kLastLanguage, kDefaultLanguage, name, language);
}

bool cRZLanguageManager::LanguageFromNativeName(const cIGZString *name, uint32_t *language)
{
    return FindByName(&cIGZLanguageManager::GetNativeLanguageName, kLastLanguage, kDefaultLanguage, name, language);
}

bool cRZLanguageManager::TranslateLanguageName(cIGZString *name, uint32_t language)
{
    LocalText copy(*name);
    // ORIGINAL-BUG: the original calls its own slot (20) on the copy, so it recurses until the stack runs out.
    const bool result = TranslateLanguageName(copy.I(), language);
    if (result) name->FromChar(copy.s.mString.c_str());
    return result;
}

bool cRZLanguageManager::GetLanguageNameAgain(cIGZString *out, uint32_t language) { return GetLanguageName(out, language); }

bool cRZLanguageManager::GetNativeLanguageNameAgain(cIGZString *out, uint32_t language)
{
    return GetNativeLanguageName(out, language);
}

uint32_t cRZLanguageManager::GetBaseLanguage(uint32_t language)
{
    if (language == 0) language = mLanguage;
    switch (language) {
    case 2:
        return 1;
    case 0x24:
    case 0x25:
    case 0x26:
        return 3;
    case 0x27:
        return 4;
    case 0x28:
        return 5;
    case 0x29:
        return 7;
    case 0x2a:
        return 6;
    case 0x17:
    case 0x18:
    case 0x19:
        return 0xd;
    default:
        return language;
    }
}

bool cRZLanguageManager::GetLanguageCode(cIGZString *out, uint32_t language)
{
    if (language == 0) language = mLanguage;
    const char *code = TableText(kLanguageCodes, language);
    if (!code) {
        out->FromChar(kEmptyText);
        return false;
    }
    out->FromChar(code);
    return true;
}

bool cRZLanguageManager::LanguageFromCode(const cIGZString *code, uint32_t *language)
{
    return FindByName(&cIGZLanguageManager::GetLanguageCode, kLastLanguage, kDefaultLanguage, code, language);
}

// ---- the country ---------------------------------------------------------------------------------------------------

bool cRZLanguageManager::GetCountryCode(cIGZString *out, uint32_t country)
{
    if (country == 0) country = mCountry;
    const char *code = TableText(kCountryCodes, country);
    if (!code) {
        out->FromChar(kEmptyText);
        return false;
    }
    out->FromChar(code);
    return true;
}

bool cRZLanguageManager::CountryFromCode(const cIGZString *code, uint32_t *country)
{
    return FindByName(&cIGZLanguageManager::GetCountryCode, kLastCountry + 1, kDefaultCountry, code, country);
}

uint32_t cRZLanguageManager::GetCountry() { return mCountry; }

bool cRZLanguageManager::SetCountry(uint32_t country)
{
    if (country == 0) country = kDefaultCountry;
    mCountry = country;
    mUtility.SetCountry(country);
    return true;
}

uint32_t cRZLanguageManager::GetCountryLanguage(uint32_t country)
{
    if (country == 0) country = mCountry;
    if (country - 2 >= std::size(kCountryLanguage)) return 0;
    return kCountryLanguage[country - 2];
}

uint32_t cRZLanguageManager::GetLanguageCountry(uint32_t language)
{
    if (language == 0) language = mLanguage;
    if (language - 1 >= std::size(kLanguageCountry)) return kDefaultCountry;
    return kLanguageCountry[language - 1];
}

int32_t cRZLanguageManager::UnidentifiedNegativeOne() { return -1; }
bool cRZLanguageManager::UnidentifiedAccept(uint32_t) { return true; }

bool cRZLanguageManager::GetCountryName(cIGZString *out, uint32_t country)
{
    if (country == 0) country = mCountry;
    const char *name = TableText(kCountryNames, country);
    if (!name) {
        out->FromChar(ts2_rva_e9f7e4);
        return false;
    }
    out->FromChar(name);
    return true;
}

bool cRZLanguageManager::GetCountryNameAgain(cIGZString *out, uint32_t country) { return GetCountryName(out, country); }

bool cRZLanguageManager::CountryFromName(const cIGZString *name, uint32_t *country)
{
    return FindByName(&cIGZLanguageManager::GetCountryName, kLastCountry + 1, kDefaultCountry, name, country);
}

bool cRZLanguageManager::CountryFromNameAgain(const cIGZString *name, uint32_t *country)
{
    return FindByName(&cIGZLanguageManager::GetCountryNameAgain, kLastCountry + 1, kDefaultCountry, name, country);
}

// ---- utilities -----------------------------------------------------------------------------------------------------

cIGZLanguageUtility *cRZLanguageManager::GetLanguageUtility(uint32_t language)
{
    if (language == 0 || language == mLanguage) return &mUtility;
    return nullptr;
}

cIGZLanguageUtility *cRZLanguageManager::CreateLanguageUtility(uint32_t language)
{
    // Not Init'ed (the constructor's utility is); the caller holds the one reference.
    cRZLanguageUtility *utility = new cRZLanguageUtility;
    utility->AddRef();
    utility->SetLanguage(language);
    return utility;
}

float cRZLanguageManager::UnidentifiedFactor(uint32_t) { return 1.0f; }
void cRZLanguageManager::UnidentifiedNoOp(uint32_t, uint32_t) {}

bool cRZLanguageManager::UnidentifiedCopyPair(uint32_t lo, uint32_t hi, uint32_t *out, uint32_t)
{
    out[0] = lo;
    out[1] = hi;
    return true;
}

bool cRZLanguageManager::UnidentifiedCopyWord(uint32_t value, uint32_t *out, uint32_t)
{
    *out = value;
    return true;
}

bool cRZLanguageManager::UnidentifiedCopyPairWithArg(uint32_t lo, uint32_t hi, uint32_t, uint32_t *out, uint32_t)
{
    out[0] = lo;
    out[1] = hi;
    return true;
}

bool cRZLanguageManager::UnidentifiedCopyWordWithArg(uint32_t value, uint32_t, uint32_t *out, uint32_t)
{
    *out = value;
    return true;
}

void cRZLanguageManager::GetLanguageNames(std::list<cRZLanguageNameEntry> *out)
{
    out->clear();
    for (uint32_t language = 1; language <= kLastLanguage; ++language) {
        if (!NextAllowedLanguage(&language)) continue;
        LocalText name;
        GetLanguageName(name.I(), language);
        out->emplace_back(name.s);
    }
}

void cRZLanguageManager::GetAllowedLanguages(std::list<uint32_t> *out)
{
    out->clear();
    for (uint32_t language : mAllowedLanguages) out->push_back(language);
}

// ---- the CRT locale ------------------------------------------------------------------------------------------------

char *cRZLanguageManager::SetLocale(int category, const char *locale)
{
    ts2_rva_ff23a4 = -3;
    return LanguageManagerCrt().setLocale(category, locale);
}

bool cRZLanguageManager::ApplyLocale(uint32_t language)
{
    LocalText name;
    if (!GetLocaleName(name.I(), language)) return false;
    const char *text = name.s.mString.c_str();
    if (SetLocale(LC_COLLATE, text) && SetLocale(LC_MONETARY, text) && SetLocale(LC_NUMERIC, text) &&
        SetLocale(LC_TIME, text))
        LanguageManagerCrt().setMbcp(_MB_CP_LOCALE);
    return true;
}
