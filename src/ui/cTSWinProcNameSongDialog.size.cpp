// The dialog that names a song (src/ui/cTSWinProcNameSongDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcNameSongDialog.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSPerson.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "ts/DataTableValue.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/NeighborhoodDialogParts.h" // WindowManagerRef
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName

#pragma comment(linker, "/alternatename:_cTSWinProcNameSongDialog_Constructor=??0cTSWinProcNameSongDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNameSongDialog_Destructor=??1cTSWinProcNameSongDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameSongDialog_vftable=??_7cTSWinProcNameSongDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameSongDialog_object_vftable=??_7cTSWinProcNameSongDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNameSongDialog_face_vftable=??_7cTSWinProcNameSongDialog@@6B@")

namespace {

constexpr uint32_t kPersonIid = 0x5a69d3d5; // cITSPerson
constexpr int32_t kEnterKey = 0xd;

// The neighbour's table of songs: the number of songs under kSongCount, then kSongEntries values for each song.
constexpr int32_t kSongTable = 6;
constexpr const char kSongTableName[] = "ModularSynthSong";
constexpr int32_t kSongCount = 0;
constexpr int32_t kSongEntries = 5;
constexpr int32_t kMaxSongs = 22;

// The words of the instrument that go with the name. UNKNOWN: what each says about the song (0x716259 only copies them).
constexpr uint32_t kSongWords[] = {1, 2, 3, 0xb};

} // namespace

cITSWinProcNameSongDialog *__cdecl cTSWinProcNameSongDialog::Create() { return new cTSWinProcNameSongDialog; }

cTSWinProcNameSongDialog::cTSWinProcNameSongDialog() = default;
cTSWinProcNameSongDialog::~cTSWinProcNameSongDialog() noexcept = default;

bool cTSWinProcNameSongDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcNameSongDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNameSongDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNameSongDialog::HasValidName(cIGZWinTextEdit *edit)
{
    if (!edit) return false;
    cRZString name(*static_cast<cIGZWin *>(edit->GetWindow())->GetCaption());
    rzini::TrimBoth(name);
    return IsValidNonEmptyName(&name);
}

bool cTSWinProcNameSongDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kFocusGained:
        if (mNameEdit) {
            const nhood_ui::WindowManagerRef manager;
            manager->SetFocus(static_cast<ifaces::cIGZWin *>(mNameEdit->GetWindow()));
        }
        break;
    case cGZWinTextEdit::kNotifyKey:
        if (message->param2 == kEnterKey && HasValidName(mNameEdit.Get())) return OnCommandA();
        break;
    case cGZWinTextEdit::kNotifyTextChanged: EnableAccept(); return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcNameSongDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    const cRZAutoRefCount<ifaces::cIGZWin> dialog(window);
    dialog->SetFlag(cGZWin::kFlagTimerWindow, 1);

    dialog->GetChildInterfaceRecursive(kNamePanel, cIGZWin::kIid, mNamePanel.AsPPVoid());
    SetChildFlagNotify(dialog.Get(), kNamePanel, true, false);
    if (mNamePanel) {
        mNamePanel->SetVisible(1);
        mNamePanel->GetChildInterfaceRecursive(kNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    }
    mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyReturn);
    EnableAccept();
    return true;
}

bool cTSWinProcNameSongDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNameEdit = nullptr;
    return cTSWinProcBaseObjectDialog::OnGenMessage6(window, message);
}

void cTSWinProcNameSongDialog::FillDialog() { EnableAccept(); }

bool cTSWinProcNameSongDialog::OnCommandA()
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    GetTarget()->QueryInterface(kPersonIid, person.AsPPVoid());
    if (!person) return true;
    cITSNeighbor *const neighbor = NeighborOfPerson(person.Get());
    if (!neighbor) return false;
    const cRZAutoRefCount<cITSDataTables> tables(neighbor->GetRecord(true));

    int32_t count = 0;
    if (tables->HasTable(kSongTable)) {
        DataTableValue value;
        tables->GetValue(kSongTable, DataTableValue(kSongCount), &value);
        count = value.AsInt();
    } else {
        cRZString name(kSongTableName);
        tables->AddTable(kSongTable, &name);
        tables->SetValue(kSongTable, DataTableValue(kSongCount), DataTableValue(0));
    }

    if (count >= 0 && count < kMaxSongs) {
        int32_t entry = count * kSongEntries;
        bool isSaved = tables->SetValue(kSongTable, DataTableValue(++entry), DataTableValue(mNameEdit->GetInitialValue()));
        auto *const instrument = static_cast<cTSObject *>(mObject);
        for (const uint32_t word : kSongWords)
            isSaved &= tables->SetValue(kSongTable, DataTableValue(++entry), DataTableValue(instrument->GetOwnerWord(word)));
        if (isSaved) tables->SetValue(kSongTable, DataTableValue(kSongCount), DataTableValue(count + 1));
    }
    return cTSWinProcBaseObjectDialog::OnCommandA();
}
