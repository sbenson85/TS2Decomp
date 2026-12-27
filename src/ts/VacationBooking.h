#pragma once
#include <cstdint>

// 0x54af60 (__cdecl): the days the stay on the current lot was booked for: a property of the token the lot's inventory keeps
// for the booking. 0 without one, and without a neighbourhood.
uint16_t __cdecl BookedVacationDays();
