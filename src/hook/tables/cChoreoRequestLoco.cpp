#include "hook/hooks.h"
#include "sg/cChoreoRequestLoco.h"

namespace {

using nGZSceneDBAnim::cChoreoRequestLoco;
using nGZSceneDBAnim::cChoreoRequestLocoAdapters;
#define CRL_ADAPTER(name) reinterpret_cast<void *>(&cChoreoRequestLocoAdapters::name)

// nGZSceneDBAnim::cChoreoRequestLoco (lane 261125a). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoRequestLoco.cpp). The bodies the tools have no function start for (their vtordisp thunks fall into them)
// have hand-computed CRCs over the body's bytes, up to 32 (tools/hookcrc.py checks them).
const HookSpec kHooks[] = {
    {"cChoreoRequestLoco_Construct", 0xa1ff20, 32, 0x2985424b, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoRequestLoco_Constructor)},
    {"cChoreoRequestLoco_Destruct", 0xa20140, 32, 0x5b3c28e4, CRL_ADAPTER(Destruct)},
    {"cChoreoRequestLoco_DeletingDestructor", 0xa202b0, 32, 0x4fd9fc94, CRL_ADAPTER(DeletingDestructor)},
    {"cChoreoRequestLoco_Create", 0xa21150, 32, 0xbe64166e, reinterpret_cast<void *>(&cChoreoRequestLoco::Create)},
    {"cChoreoRequestLocoUnknown_QueryInterface", 0xa216d0, 32, 0x9133fe8a, CRL_ADAPTER(QueryInterface)},
    {"cChoreoRequestLocoFace_Read", 0xa214e0, 32, 0x8dc2a284, CRL_ADAPTER(Read)},
    {"cChoreoRequestLocoFace_Write", 0xa22010, 32, 0x7433f5ba, CRL_ADAPTER(Write)},
    {"cChoreoRequestLocoFace_Update", 0xa20330, 32, 0x8eece6be, CRL_ADAPTER(Update)},
    {"cChoreoRequestLocoFace_Cancel", 0xa21520, 32, 0x930cf53e, CRL_ADAPTER(Cancel)},
    {"cChoreoRequestLocoFace_SetMirrored", 0xa221e0, 19, 0xcbe9e1eb, CRL_ADAPTER(SetMirrored)},
    {"cChoreoRequestLocoFace_EndTickEstimate", 0xa20fa0, 32, 0x44edd0e9, CRL_ADAPTER(EndTickEstimate)},
    {"cChoreoRequestLocoFace_TicksToTime", 0xa21750, 32, 0x75b9e859, CRL_ADAPTER(TicksToTime)},
    {"cChoreoRequestLocoFace_DurationTicks", 0xa21b60, 32, 0x879e76b4, CRL_ADAPTER(DurationTicks)},
    {"cChoreoRequestLocoFace_IsDone", 0xa21220, 32, 0x2c120d3e, CRL_ADAPTER(IsDone)},
    {"cChoreoRequestLocoLoco_SetStartHeading", 0xa22260, 17, 0xb2699c88, CRL_ADAPTER(SetStartHeading)},
    {"cChoreoRequestLocoLoco_SetDurationMs", 0xa222e0, 32, 0x4604ecb3, CRL_ADAPTER(SetDurationMs)},
    {"cChoreoRequestLocoLoco_SetSpeed", 0xa22320, 32, 0x266734cc, CRL_ADAPTER(SetSpeed)},
    {"cChoreoRequestLocoLoco_SetSpeedBlend", 0xa22290, 32, 0x895418cb, CRL_ADAPTER(SetSpeedBlend)},
    {"cChoreoRequestLocoLoco_SetStartKey", 0xa220a0, 17, 0x29e577bd, CRL_ADAPTER(SetStartKey)},
    {"cChoreoRequestLocoLoco_SetTurnTicks", 0xa22080, 13, 0xc81e4c11, CRL_ADAPTER(SetTurnTicks)},
    {"cChoreoRequestLocoLoco_SetSlotWeight", 0xa221b0, 19, 0xe8e75430, CRL_ADAPTER(SetSlotWeight)}, // eax-ignored: eax is the index argument loaded for the store; slot 14 is void and no caller reads eax
    {"cChoreoRequestLocoLoco_SetObjectCC", 0xa22140, 32, 0x0f897826, CRL_ADAPTER(SetObjectCC)},
    {"cChoreoRequestLocoLoco_SetDisplayNode", 0xa220c0, 32, 0xd950e003, CRL_ADAPTER(SetDisplayNode)},
    {"cChoreoRequestLocoLoco_EndWalk", 0xa223b0, 32, 0x4a3224b1, CRL_ADAPTER(EndWalk)},
    {"cChoreoRequestLocoLoco_StartHeading", 0xa22380, 7, 0x4a9c6bfa, CRL_ADAPTER(StartHeading)},
    {"cChoreoRequestLocoLoco_DurationMs", 0xa22640, 13, 0xb96310fa, CRL_ADAPTER(DurationMs)},
    {"cChoreoRequestLocoLoco_StartKey", 0xa20f80, 7, 0xdbcd98bd, CRL_ADAPTER(StartKey)},
    {"cChoreoRequestLocoLoco_SlotWeight", 0xa21140, 11, 0x41294830, CRL_ADAPTER(SlotWeight)},
    {"cChoreoRequestLocoLoco_PathTurn", 0xa20e40, 32, 0x3b4b69e4, CRL_ADAPTER(PathTurn)},
};
REGISTER_HOOKS(kHooks);

} // namespace
