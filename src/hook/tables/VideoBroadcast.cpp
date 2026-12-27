#include "hook/hooks.h"
#include "sg/cTextureUpdateStrategyVideo.h"
#include "sg/cVideoBroadcastManager.h"
#include "sg/cVideoBroadcastReceiver.h"
#include "sg/cVideoBroadcastSoundEmitterProxy.h"

namespace {

using nTSSG::cVideoBroadcastChannelAdapters;
using nTSSG::cVideoBroadcastManager;
using nTSSG::cVideoBroadcastManagerAdapters;
using nTSSG::cVideoBroadcastReceiverAdapters;
using nTSSG::cVideoBroadcastSoundEmitterProxyAdapters;

const HookSpec kHooks[] = {
    // nTSSG::cVideoBroadcastSoundEmitterProxy (lane 261123i)
    {"cVideoBroadcastSoundEmitterProxy_ctor", 0x404a00, 32, 0xb365deaa, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::Construct)},
    {"cVideoBroadcastSoundEmitterProxy_dtor", 0x404a80, 32, 0xe926b92a, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::Destruct)},
    {"cVideoBroadcastSoundEmitterProxy_vf37", 0x404b00, 32, 0xdd8dafa5, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::DeletingDestructor)},
    {"cVideoBroadcastSoundEmitterProxy_QueryInterface", 0x404ce0, 32, 0xca36c1fa, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::QueryInterface)},
    {"cVideoBroadcastSoundEmitterProxy_AddRef", 0x404b20, 15, 0xf7f2318e, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::AddRef)},
    {"cVideoBroadcastSoundEmitterProxy_Release", 0x404d60, 32, 0x41bf3bef, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::Release)},
    {"cVideoBroadcastSoundEmitterProxy_Shutdown", 0x404ec0, 32, 0x3559fe1a, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::Shutdown)},
    {"cVideoBroadcastSoundEmitterProxy_IsPlaying", 0x404c60, 32, 0xfa4b8ed1, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::IsPlaying)},
    {"cVideoBroadcastSoundEmitterProxy_GetVolume", 0x404c50, 6, 0xca5434e6, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::GetVolume)},
    {"cVideoBroadcastSoundEmitterProxy_GetPan", 0x404c40, 6, 0xef3f6b3a, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::GetPan)},
    {"cVideoBroadcastSoundEmitterProxy_SetDataSource", 0x404da0, 32, 0x66727ff2, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::SetDataSource)},
    {"cVideoBroadcastSoundEmitterProxy_GetDataSource", 0x404b40, 32, 0x26c316ab, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::GetDataSource)},
    {"cVideoBroadcastSoundEmitterProxy_GetElapsedTime", 0x404b90, 32, 0xa6079a92, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::GetElapsedTime)},
    // nTSSG::cVideoBroadcastManager (lane 261123i)
    {"cVideoBroadcastManager_ctor", 0x2a9ca0, 32, 0xfbf8fb19, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::Construct)},
    {"cVideoBroadcastManager_dtor", 0x2a9db0, 32, 0xef3ea169, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::Destruct)},
    {"cVideoBroadcastManager_vf3", 0x2a9ea0, 32, 0xe784a650, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::DeletingDestructor)},
    {"cVideoBroadcastManager_QueryInterface", 0x2adab0, 32, 0x04caa7e8, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::QueryInterface)},
    {"cVideoBroadcastManager_Create", 0x2ab880, 32, 0x625a1095, reinterpret_cast<void *>(&cVideoBroadcastManager::Create)},
    {"cVideoBroadcastManager_ClassId", 0x2ab8e0, 6, 0x29417a9d, reinterpret_cast<void *>(&cVideoBroadcastManager::ClassId)},
    {"cVideoBroadcastManager_FindChannel", 0x2ab8f0, 32, 0xaad76d29, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::FindChannel)},
    {"cVideoBroadcastManager_ClearChannels", 0x2adb20, 32, 0xdff4c96c, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::ClearChannels)},
    {"cVideoBroadcastManager_ReadSettings", 0x2acb70, 32, 0xc8f57255, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::ReadSettings)},
    {"cVideoBroadcastManager_Shutdown", 0x2adca0, 32, 0xdcb4aaab, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::Shutdown)},
    {"cVideoBroadcastManager_TuneReceiver", 0x2a9fc0, 32, 0xfb284e59, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::TuneReceiver)},
    {"cVideoBroadcastManager_DetachReceiver", 0x2adbe0, 32, 0x3f76beb3, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::DetachReceiver)},
    {"cVideoBroadcastManager_HasChannel", 0x2abf40, 32, 0xf3df2c41, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::HasChannel)},
    {"cVideoBroadcastManager_DoMessage", 0x2ab4a0, 32, 0xd0acc9ec, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::DoMessage)},
    {"cVideoBroadcastManager_KeyFromFileName", 0x2ab5e0, 32, 0x68c16e82, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::KeyFromFileName)},
    {"cVideoBroadcastManager_GroupOfDirectory", 0x2ab9c0, 32, 0xafc01304, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::GroupOfDirectory)},
    // nTSSG::cVideoBroadcastReceiver (lane 261124a)
    {"cVideoBroadcastReceiver_ctor", 0x404210, 32, 0xd6f24996, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::Construct)},
    {"cVideoBroadcastReceiver_dtor", 0x404280, 32, 0x2c8eb207, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::Destruct)},
    {"cVideoBroadcastReceiver_vf3", 0x4042f0, 32, 0xfcb900a3, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::DeletingDestructor)},
    {"cVideoBroadcastReceiver_CreateRenderer", 0x404310, 32, 0x99cc3ed9, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::CreateRenderer)},
    {"cVideoBroadcastReceiver_ReleaseObjects", 0x4043d0, 32, 0xe2a7b6ed, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::ReleaseObjects)},
    {"cVideoBroadcastReceiver_Start", 0x404400, 32, 0x439b1e72, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::Start)},
    {"cVideoBroadcastReceiver_Stop", 0x404880, 32, 0x7ee94b23, reinterpret_cast<void *>(&cVideoBroadcastReceiverAdapters::Stop)},
    // nTSSG::cVideoBroadcastSoundEmitterProxy::SetTarget (lane 261124e)
    {"cVideoBroadcastSoundEmitterProxy_SetTarget", 0x404e30, 32, 0x66727ff2, reinterpret_cast<void *>(&cVideoBroadcastSoundEmitterProxyAdapters::SetTarget)},
    // nTSSG::cVideoBroadcastChannel (lane 261124e)
    {"cVideoBroadcastChannel_ctor", 0x3bc860, 32, 0xc05e1ffd, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Construct)},
    {"cVideoBroadcastChannel_dtor", 0x3bc9c0, 32, 0x4bb64cd0, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Destruct)},
    {"cVideoBroadcastChannel_vf3", 0x3bcb10, 32, 0x27552ea6, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::DeletingDestructor)},
    {"cVideoBroadcastChannel_AddReceiver", 0x3bcb40, 32, 0x1e6e5692, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::AddReceiver)},
    {"cVideoBroadcastChannel_PickNextKey", 0x3bcd60, 32, 0x9eb79804, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::PickNextKey)},
    {"cVideoBroadcastChannel_CreateTexture", 0x3bcfa0, 32, 0x133f9cdc, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::CreateTexture)},
    {"cVideoBroadcastChannel_ReleaseTexture", 0x3bd1a0, 32, 0xb9a41d3b, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::ReleaseTexture)},
    {"cVideoBroadcastChannel_SoundOfFirstReceiver", 0x3bd200, 32, 0x5cca02f2, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::SoundOfFirstReceiver)},
    {"cVideoBroadcastChannel_OpenStream", 0x3bd2b0, 32, 0xd88eba12, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::OpenStream)},
    {"cVideoBroadcastChannel_HasReceiver", 0x3bd5d0, 32, 0x6e9ec10b, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::HasReceiver)},
    {"cVideoBroadcastChannel_Prepare", 0x3bd610, 32, 0xd12059b3, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Prepare)},
    {"cVideoBroadcastChannel_BuildLists", 0x3bd720, 32, 0xed117ba5, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::BuildLists)},
    {"cVideoBroadcastChannel_IsPlaying", 0x3bd8d0, 17, 0x07834719, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::IsPlaying)},
    {"cVideoBroadcastChannel_RemoveKey", 0x3bd920, 32, 0x4d1558ea, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::RemoveKey)},
    {"cVideoBroadcastChannel_RemoveReceiver", 0x3bd9d0, 32, 0x30333209, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::RemoveReceiver)},
    {"cVideoBroadcastChannel_Start", 0x3bdad0, 32, 0xf66463d0, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Start)},
    {"cVideoBroadcastChannel_SetSequential", 0x3bdbf0, 10, 0x310014a8, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::SetSequential)},
    {"cVideoBroadcastChannel_SetName", 0x3bdc00, 9, 0x8ccde05d, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::SetName)},
    {"cVideoBroadcastChannel_ApplyEmitter", 0x3bdc10, 32, 0x6bdf8621, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::ApplyEmitter)},
    {"cVideoBroadcastChannel_Close", 0x3bdc90, 32, 0xe6ae0940, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Close)},
    {"cVideoBroadcastChannel_Open", 0x3bdcc0, 32, 0xd8691d7c, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Open)},
    {"cVideoBroadcastChannel_Stop", 0x3bdf70, 32, 0x7583c80a, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Stop)},
    {"cVideoBroadcastChannel_StopReceivers", 0x3be060, 32, 0x95fcd760, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::StopReceivers)},
    {"cVideoBroadcastChannel_Advance", 0x3be0f0, 16, 0x3d9fe732, reinterpret_cast<void *>(&cVideoBroadcastChannelAdapters::Advance)},
    // nTSSG::cVideoBroadcastManager, the settings half (lane 261124g)
    {"cVideoBroadcastManager_AddBroadcastFolder", 0x2aa120, 32, 0xf88d5516, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::AddBroadcastFolder)},
    {"cVideoBroadcastManager_LoadBroadcastChannels", 0x2aa5f0, 32, 0xda39769f, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::LoadBroadcastChannels)},
    {"cVideoBroadcastManager_ReadBroadcastSettings", 0x2acc80, 32, 0x31a10c16, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::ReadBroadcastSettings)},
    {"cVideoBroadcastManager_Initialize", 0x2ac040, 32, 0x46ad3d52, reinterpret_cast<void *>(&cVideoBroadcastManagerAdapters::Initialize)},
    // nTSSG::cTextureUpdateStrategyVideo (lane 261213t)
    {"cTextureUpdateStrategyVideo_ctor", 0x404f50, 32, 0xd6aefa57, reinterpret_cast<void *>(&nTSSG::cTextureUpdateStrategyVideoAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
