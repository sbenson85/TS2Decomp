#include "hook/hooks.h"
#include "gz/cGZPersistBinaryReader.h"

#include <new>

namespace {

using R = cGZPersistBinaryReader;

// Hooked virtuals: the qualified call runs our body on the object it is given.
struct Adapters {
    static bool __fastcall QueryInterface(R *self, int /*edx*/, uint32_t id, void **out)
    {
        [[msvc::forceinline_calls]] return self->R::QueryInterface(id, out);
    }
    static bool __fastcall GetBool(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetBool();
    }
    static int8_t __fastcall GetSint8(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetSint8();
    }
    static uint8_t __fastcall GetUint8(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetUint8();
    }
    static int16_t __fastcall GetSint16(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetSint16();
    }
    static uint16_t __fastcall GetUint16(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetUint16();
    }
    static int32_t __fastcall GetSint32(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetSint32();
    }
    static uint32_t __fastcall GetUint32(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetUint32();
    }
    static float __fastcall GetFloat32(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetFloat32();
    }
    static double __fastcall GetFloat64(R *self)
    {
        [[msvc::forceinline_calls]] return self->R::GetFloat64();
    }
    static void __fastcall GetBoolArray(R *self, int /*edx*/, bool *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetBoolArray(dst, count);
    }
    static bool __fastcall GetVoid(R *self, int /*edx*/, void *dst, uint32_t size)
    {
        [[msvc::forceinline_calls]] return self->R::GetVoid(dst, size);
    }
    static bool __fastcall GetGZStr(R *self, int /*edx*/, cIGZString *text)
    {
        [[msvc::forceinline_calls]] return self->R::GetGZStr(text);
    }
    static bool __fastcall Skip(R *self, int /*edx*/, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::Skip(count);
    }
    static uint32_t __fastcall ReadObject(R *self, int /*edx*/, uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return self->R::ReadObject(iid, out);
    }
    static bool __fastcall GetObjectRef(R *self, int /*edx*/, uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return self->R::GetObjectRef(iid, out);
    }
    static cPersistTypeInfo *__fastcall ReadTypeInfo(R *self, int /*edx*/, cPersistTypeInfo *info)
    {
        [[msvc::forceinline_calls]] return self->R::ReadTypeInfo(info);
    }
    static void __fastcall ReadRoot(R *self, int /*edx*/, cIGZPersistResource2 *root, cIGZIStream *stream, cIGZUnknown *context)
    {
        [[msvc::forceinline_calls]] return self->R::ReadRoot(root, stream, context);
    }
    static void __fastcall GetSint16Array(R *self, int /*edx*/, int16_t *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetSint16Array(dst, count);
    }
    static void __fastcall GetUint16Array(R *self, int /*edx*/, uint16_t *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetUint16Array(dst, count);
    }
    static void __fastcall GetSint32Array(R *self, int /*edx*/, int32_t *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetSint32Array(dst, count);
    }
    static void __fastcall GetUint32Array(R *self, int /*edx*/, uint32_t *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetUint32Array(dst, count);
    }
    static void __fastcall GetFloat32Array(R *self, int /*edx*/, float *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetFloat32Array(dst, count);
    }
    static void __fastcall GetFloat64Array(R *self, int /*edx*/, double *dst, uint32_t count)
    {
        [[msvc::forceinline_calls]] return self->R::GetFloat64Array(dst, count);
    }
    static R *__fastcall Construct(R *self)
    {
        [[msvc::forceinline_calls]] return ::new (self) R();
    }
    static R *__fastcall DeletingDestructor(R *self, int /*edx*/, uint32_t flags)
    {
        self->R::~R();
        if (flags & 1) ::operator delete(self, sizeof(R));
        return self;
    }
};

const HookSpec kHooks[] = {
    {"cGZPersistBinaryReader_QueryInterface", 0x9bfcb0, 32, 0x1cc9923b, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cGZPersistBinaryReader_vf4", 0x9c0510, 24, 0x60aba517, reinterpret_cast<void *>(&Adapters::GetBool)},
    {"cGZPersistBinaryReader_vf5", 0x9c0800, 20, 0x315280f1, reinterpret_cast<void *>(&Adapters::GetSint8)},
    {"cGZPersistBinaryReader_vf6", 0x9c0900, 20, 0xc51da4e2, reinterpret_cast<void *>(&Adapters::GetUint8)},
    {"cGZPersistBinaryReader_vf7", 0x9c0740, 19, 0x210a46cc, reinterpret_cast<void *>(&Adapters::GetSint16)},
    {"cGZPersistBinaryReader_vf9", 0x9c07a0, 18, 0x8e891213, reinterpret_cast<void *>(&Adapters::GetSint32)},
    {"cGZPersistBinaryReader_vf10", 0x9c08a0, 18, 0x15185005, reinterpret_cast<void *>(&Adapters::GetUint32)},
    {"cGZPersistBinaryReader_vf11", 0x9c0570, 18, 0xcf8c8c23, reinterpret_cast<void *>(&Adapters::GetFloat32)},
    {"cGZPersistBinaryReader_vf12", 0x9c05d0, 22, 0x7713c1e8, reinterpret_cast<void *>(&Adapters::GetFloat64)},
    {"cGZPersistBinaryReader_vf13", 0x9c0530, 32, 0xb0c48971, reinterpret_cast<void *>(&Adapters::GetBoolArray)},
    {"cGZPersistBinaryReader_vf14", 0x9c0820, 8, 0x1aaa888a, reinterpret_cast<void *>(&Adapters::GetVoid)},
    {"cGZPersistBinaryReader_vf16", 0x9c0760, 32, 0x46dbf14f, reinterpret_cast<void *>(&Adapters::GetSint16Array)},
    {"cGZPersistBinaryReader_vf18", 0x9c07c0, 32, 0x518a6832, reinterpret_cast<void *>(&Adapters::GetSint32Array)},
    {"cGZPersistBinaryReader_vf20", 0x9c0590, 32, 0xc47f70a2, reinterpret_cast<void *>(&Adapters::GetFloat32Array)},
    {"cGZPersistBinaryReader_vf25", 0x9c06b0, 32, 0x39af9a59, reinterpret_cast<void *>(&Adapters::GetObjectRef)},
    {"cGZPersistBinaryReader_vf8", 0x9c0840, 19, 0xd54562df, reinterpret_cast<void *>(&Adapters::GetUint16)},
    {"cGZPersistBinaryReader_vf17", 0x9c0860, 32, 0xa0cbbed1, reinterpret_cast<void *>(&Adapters::GetUint16Array)},
    {"cGZPersistBinaryReader_vf19", 0x9c08c0, 32, 0xb79a27ac, reinterpret_cast<void *>(&Adapters::GetUint32Array)},
    {"cGZPersistBinaryReader_vf21", 0x9c05f0, 32, 0x226f3f3c, reinterpret_cast<void *>(&Adapters::GetFloat64Array)},
    {"cGZPersistBinaryReader_vf22", 0x9c0830, 8, 0x44747184, reinterpret_cast<void *>(&Adapters::GetGZStr)},
    {"cGZPersistBinaryReader_vf23", 0x9c0920, 8, 0x62ad4128, reinterpret_cast<void *>(&Adapters::Skip)},
    {"cGZPersistBinaryReader_vf24", 0x9c0630, 32, 0xff4996af, reinterpret_cast<void *>(&Adapters::ReadObject)},
    {"cGZPersistBinaryReader_vf26", 0x9c0490, 32, 0x5869bf2c, reinterpret_cast<void *>(&Adapters::ReadTypeInfo)},
    {"cGZPersistBinaryReader_vf29", 0x9bfc20, 32, 0x34152eb8, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cGZPersistBinaryReader_vf3", 0x9bfd10, 32, 0xed6f63f4, reinterpret_cast<void *>(&Adapters::ReadRoot)},
    {"cGZPersistBinaryReader_Constructor", 0x9bf9a0, 32, 0xca128022, reinterpret_cast<void *>(&Adapters::Construct)},
    {"cGZPersistBinaryReader_Create", 0x9b3030, 24, 0xcbad1789, reinterpret_cast<void *>(&cGZPersistBinaryReader::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
