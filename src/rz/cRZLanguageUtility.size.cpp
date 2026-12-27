#include "rz/cRZLanguageUtility.h"

#include "rz/cRZLanguageManager.h" // the "Untranslated" marker (ts2_rva_e9f4a4)

#include "app/AppServices2.h"
#include "game/game.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

namespace {

constexpr char kNoBreakSpaceText[] = "\xc2\xa0";
constexpr char kCommaText[] = ",";
constexpr char kPeriodText[] = ".";
constexpr char kMinusText[] = "-";
constexpr char kSpaceText[] = " ";
constexpr char kMiddleDotText[] = "\xc2\xb7";
constexpr char kInt64Format[] = "%lld";
constexpr char kPercentText[] = "%";
constexpr char kDoublePercentText[] = "%%";
constexpr char kConversionChars[] = "fegEGcCdiouxXnpsSlLIh"; // every printf conversion and size letter
constexpr char kFloatConversions[] = "fegEG";
constexpr char kDigitsAndSpace[] = "0123456789 ";
constexpr char kOneText[] = "1";
constexpr char kForce12HourSetting[] = "force12HrTime";

// The settings service: the framework's slot 5 with these ids gives the string-keyed property set.
constexpr uint32_t kSettingsId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;

// Import address table slots.
constexpr IatSlot kIatCharLowerBuffA = &ts2_rva_d9a508;
constexpr IatSlot kIatCharUpperBuffA = &ts2_rva_d9a504;
constexpr IatSlot kIatCompareStringA = &ts2_rva_d9a3c8;
using CharBuffFn = uint32_t(__stdcall *)(char *text, uint32_t length);
using CompareStringFn = int32_t(__stdcall *)(uint32_t locale, uint32_t flags, const char *a, int32_t aLength, const char *b,
                                             int32_t bLength);
constexpr uint32_t kLocaleUserDefault = 0x400;

// A cRZString in the frame (the original's locals carry the game's string vtable, as these do).
struct LocalText {
    union {
        cRZString s;
    };
    LocalText() { s.Construct(); }
    explicit LocalText(const char *text) { s.Construct(text); }
    ~LocalText() { s.Destruct(); }
    LocalText(const LocalText &) = delete;
    LocalText &operator=(const LocalText &) = delete;
    cIGZString *I() { return s.AsInterface(); }
};

// ---- the name tables (slots 5 to 8) --------------------------------------------------------------------------------
// Rows of names (entry i is index i + 1; nullptr: no text; owned statics, cRZLanguageUtility.h) and, per language id,
// the row it uses (-1: none). Read from the
// original's jump tables.

constexpr const char *kDayNames[][7] = {
    {ts2_rva_e095d0, ts2_rva_e095d8, ts2_rva_e095e0, ts2_rva_e095ec, ts2_rva_e095f8, ts2_rva_e09600, ts2_rva_e095c8},
    {ts2_rva_e9f7fc, ts2_rva_e9f804, ts2_rva_e9f80c, ts2_rva_e9f818, ts2_rva_e9f820, ts2_rva_e9f82c, ts2_rva_e9f834},
    {ts2_rva_e9f840, ts2_rva_e9f848, ts2_rva_e9f854, ts2_rva_e9f860, ts2_rva_e9f86c, ts2_rva_e9f874, ts2_rva_e9f87c},
    {ts2_rva_e9f954, ts2_rva_e9f95c, ts2_rva_e9f968, ts2_rva_e9f974, ts2_rva_e9f980, ts2_rva_e9f98c, ts2_rva_e9f994},
    {ts2_rva_e9f884, ts2_rva_e9f88c, ts2_rva_e9f894, ts2_rva_e9f8a0, ts2_rva_e9f8a8, ts2_rva_e9f8b0, ts2_rva_e9f8b8},
    {ts2_rva_e9f910, ts2_rva_e9f918, ts2_rva_e9f920, ts2_rva_e9f92c, ts2_rva_e9f938, ts2_rva_e9f940, ts2_rva_e9f94c},
    {ts2_rva_e9f9ec, ts2_rva_e9f9f4, ts2_rva_e9f9fc, ts2_rva_e9fa04, ts2_rva_e9fa0c, ts2_rva_e9fa14, ts2_rva_e9fa1c},
    {ts2_rva_e9f9a0, ts2_rva_e9f9ac, ts2_rva_e9f9b4, ts2_rva_e9f9c0, ts2_rva_e9f9c8, ts2_rva_e9f9d4, ts2_rva_e9f9e0},
    {ts2_rva_e9f8c0, ts2_rva_e9f8d0, ts2_rva_e9f8dc, ts2_rva_e9f8ec, ts2_rva_e9f8fc, ts2_rva_e9f908, ts2_rva_e9f8b8},
    {ts2_rva_e9fa24, ts2_rva_e9fa30, ts2_rva_e9fa3c, ts2_rva_e9fa48, ts2_rva_e9fa54, ts2_rva_e9fa60, ts2_rva_e9fa6c},
    {ts2_rva_e9fa78, ts2_rva_e9fa84, ts2_rva_e9fa90, ts2_rva_e9fa9c, ts2_rva_e9faa8, ts2_rva_e9fab4, ts2_rva_e9fac0},
    {ts2_rva_e9facc, ts2_rva_e9fad8, ts2_rva_e9fae4, ts2_rva_e9faf0, ts2_rva_e9fafc, ts2_rva_e9fb08, ts2_rva_e9fb14},
};
constexpr int8_t kDayNamesRow[0x24] = {-1, 0,  0,  1,  2,  3,  4,  5,  6,  0,  6,  7,  0,  0,  8,  9,  0,  10,
                                       10, 0,  11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 8};

constexpr const char *kShortDayNames[][7] = {
    {ts2_rva_e095b0, ts2_rva_e095b4, ts2_rva_e095b8, ts2_rva_e9fb20, ts2_rva_e095c0, ts2_rva_e095c4, ts2_rva_e095ac},
    {ts2_rva_e9fb28, ts2_rva_e9fb2c, ts2_rva_e9fb30, ts2_rva_e9fb34, ts2_rva_e9fb38, ts2_rva_e9fb3c, ts2_rva_e9fb40},
    {ts2_rva_e9fb44, ts2_rva_e9fb48, ts2_rva_e9fb4c, ts2_rva_e9fb50, ts2_rva_e9fb54, ts2_rva_e9fb58, ts2_rva_e9fb5c},
    {ts2_rva_e9fbb8, ts2_rva_da30f0, ts2_rva_e9fbbc, ts2_rva_e9fbc0, ts2_rva_e9fbc4, ts2_rva_e9fb74, ts2_rva_e9fb78},
    {ts2_rva_d9d538, ts2_rva_df3b38, ts2_rva_d9d54c, ts2_rva_e51e74, ts2_rva_e51e90, ts2_rva_d9d548, ts2_rva_d9d544},
    {ts2_rva_e9fba4, ts2_rva_e9fb48, ts2_rva_e9fba8, ts2_rva_e9fb50, ts2_rva_e9fbac, ts2_rva_e9fbb0, ts2_rva_e9fbb4},
    {ts2_rva_e9fc48, ts2_rva_e9fc4c, ts2_rva_e9fb88, ts2_rva_e9fb8c, ts2_rva_e9fb90, ts2_rva_e9fc50, ts2_rva_e9fc58},
    {ts2_rva_e9fb7c, ts2_rva_e9fb84, ts2_rva_e9fb88, ts2_rva_e9fb8c, ts2_rva_e9fb90, ts2_rva_e9fb94, ts2_rva_e9fb9c},
    {ts2_rva_e9fbf8, ts2_rva_e9fbfc, ts2_rva_e9fc00, ts2_rva_e9fc04, ts2_rva_e9fc08, ts2_rva_e9f538, ts2_rva_e9fc0c},
    {ts2_rva_e9fbc8, ts2_rva_e9fbcc, ts2_rva_e9fbd0, ts2_rva_e9fbd4, ts2_rva_e9fbd8, ts2_rva_e9fbdc, ts2_rva_e9fbe0},
    {ts2_rva_e9fb60, ts2_rva_e9fb64, ts2_rva_e9fb68, ts2_rva_e9fb6c, ts2_rva_e9fb70, ts2_rva_e9fb74, ts2_rva_e9fb78},
    {ts2_rva_e9fa24, ts2_rva_e9fa30, ts2_rva_e9fa3c, ts2_rva_e9fa48, ts2_rva_e9fa54, ts2_rva_e9fa60, ts2_rva_e9fa6c},
    {ts2_rva_e9fbe4, ts2_rva_e9fbe8, ts2_rva_e9fbec, ts2_rva_e9fbf0, ts2_rva_e9fbf4, ts2_rva_e9fb5c, ts2_rva_db0888},
    {ts2_rva_e9fa78, ts2_rva_e9fa84, ts2_rva_e9fa90, ts2_rva_e9fa9c, ts2_rva_e9faa8, ts2_rva_e9fab4, ts2_rva_e9fac0},
    {ts2_rva_e9fc10, ts2_rva_e9fc18, ts2_rva_e9fc1c, ts2_rva_e9fc20, ts2_rva_e9fc24, ts2_rva_e9fc2c, ts2_rva_e9fc30},
    {ts2_rva_e9facc, ts2_rva_e9fad8, ts2_rva_e9fae4, ts2_rva_e9faf0, ts2_rva_e9fafc, ts2_rva_e9fb08, ts2_rva_e9fb14},
    {ts2_rva_e9fbe4, ts2_rva_e9fc34, ts2_rva_e9fc38, ts2_rva_e9fc3c, ts2_rva_e9fc40, ts2_rva_e9fb5c, ts2_rva_e9fc44},
};
constexpr int8_t kShortDayNamesRow[0x24] = {-1, 0,  0,  1,  2,  3,  4,  5,  6,  7,  -1, 8,  -1, 9,  10, 11, 12, 13,
                                            13, 14, 15, -1, -1, -1, -1, -1, 16, -1, -1, -1, -1, -1, -1, -1, -1, 10};

constexpr const char *kMonthNames[][12] = {
    {ts2_rva_e0960c, ts2_rva_e09614, ts2_rva_e09620, ts2_rva_e09628, ts2_rva_da30f8, ts2_rva_e09630, ts2_rva_e09638,
     ts2_rva_e09640, ts2_rva_e09648, ts2_rva_e09654, ts2_rva_e0965c, ts2_rva_e09668},
    {ts2_rva_e9fc60, ts2_rva_e9fc68, ts2_rva_e9fc70, ts2_rva_e9fc78, ts2_rva_e9fc80, ts2_rva_e9fc84, ts2_rva_e9fc8c,
     ts2_rva_e9fc94, ts2_rva_e9fc9c, ts2_rva_e9fca8, ts2_rva_e9fcb0, ts2_rva_e9fcbc},
    {ts2_rva_e9fcc8, ts2_rva_e9fcd0, ts2_rva_e9fcd8, ts2_rva_e09628, ts2_rva_e9fce0, ts2_rva_e9fce4, ts2_rva_e9fcec,
     ts2_rva_e09640, ts2_rva_e09648, ts2_rva_e9fcf4, ts2_rva_e0965c, ts2_rva_e9fcfc},
    {ts2_rva_e9fe14, ts2_rva_e9fe1c, ts2_rva_e9fd18, ts2_rva_e9fe28, ts2_rva_e9fe30, ts2_rva_e9fe38, ts2_rva_e9fe40,
     ts2_rva_e9fd40, ts2_rva_e9fe48, ts2_rva_e9fe54, ts2_rva_e9fe5c, ts2_rva_e9fe68},
    {ts2_rva_e9fd08, ts2_rva_e9fd10, ts2_rva_e9fd18, ts2_rva_e9fd20, ts2_rva_e9fd28, ts2_rva_e9fd30, ts2_rva_e9fd38,
     ts2_rva_e9fd40, ts2_rva_e9fd48, ts2_rva_e9fd54, ts2_rva_e9fd5c, ts2_rva_e9fd68},
    {ts2_rva_e9fdd4, ts2_rva_e9fddc, ts2_rva_e9fdfc, ts2_rva_e09628, ts2_rva_e9fe04, ts2_rva_e9fce4, ts2_rva_e9fcec,
     ts2_rva_e9fe08, ts2_rva_e09648, ts2_rva_e9fcf4, ts2_rva_e0965c, ts2_rva_e09668},
    {ts2_rva_e9fef0, ts2_rva_e9fef8, ts2_rva_e9ff00, ts2_rva_e9ff08, ts2_rva_e9ff10, ts2_rva_e9ff14, ts2_rva_e9ff1c,
     ts2_rva_e9ff24, ts2_rva_e9ff2c, ts2_rva_e9ff38, ts2_rva_e9ff40, ts2_rva_e9ff4c},
    {ts2_rva_e9fdd4, ts2_rva_e9fddc, ts2_rva_e9fde8, ts2_rva_e09628, ts2_rva_e9fdf0, ts2_rva_e9fce4, ts2_rva_e9fcec,
     ts2_rva_e9fdf4, ts2_rva_e09648, ts2_rva_e9fcf4, ts2_rva_e0965c, ts2_rva_e09668},
    {ts2_rva_e9fe74, ts2_rva_e9fe7c, ts2_rva_e9fe88, ts2_rva_e9fe94, ts2_rva_e9fea0, ts2_rva_e9feac, ts2_rva_e9feb4,
     ts2_rva_e9fec0, ts2_rva_e9fec8, ts2_rva_e9fed0, ts2_rva_e9fed8, ts2_rva_e9fee4},
    {ts2_rva_e9fd74, ts2_rva_e9fd7c, ts2_rva_e9fd88, ts2_rva_e9fd20, ts2_rva_e9fd90, ts2_rva_e9fd98, ts2_rva_e9fda0,
     ts2_rva_e9fd40, ts2_rva_e9fda8, ts2_rva_e9fdb4, ts2_rva_e9fdbc, ts2_rva_e9fdc8},
    // Japanese: no text for February (the original's table has no case for it).
    {ts2_rva_e9ffd0, nullptr, ts2_rva_e9ffd8, ts2_rva_e9ffe0, ts2_rva_e9ffe8, ts2_rva_e9fff0, ts2_rva_e9fff8,
     ts2_rva_ea0000, ts2_rva_ea0008, ts2_rva_ea0010, ts2_rva_ea0018, ts2_rva_ea0020},
    {ts2_rva_e9ff58, ts2_rva_e9ff60, ts2_rva_e9ff68, ts2_rva_e9ff70, ts2_rva_e9fdf0, ts2_rva_e9ff7c, ts2_rva_e9ff88,
     ts2_rva_e9ff90, ts2_rva_e9ff9c, ts2_rva_e9ffa8, ts2_rva_e9ffb8, ts2_rva_e9ffc4},
    {ts2_rva_ea0028, ts2_rva_ea0030, ts2_rva_ea0038, ts2_rva_ea0040, ts2_rva_ea0048, ts2_rva_ea0050, ts2_rva_ea0058,
     ts2_rva_ea0060, ts2_rva_ea0068, ts2_rva_ea0070, ts2_rva_ea0078, ts2_rva_ea0080},
    {ts2_rva_ea0088, ts2_rva_ea0090, ts2_rva_ea0098, ts2_rva_ea00a0, ts2_rva_ea00a8, ts2_rva_ea00b0, ts2_rva_ea00b8,
     ts2_rva_ea00c0, ts2_rva_ea00c8, ts2_rva_ea00d0, ts2_rva_ea00d8, ts2_rva_ea00e0},
};
constexpr int8_t kMonthNamesRow[0x24] = {-1, 0,  0,  1,  2,  3,  4,  5,  6,  7,  -1, 8,  0,  0,  9,  10, 11, 12,
                                         12, 0,  13, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 9};

constexpr const char *kShortMonthNames[][12] = {
    {ts2_rva_da30e8, ts2_rva_da30ec, ts2_rva_da30f0, ts2_rva_da30f4, ts2_rva_da30f8, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_da3104, ts2_rva_da3108, ts2_rva_da310c, ts2_rva_da3110, ts2_rva_da3114},
    {ts2_rva_ea00ec, ts2_rva_ea00f0, ts2_rva_e9fb2c, ts2_rva_ea00f4, ts2_rva_e9fc80, ts2_rva_e9fc84, ts2_rva_ea00f8,
     ts2_rva_e9fc94, ts2_rva_ea0100, ts2_rva_ea0108, ts2_rva_ea010c, ts2_rva_ea0110},
    {ts2_rva_da30e8, ts2_rva_da30ec, ts2_rva_ea0114, ts2_rva_da30f4, ts2_rva_e9fce0, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_da3104, ts2_rva_da3108, ts2_rva_ea0118, ts2_rva_da3110, ts2_rva_ea011c},
    {ts2_rva_ea0144, ts2_rva_da30ec, ts2_rva_da30f0, ts2_rva_da30f4, ts2_rva_ea0148, ts2_rva_ea014c, ts2_rva_ea0150,
     ts2_rva_ea0134, ts2_rva_ea0138, ts2_rva_ea0154, ts2_rva_da3110, ts2_rva_ea012c},
    {ts2_rva_ea0120, ts2_rva_da30ec, ts2_rva_da30f0, ts2_rva_ea0124, ts2_rva_e9fd28, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_ea0128, ts2_rva_da3108, ts2_rva_da310c, ts2_rva_da3110, ts2_rva_ea012c},
    {ts2_rva_da30e8, ts2_rva_da30ec, ts2_rva_ea0140, ts2_rva_da30f4, ts2_rva_e9fe04, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_da3104, ts2_rva_da3108, ts2_rva_ea0118, ts2_rva_da3110, ts2_rva_da3114},
    {ts2_rva_da30e8, ts2_rva_da30ec, ts2_rva_da30f0, ts2_rva_da30f4, ts2_rva_e9fdf0, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_da3104, ts2_rva_da3108, ts2_rva_ea0118, ts2_rva_da3110, ts2_rva_da3114},
    {ts2_rva_da30e8, ts2_rva_ea0130, ts2_rva_da30f0, ts2_rva_ea0124, ts2_rva_e9fce0, ts2_rva_da30fc, ts2_rva_da3100,
     ts2_rva_ea0134, ts2_rva_ea0138, ts2_rva_ea013c, ts2_rva_da3110, ts2_rva_ea011c},
    {ts2_rva_e9ffd0, ts2_rva_ea0180, ts2_rva_e9ffd8, ts2_rva_e9ffe0, ts2_rva_e9ffe8, ts2_rva_e9fff0, ts2_rva_e9fff8,
     ts2_rva_ea0000, ts2_rva_ea0008, ts2_rva_ea0010, ts2_rva_ea0018, ts2_rva_ea0020},
    {ts2_rva_ea0158, ts2_rva_ea015c, ts2_rva_da30f0, ts2_rva_ea0160, ts2_rva_e9fdf0, ts2_rva_ea0164, ts2_rva_ea0168,
     ts2_rva_ea016c, ts2_rva_ea0170, ts2_rva_ea0174, ts2_rva_ea0178, ts2_rva_ea017c},
    {ts2_rva_ea0028, ts2_rva_ea0030, ts2_rva_ea0038, ts2_rva_ea0040, ts2_rva_ea0048, ts2_rva_ea0050, ts2_rva_ea0058,
     ts2_rva_ea0060, ts2_rva_ea0068, ts2_rva_ea0070, ts2_rva_ea0078, ts2_rva_ea0080},
    {ts2_rva_ea0088, ts2_rva_ea0090, ts2_rva_ea0098, ts2_rva_ea00a0, ts2_rva_ea00a8, ts2_rva_ea00b0, ts2_rva_ea00b8,
     ts2_rva_ea00c0, ts2_rva_ea00c8, ts2_rva_ea00d0, ts2_rva_ea00d8, ts2_rva_ea00e0},
};
constexpr int8_t kShortMonthNamesRow[0x24] = {-1, 0,  0,  1,  2,  3,  4,  5,  0,  6,  -1, 0,  0,  0,  7,  8,  9,  10,
                                              10, 0,  11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 7};

// The currency symbols (slot 11) by language id - 1 (nullptr: none).
constexpr const char *kCurrencySymbols[0x26] = {
    ts2_rva_ea0188, ts2_rva_ea018c, ts2_rva_ea01c4, ts2_rva_ea01c4, ts2_rva_ea01c4, ts2_rva_ea01c4, ts2_rva_ea01c4, ts2_rva_ea01c4, // 1..8
    ts2_rva_e9f59c, ts2_rva_ea01c4, ts2_rva_ea01c4, ts2_rva_ea0194, ts2_rva_ea0190, ts2_rva_ea01c4, ts2_rva_ea01a4, ts2_rva_ea01a0, // 9..0x10
    ts2_rva_ea0188, ts2_rva_ea0188, ts2_rva_ea01a8, ts2_rva_da31d4, nullptr,        nullptr,        nullptr,        nullptr, // 0x11..0x18
    nullptr,        ts2_rva_ea01bc, ts2_rva_ea01c4, ts2_rva_ea01ac, ts2_rva_e9f59c, ts2_rva_ea01b0, nullptr,        nullptr, // 0x19..0x20
    ts2_rva_ea01b4, ts2_rva_ea01b8, ts2_rva_ea0198, nullptr,        nullptr,        ts2_rva_ea01c4, // 0x21..0x26
};

// After a table text was written (or not): an empty result becomes "Untranslated" and the call fails; then the text is
// brought to the default encoding.
bool FinishName(cIGZString *out)
{
    bool found = true;
    if (out->Strlen() == 0) {
        out->FromChar(ts2_rva_e9f4a4);
        found = false;
    }
    cRZLanguageUtility::ToDefaultEncoding(out);
    return found;
}

template <size_t Width, size_t Rows, size_t Languages>
bool TableName(const char *const (&rows)[Rows][Width], const int8_t (&rowOf)[Languages], uint32_t language, uint8_t index,
               cIGZString *out)
{
    if (language < Languages && rowOf[language] >= 0 && index >= 1 && index <= Width) {
        const char *name = rows[rowOf[language]][index - 1];
        if (name) out->FromChar(name);
    }
    return FinishName(out);
}

// ---- times and dates (slots 9 and 10) ------------------------------------------------------------------------------

// The 24-hour formats of a language group: with seconds, with minutes, the hour alone.
struct TimeFormats {
    const char *seconds;
    const char *minutes;
    const char *hours;
};
constexpr TimeFormats k12HourTime = {"%u:%.2u:%.2u %s", "%u:%.2u %s", "%u %s"}; // "%u:%.2u:%.2u %s" ... (with am / pm)
constexpr TimeFormats kTimeP = {"%.2u:%.2u:%.2u", "%.2u:%.2u", "%.2u:00"};      // 2, 3, 4, 5, 0x10, 0x1d
constexpr TimeFormats kTimeQ = {"%.2u.%.2u.%.2u", "%.2u.%.2u", "%.2u.00"};      // 8, 0x24, 0x27, 0x28
constexpr TimeFormats kTimeR = {"%u.%.2u.%.2u", "%u.%.2u", "%u.00"};      // 0xb, 0x1c
constexpr TimeFormats kTimeS = {"%u.%.2u:%.2u", "%u.%.2u", "%u.00"};      // 0x1a (its own with seconds, R's otherwise)
constexpr TimeFormats kTimeOther = {"%u:%.2u:%.2u", "%u:%.2u", "%u:00"};


const TimeFormats &TimeFormatsOf(uint32_t language)
{
    switch (language) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 0x10:
    case 0x1d:
        return kTimeP;
    case 8:
    case 0x24:
    case 0x27:
    case 0x28:
        return kTimeQ;
    case 0xb:
    case 0x1c:
        return kTimeR;
    case 0x1a:
        return kTimeS;
    default:
        return kTimeOther;
    }
}

