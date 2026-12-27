#pragma once
// cTSUICASComponentPetBin: Create-a-Sim's bin of breeds, or of coats, for the edited pet. The player's own can be added,
// named, deleted and written to an archive to share. RVAs are 1.18.0.187.
#include "ts/cTSStringSet.h"
#include "ui/ClothingDialogShared.h" // KeyLess
#include "ui/PetBinOutfits.h"
#include "ui/cTSUICASComponentBin.h"
#include "ui/cTSWinProcNameArchiveDialog.h"

#include <cstddef>
#include <cstdint>
#include <map>

namespace nTSUICAS {

// cTSUICASComponentPetBin (0x2fc bytes; vtables +0 0xde025c, +0xf8 0xde0554, +0x168 0xde056c, +0x16c 0xde05c8, +0x290
// 0xde05dc). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentPetBin : public cTSUICASComponentBin {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kSize = 0x2fc;
    static constexpr uint32_t kIid = 0x91802019; // of the class itself
    static constexpr uint32_t kOriginalVTable = 0xde025c;
    static constexpr uint32_t kOriginalHandlerVTable = 0xde0554;
    static constexpr uint32_t kOriginalComponentVTable = 0xde056c;
    static constexpr uint32_t kOriginalFilterVTable = 0xde05c8;
    static constexpr uint32_t kOriginalBinVTable = 0xde05dc;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnBinVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x604718: the director's factory

    // What the panel lists.
    enum Mode : uint32_t { kNothing = 0, kBreeds = 1, kCoats = 2 };

    // The buttons of the panel's script.
    static constexpr uint32_t kExportButton = 0xb500;
    // "Package Pet to TheSims2.com"; the game's own handler for it does nothing (OnUnusedButton, set by Init, 0x604f54)
    static constexpr uint32_t kUploadBreedButton = 0xb600;
    static constexpr uint32_t kSaveBreedButton = 0x71800713;
    static constexpr uint32_t kDeleteBreedButton = 0x71800827;
    static constexpr uint32_t kSaveCoatButton = 0x11882c33;
    static constexpr uint32_t kDeleteCoatButton = 0x71882ca5;
    static constexpr uint32_t kSaveRewardButton = 0x51df8117; // for the developers: always hidden
    static constexpr uint32_t kAllBreedsButton = 0x11d4a77c;  // instead of the collection
    // The text edit of a breed's thumbnail: its name.
    static constexpr uint32_t kNameEdit = 0xd1a12d1f;
    // The window's property that makes the panel one of coats.
    static constexpr uint32_t kCoatsProperty = 0x3005000;

    cTSUICASComponentPetBin();                    // 0x603db4
    ~cTSUICASComponentPetBin() noexcept override; // 0x603e8c (deleting: slot 170, 0x603f2f)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6051a0

    bool DoMessage(cGZMessage *message) override; // slot 3, 0x60457d: a breed's name was typed

    // cTSUICASComponent
    uint32_t GetCollectionTypes() override { return nTSCASCore::kBinBreedCollection; } // slot 173, 0x6047a8
    bool IsCollectionTabSelected() override;                                          // slot 174, 0x6041eb
    void UpdateButtons() override;                                                    // slot 176, 0x6052d0
    void OnCollectionSelected(uint32_t catalogId) override;                           // slot 178, 0x604efe
    void AddThumbnail(const cIGZString *name, uint32_t id, bool toggles, bool isOn, uint32_t scriptId, void **out,
                      cITSUIThumbnailFactoryCASContext *context, const cIGZString *tooltip, uint16_t productVersion,
                      cIGZBuffer *image, bool custom) override; // slot 182, 0x604234: a breed's has its name to edit

    // cTSUICASComponentBin
    void SelectOutfit(Outfit *outfit) override; // slot 183, 0x6051f2: the edited pet gets its look
    void Accept(uint32_t buttonId) override;    // slot 184, 0x6049a5
    void Cancel(uint32_t buttonId) override;    // slot 185, 0x60492d: gives the pet its own coat back
    bool ChooseBin() override;                  // slot 186, 0x6050fb: the mode's

    virtual void SetMode(Mode mode);                      // slot 187, 0x605421
    virtual cITSUICASComponentBin *AsBin() { return this; } // slot 188, 0x6041de

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x604f54
    bool Update(uint32_t time) override;         // slot 5, 0x605158: lists the items again after one came or went
    bool Open() override;                        // slot 6, 0x603f51
    bool Close() override;                       // slot 7, 0x604567

    // The buttons' handlers.
    void OnExport(uint32_t buttonId);       // 0x6049d9
    void OnUnusedButton(uint32_t) {}        // (folded 0x300a0)
    void OnSave(uint32_t buttonId);         // 0x604819: the edited pet's breed or coat, to the bin
    void OnDelete(uint32_t buttonId);       // 0x604d14
    void OnSaveAsReward(uint32_t buttonId); // 0x6047ae
    void OnShowAllBreeds(uint32_t buttonId); // 0x604ebc

    cRZAutoRefCount<cTSWinProcNameArchiveDialog> mNameDialog;     // +0x2c8: made when first needed
    std::map<Key, Key, clothing::KeyLess> mBreedNameKeys;         // +0x2cc: the string set with a breed's name, by its outfit
    std::map<uint32_t, cRZAutoRefCount<cITSStringSet>> mBreedNames; // +0x2d4: the same by the thumbnail's id
    Mode mMode = kNothing;                                        // +0x2dc
    Key mBinKey{};                                                // +0x2e0: the mode's bin
    bool mItemsStale = false;                                     // +0x2f0: one was saved or deleted
    bool mIsListing = false;                                      // +0x2f1
    cRZAutoRefCount<Outfit> mOwnLook;                             // +0x2f4: of the pet when the panel opened, for Cancel
    bool mHasOwnLook = false;                                     // +0x2f8
    bool mIsReady = false;                                        // +0x2f9: Init has run
    bool mIsSelecting = false;                                    // +0x2fa: in SelectOutfit

private:
    static constexpr uint32_t kChangedCoat = kChangedLook | kChangedEyeColor;

    cRZAutoRefCount<Outfit> GetSelectedOutfit(); // 0x604761: null when nothing is selected
    void KeepOwnLook();
    void FindBreedNames();
    void ShowBreedName(uint32_t id, cIGZWinTextEdit *edit, const Key &namesKey);
    void OnBreedNameTyped(cIGZWinTextEdit *edit);
    bool SaveLook(bool asReward, Key *savedKey);
    void ApplyLook(Outfit *look, uint32_t aspects);
};
static_assert(sizeof(cTSUICASComponentPetBin) == cTSUICASComponentPetBin::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetBin, mNameDialog) == 0x2c8, "layout");
static_assert(offsetof(cTSUICASComponentPetBin, mBreedNames) == 0x2d4, "layout");
static_assert(offsetof(cTSUICASComponentPetBin, mBinKey) == 0x2e0, "layout");
static_assert(offsetof(cTSUICASComponentPetBin, mOwnLook) == 0x2f4, "layout");
static_assert(offsetof(cTSUICASComponentPetBin, mIsSelecting) == 0x2fa, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentPetBinAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentPetBin *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
