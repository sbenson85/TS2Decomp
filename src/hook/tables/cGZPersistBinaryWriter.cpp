#include "hook/hooks.h"
#include "gz/cGZPersistBinaryWriter.h"

#include <new>

namespace {

using W = cGZPersistBinaryWriter;

// Hooked virtuals: the qualified call runs our body on the object it is given.
struct Adapters {
    static bool __fastcall QueryInterface(W *self, int /*edx*/, uint32_t riid, void **ppvObj)
    {
        [[msvc::forceinline_calls]] return self->W::QueryInterface(riid, ppvObj);
    }
    static cIGZOStream *__fastcall GetCurrent(W *self)
    {
        [[msvc::forceinline_calls]] return self->W::GetCurrent();
    }
    static uint32_t __fastcall SetUint8(W *self, int /*edx*/, uint8_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint8(value);
    }
    static uint32_t __fastcall SetSint8(W *self, int /*edx*/, int8_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetSint8(value);
    }
    static uint32_t __fastcall SetSint16(W *self, int /*edx*/, int16_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetSint16(value);
    }
    static uint32_t __fastcall SetUint16(W *self, int /*edx*/, uint16_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint16(value);
    }
    static uint32_t __fastcall SetSint32(W *self, int /*edx*/, int32_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetSint32(value);
    }
    static uint32_t __fastcall SetUint32(W *self, int /*edx*/, uint32_t value)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint32(value);
    }
    static uint32_t __fastcall SetFloat32(W *self, int /*edx*/, float value)
    {
        [[msvc::forceinline_calls]] return self->W::SetFloat32(value);
    }
    static uint32_t __fastcall SetFloat64(W *self, int /*edx*/, double value)
    {
        [[msvc::forceinline_calls]] return self->W::SetFloat64(value);
    }
    static uint32_t __fastcall SetVoid(W *self, int /*edx*/, const void *data, uint32_t size)
    {
        [[msvc::forceinline_calls]] return self->W::SetVoid(data, size);
    }
    static uint32_t __fastcall SetUint8Array(W *self, int /*edx*/, const uint8_t *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint8Array(data, count);
    }
    static uint32_t __fastcall SetSint16Array(W *self, int /*edx*/, const int16_t *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetSint16Array(data, count);
    }
    static uint32_t __fastcall SetUint16Array(W *self, int /*edx*/, const uint16_t *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint16Array(data, count);
    }
    static uint32_t __fastcall SetSint32Array(W *self, int /*edx*/, const int32_t *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetSint32Array(data, count);
    }
    static uint32_t __fastcall SetUint32Array(W *self, int /*edx*/, const uint32_t *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetUint32Array(data, count);
    }
    static uint32_t __fastcall SetFloat32Array(W *self, int /*edx*/, const float *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetFloat32Array(data, count);
    }
    static uint32_t __fastcall SetFloat64Array(W *self, int /*edx*/, const double *data, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->W::SetFloat64Array(data, count);
    }
    static uint32_t __fastcall WriteRZCharStr(W *self, int /*edx*/, const char *text)
    {
        [[msvc::forceinline_calls]] return self->W::WriteRZCharStr(text);
    }
    static uint32_t __fastcall WriteGZStr(W *self, int /*edx*/, const cIGZString *text)
    {
        [[msvc::forceinline_calls]] return self->W::WriteGZStr(text);
    }
    static void __fastcall WriteSerialized(W *self, int /*edx*/, cIGZPersistSerializableReferent *object)
    {
        [[msvc::forceinline_calls]] return self->W::WriteSerialized(object);
    }
    static uint32_t __fastcall WriteFlaggedObject(W *self, int /*edx*/, cIGZPersistSerializableReferent *object)
    {
        [[msvc::forceinline_calls]] return self->W::WriteFlaggedObject(object);
    }
    static uint32_t __fastcall WriteTypeInfo(W *self, int /*edx*/, const cPersistTypeInfo *info)
    {
        [[msvc::forceinline_calls]] return self->W::WriteTypeInfo(info);
    }
    static void __fastcall WriteRoot(W *self, int /*edx*/, cIGZPersistResource2 *root, cIGZOStream *stream, cIGZUnknown *context)
    {
        [[msvc::forceinline_calls]] return self->W::WriteRoot(root, stream, context);
    }
    static W *__fastcall DeletingDestructor(W *self, int /*edx*/, uint32_t flags)
    {
        self->W::~W();
        if (flags & 1) ::operator delete(self, sizeof(W));
        return self;
    }
};