// A date format: the text and its arguments (the month and day numbers, the year text, the long or short month name).
enum DateArg : uint8_t { kMonth, kDay, kYear, kLong, kShort };
struct DateFormat {
    const char *format;
    DateArg args[3]; // the third unused by the two-argument formats
};
using DateStyles = DateFormat[6];

// By style: 0 numeric, 1 numeric month and year, 2 long name with day, 3 long name, 4 short name with day, 5 short name.
constexpr DateStyles kDatesOther = {
    {"%u/%u/%s", {kMonth, kDay, kYear}}, {"%u/%s", {kMonth, kYear, kYear}}, {"%s %u, %s", {kLong, kDay, kYear}},
    {"%s %s", {kLong, kYear, kYear}}, {"%s. %u, %s", {kShort, kDay, kYear}},  {"%s. %s", {kShort, kYear, kYear}},
};
constexpr DateStyles kDatesC = { // 2, 3, 5, 6, 0xd, 0x13, 0x23
    {"%u/%u/%s", {kDay, kMonth, kYear}}, {"%u/%s", {kMonth, kYear, kYear}}, {"%u %s, %s", {kDay, kLong, kYear}},
    {"%s %s", {kLong, kYear, kYear}}, {"%u %s., %s", {kDay, kShort, kYear}},  {"%s. %s", {kShort, kYear, kYear}},
};
constexpr DateStyles kDatesB = { // 4, 0xa, 0xb, 0x10: C's names
    {"%u.%u.%s", {kDay, kMonth, kYear}}, {"%u.%s", {kMonth, kYear, kYear}}, {"%u %s, %s", {kDay, kLong, kYear}},
    {"%s %s", {kLong, kYear, kYear}}, {"%u %s., %s", {kDay, kShort, kYear}},  {"%s. %s", {kShort, kYear, kYear}},
};
constexpr DateStyles kDatesD = { // 7, 8, 0xe: C's names
    {"%u-%u-%s", {kDay, kMonth, kYear}}, {"%u-%s", {kMonth, kYear, kYear}}, {"%u %s, %s", {kDay, kLong, kYear}},
    {"%s %s", {kLong, kYear, kYear}}, {"%u %s., %s", {kDay, kShort, kYear}},  {"%s. %s", {kShort, kYear, kYear}},
};
constexpr DateStyles kDatesE = { // 9
    {"%s-%02u-%02u", {kYear, kMonth, kDay}}, {"%s-%02u", {kYear, kMonth, kMonth}}, {"%u %s %s", {kDay, kLong, kYear}},
    {"%s %s", {kLong, kYear, kYear}}, {"%u %s. %s", {kDay, kShort, kYear}},   {"%s. %s", {kShort, kYear, kYear}},
};
constexpr DateStyles kDatesF = { // 0xf
    {"%s/%u/%u", {kYear, kMonth, kDay}}, {"%s/%u", {kYear, kMonth, kMonth}}, {"%s.%s.%u", {kYear, kLong, kDay}},
    {"%s.%s", {kYear, kLong, kLong}}, {"%s.%s.%u", {kYear, kShort, kDay}},   {"%s.%s", {kYear, kShort, kShort}},
};
constexpr DateStyles kDatesG = { // 0x11, 0x12, 0x14
    {"%s-%u-%u", {kYear, kMonth, kDay}}, {"%s-%u", {kYear, kMonth, kMonth}}, {"%s %s %u", {kYear, kLong, kDay}},
    {"%s %s", {kYear, kLong, kLong}}, {"%s %s %u", {kYear, kShort, kDay}},   {"%s %s", {kYear, kShort, kShort}},
};

