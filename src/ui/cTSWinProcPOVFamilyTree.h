#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSNeighbor.h"
#include "ui/cITSWinProcPOVFamilyTree.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class cIGZWin;

// cTSWinProcPOVFamilyTree (0xdc bytes; class 0xecd9b4e6; RVAs 1.18.0.187): the window that shows the family of one Sim:
// two generations of ancestors above, two of descendants below, siblings to the left and the spouse to the right. A
// click on a relative's portrait makes the tree theirs. A mark shows whose family goes on outside the tree.
//   +0x00 cRZWinProc4 (the game's vtable 0xddac20, 26 slots)
//   +0x08 cITSWinProcPOVFamilyTree (0xddac8c, 6 slots)
//
// The portraits and the lines between them are laid out around (0, 0) in a window of their own, the canvas, which the
// scroll bars move about in the tree window. Sims are known here by their person data ids.
//
// Life, messages, who is in the tree and the portraits are in cTSWinProcPOVFamilyTree.size.cpp. The constructor, the
// destructor, the factory, the slot bodies and the helpers are hooked to ours, but for the bodies the linker folded with
// other classes' (docs/subsystems/ui-game.md).
class cTSWinProcPOVFamilyTree : public cRZWinProc4, public cITSWinProcPOVFamilyTree {
public:
    static constexpr uint32_t kSize = 0xdc;
    static constexpr uint32_t kOriginalVTable = 0xddac20;
    static constexpr uint32_t kOriginalFaceVTable = 0xddac8c;

    static constexpr uint32_t kPersonScript = 0x49065191;
    static constexpr int32_t kKeyEscape = 0x1b;
    static constexpr int32_t kDefaultGenerationGap = 0x2d;
    static constexpr uint32_t kGenerations = 2; // above and below the Sim
    static constexpr uint32_t kNobody = 0;
    static constexpr uint32_t kNoneChosen = 0xffffffff;

    static constexpr uint32_t kButtonClicked = 0x287259f6;  // WindowMessage::kCommand, param1
    static constexpr uint32_t kScrollBarMoved = 0x4b42dcc7; // a message id: param2 the scroll bar, param3 its value

    enum Control : uint32_t {
        kPersonFrame = 1,
        kPersonPortrait = 2,
        kPersonButton = 3, // until it has its Sim's id
        kHasMoreRelatives = 4, // on a portrait: shown when the Sim has relatives who are not in the tree
        kPersonShadow = 5,
        kHighlight = 0x0da1f074, // a portrait of its own, put over the one of the Sim whose tree it is
        kVerticalScrollBar = 0x0d29fea8,
        kHorizontalScrollBar = 0x2d29fec7,
        kCancelButton = 0xcc33de1f,
        kTitle = 0xecacd249, // its caption is a format for the Sim's name
    };

    // The connectors' pictures. A corner is named for the side it leaves a line on: "upper" ones turn from a vertical
    // line above into a horizontal one, "lower" ones from a horizontal line into a vertical one below.
    enum ConnectorImage : uint32_t {
        kUpperToLeft = 0xab202020,
        kUpperToRight = 0xab202025,
        kLowerToLeft = 0xab202030,
        kLowerToRight = 0xab202035,
        kVerticalLine = 0xab202041,
        kLineAbove = 0xab202045,
        kLineBelow = 0xab202047,
        kHalfSiblingEnd = 0xab202070, // to the right of the corner over a half sibling
    };

    using IdVector = std::vector<uint32_t>;
    // A button's handler, called with the window and the button's id. The base's member pointer: 4 bytes, as the
    // original's.
    using ButtonHandler = void (cRZWinProc4::*)(ifaces::cIGZWin *window, uint32_t buttonId);

    // One Sim of the tree (0x20 bytes; destructor 0x5d366a, assignment 0x5d3770).
    struct Person {
        cRZAutoRefCount<cITSNeighbor> mNeighbor;       // never null in the tree
        cRZAutoRefCount<cITSFamilyRelationship> mTies; // may be null
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;      // null until the Sim has a place
        uint32_t mId = kNobody;
        cGZRect mArea{}; // the window's; for one of a couple, around both and their line
    };
    using PersonMap = std::unordered_map<uint32_t, Person>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcPOVFamilyTree();                    // 0x5d3566
    ~cTSWinProcPOVFamilyTree() noexcept override; // 0x5d36cc (deleting: 0x5d37be)
    cTSWinProcPOVFamilyTree(const cTSWinProcPOVFamilyTree &) = delete;
    cTSWinProcPOVFamilyTree &operator=(const cTSWinProcPOVFamilyTree &) = delete;

