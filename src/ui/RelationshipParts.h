#pragma once
#include <cstdint>

class cITSPerson;

// What the relationship panel's windows share. RVAs are 1.18.0.187.
namespace relationship_ui {

constexpr uint32_t kTextGroup = 0x7f96c284; // of the string tables
constexpr uint16_t kHumanTexts = 0x84;      // the table of the ties between two humans
constexpr uint16_t kPetTexts = 0xe9;        // the table of the ties a pet has

constexpr uint32_t kSpeciesData = 0xba; // of a person's data
enum Species : int32_t {
    kNoSpecies = -1,
    kHuman = 0,
    kLargeDog = 1,
    kSmallDog = 2,
    kCat = 3,
};

constexpr float kLeastRatio = 0.001f; // a value ratio (cITSUIBridgeRelationshipInfo) at or below it counts as none

// The commands of the panel's windows (WindowMessage::kCommand, param1).
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kBarChanged = 0x2c43a897;      // by the player
constexpr uint32_t kDescribePerson = 0x6d59a395;  // from a thumbnail to the panel: param2 the person data id

// 0x65efe1: the selected Sim; null without one, without the globals or without the interface's bridge.
cITSPerson *__cdecl SelectedPerson();

// 0x65efae: that Sim's species, kNoSpecies for none.
int32_t __cdecl SelectedSpecies();

} // namespace relationship_ui
