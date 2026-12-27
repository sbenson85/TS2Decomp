#pragma once
// What the source files of the full sim editor (ui/cTSUISimEditor.h) share: the ids of its script's windows, the texts of
// its dialogs, and how it asks windows and services for things. RVAs are 1.18.0.187.
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/cIPerson.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSSimDNA.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ts/cTSString.h"
#include "ui/SimEditorData.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSMainToolbar.h"

#include <bit>
#include <cstdint>

// The sound of the picture that is taken of a family that is saved ("ui_cas_camera").
TS2_OWNED_STATIC(uint32_t, 10de5a4);

namespace sim_editor {

// ---- the windows of the script ----

constexpr uint32_t kHumanPanels = 0x8c6b1ca2, kPetPanels = 0xd136a1c7;
constexpr uint32_t kFamilyPanel = 0x0c327d9f;
constexpr uint32_t kPanelTabWindow = 0x4c6b1d69;
constexpr uint32_t kPanelFrame = 0xacb7ba47;
constexpr uint32_t kFirstPanelTab = 0x8c6b0000, kPersonalityTab = 0x8c6b0005;
constexpr uint32_t kFamilyMainTab = 0xccb70000, kYoungAdultMainTab = 0xccb70003;
constexpr uint32_t kRelationshipsTab = 0xccb70001, kOptionsTab = 0xccb70002; // the main tabs after MainTabId's
constexpr uint32_t kSimNameText = 0x2cb7b3d6;
constexpr uint32_t kRotationWindow = 0x4d097b6d; // over the Sim: dragging in it turns the Sim
constexpr uint32_t kOptionsPanel = 0x6cb7bf0d;

// Buttons.
constexpr uint32_t kTurnClockwiseButton = 0x2cafb772, kTurnCounterClockwiseButton = 0x4cafb7aa;
constexpr uint32_t kZoomInButton = 0x2d486ac2, kZoomOutButton = 0x2d486acd;
constexpr uint32_t kViewButtons[] = {kTurnClockwiseButton, kTurnCounterClockwiseButton, kZoomInButton, kZoomOutButton};
constexpr uint32_t kUndoButton = 0x8d24d87a, kRedoButton = 0x8d24d88d; // on the humans' panels
constexpr uint32_t kPetUndoButton = 0x91df373e, kPetRedoButton = 0x91df3747;
constexpr uint32_t kDoneButton = 0x122; // on the window around the editor
constexpr uint32_t kCancelFamilyButton = 0x105, kFamilyDescriptionButton = 0x8cb7b638;
constexpr uint32_t kSimDoneButton = 0xec6b2109, kCancelSimButton = 0xed012a1c;
constexpr uint32_t kDescriptionButton = 0x8cb7c11f; // the text about the Sim
constexpr uint32_t kRandomizeButton = 0xac3405df;
constexpr uint32_t kSimBinButton = 0x8d014f8d, kSkinTonesButton = 0x2d1259e3;

// The tabs of what a Sim is, in the panels. A tab's id has its group's first as its bits.
constexpr uint32_t kMaleTab = 0x400, kFemaleTab = 0x401, kYoungManTab = 0x402, kYoungWomanTab = 0x403;
constexpr uint32_t kToddlerTab = 0x200, kChildTab = 0x201, kTeenTab = 0x202, kAdultTab = 0x203, kElderTab = 0x204;
constexpr uint32_t kYoungAdultTab = 0x205;
constexpr uint32_t kThinTab = 0x2c720000, kFatTab = 0x2c720001;
constexpr uint32_t kFirstSkinToneTab = 0x2cb70000, kSkinToneTabCount = 5;
constexpr uint32_t kCustomSkinToneTab = 0x2cb70004; // the last of them
constexpr uint32_t kPetMaleTab = 0x31371000, kPetFemaleTab = 0x31371001;
constexpr uint32_t kAdultDogTab = 0x31372000, kElderDogTab = 0x31372001, kAdultCatTab = 0x31372002, kElderCatTab = 0x31372003;
constexpr uint32_t kSmallDogTab = 0x31374000, kLargeDogTab = 0x31374001, kCatTab = 0x31374002;

// Text fields.
constexpr uint32_t kFamilyNameField = 0x6c6ae0bd;
constexpr uint32_t kFirstNameField = 0x8c6b1eb9, kLastNameField = 0x4e9701ed;
constexpr uint32_t kFamilyDescriptionField = 0xacb7b555;
constexpr uint32_t kDescriptionField = 0x4cd0fdd9, kDescriptionClosed = 0xad06600a;

// The windows with a component of the editor. The humans' and the pets' are in the order of their tabs.
constexpr uint32_t kHumanPanelIds[] = {0xcb980e81, 0xcb980e88, 0xcb980e82, 0xcb980e85, 0xcb980e84, 0xcb980e83};
constexpr uint32_t kSimBinPanel = 0xcb980e86, kSkinTonePanel = 0xcb980e92;
constexpr uint32_t kBabyPanel = 0xcb980e87;
constexpr uint32_t kPetNamePanel = 0xfeedca01, kPetBreedPanel = 0xfeedca02, kPetHeadPanel = 0xfeedca03;
constexpr uint32_t kPetFeaturePanel = 0xfeedca05;

constexpr uint32_t kMakeBabyChoice = 0x8d014f91; // the button that makes a child of two Sims
constexpr uint32_t kDeleteButton = 0xac33c6fe;

// ---- the dialogs' texts: a string table and the entries in it ----

constexpr uint32_t kDialogTexts = 0x7f549c7f;
constexpr uint32_t kYoungAdultTexts = 0x7f2128d7;
constexpr uint16_t kFamilyTable = 0x8c, kYoungAdultTable = 0xc8, kSimTable = 0x83, kPetTable = 0x96;
constexpr uint32_t kYesNoDialog = 0x30003, kAnsweredNo = 0x53018149;
constexpr uint32_t kOkCancelDialog = 3, kAnsweredOk = 0x5301814c;

struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry, uint32_t group) { Construct(table, entry, group, kStringTableType); }
};
inline void SetTableText(cRZString &out, uint16_t table, uint16_t entry, uint32_t group)
{
    out.mString = TableText(table, entry, group).mString.mString;
}
// The dialog's answer: the id of the button.
inline uint32_t ShowDialog(const cRZString &body, const cRZString &title, uint32_t buttons)
{
    return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->ShowDialog(&body, &title, buttons, 0, nullptr);
}

