// Property-set commands and expression functions (0xb3bc40 and its 14 classes, lane 261214k). See gz/PropCommands.h.
#include "gz/PropCommands.h"

#include "gz/CommandParser.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZAny.h"
#include "rz/RZWildcard.h"

#include <climits>

namespace nGZCommandParser {

namespace {

constexpr uint32_t kScalarType = 1; // gzexpr::Value::type element count for a scalar float

Value Scalar(float x) { return Value{{x, 0.0f, 0.0f, 0.0f}, kScalarType}; }

// Matches MSVC x86 _ftol3 (0xb3ba70): truncates via signed 64-bit integer to low 32 bits,
// handling both [2^31, 2^32) and negative floats without UB.
uint32_t FloatToUint32(float f)
{
    if (f >= -9223372036854775808.0f && f < 9223372036854775808.0f) {
        return static_cast<uint32_t>(static_cast<int64_t>(f));
    }
    return 0;
}

// Matches x86 cvttss2si (0xb3b870): in-range floats truncate toward zero; out-of-range/NaN yield INT32_MIN (0x80000000).
int32_t FloatToSint32(float f)
{
    if (f >= -2147483648.0f && f < 2147483648.0f) return static_cast<int32_t>(f);
    return INT32_MIN;
}

GZServiceString ReadPropKey(cIGZPropertySetString *propertySet, const char **cursor)
{
    if (!propertySet) throw cError("no property set");
    ExpectChar(cursor, '(');
    NameToken name;
    ReadName(&name, cursor);
    ExpectChar(cursor, ')');
    return GZServiceString(name.text, name.length);
}

Value EvalUintProp(cIGZPropertySetString *propertySet, const char **cursor)
{
    const GZServiceString key = ReadPropKey(propertySet, cursor);
    if (!propertySet->HasProperty(&key)) throw cError("no such property '%s'", key.c_str());
    gz::AnyUint32 value(0);
    if (!propertySet->GetPropertyValue(&key, &value)) throw cError("not an int property '%s'", key.c_str());
    return Scalar(static_cast<float>(value.mValue));
}

} // namespace

void cPropertySetCommand::SetContext(cIBaseParser *parser, void *state)
{
    cCommand::SetContext(parser, state);
    mState = state;
}

// 0xb3b560
void cBoolPropCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    if (!mPropertySet) return;
    const GZServiceString key(argv[0]);
    gz::AnyBoolean prop(static_cast<uint8_t>(mParser->EvalBool(argv[1])));
    mPropertySet->SetProperty(&key, &prop);
}

// 0xb3ba70
// ORIGINAL-BUG (0xb3ba70): cIntPropCommand inherits this Execute, so intProp stores AnyUint32 rather than signed int.
void cUintPropCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    if (!mPropertySet) return;
    const uint32_t value = FloatToUint32(mParser->EvalFloat(argv[1]));
    // Original also calls EvalUint(argv[1]) (preserving any virtual side effects/throws) before a dead cmove.
    (void)mParser->EvalUint(argv[1]);
    const GZServiceString key(argv[0]);
    gz::AnyUint32 prop(value);
    mPropertySet->SetProperty(&key, &prop);
}

// 0xb3b870
void cSintPropCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    if (!mPropertySet) return;
    const int32_t value = FloatToSint32(mParser->EvalFloat(argv[1]));
    // Original also calls EvalInt(argv[1]) (preserving any virtual side effects/throws) before a dead cmove.
    (void)mParser->EvalInt(argv[1]);
    const GZServiceString key(argv[0]);
    gz::AnySint32 prop(value);
    mPropertySet->SetProperty(&key, &prop);
}

// 0xb3b600
void cFloatPropCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    if (!mPropertySet) return;
    const GZServiceString key(argv[0]);
    gz::AnyFloat32 prop(mParser->EvalFloat(argv[1]));
    mPropertySet->SetProperty(&key, &prop);
}

// 0xb3b930
void cStringPropCommand::Execute(cIArguments *args)
{
    const char *const *argv = args->PositionalExactly(2);
    if (!mPropertySet) return;
    const GZServiceString key(argv[0]);
    gz::AnyString prop(argv[1]);
    mPropertySet->SetProperty(&key, &prop);
}

