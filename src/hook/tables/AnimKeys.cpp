#include "hook/hooks.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelCubicKeysConstProxy.h"
#include "sg/cSharedChannelCubicKeysConstProxy4.h"
#include "sg/cSharedChannelUniformFrames.h"
#include "sg/cSharedChannelCubicKeysConstProxy2.h"
#include "sg/cSharedChannelCubicKeysConstProxy3.h"
#include "sg/cSharedChannelCubicKeysProxyFamily.h"
#include "sg/cSharedChannelCubicKeys.h"

// AnimKeys (lane 261116l): the shared-channel base and the packed-key proxies (docs/subsystems/animation.md, A1).
// The cSharedChannel face bodies are reached only through the vtordisp thunks of the family's face vtables (those
// thunks stay the image's), so each is hooked at its body with `this` = the face. 0x9d97d0 (face slot 8) is folded
// with unrelated classes and 0x9d9280/0x9d9580 are 4 bytes: not hooked.
namespace {

using SharedChannelAdapters = nGZSceneDBAnim::cSharedChannelAdapters;
using V3Adapters = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxyAdapters;
using V6Adapters = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4Adapters;
using UniformFrames = nGZSceneDBAnim::cSharedChannelUniformFrames;
using V4Adapters = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy2Adapters;
using V5Proxy = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3;
using V5Adapters = nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3Adapters;
using UFAdapters = nGZSceneDBAnim::cSharedChannelUniformFramesAdapters;
using ProxyFamily = nGZSceneDBAnim::cSharedChannelCubicKeysProxyFamily;
using CubicKeys = nGZSceneDBAnim::cSharedChannelCubicKeys;
using CubicKeysAdapters = nGZSceneDBAnim::cSharedChannelCubicKeysAdapters;

const HookSpec kHooks[] = {
    {"nGZSceneDBAnim_cSharedChannel_Construct", 0x9d8fc0, 32, 0xa7968074, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannel_Constructor)},
    {"nGZSceneDBAnim_cSharedChannel_Destruct", 0x9d90c0, 32, 0x31ce6569, reinterpret_cast<void *>(&SharedChannelAdapters::Destruct)},
    {"nGZSceneDBAnim_cSharedChannel_vf0", 0x9d9240, 32, 0xbf54d945, reinterpret_cast<void *>(&SharedChannelAdapters::DeletingDestructor)},
    {"nGZSceneDBAnim_cSharedChannel_vf2", 0x9d9800, 13, 0xa5c79fd8, reinterpret_cast<void *>(&SharedChannelAdapters::SetFlag)},
    {"nGZSceneDBAnim_cSharedChannel_QueryInterface", 0x9d95d0, 32, 0xdffbf216, reinterpret_cast<void *>(&SharedChannelAdapters::QueryInterface)},
    {"nGZSceneDBAnim_cSharedChannel_AddRef", 0x9d9270, 8, 0x17ab61be, reinterpret_cast<void *>(&SharedChannelAdapters::AddRef)},
    {"nGZSceneDBAnim_cSharedChannel_Release", 0x9d9760, 28, 0xe0cd3a25, reinterpret_cast<void *>(&SharedChannelAdapters::Release)},
    {"nGZSceneDBAnim_cSharedChannel_Read", 0x9d9640, 32, 0x778534d3, reinterpret_cast<void *>(&SharedChannelAdapters::Read)},
    {"nGZSceneDBAnim_cSharedChannel_GetTypeName", 0x9d9880, 32, 0x432a3e39, reinterpret_cast<void *>(&SharedChannelAdapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannel_Write", 0x9d9940, 32, 0x045a834f, reinterpret_cast<void *>(&SharedChannelAdapters::Write)},
    {"nGZSceneDBAnim_cSharedChannel_TargetSlot6", 0x9d9790, 32, 0x86cd0d5e, reinterpret_cast<void *>(&SharedChannelAdapters::GetOwnerInfo)},
    {"nGZSceneDBAnim_cSharedChannel_SetTarget", 0x9d9520, 32, 0xd7012e27, reinterpret_cast<void *>(&SharedChannelAdapters::SetTarget)},
    {"nGZSceneDBAnim_cSharedChannel_SetName", 0x9d9820, 32, 0x4f42ce67, reinterpret_cast<void *>(&SharedChannelAdapters::SetName)},
    {"nGZSceneDBAnim_cSharedChannel_SetText", 0x9d97f0, 8, 0xc0669615, reinterpret_cast<void *>(&SharedChannelAdapters::SetText)},
    {"nGZSceneDBAnim_cSharedChannel_GetName", 0x9d9590, 9, 0x74b28be8, reinterpret_cast<void *>(&SharedChannelAdapters::GetName)},
    {"nGZSceneDBAnim_cSharedChannel_CopySwappedNameTo", 0x9d95b0, 20, 0xf5b89750, reinterpret_cast<void *>(&SharedChannelAdapters::CopySwappedNameTo)},
    {"nGZSceneDBAnim_cSharedChannel_GetText", 0x9d9500, 9, 0x111cb831, reinterpret_cast<void *>(&SharedChannelAdapters::GetText)},
    {"nGZSceneDBAnim_cSharedChannel_FindTextIndex", 0x9d93c0, 32, 0x2944121b, reinterpret_cast<void *>(&SharedChannelAdapters::FindTextIndex)},
    {"nGZSceneDBAnim_cSharedChannel_FindTextItem", 0x9d9290, 32, 0x2944121b, reinterpret_cast<void *>(&SharedChannelAdapters::FindTextItem)},

    // cSharedChannelCubicKeysConstProxy (v3 elements): the bodies only its vtable uses.
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_PlaceVTable", 0xa29950, 9, 0x70a16cfe, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf4", 0xa2a0c0, 32, 0xd1d127d2, reinterpret_cast<void *>(&V3Adapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf45", 0xa2a000, 32, 0x3f570fd2, reinterpret_cast<void *>(&V3Adapters::GetKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf46", 0xa29fe0, 23, 0x8a5e2954, reinterpret_cast<void *>(&V3Adapters::KeyTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf47", 0xa29f80, 24, 0xb6110661, reinterpret_cast<void *>(&V3Adapters::KeyValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf48", 0xa29fa0, 24, 0xfcc7b9d9, reinterpret_cast<void *>(&V3Adapters::KeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf49", 0xa29fc0, 24, 0x73a52e8e, reinterpret_cast<void *>(&V3Adapters::KeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf50", 0xa29ee0, 32, 0x53e99f14, reinterpret_cast<void *>(&V3Adapters::FindKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf52", 0xa2a060, 30, 0x3342ba26, reinterpret_cast<void *>(&V3Adapters::KeyCount)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy_vf56", 0xa29c60, 32, 0xdd8b5c30, reinterpret_cast<void *>(&V3Adapters::Evaluate)},
    // cSharedChannelCubicKeysConstProxy4 (v6/v7). 0xa2dd20 (register arguments) is in effect through slot 48, its only
    // caller.
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_PlaceVTable", 0xa2db10, 9, 0x82c0ab56, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy4_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf24", 0xa313b0, 19, 0x705d13ea, reinterpret_cast<void *>(&V6Adapters::FindTextIndex)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf26", 0xa2dbd0, 32, 0x1e39238f, reinterpret_cast<void *>(&V6Adapters::Duration)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf48", 0xa31ed0, 32, 0x6d6d1a75, reinterpret_cast<void *>(&V6Adapters::KeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf52", 0xa32540, 31, 0x0bf1924d, reinterpret_cast<void *>(&V6Adapters::KeyCount)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf53", 0xa31cc0, 11, 0x30a74f8d, reinterpret_cast<void *>(&V6Adapters::HasSteps)},
    // AN-1d (lane 261116n). 0xa11620 (type in cl, the component in edx, callee-popped stack) is __fastcall-compatible
    // and also called by 0xa178a0, so it is hooked rather than put in effect through slot 45.
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_DecodeKey", 0xa11620, 32, 0xf1a2c0bf, reinterpret_cast<void *>(&nGZSceneDBAnim::Proxy4DecodeKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf45", 0xa32420, 32, 0x5c327afa, reinterpret_cast<void *>(&V6Adapters::GetKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf46", 0xa32280, 32, 0x55836f9a, reinterpret_cast<void *>(&V6Adapters::KeyTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf47", 0xa31cd0, 32, 0x3fab24fd, reinterpret_cast<void *>(&V6Adapters::KeyValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf49", 0xa31f00, 32, 0x893a262f, reinterpret_cast<void *>(&V6Adapters::KeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf50", 0xa31480, 32, 0x7546b1f4, reinterpret_cast<void *>(&V6Adapters::FindKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf51", 0xa31800, 32, 0x6b341871, reinterpret_cast<void *>(&V6Adapters::FindKeyRange)},

    // cSharedChannelUniformFrames (lane 261116o, row AN-1g): lifetime.
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Construct", 0x9e5a60, 32, 0xd3c0f99b, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelUniformFrames_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Destruct", 0x9e5b20, 32, 0x6139cde9, reinterpret_cast<void *>(&UFAdapters::Destruct)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_vf0", 0x9e5b80, 32, 0x7e44b5c2, reinterpret_cast<void *>(&UFAdapters::DeletingDestructor)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Create", 0x9e62c0, 32, 0xcad06842, reinterpret_cast<void *>(&UniformFrames::Create)},
    // AN-1e (lane 261116q): slot 54 and the value decoder 0xa2dc00 (register arguments; slot 56, still the original's,
    // calls it too).
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_DecodeValue", 0xa2dc00, 32, 0x971ab2b7, reinterpret_cast<void *>(&nGZSceneDBAnim::Proxy4DecodeValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf54", 0xa2f3a0, 32, 0x540792b7, reinterpret_cast<void *>(&V6Adapters::EvaluateRange)},
    // cSharedChannelCubicKeysConstProxy2 (lane 261116r, row AN-1b): the v4 key channel's own bodies. Slots 46, 47, 50 and
    // 52 are folded with Proxy3 (not ours): not hooked.
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_PlaceVTable", 0xa2a1a0, 9, 0xc8494673, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy2_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_vf4", 0xa2b830, 32, 0xd1d127d2, reinterpret_cast<void *>(&V4Adapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_vf45", 0xa2b4e0, 32, 0x2945a8e4, reinterpret_cast<void *>(&V4Adapters::GetKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_vf48", 0xa2aec0, 32, 0x68dcc45a, reinterpret_cast<void *>(&V4Adapters::KeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_vf49", 0xa2b160, 32, 0x68dcc45a, reinterpret_cast<void *>(&V4Adapters::KeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_vf56", 0xa2a260, 32, 0x752d842e, reinterpret_cast<void *>(&V4Adapters::Evaluate)},
    // AN-1f (lane 261117a): the name slots and the sampler (slot 56).
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf4", 0xa32600, 32, 0xd1d127d2, reinterpret_cast<void *>(&V6Adapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf22", 0xa32460, 32, 0x086cefc1, reinterpret_cast<void *>(&V6Adapters::GetSwappedNameCrc)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf23", 0xa313d0, 32, 0x64c297ee, reinterpret_cast<void *>(&V6Adapters::GetText)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf25", 0xa31300, 32, 0xeba000b9, reinterpret_cast<void *>(&V6Adapters::FindTextItem)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy4_vf56", 0xa2e060, 32, 0x63886d12, reinterpret_cast<void *>(&V6Adapters::Evaluate)},
    // cSharedChannelCubicKeysConstProxy3 (lane 261117c, row AN-1c): the v5 key channel's own bodies and its two
    // tangent-scale helpers (called only from Proxy3's slots 45, 48, 49 and 56).
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_PlaceVTable", 0xa2b910, 9, 0x726e657c, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeysConstProxy3_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_vf4", 0xa2da30, 32, 0xd1d127d2, reinterpret_cast<void *>(&V5Adapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_vf45", 0xa2caf0, 32, 0x0e523a2f, reinterpret_cast<void *>(&V5Adapters::GetKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_vf48", 0xa2c450, 32, 0xa6689d17, reinterpret_cast<void *>(&V5Adapters::KeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_vf49", 0xa2c790, 32, 0xa6689d17, reinterpret_cast<void *>(&V5Adapters::KeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_vf56", 0xa2b920, 32, 0xfac9ff54, reinterpret_cast<void *>(&V5Adapters::Evaluate)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_KeyScaleIn", 0xa2c3e0, 32, 0xe532dc09, MemberAddress(&V5Proxy::Key::ScaleIn)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy3_KeyScaleOut", 0xa2d9c0, 32, 0xe6592633, MemberAddress(&V5Proxy::Key::ScaleOut)},
    // The bodies Proxy2 and Proxy3 share (this supersedes the "not hooked" note above): shared_vf_a2b410, _a2acc0,
    // _a2aae0, _a2b810 (slots 46, 47, 50, 52) and _a2a1b0 (slot 18), each referenced only from the two classes' vtables
    // 0xe680e4 and 0xe68200, both ours (docs/verification.md row 29). CRCs by tools/hookcrc.py.
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_KeyTime", 0xa2b410, 32, 0x2b73ba6b, reinterpret_cast<void *>(&V4Adapters::KeyTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_KeyValue", 0xa2acc0, 32, 0x1786ced8, reinterpret_cast<void *>(&V4Adapters::KeyValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_FindKey", 0xa2aae0, 32, 0x413a09bb, reinterpret_cast<void *>(&V4Adapters::FindKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_KeyCount", 0xa2b810, 31, 0x22356043, reinterpret_cast<void *>(&V4Adapters::KeyCount)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysConstProxy2_Slot18", 0xa2a1b0, 32, 0x3f743979, reinterpret_cast<void *>(&V4Adapters::Apply)},
    // cSharedChannelUniformFrames' own slots (lane 261117e, row AN-1g2), each hooked at its body (the vtordisp thunks
    // in front of them stay the image's). Face 2's GetFrame (0x9e6290) and Count (0x9e6430) are folded with three
    // unrelated classes: not hooked.
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_QueryInterface", 0x9e64d0, 32, 0x4b8d75ca, reinterpret_cast<void *>(&UFAdapters::QueryInterface)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Read", 0x9e6540, 32, 0x38eb9d35, reinterpret_cast<void *>(&UFAdapters::Read)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_GetTypeName", 0x9e67f0, 32, 0xd1d127d2, reinterpret_cast<void *>(&UFAdapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Write", 0x9e68e0, 32, 0x045a834f, reinterpret_cast<void *>(&UFAdapters::Write)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_IsConstant", 0x9e6120, 32, 0xc73ddba3, reinterpret_cast<void *>(&UFAdapters::IsConstant)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Collapse", 0x9e6450, 32, 0x88ab1630, reinterpret_cast<void *>(&UFAdapters::Collapse)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_ForEachFrameBetween", 0x9e5f90, 32, 0xe48f9779, reinterpret_cast<void *>(&UFAdapters::ForEachFrameBetween)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Apply", 0x9e5c70, 32, 0xd1a06acc, reinterpret_cast<void *>(&UFAdapters::Apply)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_Duration", 0x9e6220, 32, 0x3304bb6c, reinterpret_cast<void *>(&UFAdapters::Duration)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_FirstFrameFlag", 0x9e63b0, 32, 0xd28f2c7a, reinterpret_cast<void *>(&UFAdapters::FirstFrameFlag)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_PushBack", 0x9e5bb0, 32, 0x684a22eb, reinterpret_cast<void *>(&UFAdapters::PushBack)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_EraseAt", 0x9e66d0, 32, 0x72f999f2, reinterpret_cast<void *>(&UFAdapters::EraseAt)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_IndexOf", 0x9e6360, 32, 0x00706e55, reinterpret_cast<void *>(&UFAdapters::IndexOf)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_FrameSeconds", 0x9e62b0, 7, 0x9dbca27a, reinterpret_cast<void *>(&UFAdapters::FrameSeconds)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_FrameMilliseconds", 0x9e67e0, 7, 0xadcce9bb, reinterpret_cast<void *>(&UFAdapters::FrameMilliseconds)},
    {"nGZSceneDBAnim_cSharedChannelUniformFrames_TypeId", 0x9e6330, 6, 0x7b2faeb0, reinterpret_cast<void *>(&nGZSceneDBAnim::UniformFramesTypeId)},
    // The key proxy family's folded bodies (lane 261117e, row AN-1g2 part 2): each referenced only from the v3-v6 key
    // proxies' vtables (0xe67fd0, 0xe680e4, 0xe68200, 0xe68324), all ours (docs/verification.md row 29).
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_QueryInterface", 0xa2a080, 32, 0xdccf6aa7, MemberAddress(&ProxyFamily::QueryInterface)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Slot17", 0xa299c0, 32, 0xcf807cc2, MemberAddress(&ProxyFamily::ApplyCached)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Slot20", 0xa2a040, 24, 0x96cc61a4, MemberAddress(&ProxyFamily::CopySwappedNameTo)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_FindRecordIndex", 0xa29e30, 32, 0x1920ea83, MemberAddress(&ProxyFamily::FindRecordIndex)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_FindRecord", 0xa29d80, 32, 0x1894fe26, MemberAddress(&ProxyFamily::FindRecord)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Duration", 0xa29a00, 32, 0x8e5ed6c0, MemberAddress(&ProxyFamily::Duration)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Flag", 0xa29f70, 6, 0x9a080cee, MemberAddress(&ProxyFamily::Flag)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Hermite", 0xa29a30, 32, 0x8102694c, MemberAddress(&ProxyFamily::Hermite)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeysProxyFamily_Record", 0xa29960, 23, 0x1be1b3b2, MemberAddress(&ProxyFamily::Record)},
    // cSharedChannelCubicKeys (lane 261117h, row AN-1h): lifetime, persistence and the key list slots, each face body
    // hooked at its body (the vtordisp thunks in front of them stay the image's). The bodies past a thunk inside the
    // same span (0x9e3530, 0x9e4c80/4cb0/4ce0, 0x9e51b0, 0x9e5210, 0x9e52e0-0x9e5370, 0x9e53c0) are db/missed-functions
    // entries. Face 2 slots 26, 27, 53 (4 bytes) and 39 (folded) are not hooked.
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Construct", 0x9e2fa0, 32, 0xef58a1b4, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cSharedChannelCubicKeys_Constructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Destruct", 0x9e3050, 32, 0x67f124b5, reinterpret_cast<void *>(&CubicKeysAdapters::Destruct)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_vf0", 0x9e31a0, 32, 0xf919135b, reinterpret_cast<void *>(&CubicKeysAdapters::DeletingDestructor)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Create", 0x9e3da0, 32, 0xbeec00db, reinterpret_cast<void *>(&CubicKeys::Create)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_TypeId", 0x9e3e10, 6, 0xb3e0b171, reinterpret_cast<void *>(&nGZSceneDBAnim::CubicKeysTypeId)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_RecomputeMaxTime", 0x9e3590, 32, 0xfb93bece, reinterpret_cast<void *>(&CubicKeysAdapters::RecomputeMaxTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_QueryInterface", 0x9e4ee0, 32, 0x870445eb, reinterpret_cast<void *>(&CubicKeysAdapters::QueryInterface)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Read", 0x9e4f60, 32, 0xdcf2fa29, reinterpret_cast<void *>(&CubicKeysAdapters::Read)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_GetTypeName", 0x9e54d0, 32, 0xd1d127d2, reinterpret_cast<void *>(&CubicKeysAdapters::GetTypeName)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Write", 0x9e56f0, 32, 0x8bc58cd1, reinterpret_cast<void *>(&CubicKeysAdapters::Write)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetTarget", 0x9e46a0, 32, 0x04eafe71, reinterpret_cast<void *>(&CubicKeysAdapters::SetTarget)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_AddKey", 0x9e31d0, 32, 0xed73793a, reinterpret_cast<void *>(&CubicKeysAdapters::AddKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_ClearAllKeys", 0x9e3560, 32, 0x36ab3fa5, reinterpret_cast<void *>(&CubicKeysAdapters::ClearAllKeys)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyCapacity", 0x9e3310, 32, 0x0bd27437, reinterpret_cast<void *>(&CubicKeysAdapters::KeyCapacity)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_GetKey", 0x9e4d30, 32, 0xa388fc71, reinterpret_cast<void *>(&CubicKeysAdapters::GetKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyTime", 0x9e4d10, 24, 0x25368d1f, reinterpret_cast<void *>(&CubicKeysAdapters::KeyTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyCount", 0x9e4dd0, 32, 0x0bd27437, reinterpret_cast<void *>(&CubicKeysAdapters::KeyCount)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_ClearKeys", 0x9e3530, 32, 0x63e96196, reinterpret_cast<void *>(&CubicKeysAdapters::ClearKeys)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyValue", 0x9e4c80, 25, 0x57b0f6dd, reinterpret_cast<void *>(&CubicKeysAdapters::KeyValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyInTangent", 0x9e4cb0, 25, 0x1d664965, reinterpret_cast<void *>(&CubicKeysAdapters::KeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_KeyOutTangent", 0x9e4ce0, 25, 0x9204de32, reinterpret_cast<void *>(&CubicKeysAdapters::KeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetKeyTime", 0x9e5370, 32, 0xc929fb6b, reinterpret_cast<void *>(&CubicKeysAdapters::SetKeyTime)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetKeyValue", 0x9e52e0, 32, 0x5837ff3b, reinterpret_cast<void *>(&CubicKeysAdapters::SetKeyValue)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetKeyInTangent", 0x9e5310, 32, 0x512d065f, reinterpret_cast<void *>(&CubicKeysAdapters::SetKeyInTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetKeyOutTangent", 0x9e5340, 32, 0x5624ae83, reinterpret_cast<void *>(&CubicKeysAdapters::SetKeyOutTangent)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_EraseKey", 0x9e51b0, 32, 0x81e4d75f, reinterpret_cast<void *>(&CubicKeysAdapters::EraseKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_ReserveKeys", 0x9e5210, 32, 0x3751bdb5, reinterpret_cast<void *>(&CubicKeysAdapters::ReserveKeys)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_SetFlag89", 0x9e53c0, 5, 0x39933486, reinterpret_cast<void *>(&CubicKeysAdapters::MarkSteps)},
    // Lane 261117k, row AN-1h part 2. 0x9e4520, 0x9e45b0, 0x9e53d0 and 0x9e55c0 are the bodies past their vtordisp
    // thunks (manual entries in db/missed-functions.jsonl).
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Apply", 0x9e3370, 32, 0xa99cfbbe, reinterpret_cast<void *>(&CubicKeysAdapters::Apply)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_UnidentifiedHandler17", 0x9e33d0, 32, 0xa99cfbbe, reinterpret_cast<void *>(&CubicKeysAdapters::ApplyCached)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_ForEachBetween", 0x9e3470, 32, 0xed721ed1, reinterpret_cast<void *>(&CubicKeysAdapters::ForEachBetween)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_AllComponentsConstant", 0x9e3600, 32, 0x87240837, reinterpret_cast<void *>(&CubicKeysAdapters::AllComponentsConstant)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Optimize", 0x9e3690, 32, 0xfcbdec1c, reinterpret_cast<void *>(&CubicKeysAdapters::Optimize)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Hermite", 0x9e3e50, 32, 0x01819321, reinterpret_cast<void *>(&CubicKeysAdapters::Hermite)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_Evaluate", 0x9e40d0, 32, 0x1ad73b45, reinterpret_cast<void *>(&CubicKeysAdapters::Evaluate)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_EvaluateRange", 0x9e4200, 32, 0x95e49c03, reinterpret_cast<void *>(&CubicKeysAdapters::EvaluateRange)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_FindKey", 0x9e4520, 32, 0x8939d44c, reinterpret_cast<void *>(&CubicKeysAdapters::FindKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_FindKeyRange", 0x9e45b0, 32, 0xff7e90e7, reinterpret_cast<void *>(&CubicKeysAdapters::FindKeyRange)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_vf3", 0x9e4710, 32, 0xb73ee41c, reinterpret_cast<void *>(&CubicKeysAdapters::MergeSteps)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_InsertKey", 0x9e49b0, 32, 0x66ee7580, reinterpret_cast<void *>(&CubicKeysAdapters::InsertKey)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_IsComponentConstant", 0x9e4b00, 32, 0xb8264385, reinterpret_cast<void *>(&CubicKeysAdapters::IsComponentConstant)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_TrimConstantComponents", 0x9e4e20, 32, 0xfed13f47, reinterpret_cast<void *>(&CubicKeysAdapters::TrimConstantComponents)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_ShiftKeyTimes", 0x9e53d0, 32, 0x8a5143ac, reinterpret_cast<void *>(&CubicKeysAdapters::ShiftKeyTimes)},
    {"nGZSceneDBAnim_cSharedChannelCubicKeys_FitTangents", 0x9e55c0, 32, 0x2d586e78, reinterpret_cast<void *>(&CubicKeysAdapters::FitTangents)},
};

REGISTER_HOOKS(kHooks);

} // namespace
