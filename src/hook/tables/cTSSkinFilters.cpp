#include "cas/cTSSkinFilters.h"
#include "hook/hooks.h"

// The Create-a-Sim skin filters (src/cas/cTSSkinFilters.h). Every body of 5 bytes or more is hooked, constructors, slots and
// setters alike, but cTSOutfitMatchSkinFilter's slot 3 (0xb64eb0, a body it shares with an image class): image classes derive from these filters and inherit their slots, and image code builds and sets them up.
namespace {

using namespace nTSCASCore;
using A = cTSSkinFilterAdapters;

const HookSpec kHooks[] = {
    {"nTSCASCore_SkinFilters_ConstructCommon", 0xb64d00, 32, 0xf1e3b3be, reinterpret_cast<void *>(&A::ConstructCommon)},
    {"nTSCASCore_SkinFilters_DestructCommon", 0x5f965e, 26, 0xc7b948b0, reinterpret_cast<void *>(&A::DestructCommon)},
    {"nTSCASCore_cTSCommonSkinFilterBase_vf3", 0xb64e90, 32, 0x0d5f5b93, reinterpret_cast<void *>(&A::DeleteCommon)},
    {"nTSCASCore_cTSCommonSkinFilterBase_vf6", 0xb65570, 32, 0xaf36f0f3, reinterpret_cast<void *>(&A::CommonMatchOutfit)},
    {"nTSCASCore_cTSCommonSkinFilterBase_vf7", 0xb652c0, 32, 0xecd25f13, reinterpret_cast<void *>(&A::CommonReset)},
    {"nTSCASCore_SkinFilters_ConstructSkinBase", 0x5f94cd, 32, 0x2927c2ea, reinterpret_cast<void *>(&A::ConstructSkinBase)},
    {"nTSCASCore_cTSSkinBaseFilter_vf3", 0x5f97eb, 31, 0xa51ed014, reinterpret_cast<void *>(&A::DeleteSkinBase)},
    {"nTSCASCore_cTSSkinBaseFilter_QueryInterface", 0xb65460, 32, 0x380e6922, reinterpret_cast<void *>(&A::SkinBaseQueryInterface)},
    {"nTSCASCore_cTSSkinBaseFilter_vf84_3", 0xb650a0, 32, 0x9db2b651, reinterpret_cast<void *>(&A::SkinBaseAccept)},
    {"nTSCASCore_SkinFilters_ConstructOverlay", 0x5f9494, 32, 0xfc08ade5, reinterpret_cast<void *>(&A::ConstructOverlay)},
    {"nTSCASCore_cTSOverlayFilter_vf3", 0x5f97cc, 31, 0x9ce7e6e7, reinterpret_cast<void *>(&A::DeleteOverlay)},
    {"nTSCASCore_cTSOverlayFilter_vf7", 0xb65320, 32, 0x340bd026, reinterpret_cast<void *>(&A::OverlayReset)},
    {"nTSCASCore_cTSOverlayFilter_vf84_3", 0xb64f50, 32, 0xc317f5cb, reinterpret_cast<void *>(&A::OverlayAccept)},
    {"nTSCASCore_SkinFilters_ConstructSkin", 0xb64e00, 32, 0x40d45412, reinterpret_cast<void *>(&A::ConstructSkin)},
    {"nTSCASCore_cTSSkinFilter_vf3", 0xb64ee0, 32, 0x97e77420, reinterpret_cast<void *>(&A::DeleteSkin)},
    {"nTSCASCore_cTSSkinFilter_QueryInterface", 0xb654a0, 32, 0x35e4829c, reinterpret_cast<void *>(&A::SkinQueryInterface)},
    {"nTSCASCore_cTSSkinFilter_vf6", 0xb655b0, 32, 0x82ad2b35, reinterpret_cast<void *>(&A::SkinMatchOutfit)},
    {"nTSCASCore_cTSSkinFilter_vf7", 0xb65350, 32, 0x42cac457, reinterpret_cast<void *>(&A::SkinReset)},
    {"nTSCASCore_cTSSkinFilter_vf84_3", 0xb65160, 32, 0xa38e649f, reinterpret_cast<void *>(&A::SkinAccept)},
    {"nTSCASCore_SkinFilters_ConstructOutfitMatch", 0xb64d90, 32, 0x6cbcbbfa, reinterpret_cast<void *>(&A::ConstructOutfitMatch)},
    {"nTSCASCore_cTSOutfitMatchSkinFilter_vf84_3", 0xb64f00, 32, 0xefd2f0fe, reinterpret_cast<void *>(&A::OutfitMatchAccept)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetSpecies", 0xb65750, 19, 0x25066b67, MemberAddress(&cTSCommonSkinFilterBase::SetSpecies)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetAges", 0xb654f0, 19, 0x9d58dc4b, MemberAddress(&cTSCommonSkinFilterBase::SetAges)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetGenders", 0xb655f0, 19, 0xe4d5fb02, MemberAddress(&cTSCommonSkinFilterBase::SetGenders)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetFamily", 0xb65550, 23, 0xd3a26e69, MemberAddress(&cTSCommonSkinFilterBase::SetFamily)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetParts", 0xb656d0, 26, 0x33bc9723, MemberAddress(&cTSCommonSkinFilterBase::SetParts)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetRequiredFlags", 0xb65670, 26, 0x2cac065b, MemberAddress(&cTSCommonSkinFilterBase::SetRequiredFlags)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetExcludedFlags", 0xb65530, 26, 0xaf1e5c7c, MemberAddress(&cTSCommonSkinFilterBase::SetExcludedFlags)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetName", 0xb65690, 32, 0xb90a36b1, MemberAddress(&cTSCommonSkinFilterBase::SetName)},
    {"nTSCASCore_cTSCommonSkinFilterBase_MatchesParts", 0xb65810, 32, 0xa5616e6f, MemberAddress(&cTSCommonSkinFilterBase::MatchesParts)},
    {"nTSCASCore_cTSCommonSkinFilterBase_HasRequiredFlags", 0xb657c0, 28, 0x50d8a8ec, MemberAddress(&cTSCommonSkinFilterBase::HasRequiredFlags)},
    {"nTSCASCore_cTSCommonSkinFilterBase_HasNoExcludedFlags", 0xb65770, 25, 0x7a82bfd3, MemberAddress(&cTSCommonSkinFilterBase::HasNoExcludedFlags)},
    {"nTSCASCore_cTSCommonSkinFilterBase_MatchesFamily", 0xb65790, 32, 0x2677c706, MemberAddress(&cTSCommonSkinFilterBase::MatchesFamily)},
    {"nTSCASCore_cTSCommonSkinFilterBase_MatchesName", 0xb657e0, 32, 0xeaf55942, MemberAddress(&cTSCommonSkinFilterBase::MatchesName)},
    {"nTSCASCore_cTSCommonSkinFilterBase_SetCriteria", 0xb65430, 32, 0x95892a3b, MemberAddress(&cTSCommonSkinFilterBase::SetCriteria)},
    {"nTSCASCore_cTSCommonSkinFilterBase_MasksOverlap", 0xb65410, 30, 0x27f4758d, MemberAddress(&cTSCommonSkinFilterBase::MasksOverlap)},
    {"nTSCASCore_cTSCommonSkinFilterBase_KeysMatch", 0xb65380, 32, 0x319c30d5, MemberAddress(&cTSCommonSkinFilterBase::KeysMatch)},
    {"nTSCASCore_cTSSkinFilter_SetCategory", 0xb65510, 29, 0xda986aff, MemberAddress<&cTSSkinFilter::SetCategory>()},
    {"nTSCASCore_cTSSkinFilter_SetSkinTone", 0xb65700, 32, 0x0135040e, MemberAddress<&cTSSkinFilter::SetSkinTone>()},
    {"nTSCASCore_cTSSkinFilter_SetHairTone", 0xb65620, 32, 0xdee7e4fd, MemberAddress<&cTSSkinFilter::SetHairTone>()},
    {"nTSCASCore_cTSOverlayFilter_SetHairTone", 0xb65610, 14, 0xc56554e4, MemberAddress<&cTSOverlayFilter::SetHairTone>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
