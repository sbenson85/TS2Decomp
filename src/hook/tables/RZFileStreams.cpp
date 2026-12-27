#include "hook/hooks.h"
#include "rz/RZFileStreams.h"
#include "rz/cDebugStream.h"

namespace {

const HookSpec kHooks[] = {
    // cRZTextOStream
    {"cRZTextOStream_SetSint8", 0x1b63f6, 32, 0xd3e6aca0, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetSint8)},
    {"cRZTextOStream_SetUint8", 0x1b65c3, 32, 0xf581746c, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetUint8)},
    {"cRZTextOStream_SetSint16", 0x1b624d, 32, 0x40236575, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetSint16)},
    {"cRZTextOStream_SetUint16", 0x1b648d, 32, 0x3f3adfe0, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetUint16)},
    {"cRZTextOStream_SetSint32", 0x1b62dd, 32, 0xcd31abd7, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetSint32)},
    {"cRZTextOStream_SetUint32", 0x1b64f0, 32, 0x3138df31, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetUint32)},
    {"cRZTextOStream_SetSint64", 0x1b6383, 32, 0x8d2728d4, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetSint64)},
    {"cRZTextOStream_SetUint64", 0x1b655f, 32, 0xc2cf2ee3, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetUint64)},
    {"cRZTextOStream_SetFloat32", 0x1b600b, 32, 0x49c210a2, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetFloat32)},
    {"cRZTextOStream_SetFloat64", 0x1b609a, 32, 0x34543d76, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetFloat64)},
    {"cRZTextOStream_SetGZStr", 0x1b6153, 26, 0x6e8f7227, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetGZStr)},
    {"cRZTextOStream_SetVoid", 0x1b6648, 32, 0xed94e963, reinterpret_cast<void *>(&cRZTextOStreamAdapters::SetVoid)},
    {"cRZTextOStream_Destruct", 0x1b5319, 11, 0x183b224b, const_cast<uint8_t *>(&cRZTextOStream_Destructor)},
    {"cRZTextOStream_DeletingDestructor", 0x1b5848, 31, 0x91c9f320, reinterpret_cast<void *>(&cRZTextOStreamAdapters::DeletingDestructor)},
    // cRZTextODSStream
    {"cRZTextODSStream_Construct", 0x1b4f99, 18, 0x7623a32e, const_cast<uint8_t *>(&cRZTextODSStream_Constructor)},
    {"cRZTextODSStream_SetRZCharStr", 0x1b61fe, 15, 0x20620f69, reinterpret_cast<void *>(&cRZTextODSStreamAdapters::SetRZCharStr)},
    {"cRZTextODSStream_Destruct", 0x1b530e, 11, 0xd3c4b5f7, const_cast<uint8_t *>(&cRZTextODSStream_Destructor)},
    {"cRZTextODSStream_DeletingDestructor", 0x1b5829, 31, 0x2d68a4a7, reinterpret_cast<void *>(&cRZTextODSStreamAdapters::DeletingDestructor)},
    // cRZOFStream
    {"cRZOFStream_Construct", 0x1b4dd2, 32, 0x91fac84a, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromString)},
    {"cRZOFStream_ConstructChars", 0x1b4e80, 32, 0x89898169, const_cast<uint8_t *>(&cRZOFStream_ConstructorFromChars)},
    {"cRZOFStream_Destruct", 0x1b52d8, 32, 0xdefbf8e6, const_cast<uint8_t *>(&cRZOFStream_Destructor)},
    {"cRZOFStream_DeletingDestructor", 0x1b57eb, 31, 0xe48558a4, reinterpret_cast<void *>(&cRZOFStreamAdapters::DeletingDestructor)},
    {"cRZOFStream_Flush", 0x1b5939, 8, 0x61b7137b, reinterpret_cast<void *>(&cRZOFStreamAdapters::Flush)},
    {"cRZOFStream_SetSint8", 0x1b63d8, 30, 0xcbecd948, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetSint8)},
    {"cRZOFStream_SetUint8", 0x1b65b4, 15, 0xad823344, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetUint8)},
    {"cRZOFStream_SetSint16", 0x1b620d, 15, 0x1dc33ab3, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetSint16)},
    {"cRZOFStream_SetUint16", 0x1b644a, 15, 0x2a1dca81, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetUint16)},
    {"cRZOFStream_SetSint32", 0x1b62a1, 15, 0x070cd294, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetSint32)},
    {"cRZOFStream_SetUint32", 0x1b64e1, 15, 0xff0f4658, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetUint32)},
    {"cRZOFStream_SetSint64", 0x1b632f, 29, 0x8b849a65, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetSint64)},
    {"cRZOFStream_SetUint64", 0x1b6542, 29, 0x19098d3a, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetUint64)},
    {"cRZOFStream_SetFloat32", 0x1b5fdb, 32, 0x057a50c1, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetFloat32)},
    {"cRZOFStream_SetFloat64", 0x1b6069, 32, 0xffcbe673, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetFloat64)},
    {"cRZOFStream_SetRZCharStr", 0x1b616d, 32, 0x91e280c7, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetRZCharStr)},
    {"cRZOFStream_SetGZStr", 0x1b6109, 32, 0x2a895866, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetGZStr)},
    {"cRZOFStream_SetVoid", 0x1b661f, 32, 0xc5d5ab6c, reinterpret_cast<void *>(&cRZOFStreamAdapters::SetVoid)},
    // cRZIFStream
    {"cRZIFStream_Construct", 0x1b4cdc, 32, 0x09c0de75, const_cast<uint8_t *>(&cRZIFStream_Constructor)},
    {"cRZIFStream_Destruct", 0x1b528c, 32, 0x47f563ab, const_cast<uint8_t *>(&cRZIFStream_Destructor)},
    {"cRZIFStream_DeletingDestructor", 0x1b576f, 31, 0xac74ecd7, reinterpret_cast<void *>(&cRZIFStreamAdapters::DeletingDestructor)},
    {"cRZIFStream_Skip", 0x1b6704, 32, 0xd2a077f4, reinterpret_cast<void *>(&cRZIFStreamAdapters::Skip)},
    {"cRZIFStream_GetSint8", 0x1b5ddd, 32, 0x3305aac0, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetSint8)},
    {"cRZIFStream_GetSint16", 0x1b5c2b, 32, 0x7f6b4dd1, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetSint16)},
    {"cRZIFStream_GetUint16", 0x1b5e1d, 32, 0xa39b9273, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetUint16)},
    {"cRZIFStream_GetSint32", 0x1b5c9a, 32, 0x3221e46b, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetSint32)},
    {"cRZIFStream_GetUint32", 0x1b5e4d, 32, 0x82dcd4bd, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetUint32)},
    {"cRZIFStream_GetSint64", 0x1b5d04, 32, 0xc6c42025, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetSint64)},
    {"cRZIFStream_GetUint64", 0x1b5e7d, 32, 0x7abc932c, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetUint64)},
    {"cRZIFStream_GetFloat32", 0x1b5952, 32, 0x69fc2368, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetFloat32)},
    {"cRZIFStream_GetFloat64", 0x1b5990, 32, 0x3a674e72, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetFloat64)},
    {"cRZIFStream_GetRZCharStr", 0x1b5b46, 32, 0x7a6038ef, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetRZCharStr)},
    {"cRZIFStream_GetGZStr", 0x1b59db, 32, 0x9bc0072c, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetGZStr)},
    {"cRZIFStream_GetVoid", 0x1b5f0a, 32, 0x1cb8d555, reinterpret_cast<void *>(&cRZIFStreamAdapters::GetVoid)},
    // cDebugStream (vtable 0xdcf704; its destructor body 0x511760 is called by the sim code too)
    {"cDebugStream_SetSint8", 0x520d70, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetSint8)},
    {"cDebugStream_SetUint8", 0x5211f0, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetUint8)},
    {"cDebugStream_SetSint16", 0x520bd0, 32, 0x877dbf88, reinterpret_cast<void *>(&cDebugStreamAdapters::SetSint16)},
    {"cDebugStream_SetUint16", 0x521050, 32, 0x877dbf88, reinterpret_cast<void *>(&cDebugStreamAdapters::SetUint16)},
    {"cDebugStream_SetSint32", 0x520ca0, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetSint32)},
    {"cDebugStream_SetUint32", 0x521120, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetUint32)},
    {"cDebugStream_SetFloat32", 0x520720, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetFloat32)},
    {"cDebugStream_SetRZCharStr", 0x520ab0, 32, 0x086cefc1, reinterpret_cast<void *>(&cDebugStreamAdapters::SetRZCharStr)},
    {"cDebugStream_SetGZStr", 0x520800, 32, 0xa795e802, reinterpret_cast<void *>(&cDebugStreamAdapters::SetGZStr)},
    {"cDebugStream_Destruct", 0x511760, 32, 0x8e3f89d6, const_cast<uint8_t *>(&cDebugStream_Destructor)},
    {"cDebugStream_DeletingDestructor", 0x512070, 32, 0x439526a4, reinterpret_cast<void *>(&cDebugStreamAdapters::DeletingDestructor)},
    // The path helper both constructors use.
    {"RZFileStreams_ConvertPath", 0x1b5fa4, 32, 0x3bcead51, reinterpret_cast<void *>(&rzfilestreams::ConvertPath)},
};

REGISTER_HOOKS(kHooks);

} // namespace
