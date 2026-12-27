#include "hook/hooks.h"
#include "ui/cTSWinProcPOVFamilyTree.h"

#pragma comment(linker, "/include:??0cTSWinProcPOVFamilyTree@@QAE@XZ")

// The family tree as one Sim sees it.
namespace {

using Adapters = cTSWinProcPOVFamilyTreeAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcPOVFamilyTree_ctor", 0x5d3566, 32, 0x43ba1eb1,
     const_cast<uint8_t *>(&cTSWinProcPOVFamilyTree_Constructor)},
    {"cTSWinProcPOVFamilyTree_dtor", 0x5d36cc, 32, 0x4b488370,
     const_cast<uint8_t *>(&cTSWinProcPOVFamilyTree_Destructor)},
    {"cTSWinProcPOVFamilyTree_DestructPerson", 0x5d366a, 32, 0x4d42e22f,
     reinterpret_cast<void *>(&Adapters::DestructPerson)},
    {"cTSWinProcPOVFamilyTree_AssignPerson", 0x5d3770, 32, 0x7adf5320,
     reinterpret_cast<void *>(&Adapters::AssignPerson)},
    {"cTSWinProcPOVFamilyTree_Create", 0x5d4ab3, 32, 0x29a3863d,
     reinterpret_cast<void *>(&cTSWinProcPOVFamilyTree::Create)},
    {"cTSWinProcPOVFamilyTree_QueryInterface", 0x5d583f, 32, 0xebe52249,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSWinProcPOVFamilyTree_DeletingDestructor", 0x5d37be, 32, 0x903d5352,
     reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cTSWinProcPOVFamilyTree_DoWinProcMessage", 0x5d4949, 32, 0xaa7e7db9,
     reinterpret_cast<void *>(&Adapters::DoWinProcMessage)},
    {"cTSWinProcPOVFamilyTree_OnGenMessage5", 0x5d69bf, 32, 0x63532733,
     reinterpret_cast<void *>(&Adapters::OnGenMessage5)},
    {"cTSWinProcPOVFamilyTree_OnGenMessage6", 0x5d6ce7, 32, 0xe7b0a2a2,
     reinterpret_cast<void *>(&Adapters::OnGenMessage6)},
    {"cTSWinProcPOVFamilyTree_OnButtonClick", 0x5d6ba9, 32, 0x86ccac17,
     reinterpret_cast<void *>(&Adapters::OnButtonClick)},
    {"cTSWinProcPOVFamilyTree_ShowPerson", 0x5d5d65, 32, 0x2213d5ff, reinterpret_cast<void *>(&Adapters::ShowPerson)},
    {"cTSWinProcPOVFamilyTree_SetView", 0x5d502b, 32, 0x85b43269, reinterpret_cast<void *>(&Adapters::SetView)},
    {"cTSWinProcPOVFamilyTree_RegisterButton", 0x5d5d44, 32, 0x7504fd05,
     reinterpret_cast<void *>(&Adapters::RegisterButton)},
    {"cTSWinProcPOVFamilyTree_CollectPeople", 0x5d37e0, 32, 0xc9f11284,
     reinterpret_cast<void *>(&Adapters::CollectPeople)},
    {"cTSWinProcPOVFamilyTree_AddPerson", 0x5d390b, 32, 0x7e783c75, reinterpret_cast<void *>(&Adapters::AddPerson)},
    {"cTSWinProcPOVFamilyTree_AddSpouse", 0x5d3a14, 32, 0x798ae297, reinterpret_cast<void *>(&Adapters::AddSpouse)},
    {"cTSWinProcPOVFamilyTree_AddSiblings", 0x5d3854, 32, 0x12725a29, reinterpret_cast<void *>(&Adapters::AddSiblings)},
    {"cTSWinProcPOVFamilyTree_FindPerson", 0x5d4f80, 32, 0x031a9b56, reinterpret_cast<void *>(&Adapters::FindPerson)},
    {"cTSWinProcPOVFamilyTree_AreSpouses", 0x5d3a94, 32, 0x0c5a7d2e, reinterpret_cast<void *>(&Adapters::AreSpouses)},
    {"cTSWinProcPOVFamilyTree_GetParents", 0x5d4ee4, 32, 0x18ca7b3f, reinterpret_cast<void *>(&Adapters::GetParents)},
    {"cTSWinProcPOVFamilyTree_CollectChildren", 0x5d4cac, 32, 0x97cf5d0f,
     reinterpret_cast<void *>(&Adapters::CollectChildren)},
    {"cTSWinProcPOVFamilyTree_Build", 0x5d5e8a, 32, 0x0464fc50, reinterpret_cast<void *>(&Adapters::Build)},
    {"cTSWinProcPOVFamilyTree_CreatePersonWindow", 0x5d46f8, 32, 0x5a206985,
     reinterpret_cast<void *>(&Adapters::CreatePersonWindow)},
    {"cTSWinProcPOVFamilyTree_FillPersonWindow", 0x5d632f, 32, 0x2da5bc71,
     reinterpret_cast<void *>(&Adapters::FillPersonWindow)},
    {"cTSWinProcPOVFamilyTree_MakeGray", 0x5d44cb, 32, 0x4e9e2687,
     reinterpret_cast<void *>(&cTSWinProcPOVFamilyTree::MakeGray)},
    {"cTSWinProcPOVFamilyTree_GrowToHoldChild", 0x5d4fe0, 32, 0x3c7e1c53,
     reinterpret_cast<void *>(&cTSWinProcPOVFamilyTree::GrowToHoldChild)},
    {"cTSWinProcPOVFamilyTree_MoveIntoParent", 0x5d57ed, 32, 0xd9e8cdc1,
     reinterpret_cast<void *>(&cTSWinProcPOVFamilyTree::MoveIntoParent)},
    {"cTSWinProcPOVFamilyTree_Layout", 0x5d5059, 32, 0x050f75cd, reinterpret_cast<void *>(&Adapters::Layout)},
    {"cTSWinProcPOVFamilyTree_PlaceCouple", 0x5d4af9, 32, 0x46aa43ed, reinterpret_cast<void *>(&Adapters::PlaceCouple)},
    {"cTSWinProcPOVFamilyTree_PlaceAncestors", 0x5d5b4a, 32, 0xf707e7f2,
     reinterpret_cast<void *>(&Adapters::PlaceAncestors)},
    {"cTSWinProcPOVFamilyTree_PlaceDescendants", 0x5d5884, 32, 0x8e495601,
     reinterpret_cast<void *>(&Adapters::PlaceDescendants)},
    {"cTSWinProcPOVFamilyTree_ConnectPeople", 0x5d3e20, 32, 0xf834ea47,
     reinterpret_cast<void *>(&Adapters::ConnectPeople)},
    {"cTSWinProcPOVFamilyTree_ConnectHorizontally", 0x5d3b74, 32, 0x591c69a2,
     reinterpret_cast<void *>(&Adapters::ConnectHorizontally)},
    {"cTSWinProcPOVFamilyTree_ConnectVertically", 0x5d3cd0, 32, 0xc56f3262,
     reinterpret_cast<void *>(&Adapters::ConnectVertically)},
    {"cTSWinProcPOVFamilyTree_CreateCornerImage", 0x5d45f3, 32, 0x7297745b,
     reinterpret_cast<void *>(&Adapters::CreateCornerImage)},
    {"cTSWinProcPOVFamilyTree_CreateLineImage", 0x5d4802, 32, 0x2db73064,
     reinterpret_cast<void *>(&Adapters::CreateLineImage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