const DateStyles &DateStylesOf(uint32_t language)
{
    switch (language) {
    case 2:
    case 3:
    case 5:
    case 6:
    case 0xd:
    case 0x13:
    case 0x23:
        return kDatesC;
    case 4:
    case 0xa:
    case 0xb:
    case 0x10:
        return kDatesB;
    case 7:
    case 8:
    case 0xe:
        return kDatesD;
    case 9:
        return kDatesE;
    case 0xf:
        return kDatesF;
    case 0x11:
    case 0x12:
    case 0x14:
        return kDatesG;
    default:
        return kDatesOther;
    }
}

// The year as text: two to five digits, zero-padded.
const char *YearFormat(uint32_t year)
{
    if (year < 100) return "%02u";
    if (year < 1000) return "%03u";
    if (year < 10000) return "%04u";
    return "%05u";
}

// ---- numbers (slots 16 to 18) --------------------------------------------------------------------------------------

// The digits with `separator` between groups of three from the right (the first group 1 to 3 digits).
void GroupDigits(const std::string &digits, const std::string &separator, std::string &grouped)
{
    const int32_t size = static_cast<int32_t>(digits.size());
    int32_t rest = size;
    while (rest > 3) {
        int32_t take = rest % 3;
        if (take == 0) take = 3;
        grouped += digits.substr(static_cast<size_t>(size - rest), static_cast<size_t>(take));
        grouped += separator;
        rest -= take;
    }
    grouped += digits.substr(static_cast<size_t>(size - rest));
}

