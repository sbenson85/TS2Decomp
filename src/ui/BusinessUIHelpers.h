#pragma once
#include "game/owned.h"

#include <cstdint>

class cIGZString;
class cITSBusinessInfo;
class cITSNeighbor;
namespace ifaces {
class cIGZWin;
class cITSPerson;
} // namespace ifaces

// What the windows of a Sim's own business ask of businesses, employees and customers (Open for Business). RVAs are
// 1.18.0.187.
namespace business_ui {

// What a price level (1 to 7, the cheapest first) does to a price; read once from the behaviour constants 0x158.
constexpr uint32_t kPriceLevels = 7;
TS2_OWNED_STATIC(bool, 10db010);         // whether they have been asked for
TS2_OWNED_STATIC(double, 10dafd8)[kPriceLevels];

// 0x54cb80 (__cdecl): what the business is worth beyond its lot: so much for its rank and for what its employees ought to
// be paid (tuning floats 4 and 5); 0 without a business. ComputeBusinessLotValue is the same for a lot's number.
int32_t __cdecl ComputeBusinessValue(cITSBusinessInfo *business);

// 0x54ced0 (__cdecl): the title of the neighbour's job into *title: what the person on the lot goes by, or else the
// name of the job's level in the career's own texts. False, *title left alone, without a job.
bool __cdecl GetJobTitle(cITSNeighbor *neighbor, cIGZString *title);

// 0x54d1c0 (__cdecl): the factor of a price level; 0 for any other number.
double __cdecl PriceLevelFactor(uint32_t level);
// 0x54d090 (__cdecl): the profit, in percent, on what the stock of the lot's business costs, when it is sold at a price level.
int32_t __cdecl MarkupOfPriceLevel(uint32_t lotNumber, uint32_t level);

// What an employee ought to be paid, by the tree "CT - Business - Get Fair Wage"; 0 when it does not run.
int32_t __cdecl FairWageOfPerson(ifaces::cITSPerson *person); // 0x54d400
// 0x54d310: the same; for a neighbour who is not on the lot the global simulation object runs it.
int32_t __cdecl FairWageOfNeighbor(cITSNeighbor *neighbor);
// 0x54d470 (__cdecl): what the neighbour's job pays; 0 without a neighbour.
int32_t __cdecl WageOfNeighbor(cITSNeighbor *neighbor);
// 0x54d630 (__cdecl): whether the neighbour has a job: a career that this game has, or one with a business.
bool __cdecl HasJob(cITSNeighbor *neighbor);

// 0x6f1323 (__stdcall): the order the employees and the customers are shown in: those who are on the lot first. For
// std::stable_sort.
bool __stdcall IsShownBefore(int16_t neighborId, int16_t otherId);

// 0x54a3a0 (__cdecl): the number of the lot being played, 0 without a game state controller.
int32_t __cdecl CurrentLotNumber();

// 0x6f1db2 (__cdecl): the camera goes to the neighbour, if they are on the lot.
void __cdecl GoToNeighbor(int32_t neighborId);
// 0x6f3c42 (__cdecl): the camera follows the neighbour, if they are on the lot, or stops following them.
void __cdecl ToggleFollowNeighbor(int32_t neighborId);

// 0x743ea1 (__cdecl): a message box with a yes and a no button and the game's name for its title; the button pressed
// (cGZWinMsgBox), 0 without the main toolbar.
uint32_t __cdecl AskYesOrNo(const cIGZString *text);

} // namespace business_ui
