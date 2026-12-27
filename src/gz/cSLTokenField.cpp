#include "gz/cSLTokenField.h"

#include <new>

// The classes are templates; cSLTokenRecord::CreateField instantiates all twelve. Here: the vtables' names for the
// tests (tests/vt_pairs.cpp) and the base's adapters.
extern "C" const OwnedVTable ts2_cSLTokenFieldBase_vftable;
#pragma comment(linker, "/alternatename:_ts2_cSLTokenFieldBase_vftable=??_7cSLTokenFieldBase@@6B@")
const void *cSLTokenFieldBase::OwnVTable() { return &ts2_cSLTokenFieldBase_vftable; }

#define TOKEN_FIELD_VTABLE(suffix, mangledType, ...)                                                                   \
    extern "C" const OwnedVTable ts2_cSLTokenField_##suffix##_vftable;                                                 \
    __pragma(comment(linker, "/alternatename:_ts2_cSLTokenField_" #suffix "_vftable=??_7?$cSLTokenField@" mangledType "@6B@")) \
    template <> const void *cSLTokenField<__VA_ARGS__>::OwnVTable() { return &ts2_cSLTokenField_##suffix##_vftable; }  \
    template class cSLTokenField<__VA_ARGS__>;

TOKEN_FIELD_VTABLE(Uint8, "E@", uint8_t)
TOKEN_FIELD_VTABLE(Uint16, "G@", uint16_t)
TOKEN_FIELD_VTABLE(Uint32, "I@", uint32_t)
TOKEN_FIELD_VTABLE(Sint32, "H@", int32_t)
TOKEN_FIELD_VTABLE(Float32, "M@", float)
TOKEN_FIELD_VTABLE(Sint64, "_J@", int64_t)
TOKEN_FIELD_VTABLE(String, "VcRZString@@@", cRZString)
TOKEN_FIELD_VTABLE(ResKey, "UcGZPersistResourceKey@@@", cGZPersistResourceKey)
TOKEN_FIELD_VTABLE(Sint8, "C@", int8_t)
TOKEN_FIELD_VTABLE(Sint16, "F@", int16_t)
TOKEN_FIELD_VTABLE(Uint64, "_K@", uint64_t)
TOKEN_FIELD_VTABLE(Float64, "N@", double)

// ---- RVA hook adapters ----

void __fastcall cSLTokenFieldBaseAdapters::Destruct(Self *self) { self->Self::~cSLTokenFieldBase(); }

cSLTokenFieldBase *__fastcall cSLTokenFieldBaseAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cSLTokenFieldBase();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
