#include "gz/cGZLua5Numbers.h"

#include <cctype>
#include <cmath>

namespace {

bool IsDigit(int c) { return c >= '0' && c <= '9'; }
bool IsSign(int c) { return c == '-' || c == '+'; }

} // namespace

double __cdecl GZLua5_StringToNumber(const char *text, char **end)
{
    const char *next = text;
    while (std::isspace(static_cast<unsigned char>(*next))) ++next;

    int c = *next++;
    const bool negative = c == '-';
    if (IsSign(c)) c = *next++;

    double value = 0;
    bool hasDigits = false;
    for (; IsDigit(c); c = *next++) {
        value = value * 10.0 + (c - '0');
        hasDigits = true;
    }
    if (c == '.') {
        double place = 1.0;
        for (c = *next++; IsDigit(c); c = *next++) {
            place *= 0.1;
            value += (c - '0') * place;
            hasDigits = true;
        }
    }
    if (c == 'e' || c == 'E') {
        c = *next++;
        const bool negativeExponent = c == '-';
        if (IsSign(c)) c = *next++;
        int exponent = 0;
        for (; IsDigit(c); c = *next++) exponent = exponent * 10 + (c - '0');
        const double power = std::pow(10.0, exponent);
        value *= negativeExponent ? 1.0 / power : power;
    }

    *end = const_cast<char *>(hasDigits ? next - 1 : text);
    if (!hasDigits) return 0.0;
    return negative ? -value : value;
}
