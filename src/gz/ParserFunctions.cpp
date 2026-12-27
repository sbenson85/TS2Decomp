// The command parser's own expression functions (lanes NV, 261204f). See gz/ParserFunctions.h.
#include "gz/ParserFunctions.h"

#include "game/game.h"
#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "gz/cParserTexts.h"
#include "gz/cIGZPropertySet.h"
#include "rz/RZWildcard.h"

#include <string>

namespace nGZCommandParser {

namespace {


// The parser's character classes (the game's table at 0xe7d528: bit 1 blanks, bit 2 letters, bit 4 digits; bytes from
// 0x80 up are in none).
bool IsBlank(unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool IsLetterOrDigit(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

// A value of one element; the other lanes zero.
Value Scalar(float x) { return Value{{x, 0.0f, 0.0f, 0.0f}, 1}; }

// "(name)": the name read between the parentheses.
std::string ReadParenthesisedName(const char **cursor, ExpressionEvaluator *evaluator)
{
    ExpectChar(cursor, '(');
    NameToken name;
    ReadName(&name, cursor);
    ExpectChar(cursor, ')');
    return std::string(name.text, name.length);
}

} // namespace

void cParserFunction::SetContext(void *parser, void *state)
{
    cExpressionFunction::SetContext(parser, state);
    mParser = static_cast<cBaseParser *>(static_cast<cState *>(state)); // the parser's cState is at +4
}

void cPropertySetFunction::SetContext(void *parser, void *state)
{
    cExpressionFunction::SetContext(parser, state);
    mState = state;
}

NameToken *ReadName(NameToken *out, const char **cursor)
{
    while (IsBlank(static_cast<unsigned char>(**cursor))) ++*cursor;
    out->text = *cursor;
    out->length = 0;
    while (IsLetterOrDigit(static_cast<unsigned char>(**cursor))) {
        ++*cursor;
        ++out->length;
    }
    return out;
}

NameToken *__fastcall ParserFunctionsAdapters::ReadName(ExpressionEvaluator * /*evaluator*/, void * /*edx*/, NameToken *out,
                                                       const char **cursor)
{
    return nGZCommandParser::ReadName(out, cursor);
}

Value cMinVersionFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    ExpectChar(cursor, '(');
    ExpectChar(cursor, ')');
    return Scalar(static_cast<float>(mParser->mLowestVersion));
}

Value cMaxVersionFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    ExpectChar(cursor, '(');
    ExpectChar(cursor, ')');
    return Scalar(static_cast<float>(mParser->mHighestVersion));
}

Value cVarExistsFunction::Evaluate(const char **cursor, void *context)
{
    auto *evaluator = static_cast<ExpressionEvaluator *>(context);
    const std::string name = ReadParenthesisedName(cursor, evaluator);
    const bool found = mParser->FindVariable(name.c_str()) != nullptr;
    return Scalar(found ? 1.0f : 0.0f);
}

Value cCommandExistsFunction::Evaluate(const char **cursor, void *context)
{
    auto *evaluator = static_cast<ExpressionEvaluator *>(context);
    const std::string name = ReadParenthesisedName(cursor, evaluator);
    return Scalar(mParser->HasCommand(name.c_str()) ? 1.0f : 0.0f);
}

Value cDefinitionExistsFunction::Evaluate(const char **cursor, void *context)
{
    auto *evaluator = static_cast<ExpressionEvaluator *>(context);
    const std::string name = ReadParenthesisedName(cursor, evaluator);
    return Scalar(mParser->HasDefinition(name.c_str()) ? 1.0f : 0.0f);
}

Value cMatchFunction::Evaluate(const char **cursor, void *context)
{
    auto *evaluator = static_cast<ExpressionEvaluator *>(context);
    // match("text", "pattern"): the quoted texts (the original copies each whole rest of the line into a cRZString and
    // keeps its first `length` characters: the same text).
    ExpectChar(cursor, '(');
    QuotedName textName, patternName;
    evaluator->ReadQuotedName(&textName, cursor);
    ExpectChar(cursor, ',');
    evaluator->ReadQuotedName(&patternName, cursor);
    ExpectChar(cursor, ')');
    const std::string text(textName.text, textName.length);
    const std::string pattern(patternName.text, patternName.length);
    return Scalar(RZWildcard::MatchCase(text.c_str(), pattern.c_str(), 0) ? 1.0f : 0.0f);
}

Value cPropExistsFunction::Evaluate(const char **cursor, void *context)
{
    if (!mPropertySet) throw cError(ts2_rva_e83ec4);
    auto *evaluator = static_cast<ExpressionEvaluator *>(context);
    ExpectChar(cursor, '(');
    NameToken name;
    ReadName(&name, cursor);
    ExpectChar(cursor, ')');
    const GZServiceString key(name.text, name.length);
    return Scalar(mPropertySet->HasProperty(&key) ? 1.0f : 0.0f);
}

} // namespace nGZCommandParser
