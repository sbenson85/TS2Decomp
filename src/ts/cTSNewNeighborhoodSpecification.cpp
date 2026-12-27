#include "ts/cTSNewNeighborhoodSpecification.h"

cITSNewNeighborhoodSpecification *__cdecl cTSNewNeighborhoodSpecification::Create()
{
    return new cTSNewNeighborhoodSpecification;
}

cTSNewNeighborhoodSpecification::~cTSNewNeighborhoodSpecification() noexcept = default;

bool cTSNewNeighborhoodSpecification::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSNewNeighborhoodSpecification::kIID) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSNewNeighborhoodSpecification *>(this);
    AddRef();
    return true;
}

void cTSNewNeighborhoodSpecification::CopyFromTemplate(cITSNeighborhoodInfo *info)
{
    if (!info) return;
    SetName(info->GetName());
    SetDescription(info->GetDescription());
    SetKind(info->GetKind());
    SetCategory(info->GetCategory());
    SetTemplate(info);
}

void cTSNewNeighborhoodSpecification::DescribeNeighborhood(cITSNeighborhoodInfo *info)
{
    if (!info) return;
    info->SetName(GetName()->ToChar());
    info->SetDescription(GetDescription()->ToChar());
    info->SetKind(GetKind());
    info->SetCategory(GetCategory());
}
