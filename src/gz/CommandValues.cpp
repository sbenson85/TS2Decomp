// The values in a command's words (declared in gz/CommandParser.h).
#include "gz/CommandParser.h"
#include "gz/cIBaseParser.h"

namespace nGZCommandParser {

namespace {

bool IsBlank(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// Where the value that starts at `text` stops: a quoted text at its closing quote, a group at its last ')', any other word at
// the blank, quote, '(' or end of text after it.
const char *EndOfValue(const char *text)
{
    int32_t depth = 0;
    const char *p = text;
    for (; *p; ++p) {
        if (*p == '"') {
            if (depth == 0 && p != text) return p;
            do {
                if (!*++p) throw cError("missing end quote");
            } while (*p != '"');
            if (depth == 0) return p;
        } else if (*p == '(') {
            if (depth == 0 && p != text) return p;
            ++depth;
        } else if (*p == ')') {
            if (depth == 0) throw cError("unexpected ')'");
            if (--depth == 0) return p;
        } else if (depth == 0 && IsBlank(*p)) {
            return p;
        }
    }
    return p;
}

} // namespace

int32_t __cdecl CountValues(const char *text)
{
    int32_t count = 0;
    for (;;) {
        while (IsBlank(*text)) ++text;
        if (!*text) return count;
        const bool closed = *text == '"' || *text == '(';
        text = EndOfValue(text);
        // ORIGINAL-BUG: a group without its ')' stops at the end of the text, and this steps past it.
        if (closed) ++text;
        ++count;
    }
}

float *__cdecl EvalFloatPair(float *out, cIBaseParser *parser, const char *const *const &words, int32_t count)
{
    out[0] = parser->EvalFloat(words[0]);
    out[1] = count > 1 ? parser->EvalFloat(words[1]) : out[0];
    return out;
}

int32_t __cdecl EvalIntInRange(cIBaseParser *parser, const char *text, int32_t least, int32_t most)
{
    const int32_t value = parser->EvalInt(text);
    if (value < least || value > most) throw cError("argument out of range: expecting [%d..%d], got %d", least, most, value);
    return value;
}

void EvalVector3InRange(float *out, cIBaseParser *parser, const char *text, float minVal, float maxVal)
{
    parser->EvalVector3(out, text, 1);
    for (int i = 0; i < 3; ++i)
        if (minVal > out[i] || out[i] > maxVal)
            throw cError("argument out of range: expecting components (%g..%g), got (%g, %g, %g)", minVal, maxVal, out[0], out[1],
                         out[2]);
}

} // namespace nGZCommandParser
