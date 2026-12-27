#include "cas/ModifierText.h"

#include "rz/RZTextParse.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZString.h"

#include <cstdlib>
#include <string>

namespace nTSCASCore {

bool __cdecl ParseModifierText(const cRZString *text, cRZString *name, int32_t *kind, float *weight)
{
    cRZString rest(*text);
    const char *const delimiter = rest.mString.find(':') != std::string::npos ? ":" : ";";
    cRZString nameText, kindText;
    rzini::SplitOff(rest, delimiter, nameText);
    rzini::SplitOff(rest, delimiter, kindText);
    name->mString = nameText.mString;
    if (kindText.mString.empty() || rest.mString.empty()) return false;
    *kind = std::atoi(kindText.ToChar());
    *weight = static_cast<float>(rztext::ParseStrtod(rest.ToChar()));
    return true;
}

bool __cdecl FormatModifierText(const cRZString *name, const int32_t *kind, const float *weight, cRZString *text)
{
    text->Sprintf("%s:%d:%f", name->mString.c_str(), *kind, static_cast<double>(*weight));
    return true;
}

} // namespace nTSCASCore
