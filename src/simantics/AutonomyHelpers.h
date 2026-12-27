#pragma once
#include <cstdint>
#include <map>

#include "game/owned.h"

// Helpers of the person's FindBestAction machinery (opcode 0x03) that are free functions or belong to no class of
// their own. RVAs are 1.18.0.187.

namespace ifaces {
class cTSInteraction;
class cTSObject;
} // namespace ifaces

// 0x4529b0 (__cdecl, one argument) and 0x452690 (__cdecl, none): the byte at game global 0x10da96c that says an action string was
// made (MakeActionString, opcode 0x32) since the check of the current interaction began. The setter stores the low byte of its
// argument; the getter returns the byte.
void __cdecl SetActionStringShown(uint32_t shown);
uint8_t __cdecl WasActionStringShown();

// 0x516e00 (__stdcall, two stack arguments): whether the check tree of `interaction` has any of the flag bits in `mask` (low
// byte). Trees whose header flag bit 0 is clear are prepared for their owner first (tree slot 34), and the flags read afterwards
// are remembered per (tree id, tree identity) in a map (game global 0x10dac2c); trees with bit 0 set use their flags as they
// are. False when the owner has no such tree.
bool __stdcall InteractionTreeHasFlags(ifaces::cTSInteraction *interaction, uint32_t mask);

// That map: key as InteractionTreeHasFlags builds it, value the tree's flags after preparation (owned static, game/owned.h).
using TreeFlagCache = std::map<uint64_t, uint8_t>;
TS2_OWNED_STATIC(TreeFlagCache, 10dac2c);

// 0x512860 (__cdecl, one argument, float result in st0): a score factor for interactions on `stackObject`. 1.0 when game option
// bit 0x80 is set (0xb39490); otherwise, when the object's GUID is known to the cached service (global 0x10cc45c) and the
// current selection (0x10cc288 slot 33) exists, the entry of a 4 x 4 table of floats (game global 0x10dac68) chosen by the
// selection's two levels. The table starts as all ones and, on the first call, takes its inner 3 x 3 from BCON 0x141 entries
// 0x41..0x49 divided by 100. The levels index the table unchecked.
float GetStackObjectScoreFactor(ifaces::cTSObject *stackObject);

// Autonomy tuning globals (game data, set from the ini; owned statics, standalone/owned_statics.cpp).
TS2_OWNED_STATIC(float, 1014404);   // default distance handed to GetDistanceScale (10.0f)
TS2_OWNED_STATIC(float, 101450c);   // plain minimum score threshold (0.2f)
TS2_OWNED_STATIC(float, 1014510);   // minimum score threshold when picking best only (0.05f)
TS2_OWNED_STATIC(float, 1014514);   // minimum score required to start a chosen action (0.1f)
TS2_OWNED_STATIC(int32_t, 1014518); // number of top choices for random pick (10)
TS2_OWNED_STATIC(int32_t, 1014520); // check-tree run limit per wait (200)
TS2_OWNED_STATIC(int32_t, 1014524); // recent-action memory limit (7)
TS2_OWNED_STATIC(int32_t, 1014528); // recent-action expiry duration in ticks (3600)
TS2_OWNED_STATIC(float, 1014530);   // numerator of capped proximity for gathered interactions (2.0f)
TS2_OWNED_STATIC(int32_t, 10dac40); // whether gathered interactions use capped proximity (0)
TS2_OWNED_STATIC(int32_t, 10dac44); // whether to ignore recent-action discount (0)

namespace autonomy_tuning {
inline float DefaultDistance() { return ts2_rva_1014404; }
inline float PlainThreshold() { return ts2_rva_101450c; }
inline float LowThreshold() { return ts2_rva_1014510; }
inline float MinimumScore() { return ts2_rva_1014514; }
inline int32_t ChoiceWidth() { return ts2_rva_1014518; }
inline int32_t CheckLimit() { return ts2_rva_1014520; }
inline int32_t RecentActionLimit() { return ts2_rva_1014524; }
inline int32_t RecentActionTicks() { return ts2_rva_1014528; }
inline float ProximityCap() { return ts2_rva_1014530; }
inline int32_t CappedProximity() { return ts2_rva_10dac40; }
inline int32_t NoRecentDiscount() { return ts2_rva_10dac44; }
} // namespace autonomy_tuning
