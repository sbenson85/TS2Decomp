#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIObjectProduct;
class cITSObject;
class cITSObjectSelector;
class cITSProduct;

// The catalogue's products as the rewards panel sorts them: which are rewards, and which the selected Sim can take
// (RVAs 1.18.0.187). ui/ObjectRewards.h has the aspiration rewards by their object.

// 0x777e9e / 0x777f79: whether the product sells an object that is such a reward; false for null and for any other kind of
// product.
bool __cdecl IsAspirationReward(cITSProduct *product);
bool __cdecl IsCareerReward(cITSProduct *product);
// 0x777f56: by the object's definition; false for null or without a definition.
bool __cdecl IsCareerReward(cITSObjectSelector *selector);
// 0x777f30: by the object's master definition; false for null.
bool __cdecl IsCareerReward(cITSObject *item);

// 0x77800b / 0x778103: whether the selected Sim's career has unlocked the reward: the Sim carries its token.
bool __cdecl IsCareerRewardUnlocked(cITSObjectSelector *selector);
bool __cdecl IsCareerRewardUnlocked(cITSProduct *product);

// 0x778195 / 0x778227: the selected Sim pays for the aspiration reward with aspiration points, or has them back. False
// without the object, a selected Sim or the want simulator.
bool __cdecl SpendAspirationPoints(cITSObject *reward);
bool __cdecl RefundAspirationPoints(cITSObject *reward);

// 0x7782e6: the selected Sim's token of a career reward is used up, or given back. The change is announced. False for null,
// without a selected Sim and when the inventory refuses. 0x7782bb: by the object's master definition.
bool __cdecl MoveCareerRewardToken(cITSObjectSelector *selector, bool giveBack);
bool __cdecl MoveCareerRewardToken(cITSObject *reward, bool giveBack);

// The product as one that sells an object; null for null and for any other kind.
cRZAutoRefCount<cIObjectProduct> ObjectProductOf(cITSProduct *product);
