// The names of the zodiac signs (src/ts/ZodiacNames.h).
#include "ts/ZodiacNames.h"

#include "ts/cTSString.h"

#include <algorithm>

namespace {

constexpr uint16_t kSignTable = 0xa4; // entry n is sign n's name
constexpr uint16_t kOtherTable = 0x9a;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;

void ReadText(cRZString &out, uint16_t table, uint16_t entry)
{
    cTSString text;
    text.Construct(table, entry, kTextGroup, cTSString::kStringTableType);
    out.mString = text.mString.mString;
}

} // namespace

const char *__cdecl GetZodiacSignName(int16_t sign)
{
    if (!ts2_rva_10fd6d8) LoadZodiacSignNames();
    return ts2_rva_10fd558[std::clamp<int16_t>(sign, 1, kZodiacSignCount) - 1].mString.c_str();
}

bool __cdecl LoadZodiacSignNames()
{
    if (ts2_rva_10fd6d8) return true;
    for (int16_t sign = 1; sign <= kZodiacSignCount; ++sign)
        ReadText(ts2_rva_10fd558[sign - 1], kSignTable, static_cast<uint16_t>(sign));
    ReadText(ts2_rva_10805e0, kOtherTable, 7);
    ReadText(ts2_rva_1080600, kOtherTable, 8);
    ts2_rva_10fd6d8 = true;
    return true;
}
