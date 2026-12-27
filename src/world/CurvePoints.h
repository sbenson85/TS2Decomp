#pragma once
#include "misc/StartupObjects.h"

#include <vector>

// 0xc0a727 (thiscall on the curve, ret 4): the (x, y) points the curve was loaded from, as many as its count says.
void GetCurvePoints(const startupobj::ZeroedVector20 &curve, std::vector<startupobj::CurvePoint> &points);

// RVA hook entry point (src/hook/tables/CurvePoints.cpp).
struct CurvePointsAdapters {
    static void __fastcall GetCurvePoints(const startupobj::ZeroedVector20 *curve, void *,
                                          std::vector<startupobj::CurvePoint> *points);
};
