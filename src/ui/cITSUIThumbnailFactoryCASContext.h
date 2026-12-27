#pragma once
// What a Create-a-Sim picture shows, as the thumbnail factory that draws it (cTSUIThumbnailFactoryCAS) is told. RVAs are
// 1.18.0.187.
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nTSCASCore {
class cITSSimFragment;
class cITSSimOutfitData;
} // namespace nTSCASCore

namespace caspicture {

// How the picture is framed. The numbers from kCranium to kWholePet are those of pets; any other number shows all of the
// Sim. SkinPictureKind (ui/SkinThumbnail.h) is what the pictures of skins use of these.
enum Framing : uint32_t {
    kFaceAndHair = 0x00,
    kFullFace = 0x01,
    kTops = 0x02,
    kBottoms = 0x03,
    kFullBody = 0x04,
    kNose = 0x06,
    kBrow = 0x07,
    kLips = 0x08,
    kChin = 0x09,
    kEyes = 0x0a,
    kPetCranium = 0x0b,
    kPetEyes = 0x0c,
    kPetSnout = 0x0d,
    kWholePet = 0x0e,
    kPetFace = 0x0f,
    kPetEars = 0x10,
    kPetTail = 0x11,
    kPetCraniumToo = 0x12,
    kLeftEarring = 0x13,
    kRightEarring = 0x14,
    kNecklace = 0x15,
    kRightHand = 0x16,
    kLeftHand = 0x17,
    kLeftHandToo = 0x18,
    kRightHandToo = 0x19,
    kFullFaceToo = 0x1a,
};

// What the Sim shows.
enum Subject : uint32_t {
    kOverlay = 0,       // make-up, a marking or a coat: GetOverlayFamily
    kOutfit = 1,        // an outfit: GetOutfit
    kSkin = 2,          // one piece of clothing or hair: GetSkin
    kMorph = 3,         // a shape of the face or body: GetMorphName
    kPetBodyOption = 4, // the ears or the tail of a pet: GetPetBodyOption
};

// The codes of ages, genders and species, as AgeFlagsToCode, GenderFlagsToCode and SpeciesFlagsToCode (cas/AgeBits.h) make
// them.
enum AgeCode : uint32_t { kToddler = 0, kChild = 1, kTeen = 2 };
enum SpeciesCode : uint32_t { kHuman = 0, kLargeDog = 1, kSmallDog = 2, kCat = 3 };

// Whether a Sim that shows an outfit also gets its default parts (GetDefaultParts).
enum DefaultParts : uint32_t { kWithoutDefaultParts = 0, kWithDefaultParts = 1, kDefaultPartsIfFaceless = 2 };

} // namespace caspicture

// The description of a Create-a-Sim picture (cTSUIThumbnailFactoryCASContext, vtable 0xdf53f0): properties, each with a
// getter and then a setter. The skin and overlay thumbnails (ui/SkinThumbnail.h, ui/OverlayThumbnail.h) fill it in, and
// cTSUIThumbnailFactoryCAS draws it; the panels of the sim editors (ui/cTSUICASComponent.h) hand it to the thumbnail service.
class cITSUIThumbnailFactoryCASContext : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c7eadaa;
    static constexpr uint32_t kClassId = 0x4c7eada6;

    virtual uint32_t GetFraming() = 0;                                       // slot 3: Framing
    virtual void SetFraming(uint32_t framing) = 0;                           // slot 4
    virtual uint32_t GetSubject() = 0;                                       // slot 5: Subject
    virtual void SetSubject(uint32_t subject) = 0;                           // slot 6
    virtual uint32_t GetAge() = 0;                                           // slot 7: AgeCode
    virtual void SetAge(uint32_t age) = 0;                                   // slot 8
    virtual uint32_t GetGender() = 0;                                        // slot 9
    virtual void SetGender(uint32_t gender) = 0;                             // slot 10
    virtual uint32_t GetSpecies() = 0;                                       // slot 11: SpeciesCode
    virtual void SetSpecies(uint32_t species) = 0;                           // slot 12
    virtual const cGZPersistResourceKey *GetSkinTone() = 0;                  // slot 13
    virtual void SetSkinTone(const cGZPersistResourceKey *tone) = 0;         // slot 14
    virtual const cGZPersistResourceKey *GetHairTone() = 0;                  // slot 15
    virtual void SetHairTone(const cGZPersistResourceKey *tone) = 0;         // slot 16
    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0;                  // slot 17
    virtual void SetOutfit(nTSCASCore::cITSSimOutfitData *outfit) = 0;       // slot 18
    // Slots 19 and 20: the sim fragment the outfit comes from; the factory does not ask for it.
    virtual nTSCASCore::cITSSimFragment *GetFragment() = 0;
    virtual void SetFragment(nTSCASCore::cITSSimFragment *fragment) = 0;
    virtual const char *GetMorphName() = 0;                                  // slot 21
    virtual void SetMorphName(const char *name) = 0;                         // slot 22
    virtual const cGZPersistResourceKey *GetPetBodyOption() = 0;             // slot 23: its family
    virtual void SetPetBodyOption(const cGZPersistResourceKey *family) = 0;  // slot 24
    virtual const cGZPersistResourceKey *GetOverlayFamily() = 0;             // slot 25
    virtual void SetOverlayFamily(const cGZPersistResourceKey *family) = 0;  // slot 26
    virtual const cGZPersistResourceKey *GetSkin() = 0;                      // slot 27
    virtual void SetSkin(const cGZPersistResourceKey *key) = 0;              // slot 28
    virtual uint16_t GetCategory() = 0;                                      // slot 29: the outfit category worn
    virtual void SetCategory(uint32_t category) = 0;                         // slot 30: its low word is kept (0x4e7d30)
    virtual uint16_t GetParts() = 0;                                         // slot 31: what the skin covers (OutfitPart)
    virtual void SetParts(uint32_t parts) = 0;                               // slot 32: likewise (0x4e7e60)
    virtual uint64_t GetThumbnailId() = 0;                                   // slot 33
    virtual void SetThumbnailId(uint64_t id) = 0;                            // slot 34
    virtual const cGZPersistResourceKey *GetCacheKey() = 0;                  // slot 35
    virtual void SetCacheKey(const cGZPersistResourceKey *key) = 0;          // slot 36
    // Slots 37 and 38: DefaultParts for the kind of picture `mask`; the factory asks for 1.
    virtual uint32_t GetDefaultParts(uint32_t mask) = 0;
    virtual void SetDefaultParts(uint32_t mask, uint32_t choice) = 0;
    virtual void SetKeepBody(bool keep) = 0;                                 // slot 39
    virtual bool GetKeepBody() = 0; // slot 40: the body part system is put back afterwards, for the Sim being worked on
};