    static cITSWinProcPOVFamilyTree *__cdecl Create(); // 0x5d4ab3: a new window procedure's +8 face

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5d583f
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5d4949
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x5d69bf: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x5d6ce7: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5d6ba9

    // cITSWinProcPOVFamilyTree
    cIGZWinProc *AsWinProc() override { return this; }               // folded 0x5bde30
    bool ShowPerson(uint32_t personDataId) override;                 // 0x5d5d65 (the slot is a thunk to it, 0x5d5e82)
    void SetView(cIGZUnknown *window, uint32_t personDataId) override; // 0x5d502b

    // ---- the buttons ----
    void RegisterButton(uint32_t buttonId, ButtonHandler handler); // 0x5d5d44
    // Not hooked: the original's is cTSWinProcFamilyTree's body, 0x5d100e.
    void OnCancel(ifaces::cIGZWin *window, uint32_t buttonId);

    // ---- who is in the tree ----
    void CollectPeople(); // 0x5d37e0: the chosen Sim, spouse and siblings; the layout finds the others
    // These put Sims in the tree, and their ids in `ids` if there is one. False when a Sim is no neighbour any more.
    bool AddPerson(uint32_t id, IdVector *ids);   // 0x5d390b
    bool AddSpouse(uint32_t id, IdVector *ids);   // 0x5d3a14: of someone in the tree
    bool AddSiblings(uint32_t id, IdVector *ids); // 0x5d3854: of someone in the tree
    Person *FindPerson(uint32_t id);              // 0x5d4f80: put in the tree if need be; null when that fails
    bool AreSpouses(uint32_t first, uint32_t second); // 0x5d3a94: each the other's spouse, both in the tree
    // 0x5d4ee4: leaves the id of a missing parent as it was; false without either.
    bool GetParents(uint32_t id, uint32_t *mother, uint32_t *father);
    // 0x5d4cac: the children two Sims share or, with `notShared`, those only the first has. All of the first's when
    // there is no second. False without any.
    bool CollectChildren(uint32_t first, uint32_t second, IdVector &children, bool notShared);

    // ---- the portraits ----
    void Build(); // 0x5d5e8a: draws the tree anew
    // 0x5d46f8: a new portrait in the canvas, at (x, y) unless either is -1.
    ifaces::cIGZWin *CreatePersonWindow(const Person *person, int32_t x, int32_t y);
    void FillPersonWindow(const Person *person, ifaces::cIGZWin *window); // 0x5d632f: name, id, portrait, shadow
    // 0x5d44cb: for the portrait of a dead Sim; transparent pixels stay. False when the buffer cannot be locked.
    static bool __cdecl MakeGray(cIGZBuffer *buffer);
    // cIGZWin::VisitChildren callbacks.
    static bool __cdecl GrowToHoldChild(cIGZWin *parent, uint32_t id, void *child, void *context); // 0x5d4fe0
    // 0x5d57ed: from the parent's own coordinates to those inside the parent.
    static bool __cdecl MoveIntoParent(cIGZWin *parent, uint32_t id, void *child, void *context);

    // ---- the layout (cTSWinProcPOVFamilyTreeLayout.size.cpp); each place is a window's top left ----
    void Layout(int32_t x, int32_t y); // 0x5d5059
    // 0x5d4af9: the second Sim to the right of the first, with a line under them if they are a couple. Those with a
    // window stay where they are. Answers the area of both.
    cGZRect PlaceCouple(int32_t x, int32_t y, uint32_t first, uint32_t second, bool centerFirst, bool centerSecond);
    cGZRect PlaceAncestors(int32_t x, int32_t y, uint32_t id, uint32_t generations); // 0x5d5b4a: the Sim included
    // 0x5d5884: the children of a couple (CollectChildren) and their descendants, in a row that starts at `x` and grows
    // to the right or to the left; `y` is the parents' bottom. Answers their area, at least the point (x, y).
    cGZRect PlaceDescendants(int32_t x, int32_t y, uint32_t id, uint32_t spouse, uint32_t generations, bool toRight,
                             bool notShared);

