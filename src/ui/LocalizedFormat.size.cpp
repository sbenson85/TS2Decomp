// ui_text::AppendLocalizedFormat (src/ui/LocalizedFormat.h). Built /O1 as the game's.
#include "ui/LocalizedFormat.h"

#include "app/AppInit.h" // GetLanguageService
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZString.h"

#include <cstdarg>
#include <cstring>

namespace {

// The digits alone when no language service is there.
cRZString FormatNumber(cIGZLanguageUtility *language, int32_t value)
{
    cRZString number;
    if (language) language->FormatInteger(value, &number);
    else number.Sprintf("%d", value);
    return number;
}

} // namespace

uint32_t __cdecl ui_text::AppendLocalizedFormat(cRZString *out, const char *format, ...)
{
    auto *const languages = static_cast<cIGZLanguageManager *>(appinit::GetLanguageService());
    cIGZLanguageUtility *const language = languages ? languages->GetLanguageUtility(0) : nullptr;
    std::string &text = out->mString;
    text.reserve(std::strlen(format));

    va_list arguments;
    va_start(arguments, format);
    for (const char *next = format; *next != '\0'; ++next) {
        if (*next != '%') {
            text.push_back(*next);
            continue;
        }
        ++next;
        if (*next == 'd') {
            out->Append(FormatNumber(language, va_arg(arguments, int32_t)));
        } else if (*next == 's') {
            text.append(va_arg(arguments, const char *));
        } else {
            // ORIGINAL-BUG: the character after the % is dropped when it stands for nothing, so "50% off" loses its space
            // (0x743a3a steps over it, 0x743ab5 writes the % alone)
            text.push_back('%');
            if (*next == '0') text.push_back('0');
            // DEVIATION(ub-fix): 0x743a3a steps over the end of a format that ends in a single %, and 0x743aca reads on
            if (*next == '\0') break;
        }
    }
    va_end(arguments);
    return out->Strlen();
}
