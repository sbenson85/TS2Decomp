#include "hook/hooks.h"
#include "sg/cChoreoRequestLookAt.h"

namespace {

using nGZSceneDBAnim::cChoreoRequestLookAt;
using nGZSceneDBAnim::cChoreoRequestLookAtAdapters;
#define CRLA_ADAPTER(name) reinterpret_cast<void *>(&cChoreoRequestLookAtAdapters::name)

// nGZSceneDBAnim::cChoreoRequestLookAt (lane 261125a). The constructor is the compiler's (named by /alternatename in
// src/sg/cChoreoRequestLookAt.cpp). The bodies at 0xa22e50, 0xa230c0, 0xa23260, 0xa232d0, 0xa23230 and 0xa22de0 are not
// function starts in the tools (their vtordisp thunks fall into them): their CRCs are hand-computed over the body's
// bytes, up to 32 (tools/hookcrc.py checks them).
const HookSpec kHooks[] = {
    {"cChoreoRequestLookAt_Construct", 0xa22690, 32, 0xa59a8630, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoRequestLookAt_Constructor)},
    {"cChoreoRequestLookAt_Destruct", 0xa22870, 32, 0xb7d39a25, CRLA_ADAPTER(Destruct)},
    {"cChoreoRequestLookAt_DeletingDestructor", 0xa22960, 32, 0xa1bbd1b4, CRLA_ADAPTER(DeletingDestructor)},
    {"cChoreoRequestLookAt_Create", 0xa22bd0, 32, 0xc0adeb74, reinterpret_cast<void *>(&cChoreoRequestLookAt::Create)},
    {"cChoreoRequestLookAtUnknown_QueryInterface", 0xa22e50, 32, 0xfde4a6af, CRLA_ADAPTER(QueryInterface)},
    {"cChoreoRequestLookAtFace_Read", 0xa22cf0, 32, 0xe4a308e2, CRLA_ADAPTER(Read)},
    {"cChoreoRequestLookAtFace_Write", 0xa230c0, 32, 0x7b7be4a2, CRLA_ADAPTER(Write)},
    {"cChoreoRequestLookAtFace_Update", 0xa229e0, 32, 0x6517dc41, CRLA_ADAPTER(Update)},
    {"cChoreoRequestLookAtFace_SetLoopCount", 0xa23260, 16, 0x3e726c16, CRLA_ADAPTER(SetLoopCount)},
    {"cChoreoRequestLookAtFace_SetRate", 0xa232d0, 19, 0xbecd0d21, CRLA_ADAPTER(SetRate)},
    {"cChoreoRequestLookAtFace_EndTickEstimate", 0xa22b10, 32, 0x2dd21662, CRLA_ADAPTER(EndTickEstimate)},
    {"cChoreoRequestLookAtFace_TicksToTime", 0xa22ed0, 32, 0x59b98db6, CRLA_ADAPTER(TicksToTime)},
    {"cChoreoRequestLookAtFace_DurationTicks", 0xa22f90, 32, 0x63c539dc, CRLA_ADAPTER(DurationTicks)},
    {"cChoreoRequestLookAtLookAt_SetName", 0xa23230, 26, 0xfc88eb81, CRLA_ADAPTER(SetName)},
    {"cChoreoRequestLookAtLookAt_SetFlag125", 0xa23210, 10, 0x22cb7d7f, CRLA_ADAPTER(SetShowBoxes)},
    {"cChoreoRequestLookAtLookAt_Name", 0xa22de0, 9, 0x6010ae0e, CRLA_ADAPTER(Name)},
};
REGISTER_HOOKS(kHooks);

} // namespace