const HookSpec kHooks[] = {
    {"cGZPersistBinaryWriter_QueryInterface", 0x9bfce0, 32, 0xb1aa7764, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cGZPersistBinaryWriter_GetCurrent", 0x9bfc80, 32, 0x7cf0a8b9, reinterpret_cast<void *>(&Adapters::GetCurrent)},
    {"cGZPersistBinaryWriter_SetUint8", 0x9c0930, 12, 0x020dc631, reinterpret_cast<void *>(&Adapters::SetUint8)},
    {"cGZPersistBinaryWriter_SetSint8", 0x9c0c80, 12, 0x05600228, reinterpret_cast<void *>(&Adapters::SetSint8)},
    {"cGZPersistBinaryWriter_SetSint16", 0x9c0be0, 12, 0x0bbb8a1a, reinterpret_cast<void *>(&Adapters::SetSint16)},
    {"cGZPersistBinaryWriter_SetUint16", 0x9c0cb0, 12, 0x0cd64e03, reinterpret_cast<void *>(&Adapters::SetUint16)},
    {"cGZPersistBinaryWriter_SetSint32", 0x9c0c30, 12, 0x23b93284, reinterpret_cast<void *>(&Adapters::SetSint32)},
    {"cGZPersistBinaryWriter_SetUint32", 0x9c0d00, 12, 0x24d4f69d, reinterpret_cast<void *>(&Adapters::SetUint32)},
    {"cGZPersistBinaryWriter_SetFloat32", 0x9c0980, 27, 0x43195825, reinterpret_cast<void *>(&Adapters::SetFloat32)},
    {"cGZPersistBinaryWriter_SetFloat64", 0x9c09f0, 29, 0xb583f27a, reinterpret_cast<void *>(&Adapters::SetFloat64)},
    {"cGZPersistBinaryWriter_SetVoid", 0x9c0bd0, 12, 0x696697c5, reinterpret_cast<void *>(&Adapters::SetVoid)},
    {"cGZPersistBinaryWriter_SetUint8Array", 0x9c0940, 32, 0xff3eb022, reinterpret_cast<void *>(&Adapters::SetUint8Array)},
    {"cGZPersistBinaryWriter_SetSint16Array", 0x9c0bf0, 32, 0x6baf4199, reinterpret_cast<void *>(&Adapters::SetSint16Array)},
    {"cGZPersistBinaryWriter_SetUint16Array", 0x9c0cc0, 32, 0x6baf4199, reinterpret_cast<void *>(&Adapters::SetUint16Array)},
    {"cGZPersistBinaryWriter_SetSint32Array", 0x9c0c40, 32, 0x04e520b7, reinterpret_cast<void *>(&Adapters::SetSint32Array)},
    {"cGZPersistBinaryWriter_vf19", 0x9c0d10, 32, 0x04e520b7, reinterpret_cast<void *>(&Adapters::SetUint32Array)},
    {"cGZPersistBinaryWriter_vf20", 0x9c09a0, 32, 0xa38a35b3, reinterpret_cast<void *>(&Adapters::SetFloat32Array)},
    {"cGZPersistBinaryWriter_vf21", 0x9c0a10, 32, 0x6f5a9097, reinterpret_cast<void *>(&Adapters::SetFloat64Array)},
    {"cGZPersistBinaryWriter_vf23", 0x9c0c90, 12, 0x30d5aad2, reinterpret_cast<void *>(&Adapters::WriteRZCharStr)},
    {"cGZPersistBinaryWriter_vf24", 0x9c0ca0, 12, 0x37b86ecb, reinterpret_cast<void *>(&Adapters::WriteGZStr)},
    {"cGZPersistBinaryWriter_vf25", 0x9c0a60, 32, 0x9e43b2be, reinterpret_cast<void *>(&Adapters::WriteSerialized)},
    {"cGZPersistBinaryWriter_vf27", 0x9c0ad0, 32, 0xa50bb2d8, reinterpret_cast<void *>(&Adapters::WriteFlaggedObject)},
    {"cGZPersistBinaryWriter_vf28", 0x9c1230, 32, 0xed16e7a2, reinterpret_cast<void *>(&Adapters::WriteTypeInfo)},
    {"cGZPersistBinaryWriter_vf3", 0x9c0d50, 32, 0x903c091e, reinterpret_cast<void *>(&Adapters::WriteRoot)},
    {"cGZPersistBinaryWriter_vf31", 0x9bfc50, 32, 0x2c130b3a, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cGZPersistBinaryWriter_Create", 0x9b3070, 24, 0x94361a1b, reinterpret_cast<void *>(&cGZPersistBinaryWriter::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
