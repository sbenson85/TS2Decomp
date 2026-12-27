#pragma once
// golden_gfx's shared helpers: the areas, a comparison with a tolerance, software buffers read as text pictures, a command
// parser that is given back at the end of a scope, and the text of an engine error.
#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "gz/cGZBuffer.h"
#include "tests/core/harness.h"

#include <cstdint>
#include <string>
#include <vector>

namespace golden {

// The areas, one per file of this folder.
Area GraphicsMathTests();
Area LightingTests();
Area PixelTests();
Area CanvasTests();
Area ParserTests();

namespace gfx {

// `actual` is within `tolerance` of `expected`. For results of roots, sines and chains of roundings; exact results are
// compared with Test::Equal.
void Near(Test &test, const std::string &what, double actual, double expected, double tolerance = 1e-6);
void Near3(Test &test, const std::string &what, const float *actual, float x, float y, float z, double tolerance = 1e-6);

// The colour (or packed pixel) as eight hexadecimal digits, so that a failure reads well.
std::string Hex8(uint32_t value);

// A software buffer (cGZBuffer) that is released at the end of the scope.
class Canvas {
public:
    Canvas(uint32_t width, uint32_t height, uint32_t format = 5, uint32_t bits = 16);
    ~Canvas();
    Canvas(const Canvas &) = delete;
    Canvas &operator=(const Canvas &) = delete;
    cGZBuffer *operator->() const { return mBuffer; }
    cGZBuffer *Get() const { return mBuffer; }

private:
    cGZBuffer *mBuffer;
};

// The buffer's pixels, a line of text per row ('/' between them): '.' for 0, a hexadecimal digit for 1 to 15, '#' for
// any other value.
std::string Picture(cIGZBuffer *buffer);

// A parser of the given class, initialised (names not case sensitive), counted and released at the end of the scope.
template <class Parser = nGZCommandParser::cBaseParser> class ParserRef {
public:
    ParserRef() : mParser(new Parser)
    {
        mParser->AddRef();
        mParser->Initialise(0);
    }
    ~ParserRef() { mParser->Release(); }
    ParserRef(const ParserRef &) = delete;
    ParserRef &operator=(const ParserRef &) = delete;
    Parser *operator->() const { return mParser; }
    nGZCommandParser::cIBaseParser *Face() const { return static_cast<nGZCommandParser::cIBaseParser *>(mParser); }

    // Runs a script (the parser cuts the lines in place, so it gets a copy).
    void Run(const std::string &script, const char *fileName = "script")
    {
        std::vector<char> text(script.begin(), script.end());
        text.push_back('\0');
        mParser->RunText(text.data(), static_cast<uint32_t>(script.size()), fileName);
    }
    // The variable's value, or "(none)".
    std::string Variable(const char *name)
    {
        const char *value = mParser->FindVariable(name);
        return value ? value : "(none)";
    }

private:
    Parser *mParser;
};

// The text of the engine error `action` throws, or "(no error)".
template <class Action> std::string ErrorOf(Action action)
{
    try {
        action();
    } catch (const cIGZExceptionBase &error) {
        return error.GetText();
    }
    return "(no error)";
}
inline bool Contains(const std::string &text, const char *part) { return text.find(part) != std::string::npos; }

} // namespace gfx
} // namespace golden
