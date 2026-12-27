#include "hook/hooks.h"
#include "sg/cAnimationRecorder.h"

namespace {

using nTSSG::cAnimationRecorder;
using nTSSG::cAnimationRecorderAdapters;

// Every body but the getters folded with other classes (slots 1, 9-13: shared_vf_*); the +4 face's thunks (0x37b3c3,
// 0x37e369) are the compiler's and reach the hooked bodies.
const HookSpec kHooks[] = {
    {"nTSSG_cAnimationRecorder_Start", 0x37b8d0, 32, 0xb9cbdf90,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Start)},
    {"nTSSG_cAnimationRecorder_ParseCodecSettings", 0x37dcc0, 32, 0x597bf5ce,
     reinterpret_cast<void *>(&cAnimationRecorder::ParseCodecSettings)},
    {"nTSSG_cAnimationRecorder_CollectCodec", 0x37b880, 32, 0xdb648dd4,
     reinterpret_cast<void *>(&cAnimationRecorder::CollectCodec)},
    {"nTSSG_cAnimationRecorder_Construct", 0x37adb0, 32, 0xb5b8ada6,
     const_cast<uint8_t *>(&nTSSG::AN_cAnimationRecorder_Constructor)},
    {"nTSSG_cAnimationRecorder_Destruct", 0x37b0c0, 32, 0xded30c99,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Destruct)},
    {"nTSSG_cAnimationRecorder_DeletingDestructor", 0x37b3a0, 32, 0xa9e27e1a,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::DeletingDestructor)},
    {"nTSSG_cAnimationRecorder_Create", 0x37b670, 32, 0xbcfae45b, reinterpret_cast<void *>(&cAnimationRecorder::Create)},
    {"nTSSG_cAnimationRecorder_QueryInterface", 0x37e320, 32, 0x8d793fc7,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::QueryInterface)},
    {"nTSSG_cAnimationRecorder_Release", 0x37e620, 23, 0x38826575,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Release)},
    {"nTSSG_cAnimationRecorder_Stop", 0x37e6b0, 32, 0xcbb905e8,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Stop)},
    {"nTSSG_cAnimationRecorder_CaptureFrame", 0x37e380, 32, 0xec94c48c,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::CaptureFrame)},
    {"nTSSG_cAnimationRecorder_AddAudio", 0x37b6e0, 32, 0x97c774a0,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::AddAudio)},
    {"nTSSG_cAnimationRecorder_Pause", 0x37e280, 32, 0xd61232de,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Pause)},
    {"nTSSG_cAnimationRecorder_Resume", 0x37e640, 32, 0x7aa08e19,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::Resume)},
    {"nTSSG_cAnimationRecorder_DoMessage", 0x37b5c0, 32, 0x6c776019,
     reinterpret_cast<void *>(&cAnimationRecorderAdapters::DoMessage)},
    {"nTSSG_cAnimationRecorder_AviErrorToStatus", 0x37e880, 32, 0xdb07a39f,
     MemberAddress<&cAnimationRecorder::AviErrorToStatus>()},
    {"nTSSG_cAnimationRecorder_FlushAudio", 0x37e8b0, 32, 0x562af6f7, MemberAddress<&cAnimationRecorder::FlushAudio>()},
    {"nTSSG_cAnimationRecorder_EnsureCaptureTexture", 0x37b3d0, 32, 0x12b51aeb,
     MemberAddress<&cAnimationRecorder::EnsureCaptureTexture>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