// The magnitude of a 64-bit value (the most negative stays as it is) and whether it was negative.
int64_t Magnitude(int64_t value, bool &negative)
{
    negative = value < 0;
    return negative ? static_cast<int64_t>(0 - static_cast<uint64_t>(value)) : value;
}

// Every "%%" from position 1 on becomes "%" (a doubled percent at the very start is kept).
void UndoublePercents(cRZString &text)
{
    for (int32_t at = text.Find(kDoublePercentText, 1, true); at != -1;
         at = text.Find(kDoublePercentText, static_cast<uint32_t>(at) + 1, true))
        text.Erase(static_cast<uint32_t>(at), 1);
}

} // namespace

// ---- construction --------------------------------------------------------------------------------------------------

cRZLanguageUtility::cRZLanguageUtility()
    : mRefCount(0), mLanguage(kDefaultLanguage), mCountry(kDefaultCountry), mLocalCurrency(false)
{
    mGroupSpace.Construct(kNoBreakSpaceText);
}

cRZLanguageUtility::~cRZLanguageUtility()
{
    mGroupSpace.Destruct();
}

// ---- cIGZUnknown ---------------------------------------------------------------------------------------------------

bool cRZLanguageUtility::QueryInterface(uint32_t riid, void **ppv)
{
    // No null check on ppv for the matching ids (the original faults on null there as well).
    if (riid == cIGZLanguageUtility::kIid || riid == 1) {
        *ppv = static_cast<cIGZLanguageUtility *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cRZLanguageUtility::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZLanguageUtility::Release()
{
    const uint32_t count = mRefCount;
    if (count <= 1) {
        delete this;
        return 0;
    }
    mRefCount = count - 1;
    return count - 1;
}

// ---- slots 3 to 8 --------------------------------------------------------------------------------------------------

bool cRZLanguageUtility::Init()
{
    mGroupSpace.mString.assign(kNoBreakSpaceText, 2);
    ToDefaultEncoding(mGroupSpace.AsInterface());
    return true;
}

bool cRZLanguageUtility::Shutdown()
{
    return true;
}

bool cRZLanguageUtility::GetDayName(uint8_t day, cIGZString *out)
{
    return TableName(kDayNames, kDayNamesRow, mLanguage, day, out);
}

bool cRZLanguageUtility::GetShortDayName(uint8_t day, cIGZString *out)
{
    return TableName(kShortDayNames, kShortDayNamesRow, mLanguage, day, out);
}

bool cRZLanguageUtility::GetMonthName(uint8_t month, cIGZString *out)
{
    return TableName(kMonthNames, kMonthNamesRow, mLanguage, month, out);
}

bool cRZLanguageUtility::GetShortMonthName(uint8_t month, cIGZString *out)
{
    return TableName(kShortMonthNames, kShortMonthNamesRow, mLanguage, month, out);
}

// ---- times and dates -----------------------------------------------------------------------------------------------

bool cRZLanguageUtility::FormatTime(int32_t hour, int32_t minute, int32_t second, cIGZString *out)
{
    LocalText text;
    // Values past the range wrap (as unsigned); negative ones are kept and drop the minutes or seconds below.
    if (hour >= 24) hour = static_cast<int32_t>(static_cast<uint32_t>(hour) % 24u);
    if (minute >= 60) minute = static_cast<int32_t>(static_cast<uint32_t>(minute) % 60u);
    if (second >= 60) second = static_cast<int32_t>(static_cast<uint32_t>(second) % 60u);

    // The "force12HrTime" setting. ORIGINAL-BUG: the settings service is used without a null test (no framework, or no
    // settings service: an access violation).
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    gz::AnyBoolean force12Hour(0);
    {
        GZServiceString name(kForce12HourSetting);
        As<ifaces::cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&name, static_cast<cIGZAny *>(&force12Hour));
    }

    if (mLanguage == 1 || mLanguage == 0x2a || force12Hour.mValue != 0) {
        const char *half = hour >= 12 ? ts2_rva_ea0210 : ts2_rva_ea020c;
        if (hour == 0)
            hour = 12;
        else if (hour > 12)
            hour -= 12;
        if (second >= 0)
            text.s.Sprintf(k12HourTime.seconds, hour, minute, second, half);
        else if (minute >= 0)
            text.s.Sprintf(k12HourTime.minutes, hour, minute, half);
        else
            text.s.Sprintf(k12HourTime.hours, hour, half);
    } else {
        const TimeFormats &formats = TimeFormatsOf(mLanguage);
        if (second >= 0)
            text.s.Sprintf(formats.seconds, hour, minute, second);
        else if (minute >= 0)
            text.s.Sprintf(formats.minutes, hour, minute);
        else
            text.s.Sprintf(formats.hours, hour);
    }
    out->FromChar(text.s.ToChar());
    settings.ReleaseObject();
    return true;
}

bool cRZLanguageUtility::FormatDate(uint32_t month, uint32_t day, uint32_t year, cIGZString *out, uint32_t style)
{
    LocalText result;
    LocalText longName;
    LocalText shortName;
    if (style != 0 && style != 1) {
        GetMonthName(static_cast<uint8_t>(month), longName.I());
        GetShortMonthName(static_cast<uint8_t>(month), shortName.I());
    }
    LocalText yearText;
    yearText.s.Sprintf(YearFormat(year), year);

    if (style > 5) return false;
    const DateFormat &format = DateStylesOf(mLanguage)[style];
    const uintptr_t values[] = {
        month,
        day,
        reinterpret_cast<uintptr_t>(yearText.s.ToChar()),
        reinterpret_cast<uintptr_t>(longName.s.mString.c_str()),
        reinterpret_cast<uintptr_t>(shortName.s.mString.c_str()),
    };
    // Every argument is one stack word; a two-argument format ignores the third.
    result.s.Sprintf(format.format, values[format.args[0]], values[format.args[1]], values[format.args[2]]);
    out->FromChar(result.s.ToChar());
    return true;
}

// ---- currency and separators ---------------------------------------------------------------------------------------

bool cRZLanguageUtility::GetCurrencySymbol(cIGZString *out)
{
    if (!mLocalCurrency) {
        out->FromChar(ts2_rva_ea0188);
    } else {
        const uint32_t index = mLanguage - 1;
        if (index < sizeof(kCurrencySymbols) / sizeof(kCurrencySymbols[0]) && kCurrencySymbols[index])
            out->FromChar(kCurrencySymbols[index]);
    }
    return FinishName(out);
}

bool cRZLanguageUtility::CurrencySymbolFirst()
{
    // True for ids 1 to 0x23 in this set (bit n: id n). Ids 0 and 0x24 up are false.
    constexpr uint64_t kTrue = (1ull << 1) | (1ull << 2) | (1ull << 5) | (1ull << 7) | (1ull << 8) | (1ull << 12) |
                               (1ull << 14) | (1ull << 15) | (1ull << 17) | (1ull << 18) | (1ull << 19) | (1ull << 20) |
                               (1ull << 34) | (1ull << 35);
    if (mLanguage >= 64) return false;
    return ((kTrue >> mLanguage) & 1) != 0;
}

bool cRZLanguageUtility::CurrencySymbolSpaced()
{
    // Ids from 0x15 up are true; below: 0, 3 to 0xb, 0xd, 0xe, 0x10 (bit n: id n).
    if (mLanguage >= 0x15) return true;
    constexpr uint64_t kTrue = (1ull << 0) | 0xff8ull | (1ull << 13) | (1ull << 14) | (1ull << 16);
    return ((kTrue >> mLanguage) & 1) != 0;
}

bool cRZLanguageUtility::GetThousandsSeparator(cIGZString *out)
{
    switch (mLanguage) {
    case 1:
    case 2:
    case 0xc:
    case 0xf:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x1c:
        out->FromChar(kCommaText);
        return true;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 0xe:
    case 0x23:
        out->FromChar(kPeriodText);
        return true;
    case 3:
    case 9:
    case 0xa:
    case 0xb:
    case 0xd:
    case 0x10:
    case 0x1a:
        out->FromChar(mGroupSpace.mString.c_str(), static_cast<uint32_t>(mGroupSpace.mString.size()));
        return true;
    default:
        out->FromChar(kCommaText);
        return false;
    }
}

bool cRZLanguageUtility::GetDecimalSeparator(cIGZString *out)
{
    switch (mLanguage) {
    case 1:
    case 2:
    case 0xc:
    case 0xf:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
        out->FromChar(kPeriodText);
        return true;
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 0xa:
    case 0xb:
    case 0xd:
    case 0xe:
    case 0x10:
    case 0x1c:
    case 0x23:
        out->FromChar(kCommaText);
        return true;
    default:
        out->FromChar(kPeriodText);
        return false;
    }
}

bool cRZLanguageUtility::FormatMoney(int64_t value, cIGZString *out, const cIGZString *symbol)
{
    LocalText digits;
    LocalText separator(kCommaText);
    LocalText grouped;
    LocalText amount;   // the symbol and the digits in the language's order
    LocalText trailing; // a symbol that goes after the digits
    LocalText minus(kMinusText);
    LocalText result;

    bool negative;
    digits.s.Sprintf(kInt64Format, Magnitude(value, negative));
    GetThousandsSeparator(separator.I());
    GroupDigits(digits.s.mString, separator.s.mString, grouped.s.mString);

    if (CurrencySymbolFirst()) {
        if (symbol)
            amount.s = *symbol;
        else
            GetCurrencySymbol(amount.I());
        if (CurrencySymbolSpaced()) amount.s.mString += mGroupSpace.mString;
        amount.s.mString += grouped.s.mString;
    } else {
        amount.s.mString = grouped.s.mString;
        if (CurrencySymbolSpaced()) amount.s.mString += mGroupSpace.mString;
        if (symbol)
            trailing.s = *symbol;
        else
            GetCurrencySymbol(trailing.I());
        amount.s.mString += trailing.s.mString;
    }

    if (!negative) {
        result.s.mString = amount.s.mString;
    } else if (mLanguage == 8 || mLanguage == 0xc) {
        // Danish and Hebrew: the symbol, the space, the minus, the digits.
        if (symbol)
            result.s = *symbol;
        else
            GetCurrencySymbol(result.I());
        result.s.mString += mGroupSpace.mString;
        result.s.mString += minus.s.mString;
        result.s.mString += grouped.s.mString;
    } else if (mLanguage == 0xa) {
        // Norwegian: the minus, the digits, the symbol (no space).
        result.s.mString = minus.s.mString;
        result.s.mString += grouped.s.mString;
        if (symbol)
            trailing.s = *symbol;
        else
            GetCurrencySymbol(trailing.I());
        result.s.mString += trailing.s.mString;
    } else {
        result.s.mString = minus.s.mString + amount.s.mString;
    }
    out->FromChar(result.s.ToChar());
    return true;
}

bool cRZLanguageUtility::FormatMoneyFloat(double value, cIGZString *out, const cIGZString *format, const cIGZString *symbol)
{
    out->Erase(0, 0xffffffffu);
    LocalText prefix;
    LocalText body;
    LocalText suffix;

    // The first '%' that is not a doubled one (a '%' among the last two characters is taken as it is).
    const uint32_t lastPair = format->Strlen() - 2;
    int32_t at = format->Find(kPercentText, 0, true);
    if (at == -1) return false;
    while (static_cast<uint32_t>(at) < lastPair) {
        if (format->ToChar()[at + 1] != '%') break;
        at = format->Find(kPercentText, static_cast<uint32_t>(at) + 2, true);
        if (at == -1) return false;
    }

    // prefix: the text before it; body: the conversion, which must be a floating-point one; suffix: the rest.
    if (at != 0) prefix.s.FromChar(format->ToChar(), static_cast<uint32_t>(at));
    body.s.FromChar(format->ToChar() + at);
    const size_t conversion = body.s.mString.find_first_of(kConversionChars, 0);
    if (conversion == std::string::npos) return false;
    if (!std::strchr(kFloatConversions, body.s.ToChar()[conversion])) return false;
    const uint32_t end = static_cast<uint32_t>(conversion) + 1;
    suffix.s.FromChar(body.s.ToChar() + end);
    body.s.Erase(end, 0xffffffffu);
    UndoublePercents(prefix.s);
    UndoublePercents(suffix.s);

    // The number, its integer digits grouped in threes with the language's separator.
    LocalText number;
    number.s.Sprintf(body.s.ToChar(), std::fabs(value));
    LocalText separator;
    GetThousandsSeparator(separator.I());
    if (separator.s.mString.size() != 0) {
        size_t point = number.s.mString.find_first_not_of(kDigitsAndSpace, 0);
        if (point == std::string::npos) point = number.s.Strlen();
        for (int32_t i = static_cast<int32_t>(point) - 3; i > 0 && number.s.ToChar()[i - 1] != ' '; i -= 3)
            number.s.Insert(static_cast<uint32_t>(i), *separator.I());
    }

    // The money form of 1 or -1 with the symbol, its "1" replaced by the number.
    LocalText money;
    if (!FormatMoney(value < 0.0 ? -1 : 1, money.I(), symbol)) return false;
    out->Append(*prefix.I());
    const int32_t one = money.s.Find(kOneText, 0, true);
    money.s.Replace(static_cast<uint32_t>(one), number.s.ToChar(), 1);
    out->Append(*money.I());
    out->Append(*suffix.I());
    return true;
}

bool cRZLanguageUtility::FormatInteger(int64_t value, cIGZString *out)
{
    LocalText digits;
    LocalText separator;
    separator.s.mString.assign(1, ',');
    LocalText grouped;
    LocalText minus;
    minus.s.mString.assign(1, '-');
    LocalText result;

    bool negative;
    digits.s.Sprintf(kInt64Format, Magnitude(value, negative));
    GetThousandsSeparator(separator.I());
    GroupDigits(digits.s.mString, separator.s.mString, grouped.s.mString);
    if (negative)
        result.s.mString = minus.s.mString + grouped.s.mString;
    else
        result.s.mString = grouped.s.mString;
    out->FromChar(result.s.ToChar());
    return true;
}

bool cRZLanguageUtility::FormatFloat(double value, cIGZString *out, const cIGZString *format)
{
    out->Sprintf(format->ToChar(), value);
    return true;
}

// ---- case, comparison, code pages ----------------------------------------------------------------------------------

void cRZLanguageUtility::ToLower(const cIGZString *src, cIGZString *dst)
{
    LocalText text;
    RZText::ConvertStringToString(*src, *text.I(), RZText::kSystemCodePage);
    // ORIGINAL-BUG: the length is dst's, not the converted text's (a longer dst runs past the text).
    ImportSlot<CharBuffFn, kIatCharLowerBuffA>()(text.s.mString.data(), dst->Strlen());
    as2::ConvertStringFrom(text.I(), RZText::kSystemCodePage, dst);
}

void cRZLanguageUtility::ToUpper(const cIGZString *src, cIGZString *dst)
{
    LocalText text;
    RZText::ConvertStringToString(*src, *text.I(), RZText::kSystemCodePage);
    // ORIGINAL-BUG: the length is dst's, as ToLower's.
    ImportSlot<CharBuffFn, kIatCharUpperBuffA>()(text.s.mString.data(), dst->Strlen());
    as2::ConvertStringFrom(text.I(), RZText::kSystemCodePage, dst);
}

int32_t cRZLanguageUtility::Compare(const cIGZString *a, const cIGZString *b, bool caseSensitive)
{
    LocalText first;
    LocalText second;
    RZText::ConvertStringToString(*a, *first.I(), RZText::kSystemCodePage);
    RZText::ConvertStringToString(*b, *second.I(), RZText::kSystemCodePage);
    // NORM_IGNORECASE (1) unless case-sensitive; CSTR_LESS_THAN / EQUAL / GREATER_THAN (1, 2, 3) become -1, 0, 1.
    const int32_t order = ImportSlot<CompareStringFn, kIatCompareStringA>()(
        kLocaleUserDefault, static_cast<uint32_t>(caseSensitive) ^ 1u, first.s.mString.c_str(),
        static_cast<int32_t>(first.s.mString.size()), second.s.mString.c_str(), static_cast<int32_t>(second.s.mString.size()));
    return order == 0 ? 0 : order - 2;
}

uint32_t cRZLanguageUtility::GetCodePage()
{
    // The first code page the language supports, in this order (0x4e3 is asked twice); Western European otherwise.
    static constexpr uint32_t kOrder[] = {0x4e4, 0x4e2, 0x36a, 0x3a4, 0x3a8, 0x3b6, 0x3b5,
                                          0x4e3, 0x4e3, 0x4e5, 0x4e6, 0x4e7, 0x4e8, 0x4e9};
    for (uint32_t codePage : kOrder)
        if (SupportsCodePage(codePage)) return codePage;
    return 0x4e4;
}

bool cRZLanguageUtility::SupportsCodePage(uint32_t codePage)
{
    const uint32_t language = mLanguage;
    switch (codePage) {
    case 0x4e4: // Western European
        switch (language) {
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 0xa:
        case 0xb:
        case 0xe:
        case 0x1c:
        case 0x1d:
        case 0x1e:
        case 0x1f:
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
        case 0x28:
        case 0x29:
        case 0x2a:
            return true;
        default:
            return false;
        }
    case 0x4e2: // Central European
        return language == 0x10 || language == 0xd || language == 0x21 || language == 0x1a || language == 0x1c ||
               language == 0x1e || language == 0x20;
    case 0x3a4: // Japanese
        return language == 0xf;
    case 0x3b5: // Korean
        return language == 0x14;
    case 0x3a8: // Simplified Chinese
        return language == 0x11;
    case 0x3b6: // Traditional Chinese
        return language == 0x12;
    case 0x36a: // Thai
        return language == 0x13;
    case 0x4e3: // Cyrillic
        return language == 0xd || language == 0x18 || language == 0x17;
    case 0x4e5: // Greek
        return language == 0x1b;
    case 0x4e6: // Turkish
        return language == 0x22;
    case 0x4e7: // Hebrew
        return language == 0xc;
    case 0x4e8: // Arabic
        return language == 0x16;
    default:
        return false;
    }
}

// ---- language rules ------------------------------------------------------------------------------------------------

bool cRZLanguageUtility::UnidentifiedLanguageRule()
{
    return mLanguage != 2 && mLanguage != 0xf;
}

uint32_t cRZLanguageUtility::CountryIsNotDefault()
{
    return mCountry != kDefaultCountry ? 1u : 0u;
}

bool cRZLanguageUtility::FamilyNameFirst()
{
    return mLanguage == 0xf || mLanguage == 0x11 || mLanguage == 0x12 || mLanguage == 0x14;
}

void cRZLanguageUtility::FormatFullName(const cIGZString *given, const cIGZString *family, cIGZString *out)
{
    out->Erase(0, 0xffffffffu);
    if (family->Strlen() != 0 && given->Strlen() != 0) {
        LocalText separator(kSpaceText);
        if (mLanguage == 0x11) {
            LocalText dot(kMiddleDotText);
            separator.s.mString = dot.s.mString;
        } else if (mLanguage == 0x12) {
            LocalText none;
            separator.s.mString = none.s.mString;
        }
        if (FamilyNameFirst())
            out->Append(*family)->Append(*separator.I())->Append(*given);
        else
            out->Append(*given)->Append(*separator.I())->Append(*family);
    } else {
        *out = family->Strlen() != 0 ? *family : *given;
    }
}

bool cRZLanguageUtility::IsEastAsianLanguage()
{
    return mLanguage == 0xf || mLanguage == 0x11 || mLanguage == 0x12 || mLanguage == 0x14;
}

bool cRZLanguageUtility::TextMayBeMultiByte()
{
    switch (RZText::DefaultEncoding()) {
    case RZText::kAscii:
        return false;
    case RZText::kUtf8:
        return mLanguage != 1 && mLanguage != 2;
    case RZText::kUtf16:
        return false;
    default:
        return mLanguage == 0xf || mLanguage == 0x11 || mLanguage == 0x12 || mLanguage == 0x14 || mLanguage == 0x13;
    }
}

void cRZLanguageUtility::SetLanguage(uint32_t language)
{
    mLanguage = language;
}

void cRZLanguageUtility::SetCountry(uint32_t country)
{
    mCountry = country;
}

void __cdecl cRZLanguageUtility::ToDefaultEncoding(cIGZString *)
{
    // The original converts the text from UTF-8 when the default encoding is ASCII or a code page; it is UTF-8 here
    // (RZText::DefaultEncoding), so, as the original, nothing is done.
}

// ---- adapters ------------------------------------------------------------------------------------------------------

cRZLanguageUtility *__fastcall cRZLanguageUtilityAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRZLanguageUtility;
}
