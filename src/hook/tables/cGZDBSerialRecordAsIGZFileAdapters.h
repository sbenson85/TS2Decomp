#pragma once
// Hook-table glue of cGZDBSerialRecordAsIGZFile: the __fastcall forwarders the table points the old RVAs at (a __thiscall
// member and a __fastcall function with a dummy second parameter take `this` in ecx and pop their stack arguments alike).
// Each calls the class's own member, not through the object's table: the object may carry the game's. The cIGZFile face's
// slots receive the +4 interface pointer; the static_cast to the class adjusts it back.
#include "gz/cGZDBSerialRecordAsIGZFile.h"

#include <new>

struct cGZDBSerialRecordAsIGZFileAdapters {
    using C = cGZDBSerialRecordAsIGZFile;

    // Primary face (this = the object).
    static bool __fastcall QueryInterface(C *self, void *, uint32_t riid, void **out)
    {
        [[msvc::forceinline_calls]] return self->C::QueryInterface(riid, out);
    }
    // Defined in cGZDBSerialRecordAsIGZFile.cpp, where the member bodies are visible and fold into the forwarder.
    static uint32_t __fastcall Release(C *self, void *);
    static bool __fastcall SetRecord(C *self, void *, cIGZPersistDBSerialRecord *record);
    static C *__fastcall DeletingDestructor(C *self, void *, uint32_t flags)
    {
        self->C::~C();
        if (flags & 1) ::operator delete(self, sizeof(C));
        return self;
    }

    // cIGZFile face (this = the object + 4).
    static C *Owner(cIGZFile *file) { return static_cast<C *>(file); }

    static bool __fastcall Close(cIGZFile *f, void *) { [[msvc::forceinline_calls]] return Owner(f)->C::Close(); }
    static int32_t __fastcall Position(cIGZFile *f, void *) { [[msvc::forceinline_calls]] return Owner(f)->C::Position(); }
    static uint32_t __fastcall Length(cIGZFile *f, void *) { [[msvc::forceinline_calls]] return Owner(f)->C::Length(); }
    static bool __fastcall SetLength(cIGZFile *f, void *, uint32_t length)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::SetLength(length);
    }
    static int32_t __fastcall SeekToBegin(cIGZFile *f, void *) { [[msvc::forceinline_calls]] return Owner(f)->C::SeekToBegin(); }
    static int32_t __fastcall SeekToEnd(cIGZFile *f, void *) { [[msvc::forceinline_calls]] return Owner(f)->C::SeekToEnd(); }
    static int32_t __fastcall SeekToRelativePosition(cIGZFile *f, void *, int32_t offset)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::SeekToRelativePosition(offset);
    }
    static int32_t __fastcall SeekToPosition(cIGZFile *f, void *, int32_t position)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::SeekToPosition(position);
    }
    static int32_t __fastcall Seek(cIGZFile *f, void *, int32_t offset, uint32_t origin)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::Seek(offset, origin);
    }
    static bool __fastcall Read(cIGZFile *f, void *, void *dst, uint32_t length)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::Read(dst, length);
    }
    static bool __fastcall ReadWithCount(cIGZFile *f, void *, void *dst, uint32_t &length)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::ReadWithCount(dst, length);
    }
    static bool __fastcall Write(cIGZFile *f, void *, const void *src, uint32_t length)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::Write(src, length);
    }
    static bool __fastcall WriteWithCount(cIGZFile *f, void *, const void *src, uint32_t &length)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::WriteWithCount(src, length);
    }
    static const cIGZString *__fastcall GetPath(cIGZFile *f, void *)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::GetPath();
    }
    static bool __fastcall GetOpenModes(cIGZFile *f, void *, uint32_t *access, uint32_t *creation, uint32_t *sharing)
    {
        [[msvc::forceinline_calls]] return Owner(f)->C::GetOpenModes(access, creation, sharing);
    }
};