// 0xb3b750
void cListPropsCommand::Execute(cIArguments *args)
{
    if (!mPropertySet) return;
    constexpr uint32_t kMinPatternArgs = 0;
    constexpr uint32_t kMaxPatternArgs = 1;
    uint32_t count = 0;
    const char *const *argv = args->Positional(&count, kMinPatternArgs, kMaxPatternArgs);
    const char *pattern = count > 0 ? argv[0] : nullptr;
    args->TakeSwitch("ints");
    args->TakeSwitch("floats");
    args->TakeSwitch("bools");
    args->TakeSwitch("strings");

    GZServiceString key;
    void *prop = nullptr;
    for (bool more = mPropertySet->GetFirst(&key, &prop); more; more = mPropertySet->GetNext(&key, &prop)) {
        if (!pattern || RZWildcard::MatchCase(key.c_str(), pattern, 0)) {
            // ORIGINAL-BUG (0xb3b750): the release binary calls GetType() and discards the result without printing anything.
            static_cast<cIGZAny *>(prop)->GetType();
        }
    }
}

// 0xb3b6b0
void cListPropNamesCommand::Execute(cIArguments *args)
{
    (void)args;
    if (!mPropertySet) return;
    GZServiceString key;
    void *prop = nullptr;
    // ORIGINAL-BUG (0xb3b6b0): the release binary enumerates every property with an empty loop body and prints nothing.
    for (bool more = mPropertySet->GetFirst(&key, &prop); more; more = mPropertySet->GetNext(&key, &prop)) {
    }
}

// 0xb3acf0
Value cBoolPropFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    const GZServiceString key = ReadPropKey(mPropertySet, cursor);
    if (!mPropertySet->HasProperty(&key)) throw cError("no such property '%s'", key.c_str());
    gz::AnyBoolean value(0);
    if (!mPropertySet->GetPropertyValue(&key, &value)) throw cError("not a bool property '%s'", key.c_str());
    return Scalar(value.mValue != 0 ? 1.0f : 0.0f);
}

// 0xb3b030 (shared with cUintPropFunction)
Value cIntPropFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    return EvalUintProp(mPropertySet, cursor);
}

// 0xb3b030 (shared with cIntPropFunction)
Value cUintPropFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    return EvalUintProp(mPropertySet, cursor);
}

// 0xb3b2f0
Value cSintPropFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    const GZServiceString key = ReadPropKey(mPropertySet, cursor);
    if (!mPropertySet->HasProperty(&key)) throw cError("no such property '%s'", key.c_str());
    gz::AnySint32 value(0);
    if (!mPropertySet->GetPropertyValue(&key, &value)) throw cError("not an int property '%s'", key.c_str());
    return Scalar(static_cast<float>(value.mValue));
}

// 0xb3ae90
Value cFloatPropFunction::Evaluate(const char **cursor, void * /*evaluator*/)
{
    const GZServiceString key = ReadPropKey(mPropertySet, cursor);
    if (!mPropertySet->HasProperty(&key)) throw cError("no such property '%s'", key.c_str());
    gz::AnyFloat32 value(0.0f);
    if (!mPropertySet->GetPropertyValue(&key, &value)) throw cError("not a float property '%s'", key.c_str());
    return Scalar(value.mValue);
}

// 0xb3bc40
void __cdecl RegisterPropCommands(cIBaseParser *parser, cIGZPropertySetString *propertySet)
{
    if (!parser || !propertySet) return;
    // Standard operator new throws on allocation failure, so the original's post-new null checks are omitted.
    parser->RegisterCommand(new cBoolPropCommand(propertySet));
    parser->RegisterCommand(new cIntPropCommand(propertySet));
    parser->RegisterCommand(new cUintPropCommand(propertySet));
    parser->RegisterCommand(new cSintPropCommand(propertySet));
    parser->RegisterCommand(new cFloatPropCommand(propertySet));
    parser->RegisterCommand(new cStringPropCommand(propertySet));
    parser->RegisterCommand(new cListPropsCommand(propertySet));
    parser->RegisterCommand(new cListPropNamesCommand(propertySet));

    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cBoolPropFunction(propertySet)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cIntPropFunction(propertySet)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cUintPropFunction(propertySet)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cSintPropFunction(propertySet)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cFloatPropFunction(propertySet)));
    parser->RegisterMetaCommand(static_cast<gzexpr::cIExpressionFunction *>(new cPropExistsFunction(propertySet)));
}

} // namespace nGZCommandParser
