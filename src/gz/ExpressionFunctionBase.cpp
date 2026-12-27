// The command parser's expression-function bases (lanes LF, 261204f). Layout and slots: src/gz/ExpressionFunctionBase.h.
#include "gz/ExpressionFunctionBase.h"

#include <new>

// The constructor as the hook table names it (src/hook/tables/cParserRun.cpp).
#pragma comment(linker, "/alternatename:_gzexpr_cExpressionFunction_Constructor=??0cExpressionFunction@gzexpr@@QAE@XZ")

namespace gzexpr {

cExpressionFunction::cExpressionFunction() : mRefCount(0) {}

cExpressionFunction::~cExpressionFunction() {}

// 0xaf7c60: the face for its own id and cIGZUnknown's (counted through slot 1); false without an out pointer.
bool cExpressionFunction::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != cIExpressionFunction::kIid) return false;
    *out = static_cast<cIExpressionFunction *>(this);
    AddRef();
    return true;
}

// 0x148fb0
uint32_t cExpressionFunction::AddRef() { return ++mRefCount; }

// 0xaf7d80: no floor at 0; at 0 the object is deleted through the function's vtable (slot 1 with 1).
uint32_t cExpressionFunction::Release()
{
    const uint32_t count = --mRefCount;
    if (count != 0) return count;
    delete this;
    return 0;
}

// 0x1b9a50
void cExpressionFunction::SetContext(void *, void *) {}

// 0x142700
cFunction *cExpressionFunction::GetFunction() { return this; }

// 0x12e40
const char *cExpressionFunction::GetHelp(uint32_t) { return nullptr; }

// 0x24c860: the base's (nothing), then the state object (the face minus 4; null stays null).
void cFunctionT::SetContext(void *parser, void *state)
{
    cExpressionFunction::SetContext(parser, state);
    mState = state ? static_cast<uint8_t *>(state) - 4 : nullptr;
}

bool __fastcall cExpressionFunctionAdapters::QueryInterface(cIExpressionFunction *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cExpressionFunction *>(face)->cExpressionFunction::QueryInterface(riid, out);
}

uint32_t __fastcall cExpressionFunctionAdapters::Release(cIExpressionFunction *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cExpressionFunction *>(face)->cExpressionFunction::Release();
}

void __fastcall cExpressionFunctionAdapters::Destruct(cExpressionFunction *self, void *)
{
    self->cExpressionFunction::~cExpressionFunction();
}

cExpressionFunction *__fastcall cExpressionFunctionAdapters::DeletingDestructor(cExpressionFunction *self, void *, uint32_t flags)
{
    self->cExpressionFunction::~cExpressionFunction();
    if (flags & 1) ::operator delete(self, sizeof(cExpressionFunction));
    return self;
}

} // namespace gzexpr
