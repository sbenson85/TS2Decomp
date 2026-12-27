#pragma once
// What the standard action tool (src/ts/cTSUserToolStandardAction.h) asks about objects, sims and the lot. Free __cdecl
// functions; RVAs are 1.18.0.187.
#include <cstdint>

class cIGZString;
class cITSWinSceneGraph;
namespace ifaces {
class cITSPerson;
class cTSObject;
} // namespace ifaces
namespace nTSWorld {
struct WorldTile;
} // namespace nTSWorld

namespace standardaction {

// ---- the sims and the camera ----

// 0x68c554: the sim the player controls, or null.
ifaces::cITSPerson *__cdecl SelectedPerson();
// 0x54b300: the person's family number (person data 0x3d) is one of a household's: 1 to 31999.
bool __cdecl HasHouseholdNumber(ifaces::cITSPerson *person);
// 0xc24eb0: the player looks through a sim's eyes.
bool __cdecl IsFirstPersonCamera();

// ---- the lot ----

// 0x68c58d: snow lies on it, higher than its first level.
bool __cdecl HasDeepSnow();
// 0x7e1850: the tile is inside the lot, above the ground at every corner, with nothing there to stand on.
bool __cdecl IsOpenAirTile(const nTSWorld::WorldTile *tile);
constexpr uint32_t kLotInfoIid = 0x6bf97e03; // cITSLotInfo
// 0x68bf4c: the lot whose imposter is under the mouse (a position in `win`) as an `iid`, and the point hit. False, with
// `point` alone, when there is none.
bool __cdecl PickLotImposter(const int32_t *mousePos, float *point, cITSWinSceneGraph *win, uint32_t iid, void **lot);

// ---- objects ----

// What a marker is for; a sim goes to the object it names. The first one that is set counts.
enum MarkerFlags : uint8_t {
    kMarkerInPool = 1 << 0,
    kMarkerInOpenAir = 1 << 1,
    kMarkerOnRoad = 1 << 2,
};
// 0x68d975: makes the object that a sim is sent to, not yet put anywhere. The object's id, or 0 when it is not installed.
int16_t __cdecl CreateMarker(uint8_t flags);

// 0x68c601: the sign a shop puts where an article was sold.
bool __cdecl IsOutOfStockSign(ifaces::cTSObject *candidate);
// 0x68c56a: a tooltip tells the player what it is: attribute 0x6a says so, or it is an out-of-stock sign.
bool __cdecl IsNamedToPlayer(ifaces::cTSObject *candidate);
// 0x68c18f: that the article of an out-of-stock sign is sold out, with its catalog name. False when the catalog or the lot
// does not have it.
bool __cdecl DescribeOutOfStock(ifaces::cTSObject *sign, cIGZString *text);
// 0x68bea2: what an object for sale costs, and whether that is much. False when it is not for sale; null is allowed.
bool __cdecl DescribePrice(ifaces::cTSObject *article, cIGZString *text);
// 0x68da51: the text that the selected sim can do nothing with what was clicked, or that it clicked itself. What *text
// held is released.
bool __cdecl GetNothingToDoText(bool isSelectedPerson, cIGZString **text);

// 0x68dcae: sets or clears state flag 0x2000: the shift key was held when the object was asked for its interactions.
void __cdecl SetAskedWithShift(ifaces::cTSObject *clicked, bool shiftHeld);
// 0x68dc28: the same on every part of the object.
void __cdecl SetAskedWithShiftOnParts(ifaces::cTSObject *clicked, bool shiftHeld);

// 0x68daa9: tells the game that the player clicked an object, and with a marker, the place to go to first. Both may be null.
void __cdecl SendObjectClicked(ifaces::cTSObject *clicked, ifaces::cTSObject *marker);

} // namespace standardaction
