#include "ts/cTSMotiveCurve.h"

cTSMotiveCurve::cTSMotiveCurve() : cTSPiecewiseFunction(), mMotiveIndex(-1) {}

cTSMotiveCurve::~cTSMotiveCurve() = default;

bool cTSMotiveCurve::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return cTSPiecewiseFunction::QueryInterface(riid, out);
    *out = static_cast<cITSMotiveCurve *>(this);
    AddRef();
    return true;
}

uint32_t cTSMotiveCurve::AddRef()
{
    return cTSPiecewiseFunction::AddRef();
}

uint32_t cTSMotiveCurve::Release()
{
    return cTSPiecewiseFunction::ReleaseNoDelete();
}

float cTSMotiveCurve::Evaluate(float x)
{
    return cTSPiecewiseFunction::Evaluate(x);
}

cITSPiecewiseFunction *cTSMotiveCurve::GetFunction()
{
    return static_cast<cITSPiecewiseFunction *>(this);
}

void cTSMotiveCurve::SetMotiveIndex(int32_t index)
{
    mMotiveIndex = index;
}

int32_t cTSMotiveCurve::GetMotiveIndex()
{
    return mMotiveIndex;
}

bool __fastcall cTSMotiveCurveAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSMotiveCurve::QueryInterface(riid, out);
}

float __fastcall cTSMotiveCurveAdapters::Evaluate(Self *self, void *, float x)
{
    return self->cTSMotiveCurve::Evaluate(x);
}

cTSMotiveCurve *__fastcall cTSMotiveCurveAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSMotiveCurve::~cTSMotiveCurve();
    if (flags & 1u) ::operator delete(self, sizeof(cTSMotiveCurve));
    return self;
}
