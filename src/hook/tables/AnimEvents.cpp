#include "hook/hooks.h"
#include "sg/cAnimTimer.h"
#include "sg/cCustomAnimTimer2.h"
#include "sg/EventKeyText.h"
#include "sg/cEventChannel.h"
#include "sg/cEventChannelConstProxy.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"
#include "sg/cAnimTarget.h"
#include "sg/cAnimTargetConstProxy.h"

namespace {

using nGZSceneDBAnim::cEventChannel;
using nGZSceneDBAnim::cEventChannelAdapters;
using nGZSceneDBAnim::AN_cEventChannel_Constructor;
using nGZSceneDBAnim::cEventKey;
using nGZSceneDBAnim::cEventKeyAdapters;
using nGZSceneDBAnim::AN_cEventKey_Constructor;
using nGZSceneDBAnim::AN_cEventKey_CopyConstructor;
using nGZSceneDBAnim::AN_cEventKey_FromConstConstructor;
using nGZSceneDBAnim::cEventKeyList;
using nGZSceneDBAnim::cEventKeyListAdapters;
using nGZSceneDBAnim::AN_cEventKeyList_Constructor;
using nGZSceneDBAnim::EventKeyText;
using nGZSceneDBAnim::AN_cAnimTimer_Constructor;
using nGZSceneDBAnim::cAnimTimer;
using nGZSceneDBAnim::cAnimTimerAdapters;
using nTSSG::AN_cCustomAnimTimer2_Constructor;
using nTSSG::cCustomAnimTimer2;
using nTSSG::cCustomAnimTimer2Adapters;
using nGZSceneDBAnim::cAnimTarget;
using nGZSceneDBAnim::AN_cAnimTarget_Constructor;
using nGZSceneDBAnim::AN_cAnimTarget_Destructor;
using nGZSceneDBAnim::AN_cAnimTargetConstProxy_Constructor;
using nGZSceneDBAnim::AN_cEventChannelConstProxy_Constructor;

// Lane 261118j, row AN-3a: the slot bodies sit behind vtordisp thunks (not hooked); each is hooked at its body.
const HookSpec kHooks[] = {
    {"cAnimTimer_Construct", 0xa24cf0, 32, 0x0684fc87, const_cast<uint8_t *>(&AN_cAnimTimer_Constructor)},
    {"cAnimTimer_Destruct", 0xa24dd0, 32, 0x31e8cab0, reinterpret_cast<void *>(&cAnimTimerAdapters::Destruct)},
    {"cAnimTimer_DeletingDestructor", 0xa24f00, 32, 0xa26f2de1, reinterpret_cast<void *>(&cAnimTimerAdapters::DeletingDestructor)},
    {"cAnimTimer_Create", 0xa24fd0, 32, 0x98568f45, reinterpret_cast<void *>(&cAnimTimer::Create)},
    {"cAnimTimer_TypeId", 0xa25040, 6, 0x0aa4294d, reinterpret_cast<void *>(&cAnimTimer::TypeId)},
    {"cAnimTimer_QueryInterface", 0xa25100, 32, 0x0910faf8, reinterpret_cast<void *>(&cAnimTimerAdapters::QueryInterface)},
    {"cAnimTimer_AddRef", 0xa24f60, 8, 0x336ad7f2, reinterpret_cast<void *>(&cAnimTimerAdapters::AddRef)},
    {"cAnimTimer_Release", 0xa25160, 25, 0x9374c73a, reinterpret_cast<void *>(&cAnimTimerAdapters::Release)},
    {"cAnimTimer_Start", 0xa25220, 8, 0xe8131dcf, reinterpret_cast<void *>(&cAnimTimerAdapters::Start)},
    {"cAnimTimer_Stop", 0xa25230, 32, 0x9e572063, reinterpret_cast<void *>(&cAnimTimerAdapters::Stop)},
    {"cAnimTimer_Reset", 0xa251f0, 32, 0xe7698c4f, reinterpret_cast<void *>(&cAnimTimerAdapters::Reset)},
    {"cAnimTimer_Update", 0xa25260, 32, 0xba472094, reinterpret_cast<void *>(&cAnimTimerAdapters::Update)},
    {"cAnimTimer_AddListener", 0xa24f30, 32, 0x780e284a, reinterpret_cast<void *>(&cAnimTimerAdapters::AddListener)},
    {"cAnimTimer_RemoveListenerAt", 0xa25190, 32, 0x6056c301, reinterpret_cast<void *>(&cAnimTimerAdapters::RemoveListenerAt)},
    {"cAnimTimer_AddCallback", 0xa24f70, 32, 0x90c35303, reinterpret_cast<void *>(&cAnimTimerAdapters::AddCallback)},
    {"cAnimTimer_RemoveCallbackAt", 0xa251c0, 32, 0xdbe672df, reinterpret_cast<void *>(&cAnimTimerAdapters::RemoveCallbackAt)},
    {"cAnimTimer_IsRunning", 0xa250d0, 8, 0xe2934851, reinterpret_cast<void *>(&cAnimTimerAdapters::IsRunning)},
    {"cAnimTimer_GetTime", 0xa24fc0, 8, 0xf029dbf5, reinterpret_cast<void *>(&cAnimTimerAdapters::GetTime)},
    {"cAnimTimer_GetListener", 0xa24fa0, 13, 0x663ca444, reinterpret_cast<void *>(&cAnimTimerAdapters::GetListener)},
    {"cAnimTimer_FindListener", 0xa25050, 32, 0x954c272f, reinterpret_cast<void *>(&cAnimTimerAdapters::FindListener)},
    {"cAnimTimer_ListenerCount", 0xa250e0, 10, 0x90723423, reinterpret_cast<void *>(&cAnimTimerAdapters::ListenerCount)},
    {"cAnimTimer_FindCallback", 0xa25090, 32, 0xec410a9b, reinterpret_cast<void *>(&cAnimTimerAdapters::FindCallback)},

    {"cCustomAnimTimer2_Construct", 0x2b7080, 32, 0x3e2a6164, const_cast<uint8_t *>(&AN_cCustomAnimTimer2_Constructor)},
    {"cCustomAnimTimer2_Destruct", 0x2b71e0, 32, 0xeef4b4fc, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Destruct)},
    {"cCustomAnimTimer2_DeletingDestructor", 0x2b7320, 32, 0x4b70f00e, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::DeletingDestructor)},
    {"cCustomAnimTimer2_Create", 0x2b7420, 32, 0xdf7fa1eb, reinterpret_cast<void *>(&cCustomAnimTimer2::Create)},
    {"cCustomAnimTimer2_TypeId", 0x2b7490, 6, 0x0b80bb5d, reinterpret_cast<void *>(&cCustomAnimTimer2::TypeId)},
    {"cCustomAnimTimer2_QueryInterface", 0x2b7570, 32, 0x45273225, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::QueryInterface)},
    {"cCustomAnimTimer2_AddRef", 0x2b7390, 8, 0x85c8fe03, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddRef)},
    {"cCustomAnimTimer2_Release", 0x2b75f0, 25, 0x47a658e6, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Release)},
    {"cCustomAnimTimer2_Start", 0x2b7730, 8, 0x11a77a21, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Start)},
    {"cCustomAnimTimer2_Stop", 0x2b7740, 32, 0xfb8eaf46, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Stop)},
    {"cCustomAnimTimer2_Reset", 0x2b7680, 32, 0x081ee8c3, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Reset)},
    {"cCustomAnimTimer2_SetRate", 0x2b76c0, 31, 0x330b89f5, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::SetRate)},
    {"cCustomAnimTimer2_Update", 0x2b77b0, 32, 0x4787ee92, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Update)},
    {"cCustomAnimTimer2_AddListener", 0x2b7360, 32, 0xac9dcb71, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddListener)},
    {"cCustomAnimTimer2_RemoveListenerAt", 0x2b7620, 32, 0x6c8c0983, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::RemoveListenerAt)},
    {"cCustomAnimTimer2_AddCallback", 0x2b73a0, 32, 0xa9e83318, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddCallback)},
    {"cCustomAnimTimer2_RemoveCallbackAt", 0x2b7650, 32, 0x9861bb8d, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::RemoveCallbackAt)},
    {"cCustomAnimTimer2_IsRunning", 0x2b7520, 8, 0x55c8e2d4, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::IsRunning)},
    {"cCustomAnimTimer2_GetTime", 0x2b73f0, 16, 0xefac3d2f, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::GetTime)},
    {"cCustomAnimTimer2_FindListener", 0x2b74a0, 32, 0xa704fff5, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::FindListener)},
    {"cCustomAnimTimer2_FindCallback", 0x2b74e0, 32, 0xde09d241, reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::FindCallback)},

    // Lane 261118k, row AN-3b: the event keys, their list and the property text helpers. Face slots are hooked at
    // their bodies, behind the image's vtordisp thunks.
    {"cEventKey_CopyConstruct", 0x9e1150, 32, 0xbd2fea7f, const_cast<uint8_t *>(&AN_cEventKey_CopyConstructor)},
    {"cEventKey_ConstructFromConst", 0x9e1220, 32, 0xbd2fea7f, const_cast<uint8_t *>(&AN_cEventKey_FromConstConstructor)},
    {"cEventKey_Construct", 0x9e12f0, 32, 0x0727b039, const_cast<uint8_t *>(&AN_cEventKey_Constructor)},
    {"cEventKey_Destruct", 0x9e1370, 32, 0xb2c28976, reinterpret_cast<void *>(&cEventKeyAdapters::Destruct)},
    {"cEventKey_DeletingDestructor", 0x9e1490, 32, 0x5091696e, reinterpret_cast<void *>(&cEventKeyAdapters::DeletingDestructor)},
    {"cEventKey_PoolAlloc", 0x9e13f0, 32, 0x0df1de86, reinterpret_cast<void *>(&cEventKey::PoolAlloc)},
    {"cEventKey_PoolFree", 0x9e1470, 22, 0x2aa410d3, reinterpret_cast<void *>(&cEventKey::PoolFree)},
    {"cEventKey_Create", 0x9e1550, 32, 0x221049dc, reinterpret_cast<void *>(&cEventKey::Create)},
    {"cEventKey_QueryInterface", 0x9e15c0, 32, 0xca973f55, reinterpret_cast<void *>(&cEventKeyAdapters::QueryInterface)},
    {"cEventKey_Read", 0x9e1620, 32, 0xb742a17e, reinterpret_cast<void *>(&cEventKeyAdapters::Read)},
    {"cEventKey_GetTypeInfo", 0x9e1790, 32, 0x7d59fef2, reinterpret_cast<void *>(&cEventKeyAdapters::GetTypeInfo)},
    {"cEventKey_Write", 0x9e1840, 32, 0x045a834f, reinterpret_cast<void *>(&cEventKeyAdapters::Write)},
    {"cEventKey_Clone", 0x9e14e0, 32, 0xcf1a3cdf, reinterpret_cast<void *>(&cEventKeyAdapters::Clone)},
    {"cEventKey_SetName", 0x9e1710, 32, 0xc881f664, reinterpret_cast<void *>(&cEventKeyAdapters::SetName)}, // eax-ignored: slot 9 is void; the tail-called assign's eax is read by no caller
    {"cEventKey_SetProperty", 0x9e16e0, 25, 0xf76474a5, reinterpret_cast<void *>(&cEventKeyAdapters::SetProperty)},
    {"cEventKey_GetName", 0x9e1760, 9, 0x6a310b75, reinterpret_cast<void *>(&cEventKeyAdapters::GetName)},
    {"cEventKey_GetProperty", 0x9e1590, 31, 0xc6b23187, reinterpret_cast<void *>(&cEventKeyAdapters::GetProperty)},
    {"EventKeyText_GetProperty", 0xaf46e0, 32, 0x9d23d9d1, reinterpret_cast<void *>(&EventKeyText::GetProperty)},
    {"EventKeyText_SetProperty", 0xaf4900, 32, 0x29d79b32, reinterpret_cast<void *>(&EventKeyText::SetProperty)},

    {"cEventKeyList_Construct", 0x9e1a30, 32, 0xbf8a364d, const_cast<uint8_t *>(&AN_cEventKeyList_Constructor)},
    {"cEventKeyList_Destruct", 0x9e1a90, 32, 0xeddcdd09, reinterpret_cast<void *>(&cEventKeyListAdapters::Destruct)},
    {"cEventKeyList_DeletingDestructor", 0x9e1ac0, 32, 0xaacf360c, reinterpret_cast<void *>(&cEventKeyListAdapters::DeletingDestructor)},
    {"cEventKeyList_Create", 0x9e1b90, 32, 0x1861ba74, reinterpret_cast<void *>(&cEventKeyList::Create)},
    {"cEventKeyList_PushBackPrimary", 0x9e1ca0, 32, 0x12f579cf, reinterpret_cast<void *>(&cEventKeyListAdapters::Append)},
    {"cEventKeyList_Insert", 0x9e1c10, 32, 0x12f579cf, reinterpret_cast<void *>(&cEventKeyListAdapters::Insert)},
    {"cEventKeyList_QueryInterface", 0x9e1d30, 32, 0xe988fc80, reinterpret_cast<void *>(&cEventKeyListAdapters::QueryInterface)},
    {"cEventKeyList_Read", 0x9e1d90, 32, 0xcb1374ad, reinterpret_cast<void *>(&cEventKeyListAdapters::Read)},
    {"cEventKeyList_GetTypeInfo", 0x9e2060, 32, 0x35cd1189, reinterpret_cast<void *>(&cEventKeyListAdapters::GetTypeInfo)},
    {"cEventKeyList_Write", 0x9e2120, 32, 0x81adf82a, reinterpret_cast<void *>(&cEventKeyListAdapters::Write)},
    {"cEventKeyList_PushBack", 0x9e1af0, 32, 0x12f579cf, reinterpret_cast<void *>(&cEventKeyListAdapters::PushBack)},
    {"cEventKeyList_RemoveAt", 0x9e1f50, 32, 0x4d62c6e0, reinterpret_cast<void *>(&cEventKeyListAdapters::RemoveAt)},
    {"cEventKeyList_EraseFrom", 0x9e1fc0, 32, 0xeeb0abe7, reinterpret_cast<void *>(&cEventKeyListAdapters::EraseFrom)},
    {"cEventKeyList_Clear", 0x9e1ed0, 32, 0x350f076c, reinterpret_cast<void *>(&cEventKeyListAdapters::Clear)},
    {"cEventKeyList_Find", 0x9e1bd0, 32, 0x585e2017, reinterpret_cast<void *>(&cEventKeyListAdapters::Find)},
    // Lane 261118l, row AN-3c: the channel's face bodies sit behind vtordisp thunks (not hooked); slots 14/15, 18, 19
    // and 20 are fused with their thunk (db/missed-functions.jsonl) and hooked at the body.
    {"cEventChannel_Construct", 0x9e2290, 32, 0x07d700d9, const_cast<uint8_t *>(&AN_cEventChannel_Constructor)},
    {"cEventChannel_Destruct", 0x9e2330, 32, 0x4779cd21, reinterpret_cast<void *>(&cEventChannelAdapters::Destruct)},
    {"cEventChannel_DeletingDestructor", 0x9e2390, 32, 0x7429053b, reinterpret_cast<void *>(&cEventChannelAdapters::DeletingDestructor)},
    {"cEventChannel_Create", 0x9e2520, 32, 0xa9b5d6cf, reinterpret_cast<void *>(&cEventChannel::Create)},
    {"cEventChannel_TypeId", 0x9e2590, 6, 0x806acead, reinterpret_cast<void *>(&cEventChannel::TypeId)},
    {"cEventChannel_QueryInterface", 0x9e2b00, 32, 0xe398f2e2, reinterpret_cast<void *>(&cEventChannelAdapters::QueryInterface)},
    {"cEventChannel_Read", 0x9e2b90, 32, 0xcd063853, reinterpret_cast<void *>(&cEventChannelAdapters::Read)},
    {"cEventChannel_GetTypeInfo", 0x9e2ce0, 32, 0x2121f545, reinterpret_cast<void *>(&cEventChannelAdapters::GetTypeInfo)},
    {"cEventChannel_Write", 0x9e2db0, 32, 0x045a834f, reinterpret_cast<void *>(&cEventChannelAdapters::Write)},
    {"cEventChannel_OwnerRoot", 0x9e2c80, 32, 0x4527fc56, reinterpret_cast<void *>(&cEventChannelAdapters::OwnerRoot)},
    {"cEventChannel_AddKey", 0x9e23d0, 32, 0x9151c728, reinterpret_cast<void *>(&cEventChannelAdapters::AddKey)},
    {"cEventChannel_PersistFace", 0x9e24e0, 20, 0x2366870e, reinterpret_cast<void *>(&cEventChannelAdapters::PersistFace)},
    {"cEventChannel_FirstAfter", 0x9e2a20, 32, 0x019a14ee, reinterpret_cast<void *>(&cEventChannelAdapters::FirstAfter)},
    {"cEventChannel_FirstAtOrAfter", 0x9e2980, 32, 0x019a14ee, reinterpret_cast<void *>(&cEventChannelAdapters::FirstAtOrAfter)},
    {"cEventChannel_FindValue", 0x9e25c0, 32, 0x3bb2e21f, reinterpret_cast<void *>(&cEventChannelAdapters::FindValue)},
    {"cEventChannel_FindValueText", 0x9e2670, 32, 0x21291e60, reinterpret_cast<void *>(&cEventChannelAdapters::FindValueText)},
    {"cEventChannel_FindValueNumber", 0x9e2800, 32, 0x21291e60, reinterpret_cast<void *>(&cEventChannelAdapters::FindValueNumber)},
    // cEventChannelConstProxy (real C++ since lane 261215x): the constructor stores our vtable, so the image's slot
    // bodies are reached by no object (in_effect "callers", trapped).
    {"cEventChannelConstProxy_Construct", 0xa29320, 9, 0xf8b7860c,
     const_cast<uint8_t *>(&AN_cEventChannelConstProxy_Constructor)},
    // cAnimTarget (real C++ since lane 261210f): the constructor stores our vtables, so the image's slot bodies
    // (deleting destructor and face) are reached by no object (in_effect "callers", trapped).
    {"cAnimTarget_Construct", 0xa0dc00, 32, 0x8d72aa48, const_cast<uint8_t *>(&AN_cAnimTarget_Constructor)},
    {"cAnimTarget_Destruct", 0xa0dcb0, 32, 0xf28bd11b, const_cast<uint8_t *>(&AN_cAnimTarget_Destructor)},
    {"cAnimTarget_Create", 0xa0df40, 32, 0x2cb51266, reinterpret_cast<void *>(&cAnimTarget::Create)},
    // cAnimTargetConstProxy (real C++ since lane 261210f): the constructor stores our vtable, so the image's slot
    // bodies are reached by no object (in_effect "callers", trapped).
    {"cAnimTargetConstProxy_Construct", 0xa326e0, 9, 0x1473d70b,
     const_cast<uint8_t *>(&AN_cAnimTargetConstProxy_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