// ---- windows ----

using WindowRef = cRZAutoRefCount<ifaces::cIGZWin>;

inline ifaces::cIGZWin *ChildOf(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
}
// The interface T of a window, or null.
template <class T> cRZAutoRefCount<T> Query(ifaces::cIGZWin *window)
{
    cRZAutoRefCount<T> found;
    if (window) window->QueryInterface(T::kIid, found.AsPPVoid());
    return found;
}
// The interface T of a window's child, or null.
template <class T> cRZAutoRefCount<T> QueryChild(ifaces::cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<T> found;
    window->GetChildInterfaceRecursive(id, T::kIid, found.AsPPVoid());
    return found;
}
// A child as the window that has a procedure, or null.
inline cRZAutoRefCount<cIGZWinGen> GenericChild(ifaces::cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinGen> found;
    window->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, found.AsPPVoid());
    return found;
}
// The procedure of a text field that has to be filled in, or null.
inline cRZAutoRefCount<cITSWinProcRequiredText> RequiredText(ifaces::cIGZWin *window, uint32_t fieldId)
{
    cRZAutoRefCount<cITSWinProcRequiredText> text;
    if (const auto field = GenericChild(window, fieldId))
        field->GetWinProcInterface(cITSWinProcRequiredText::kIid, text.AsPPVoid());
    return text;
}
inline void ShowText(cITSWinProcRequiredText *field, const cRZString &text)
{
    if (text.IsEmpty()) field->ShowHint();
    else field->SetText(&text);
}

// ---- services ----

inline ifaces::cIGZWinMgr *WindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()); }
inline cIGZCursorManager *CursorsOf(ifaces::cIGZWinMgr *windows)
{
    return static_cast<cIGZCursorManager *>(windows->GetCursorManager());
}
inline void FocusOn(cGZWin *window) { WindowManager()->SetFocus(window); }

inline nTSGenetics::cITSGeneticsManager *GeneticsManager()
{
    return static_cast<nTSGenetics::cITSGeneticsManager *>(TSGlobals()->GetGeneticsManager());
}
inline cITSFamilyRelationshipArray *Relationships()
{
    return static_cast<cITSFamilyRelationshipArray *>(TSGlobals()->GetUnidentified84());
}

// ---- a Sim ----

constexpr int32_t kPersonDataFlag = 1;                    // the last argument of every person data access of a person
constexpr int16_t kThinFitness = 500, kFatFitness = 1000; // a person's fitness, of 1000

inline ifaces::cITSObjectSelector *CharacterOf(const SimEditorData &sim)
{
    return static_cast<ifaces::cITSObjectSelector *>(sim.mNeighbor->GetPersonData());
}
inline cITSCatalogResource *CatalogOf(const SimEditorData &sim)
{
    return As<cITSCatalogResource>(CharacterOf(sim)->GetCatalogResource());
}
// The Sim's body in the scene, by the whole of its interface.
inline nTSSG::cIPerson *BodyOf(const SimEditorData &sim) { return reinterpret_cast<nTSSG::cIPerson *>(sim.mModel.Get()); }

// The hair tone there are skins of at an age and gender (codes): `tone`, or another when it has none.
inline cGZPersistResourceKey HairToneAt(uint32_t age, uint32_t gender, const cGZPersistResourceKey &tone)
{
    const auto wanted = std::bit_cast<nTSGenetics::DNAResourceKey>(tone);
    nTSGenetics::DNAResourceKey found;
    const uint32_t genders = nTSCASCore::PartSubKindCode(gender);
    nTSGenetics::ValidateOrPickSkinKey(&found, nTSCASCore::PartKindBit(age), genders, &wanted);
    return std::bit_cast<cGZPersistResourceKey>(found);
}

// Both alleles of a gene become the tone or colour.
inline void SetGene(const SimEditorData &sim, nTSGenetics::Gene gene, const cGZPersistResourceKey &key)
{
    nTSGenetics::GenePair alleles(sim.mDNA.Get(), gene);
    alleles.SetBoth(key);
    alleles.StoreIn(sim.mDNA.Get(), gene);
}
// The skin tone, and with it the two that the tones of the Sim's children lie between.
inline void SetSkinToneGenes(const SimEditorData &sim, const cGZPersistResourceKey &tone)
{
    nTSGenetics::GenePair alleles(sim.mDNA.Get(), nTSGenetics::kSkinToneGene);
    alleles.SetBoth(tone);
    alleles.StoreIn(sim.mDNA.Get(), nTSGenetics::kSkinToneGene);
    alleles.StoreIn(sim.mDNA.Get(), nTSGenetics::kSkinToneRangeGene);
}

} // namespace sim_editor
