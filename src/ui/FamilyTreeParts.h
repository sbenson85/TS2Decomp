#pragma once
#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"

#include <cstdint>
#include <list>

class cITSFamilyRelationship;
struct ScopedRef;

// The free functions of the family tree window (cTSWinProcFamilyTree) and its relationship dialog.
namespace family_tree {

// 0x5cfbe1: the upper bound of the age band an age attribute falls in, which is how the tree compares ages.
enum AgeBand : int32_t {
    kToddler = 1,
    kUnusedBand = 2, // no Sim has this age
    kChild = 15,
    kTeen = 18,
    kAdult = 50,
    kElder = 51,
};
int32_t __cdecl GetAgeBand(int32_t age);

// The relationships the player picks between a first and a second Sim. They are the ids of the dialog's buttons, and
// its modal result.
enum Relation : uint32_t {
    kNoRelation = 0,
    kUnrelated = 0x2000,
    kSiblingOf = 0x2001,
    kSpouseOf = 0x2002,
    kChildOf = 0x2003,
    kParentOf = 0x2004,
};

// The window ids of the connectors, one for each kind: they are raised kind by kind.
enum ConnectorId : uint32_t {
    kCornerId = 0x2d20d1bb,
    kVerticalLineId = 0x0d20d197,
    kHorizontalLineId = 0x0d20d1a4,
};

// The connectors' pictures. A corner is named for the side it leaves a line on: "upper" ones turn from a vertical line
// above into a horizontal one, "lower" ones from a horizontal line into a vertical one below.
enum ConnectorImage : uint32_t {
    kUpperToLeft = 0xca202010,
    kVerticalLine = 0xca202015,
    kLineAbove = 0xca202020,
    kLowerToRight = 0xca202025,
    kUpperToRight = 0xca202035,
    kLowerToLeft = 0xca202040,
    kLineBelow = 0xca202050,
};

// 0x5ce149: gives the window of a connector picture its kind's id; any other picture leaves the window alone.
void __cdecl SetConnectorId(ifaces::cIGZWin *window, uint32_t imageId);

// 0x5cf3fb: gives `target` every tie `source` has. False when either is missing.
bool __cdecl CopyTies(cITSFamilyRelationship *source, cITSFamilyRelationship *target);

// 0x743492: a window's property as an unsigned number. False without the window or the property.
bool __cdecl GetWindowUint32(ifaces::cIGZWin *window, uint32_t propertyId, uint32_t *out);

// 0x5cdb65 (__thiscall on the reference): the drag-and-drop manager (cIGZWinDragAndDropManager), null without one.
ScopedRef *__fastcall AcquireDragAndDropManager(ScopedRef *ref);

// 0x5d1f49: the window's answer to the message, false without a window.
bool __stdcall DeliverMessage(ifaces::cIGZWin *window, WindowMessage *message);
// 0x5d1f61: the same for a new message with these fields.
bool __stdcall DeliverNewMessage(ifaces::cIGZWin *window, uint32_t id, uint32_t param1, uint32_t param2,
                                 uint32_t param3);

// cIGZWin::VisitChildren callbacks. The context of the first three is the rectangle around the children.
bool __cdecl UniteChildArea(cIGZWin *parent, uint32_t id, void *child, void *context); // 0x5d0cfd
bool __cdecl MoveToOrigin(cIGZWin *parent, uint32_t id, void *child, void *context);   // 0x5d12da
bool __cdecl CenterInParent(cIGZWin *parent, uint32_t id, void *child, void *context); // 0x5ce3a3
// 0x5d25f9: moves the children with the window id `context` points at to the end of the list, over their siblings.
bool __cdecl RaiseWithId(cIGZWin *parent, uint32_t id, void *child, void *context);

void Unite(cGZRect &area, const cGZRect &other); // the smallest area around both, into the first
bool Overlap(const cGZRect &a, const cGZRect &b); // by more than an edge
bool Contains(const std::list<uint32_t> &ids, uint32_t id);
void EraseFirst(std::list<uint32_t> &ids, uint32_t id); // of an id that may be there twice, or not at all

inline const cGZRect &AreaOf(ifaces::cIGZWin *window) { return *As<cGZRect>(window->GetAreaPtr()); }

// The window manager, held while this lives.
class WindowManagerRef {
public:
    WindowManagerRef() { mHolder.QueryWithIdsA(); }
    ~WindowManagerRef() noexcept(false) { mHolder.ReleaseObject(); }
    WindowManagerRef(const WindowManagerRef &) = delete;
    WindowManagerRef &operator=(const WindowManagerRef &) = delete;
    ifaces::cIGZWinMgr *operator->() const { return As<ifaces::cIGZWinMgr>(mHolder.mObject); }

private:
    ServiceQueryHolder mHolder{};
};

} // namespace family_tree
