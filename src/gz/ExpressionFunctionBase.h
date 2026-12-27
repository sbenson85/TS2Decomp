#pragma once
// The command parser's expression functions as real C++ classes (lanes LF, 261204f): the bases of the parser's own
// functions (gz/ParserFunctions.h), the material parser's (sg/MaterialParserFunctions.h) and cTSCommonSystem's
// (ts/cTSCommonSystemObjects.h), in the standalone shape (docs/standalone-shape.md). The game's classes are
// nGZCommandParser::cExpressionFunction and its cFunctionT<State> children; ours live in namespace gzexpr (nothing in
// the image reads RTTI).
//
// Layout (0x10 bytes for a cFunctionT): +0 cFunction (vtable: Evaluate, the deleting destructor, then a cFunctionT
// subclass's GetHelp), +4 the cIExpressionFunction face (the face the parser holds: QueryInterface, AddRef, Release,
// SetContext, GetFunction, GetName, GetHelp), +8 the reference count, +0xc (cFunctionT) the parser state SetContext
// stores.
//
// The game's bodies (vtables 0xe7d7c4 / 0xe7d7d0): the constructor 0xaf7840, QueryInterface 0xaf7c60, AddRef 0x148fb0
// (folded), Release 0xaf7d80, SetContext 0x1b9a50 (folded, nothing) / 0x24c860 (cFunctionT, folded), GetFunction
// 0x142700 (folded), GetHelp 0x12e40 (folded), the destructor 0xaf79a0 (14 bytes: the class's two vtables stored),
// the deleting destructor 0xaf7a30 and the cFunctionT children's 0x247a80 (folded). The game's other parsers build
// their functions on the game's constructor and inherit its QueryInterface, Release and deleting destructor (46
// classes), so those four are hooked to ours (src/hook/tables/cParserRun.cpp: the constructor through its symbol, the
// rest through cExpressionFunctionAdapters); the folded bodies are ours only in our vtables.
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace gzexpr {

// An evaluated value (0x14 bytes): four floats and a type (1: a number).
struct Value {
    float v[4];
    int32_t type;
};
static_assert(sizeof(Value) == 0x14, "Value layout");

class cFunction;

// The face the parser holds (iid 0xcc1d5da0).
class __declspec(novtable) cIExpressionFunction : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcc1d5da0;

    // 3 (ret 8): the parser and its state, handed on registration.
    virtual void SetContext(void *parser, void *state) = 0;
    // 4: the function object (this face - 4).
    virtual cFunction *GetFunction() = 0;
    // 5: the name the parser files the function under.
    virtual const char *GetName() = 0;
    // 6 (ret 4): the help text (the parser's own functions'; the base has none).
    virtual const char *GetHelp(uint32_t index) = 0;
};

class __declspec(novtable) cFunction {
public:
    // 0 (ret 0xc: the hidden result pointer, then two): the value of a call; `cursor` points into the expression's text
    // after the function's name, `evaluator` is the expression evaluator running it.
    virtual Value Evaluate(const char **cursor, void *evaluator) = 0;
    // 1: the deleting destructor.
    virtual ~cFunction() = default;
};

class cExpressionFunction : public cFunction, public cIExpressionFunction {
public:
    cExpressionFunction();                 // 0xaf7840 (the vtables and a zero count)
    ~cExpressionFunction() override;       // 0xaf79a0 (the class's two vtables stored)
    cExpressionFunction(const cExpressionFunction &) = delete;
    cExpressionFunction &operator=(const cExpressionFunction &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0xaf7c60
    uint32_t AddRef() override;                              // 0x148fb0
    uint32_t Release() override;                             // 0xaf7d80
    void SetContext(void *parser, void *state) override;     // 0x1b9a50
    cFunction *GetFunction() override;                       // 0x142700
    const char *GetHelp(uint32_t index) override;            // 0x12e40: none

    uint32_t mRefCount; // +8
};
static_assert(sizeof(cExpressionFunction) == 0xc, "cExpressionFunction layout");

// cFunctionT<State>: the parser's state kept (the face SetContext gets is 4 bytes into the state object).
class cFunctionT : public cExpressionFunction {
public:
    cFunctionT() = default;

    void SetContext(void *parser, void *state) override; // 0x24c860
    // +0 slot 2: the help text (these classes' own; the face's GetHelp stays the base's).
    virtual const char *GetHelp() = 0;
    using cExpressionFunction::GetHelp;

    void *mState; // +0xc (not written before SetContext)
};

static_assert(sizeof(cFunctionT) == 0x10, "cFunctionT layout");

// The bodies the game's own expression functions inherit (__fastcall: the object or face in ecx).
struct cExpressionFunctionAdapters {
    // 0xaf7c60 (ret 8, on the face).
    static bool __fastcall QueryInterface(cIExpressionFunction *face, void *, uint32_t riid, void **out);
    // 0xaf7d80 (on the face).
    static uint32_t __fastcall Release(cIExpressionFunction *face, void *);
    // 0xaf79a0: the destructor (stores cExpressionFunction's two vtables).
    static void __fastcall Destruct(cExpressionFunction *self, void *);
    // 0xaf7a30 (ret 4): the destructor, then 0xc bytes freed when flags & 1.
    static cExpressionFunction *__fastcall DeletingDestructor(cExpressionFunction *self, void *, uint32_t flags);
};

} // namespace gzexpr
