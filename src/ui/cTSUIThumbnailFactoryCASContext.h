#pragma once
// cTSUIThumbnailFactoryCASContext: the description of a Create-a-Sim picture, as the panels and the thumbnail service fill
// it in for cTSUIThumbnailFactoryCAS. RVAs are 1.18.0.187.
//
// The COM director makes one through Create (src/rz/COMDirectorData.cpp has the class id).
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cITSUIThumbnailFactoryCASContext.h"

#include <cstddef>
#include <cstdint>

class cTSUIThumbnailFactoryCASContext : public cITSUIThumbnailFactoryCASContext {
public:
    static constexpr uint32_t kVTable = 0xdf53f0; // the game's
    static const void *OwnVTable();
    static cITSUIThumbnailFactoryCASContext *__cdecl Create(); // 0x739656: the director's factory

    using Key = cGZPersistResourceKey;

    cTSUIThumbnailFactoryCASContext(); // 0x7389eb

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x7399c7
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1 (folded 0x1972b0)
    uint32_t Release() override;                             // slot 2, 0x7399eb

    // The getters and setters of one word or a key's address are folded with other classes' or too short to hook.
    uint32_t GetFraming() override { return mFraming; }                       // slot 3
    void SetFraming(uint32_t framing) override { mFraming = framing; }        // slot 4
    uint32_t GetSubject() override { return mSubject; }                       // slot 5
    void SetSubject(uint32_t subject) override { mSubject = subject; }        // slot 6
    uint32_t GetAge() override { return mAge; }                               // slot 7
    void SetAge(uint32_t age) override { mAge = age; }                        // slot 8
    uint32_t GetGender() override { return mGender; }                         // slot 9
    void SetGender(uint32_t gender) override { mGender = gender; }            // slot 10
    uint32_t GetSpecies() override { return mSpecies; }                       // slot 11
    void SetSpecies(uint32_t species) override { mSpecies = species; }        // slot 12
    const Key *GetSkinTone() override { return &mSkinTone; }                  // slot 13
    void SetSkinTone(const Key *tone) override { mSkinTone = *tone; }         // slot 14 (0x5c2b3e)
    const Key *GetHairTone() override { return &mHairTone; }                  // slot 15
    void SetHairTone(const Key *tone) override { mHairTone = *tone; }         // slot 16, 0x739a90
    nTSCASCore::cITSSimOutfitData *GetOutfit() override { return mOutfit.Get(); } // slot 17
    // Slot 18, 0x739ac5: takes over the outfit's age, gender, species, tones and active category too.
    void SetOutfit(nTSCASCore::cITSSimOutfitData *outfit) override;
    nTSCASCore::cITSSimFragment *GetFragment() override { return mFragment.Get(); }                 // slot 19
    void SetFragment(nTSCASCore::cITSSimFragment *fragment) override { mFragment.Assign(fragment); } // slot 20 (0x739a85)
    const char *GetMorphName() override { return mMorphName.ToChar(); }       // slot 21, 0x739697
    void SetMorphName(const char *name) override;                             // slot 22, 0x739a05: null changes nothing
    const Key *GetPetBodyOption() override { return &mPetBodyOption; }        // slot 23
    void SetPetBodyOption(const Key *family) override { mPetBodyOption = *family; } // slot 24, 0x739a17
    const Key *GetOverlayFamily() override { return &mOverlayFamily; }        // slot 25
    void SetOverlayFamily(const Key *family) override { mOverlayFamily = *family; } // slot 26, 0x739b53
    const Key *GetSkin() override { return &mSkin; }                          // slot 27
    void SetSkin(const Key *key) override { mSkin = *key; }                   // slot 28, 0x739b72
    uint16_t GetCategory() override { return mCategory; }                     // slot 29
    void SetCategory(uint32_t category) override { mCategory = static_cast<uint16_t>(category); } // slot 30 (0x4e7d30)
    uint16_t GetParts() override { return mParts; }                           // slot 31, 0x73992e
    void SetParts(uint32_t parts) override { mParts = static_cast<uint16_t>(parts); } // slot 32 (0x4e7e60)
    uint64_t GetThumbnailId() override;                                       // slot 33, 0x739925
    void SetThumbnailId(uint64_t id) override;                                // slot 34, 0x739aa2
    const Key *GetCacheKey() override { return &mCacheKey; }                  // slot 35 (folded 0x237d60)
    void SetCacheKey(const Key *key) override { mCacheKey = *key; }           // slot 36, 0x739ab3
    uint32_t GetDefaultParts(uint32_t mask) override;                         // slot 37, 0x73991a
    void SetDefaultParts(uint32_t mask, uint32_t choice) override;            // slot 38, 0x739a3d
    void SetKeepBody(bool keep) override { mKeepBody = keep; }                // slot 39, 0x739b65
    bool GetKeepBody() override { return mKeepBody; }                         // slot 40, 0x739933

    virtual ~cTSUIThumbnailFactoryCASContext() noexcept; // 0x738b74; slot 41 the deleting destructor 0x738c01

private:
    // Two bits for each kind of picture: whether the choice was made, and whether it is kWithDefaultParts.
    struct DefaultPartChoices {
        uint32_t mWanted = 0;
        uint32_t mMade = 0;

        uint32_t Get(uint32_t mask) const;           // 0x7398ff
        void Set(uint32_t mask, uint32_t choice);    // 0x739a48
    };

    uint32_t mAge = 3;                                      // +0x04: an adult
    uint32_t mGender = 1;                                   // +0x08
    uint32_t mSpecies = caspicture::kHuman;                 // +0x0c
    Key mSkinTone{};                                        // +0x10
    Key mHairTone{};                                        // +0x20
    Key mOverlayFamily{};                                   // +0x30
    Key mPetBodyOption{};                                   // +0x40
    Key mSkin{};                                            // +0x50
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit; // +0x60
    uint32_t mRefCount = 0;                                 // +0x64
    uint16_t mCategory = nTSCASCore::kCategoryCasual1;      // +0x68
    uint16_t mParts = nTSCASCore::kPartBody;                // +0x6a
    Key mCacheKey{};                                        // +0x6c: the thumbnail id is its last two words
    cRZString mMorphName;                                   // +0x7c
    uint32_t mFraming = caspicture::kFullBody;              // +0x9c
    uint32_t mSubject = caspicture::kOutfit;                // +0xa0
    bool mKeepBody = true;                                  // +0xa4
    DefaultPartChoices mDefaultParts;                       // +0xa8
    cRZAutoRefCount<nTSCASCore::cITSSimFragment> mFragment; // +0xb0: where the outfit comes from
};
static_assert(sizeof(cTSUIThumbnailFactoryCASContext) == 0xb4, "layout: the size the game allocates");
