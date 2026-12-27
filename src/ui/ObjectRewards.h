#pragma once

class cITSObject;
class cITSObjectSelector;

// Objects bought with aspiration points (RVAs 1.18.0.187): the catalogue lists them among the rewards, and they have no
// price in money.
bool IsAspirationReward(cITSObject *item);           // 0x777e55: by its master definition; false for null
bool IsAspirationReward(cITSObjectSelector *selector); // 0x777e7b: false for null or without a definition