    // ---- the lines (cTSWinProcPOVFamilyTreeConnectors.size.cpp); each answers the area drawn over ----
    // 0x5d3e20: joins two portraits: from under the upper one to above the lower one, or with a line over (`above`) or
    // under two of the same height. The line leaves each at its middle, or off centre without `centerA` / `centerB`.
    cGZRect ConnectPeople(const Person *a, const Person *b, bool above, bool centerA, bool centerB);
    // 0x5d3b74: between two areas side by side, along their top or bottom edges.
    cGZRect ConnectHorizontally(const cGZRect &a, const cGZRect &b, bool above);
    cGZRect ConnectVertically(const cGZRect &a, const cGZRect &b); // 0x5d3cd0: between two areas one above the other
    // 0x5d45f3: a new bitmap window (cIGZWinBitmap) as big as the picture `imageId` that lets clicks through; asked for
    // `iid`. False without the class or the picture.
    bool CreateCornerImage(uint32_t iid, void **out, uint32_t imageId);
    // 0x5d4802: the same for a line, whose picture is stretched when the window is resized.
    bool CreateLineImage(uint32_t iid, void **out, uint32_t imageId);

    // The original's constructor leaves mTreeArea and the sizes unset; the sizes are set before they are read.
    // Unused: 0x5d502b keeps the tree window's area here, and nothing in the class reads it.
    cGZRect mTreeArea{};                                         // +0x0c
    ifaces::cIGZWin *mWindow = nullptr;                          // +0x1c: the dialog's
    ifaces::cIGZWin *mTreeWindow = nullptr;                      // +0x20: where the tree is drawn
    cRZString mTitleFormat;                                      // +0x24
    std::unordered_map<uint32_t, ButtonHandler> mButtonHandlers; // +0x44
    uint32_t mPersonDataId = kNoneChosen;                        // +0x64: whose tree it is
    IdVector mSiblings;                                          // +0x68
    IdVector mSpouses;                                           // +0x74: at most one
    cRZAutoRefCount<ifaces::cIGZWin> mCanvas;                    // +0x80
    PersonMap mPeople;                                           // +0x84
    int32_t mPersonHeight = 0;                                   // +0xa4
    int32_t mPersonWidth = 0;                                    // +0xa8
    int32_t mGenerationGap = 0;                                  // +0xac: between two rows of portraits
    // ORIGINAL-BUG: 0x5d69bf reads these two from the window's properties, and the layout (0x5d5059) shows kGenerations
    // whatever they say.
    uint32_t mAncestorLevels = 0;                                // +0xb0
    uint32_t mDescendantLevels = 0;                              // +0xb4
    cTSUIPropertyTable mProperties;                              // +0xb8: the dialog's

private:
    void CenterOnScreen();
    void ShowHighlight(ifaces::cIGZWin *highlight);
    void SetScrollRange(uint32_t scrollBarId, int32_t content, int32_t view, int32_t offset);
    void PlacePerson(Person &person, int32_t x, int32_t y);
    void PlaceSiblings(int32_t x, int32_t y);
    bool IsFullSibling(uint32_t sibling, bool hasParents, uint32_t mother, uint32_t father);
    bool ShowsAllRelatives(const Person &person) const;
    void ConnectDown(int32_t fromY, const Person &person);
    void MarkHalfSibling(const Person &person);
    cGZRect ConnectUpperToLower(const cGZRect &upper, const cGZRect &lower, bool centerUpper, bool centerLower);
    cGZRect ConnectSideBySide(const cGZRect &left, const cGZRect &right, bool above, bool centerLeft, bool centerRight);
};

