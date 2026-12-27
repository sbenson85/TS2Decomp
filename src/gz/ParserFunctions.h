#pragma once
// The command parser's own expression functions (lanes NV, 261204f): minVersion, maxVersion, varExists, commandExists,
// definitionExists and match (the six cBaseParser::Initialise registers through face slot 7), and the effects
// scripts' propExists. RVAs are 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): real classes on gzexpr::cExpressionFunction (gz/ExpressionFunctionBase.h).
// Initialise (ours) builds the six with our vtables. Each class's own slots are hooked through ParserFunctionAdapters
// (src/hook/tables/ParserFunctions.cpp): Evaluate (function vtable slot 0, ret 0xc, the result through a hidden
// pointer), GetName and GetHelp (face slots 5 and 6; `this` is the face, not used). propExists is built by the game's
// effects code (0xb3bc40, not ours), so only those three hooks reach it. The shared slots are the base's: the
// cFunctionT<cBaseParser> SetContext 0x24c860 and the deleting destructor 0x247a80 are folded across unrelated classes
// (ours only in our vtables), the cFunctionT<cNullState> ones 0x24c840 / 0xb3b4b0 run only on the game's objects.
//
// Layout of cFunctionT<cBaseParser> (0x10 bytes): +0 the cFunction vtable, +4 the cIExpressionFunction face, +8 the
// reference count, +0xc the parser (SetContext's state: the cBaseParser face 4 bytes into the parser).
// cPropExistsFunction is a cFunctionT<cNullState> (0x14 bytes): +0xc the null state (as given), +0x10 the property set
// it asks (cIGZPropertySetString, given when it is made).
#include "gz/ExpressionEvaluator.h"
#include "gz/ExpressionFunctionBase.h"
#include "gz/cParserTexts.h"
#include "gz/cIGZPropertySet.h"

#include <cstdint>
#include <new>

namespace nGZCommandParser {

class cBaseParser;

// cFunctionT<cBaseParser>: the parser kept.
class cParserFunction : public gzexpr::cExpressionFunction {
public:
    // 0x24c860: the base's (nothing), then the parser (the face minus 4; null stays null).
    void SetContext(void *parser, void *state) override;

    cBaseParser *mParser = nullptr; // +0xc (the original leaves it until SetContext)
};
static_assert(sizeof(cParserFunction) == 0x10, "cFunctionT<cBaseParser> layout");

// GetName / GetHelp (face slots 5 and 6) return the image's name and help strings (gz/cParserTexts.h); `this` is not
// used. They are inline so the hooked adapters below are the bare return the image has.
#define NGZ_PARSER_FUNCTION(Name, Base, name, help)                                                     \
    class Name : public Base {                                                                          \
    public:                                                                                             \
        using Base::Base;                                                                               \
        Value Evaluate(const char **cursor, void *evaluator) override;                                  \
        const char *GetName() override { return ts2_rva_##name; }                                       \
        const char *GetHelp(uint32_t) override { return ts2_rva_##help; }                               \
    }

// "minVersion()" (0xafeeb0): the parser's lowest accepted version (+0x60, set by face slot 2) as one element.
// GetName 0xb03cf0, GetHelp 0xaff750.
NGZ_PARSER_FUNCTION(cMinVersionFunction, cParserFunction, e7f090, e7f09c);
// "maxVersion()" (0xafee50): the highest accepted version (+0x64). GetName 0xb03ce0, GetHelp 0xaff740.
NGZ_PARSER_FUNCTION(cMaxVersionFunction, cParserFunction, e7f104, e7f110);
// "varExists(name)" (0xafef10): 1 when the parser finds the variable (face slot 27), else 0. GetName 0xb03df0, GetHelp
// 0xaff850.
NGZ_PARSER_FUNCTION(cVarExistsFunction, cParserFunction, e7ef44, e7ef50);
// "commandExists(name)" (0xafe850): face slot 49. GetName 0xb03bb0, GetHelp 0xaff610.
NGZ_PARSER_FUNCTION(cCommandExistsFunction, cParserFunction, e7f028, e7f038);
// "definitionExists(name)" (0xafe970): face slot 48. GetName 0xb03c00, GetHelp 0xaff660.
NGZ_PARSER_FUNCTION(cDefinitionExistsFunction, cParserFunction, e7efb8, e7efcc);
// "match(\"text\", \"pattern\")" (0xafeb90): RZWildcard::MatchCase(text, pattern, not case-sensitive) as 1 or 0.
// GetName 0xb03cd0, GetHelp 0xaff730.
NGZ_PARSER_FUNCTION(cMatchFunction, cParserFunction, e7f178, e7f180);

// cFunctionT<cNullState> with the property set.
class cPropertySetFunction : public gzexpr::cExpressionFunction {
public:
    explicit cPropertySetFunction(cIGZPropertySetString *propertySet = nullptr) : mPropertySet(propertySet) {}
    // 0x24c840: the state kept as given.
    void SetContext(void *parser, void *state) override;

    void *mState = nullptr;                        // +0xc (the null state; not read)
    cIGZPropertySetString *mPropertySet = nullptr; // +0x10
};
static_assert(sizeof(cPropertySetFunction) == 0x14, "cPropExistsFunction layout");

// "propExists(name)" (0xb3b1e0): "no property set" without one; else 1 when the set has the property (its slot 10).
// GetName 0xb3bb90, GetHelp 0xb3b520.
NGZ_PARSER_FUNCTION(cPropExistsFunction, cPropertySetFunction, e8401c, e84028);
#undef NGZ_PARSER_FUNCTION

// The hooked slots (__fastcall: the object, or the face, in ecx).
struct ParserFunctionAdapters {
    template <class F> static Value *__fastcall Evaluate(F *self, void *, Value *out, const char **cursor, void *evaluator)
    {
        [[msvc::forceinline_calls]] return ::new (out) Value(self->F::Evaluate(cursor, evaluator));
    }
    template <class F> static const char *__fastcall GetName(gzexpr::cIExpressionFunction *face, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<F *>(face)->F::GetName();
    }
    template <class F> static const char *__fastcall GetHelp(gzexpr::cIExpressionFunction *face, void *, uint32_t index)
    {
        [[msvc::forceinline_calls]] return static_cast<F *>(face)->F::GetHelp(index);
    }
};

// A word as ReadName finds it: its first character and its length (not terminated).
struct NameToken {
    const char *text; // +0
    uint32_t length;  // +4
};
static_assert(sizeof(NameToken) == 8, "NameToken layout");

// 0xb0a600 (__thiscall on the evaluator, `this` not used, ret 8): blanks skipped (the cursor moves past them), then the
// letters and digits that follow (the cursor moves past them too). An empty name is not an error here.
NameToken *ReadName(NameToken *out, const char **cursor);

// The hook's face of ReadName (the evaluator is `this`, unused).
struct ParserFunctionsAdapters {
    static NameToken *__fastcall ReadName(ExpressionEvaluator *evaluator, void *edx, NameToken *out, const char **cursor);
};

} // namespace nGZCommandParser
