#include "world/CurvePoints.h"

void GetCurvePoints(const startupobj::ZeroedVector20 &curve, std::vector<startupobj::CurvePoint> &points)
{
    points.resize(curve.count);
    for (int32_t i = 0; i < curve.count; ++i) points[i] = {curve.items[i].key, curve.items[i].value};
}

void __fastcall CurvePointsAdapters::GetCurvePoints(const startupobj::ZeroedVector20 *curve, void *,
                                                    std::vector<startupobj::CurvePoint> *points)
{
    ::GetCurvePoints(*curve, *points);
}
