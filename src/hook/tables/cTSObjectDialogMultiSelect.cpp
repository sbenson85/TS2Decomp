#include "hook/hooks.h"
#include "ui/cTSObjectDialog.h"
#include "ui/cTSUIMultiObjectSelectEntryObject.h"
#include "ui/cTSWinProcMultiObjectSelectDialog.h"

#pragma comment(linker, "/include:??0cTSObjectDialog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUIMultiObjectSelectEntryObject@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcMultiObjectSelectDialog@@QAE@XZ")

// The object dialog of the dialog primitive, and the dialog that picks several objects with its entries.
namespace {

using DialogAdapters = cTSObjectDialogAdapters;
using EntryAdapters = cTSUIMultiObjectSelectEntryObjectAdapters;
using SelectDialog = cTSWinProcMultiObjectSelectDialog;
using SelectAdapters = cTSWinProcMultiObjectSelectDialogAdapters;

const HookSpec kHooks[] = {
    {"cTSObjectDialog_Constructor", 0x614ff3, 32, 0x11680337, const_cast<uint8_t *>(&cTSObjectDialog_Constructor)},
    {"cTSObjectDialog_Destructor", 0x615085, 32, 0x02d603a4, const_cast<uint8_t *>(&cTSObjectDialog_Destructor)},
    {"cTSObjectDialog_DeletingDestructor", 0x61514e, 32, 0x32e21904,
     reinterpret_cast<void *>(&DialogAdapters::DeletingDestructor)},
    {"cTSObjectDialog_Create", 0x6158d1, 32, 0x424de780, reinterpret_cast<void *>(&cTSObjectDialog::Create)},
    {"cTSObjectDialog_QueryInterface", 0x615964, 32, 0x7aa5470f,
     reinterpret_cast<void *>(&DialogAdapters::QueryInterface)},
    {"cTSObjectDialog_ButtonPressed", 0x6152f0, 32, 0xbebae4dd,
     reinterpret_cast<void *>(&DialogAdapters::ButtonPressed)},
    {"cTSObjectDialog_SetTarget", 0x6159ad, 32, 0x936ff545, reinterpret_cast<void *>(&DialogAdapters::SetTarget)},
    {"cTSObjectDialog_Bind", 0x6159ce, 32, 0x6d368643, reinterpret_cast<void *>(&DialogAdapters::Bind)},
    {"cTSObjectDialog_Show", 0x616523, 32, 0x553f5a8a, reinterpret_cast<void *>(&DialogAdapters::Show)},
    {"cTSObjectDialog_Accept", 0x615170, 32, 0x91f9438c, reinterpret_cast<void *>(&DialogAdapters::Accept)},
    {"cTSObjectDialog_MarkClosed", 0x61598c, 32, 0xda1c7790, reinterpret_cast<void *>(&DialogAdapters::MarkClosed)},
    {"cTSObjectDialog_IsAnswerIgnored", 0x61590c, 7, 0x7e2fb2ab,
     reinterpret_cast<void *>(&DialogAdapters::IsAnswerIgnored)},
    {"cTSObjectDialog_LoadPicture", 0x61542d, 32, 0x1a2ffea7, reinterpret_cast<void *>(&DialogAdapters::LoadPicture)},
    {"cTSObjectDialog_FillWindow", 0x6161a5, 32, 0x9abaa6c3, reinterpret_cast<void *>(&DialogAdapters::FillWindow)},
    {"cTSObjectDialog_LoadDefaultLabel", 0x615913, 32, 0xe0ae0f36,
     reinterpret_cast<void *>(&DialogAdapters::LoadDefaultLabel)},
    {"cTSObjectDialog_AppendDialogText", 0x615229, 32, 0xfb2bb3bb,
     reinterpret_cast<void *>(&DialogAdapters::AppendDialogText)},
    {"cTSUIMultiObjectSelectEntryObject_Constructor", 0x6f62b3, 32, 0x43bd4ff1,
     const_cast<uint8_t *>(&cTSUIMultiObjectSelectEntryObject_Constructor)},
    {"cTSUIMultiObjectSelectEntryObject_Destructor", 0x6f645a, 32, 0x15d0db55,
     const_cast<uint8_t *>(&cTSUIMultiObjectSelectEntryObject_Destructor)},
    {"cTSUIMultiObjectSelectEntryObject_DeletingDestructor", 0x6f66a0, 31, 0x444ca706,
     reinterpret_cast<void *>(&EntryAdapters::DeletingDestructor)},
    {"cTSUIMultiObjectSelectEntryObject_QueryInterface", 0x6f7350, 32, 0xc0191718,
     reinterpret_cast<void *>(&EntryAdapters::QueryInterface)},
    {"cTSUIMultiObjectSelectEntryObject_Compare", 0x6f6846, 32, 0xd31bb32b,
     reinterpret_cast<void *>(&EntryAdapters::Compare)},
    {"cTSWinProcMultiObjectSelectDialog_Constructor", 0x6f6330, 32, 0x419a0917,
     const_cast<uint8_t *>(&cTSWinProcMultiObjectSelectDialog_Constructor)},
    {"cTSWinProcMultiObjectSelectDialog_Destructor", 0x6f6481, 32, 0x48ceafbe,
     const_cast<uint8_t *>(&cTSWinProcMultiObjectSelectDialog_Destructor)},
    {"cTSWinProcMultiObjectSelectDialog_DeletingDestructor", 0x6f66bf, 32, 0xdcca9959,
     reinterpret_cast<void *>(&SelectAdapters::DeletingDestructor)},
    {"cTSWinProcMultiObjectSelectDialog_Create", 0x6f6b70, 32, 0xfb47743e,
     reinterpret_cast<void *>(&cTSWinProcMultiObjectSelectDialog::Create)},
    {"cTSWinProcMultiObjectSelectDialog_QueryInterface", 0x6f7395, 32, 0x174ce279,
     reinterpret_cast<void *>(&SelectAdapters::QueryInterface)},
    {"cTSWinProcMultiObjectSelectDialog_OnGenMessage5", 0x6f7cb8, 32, 0x33d588a2,
     reinterpret_cast<void *>(&SelectAdapters::OnGenMessage5)},
    {"cTSWinProcMultiObjectSelectDialog_OnGenMessage6", 0x6f8446, 32, 0x6a794d65,
     reinterpret_cast<void *>(&SelectAdapters::OnGenMessage6)},
    {"cTSWinProcMultiObjectSelectDialog_OnCommand", 0x6f8355, 32, 0xb68762d0,
     reinterpret_cast<void *>(&SelectAdapters::OnCommand)},
    {"cTSWinProcMultiObjectSelectDialog_OnButtonClick", 0x6f81e9, 32, 0xc59d9960,
     reinterpret_cast<void *>(&SelectAdapters::OnButtonClick)},
    {"cTSWinProcMultiObjectSelectDialog_AcceptChoice", 0x6f6f1e, 32, 0x7305489f,
     reinterpret_cast<void *>(&SelectAdapters::AcceptChoice)},
    {"cTSWinProcMultiObjectSelectDialog_CancelChoice", 0x6f6ef7, 32, 0x57d542d0,
     reinterpret_cast<void *>(&SelectAdapters::CancelChoice)},
    {"cTSWinProcMultiObjectSelectDialog_OnBeforeModal", 0x6f6ffa, 32, 0x9bb33cb3,
     reinterpret_cast<void *>(&SelectAdapters::OnBeforeModal)},
    {"cTSWinProcMultiObjectSelectDialog_LoadDialog", 0x6f6de7, 32, 0x460d433b,
     reinterpret_cast<void *>(&SelectAdapters::LoadDialog)},
    {"cTSWinProcMultiObjectSelectDialog_InitListBox", 0x6f6bb6, 32, 0x9e9cdf06,
     reinterpret_cast<void *>(&SelectAdapters::InitListBox)},
    {"cTSWinProcMultiObjectSelectDialog_GatherEntries", 0x6f6877, 32, 0x3bc5328a,
     reinterpret_cast<void *>(&SelectAdapters::GatherEntries)},
    {"cTSWinProcMultiObjectSelectDialog_SortByName", 0x6f7c8d, 32, 0x63755774,
     reinterpret_cast<void *>(&SelectAdapters::SortByName)},
    {"cTSWinProcMultiObjectSelectDialog_FindEntry", 0x6f6d22, 32, 0x9eb4a13d,
     reinterpret_cast<void *>(&SelectAdapters::FindEntry)},
    {"cTSWinProcMultiObjectSelectDialog_SetTarget", 0x6f73fc, 20, 0x274457dc,
     reinterpret_cast<void *>(&SelectAdapters::SetTarget)},
    {"cTSWinProcMultiObjectSelectDialog_Bind", 0x6f7422, 32, 0x37d70fd3,
     reinterpret_cast<void *>(&SelectAdapters::Bind)},
    {"cTSWinProcMultiObjectSelectDialog_Show", 0x6f7868, 32, 0x3752e968,
     reinterpret_cast<void *>(&SelectAdapters::Show)},
    {"cTSWinProcMultiObjectSelectDialog_Accept", 0x6f66e1, 23, 0x384b3a29,
     reinterpret_cast<void *>(&SelectAdapters::Accept)},
    {"cTSWinProcMultiObjectSelectDialog_MarkClosed", 0x6f73f1, 11, 0x88308773,
     reinterpret_cast<void *>(&SelectAdapters::MarkClosed)},
    {"cTSWinProcMultiObjectSelectDialog_GetName", 0x6f6cc8, 32, 0xafcbe931,
     reinterpret_cast<void *>(&SelectAdapters::GetName)},
    {"cTSWinProcMultiObjectSelectDialog_AddToChosen", 0x6f66f8, 32, 0xf1e76fa8,
     MemberAddress<&SelectDialog::AddToChosen>()},
    {"cTSWinProcMultiObjectSelectDialog_AddToAvailable", 0x6f679f, 32, 0x94d90ef2,
     MemberAddress<&SelectDialog::AddToAvailable>()},
    {"cTSWinProcMultiObjectSelectDialog_GetChosenIds", 0x6f6d44, 32, 0xa71b9c0c,
     MemberAddress<&SelectDialog::GetChosenIds>()},
    {"cTSWinProcMultiObjectSelectDialog_SetChosenSort", 0x6f780c, 32, 0x310538c2,
     MemberAddress<&SelectDialog::SetChosenSort>()},
    {"cTSWinProcMultiObjectSelectDialog_SetAvailableSort", 0x6f783a, 32, 0xe5044576,
     MemberAddress<&SelectDialog::SetAvailableSort>()},
    {"cTSWinProcMultiObjectSelectDialog_UpdatePreview", 0x6f79b7, 32, 0xc1d2d425,
     MemberAddress<&SelectDialog::UpdatePreview>()},
    {"cTSWinProcMultiObjectSelectDialog_CompareRows", 0x6f6eb1, 32, 0x3491ed0b,
     reinterpret_cast<void *>(&cTSWinProcMultiObjectSelectDialog::CompareRows)},
};
REGISTER_HOOKS(kHooks);

} // namespace