static_assert(sizeof(cTSWinProcPOVFamilyTree::Person) == 0x20, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree::Person, mId) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree::Person, mArea) == 0x10, "layout");
static_assert(sizeof(cTSWinProcPOVFamilyTree::ButtonHandler) == 4, "layout");
static_assert(sizeof(cTSWinProcPOVFamilyTree) == cTSWinProcPOVFamilyTree::kSize, "size");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mTreeArea) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mWindow) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mTitleFormat) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mButtonHandlers) == 0x44, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mPersonDataId) == 0x64, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mSiblings) == 0x68, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mSpouses) == 0x74, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mCanvas) == 0x80, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mPeople) == 0x84, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mPersonHeight) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mGenerationGap) == 0xac, "layout");
static_assert(offsetof(cTSWinProcPOVFamilyTree, mProperties) == 0xb8, "layout");

extern "C" const uint8_t cTSWinProcPOVFamilyTree_Constructor; // 0x5d3566
extern "C" const uint8_t cTSWinProcPOVFamilyTree_Destructor;  // 0x5d36cc

extern "C" const OwnedVTable ts2_cTSWinProcPOVFamilyTree_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPOVFamilyTree_face_vftable;
inline const void *cTSWinProcPOVFamilyTree::OwnVTable() { return &ts2_cTSWinProcPOVFamilyTree_vftable; }
inline const void *cTSWinProcPOVFamilyTree::OwnFaceVTable() { return &ts2_cTSWinProcPOVFamilyTree_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPOVFamilyTree.cpp): `this`, or for SetView the face, in ecx. An area the
// original answers through a hidden pointer is `out`.
struct cTSWinProcPOVFamilyTreeAdapters {
    using Self = cTSWinProcPOVFamilyTree;
    using Face = cITSWinProcPOVFamilyTree;
    using Person = Self::Person;
    using IdVector = Self::IdVector;

    static void __fastcall DestructPerson(Person *person);
    static Person *__fastcall AssignPerson(Person *person, void *, const Person *other);

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall ShowPerson(Self *self, void *, uint32_t personDataId);
    static void __fastcall SetView(Face *face, void *, cIGZUnknown *window, uint32_t personDataId);
    static void __fastcall RegisterButton(Self *self, void *, uint32_t buttonId, Self::ButtonHandler handler);

    static void __fastcall CollectPeople(Self *self);
    static bool __fastcall AddPerson(Self *self, void *, uint32_t id, IdVector *ids);
    static bool __fastcall AddSpouse(Self *self, void *, uint32_t id, IdVector *ids);
    static bool __fastcall AddSiblings(Self *self, void *, uint32_t id, IdVector *ids);
    static Person *__fastcall FindPerson(Self *self, void *, uint32_t id);
    static bool __fastcall AreSpouses(Self *self, void *, uint32_t first, uint32_t second);
    static bool __fastcall GetParents(Self *self, void *, uint32_t id, uint32_t *mother, uint32_t *father);
    static bool __fastcall CollectChildren(Self *self, void *, uint32_t first, uint32_t second, IdVector *children,
                                           bool notShared);

    static void __fastcall Build(Self *self);
    static ifaces::cIGZWin *__fastcall CreatePersonWindow(Self *self, void *, const Person *person, int32_t x,
                                                          int32_t y);
    static void __fastcall FillPersonWindow(Self *self, void *, const Person *person, ifaces::cIGZWin *window);

    static void __fastcall Layout(Self *self, void *, int32_t x, int32_t y);
    static cGZRect *__fastcall PlaceCouple(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t first,
                                           uint32_t second, bool centerFirst, bool centerSecond);
    static cGZRect *__fastcall PlaceAncestors(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t id,
                                              uint32_t generations);
    static cGZRect *__fastcall PlaceDescendants(Self *self, void *, cGZRect *out, int32_t x, int32_t y, uint32_t id,
                                                uint32_t spouse, uint32_t generations, bool toRight, bool notShared);

    static cGZRect *__fastcall ConnectPeople(Self *self, void *, cGZRect *out, const Person *a, const Person *b,
                                             bool above, bool centerA, bool centerB);
    static cGZRect *__fastcall ConnectHorizontally(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                                   bool above);
    static cGZRect *__fastcall ConnectVertically(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b);
    static bool __fastcall CreateCornerImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId);
    static bool __fastcall CreateLineImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId);
};
