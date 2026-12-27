#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSFamilyRelationship.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cITSWinProcFamilyTree (iid 0xcc33787f, 11 slots): the +8 face, through which a dialog shows a family tree.
class cITSWinProcFamilyTree : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcc33787f;

    virtual cIGZWinProc *AsWinProc() = 0; // slot 3
    // Slot 4: makes this Sim the selected one; false when the tree has no such Sim.
    virtual bool Select(uint32_t id) = 0;
    // Slot 5: the Sims to show (neighbour ids), with copies of their ties. `owner` is the window told of a selection and
    // of the accepted ties; the tree is drawn in `treeWindow`, or in the dialog's own window without one.
    virtual void Init(ifaces::cIGZWin *owner, ifaces::cIGZWin *treeWindow, const std::list<uint32_t> &ids, bool center,
                      bool draggable) = 0;
    virtual void Rebuild() = 0; // slot 6: lays the tree out and draws it anew
    virtual void Clear() = 0;   // slot 7
    // Slot 8: a portrait is being dragged (or no longer is); `source`, the portrait, is disabled meanwhile.
    virtual void SetEditing(bool editing, ifaces::cIGZWin *source) = 0;
    // Slot 9: asks the player what the first Sim is to the second, and changes the ties to it.
    virtual void EditRelationship(uint32_t first, uint32_t second) = 0;
    virtual bool CanRelate(uint32_t first, uint32_t second) = 0; // slot 10
};

// cTSWinProcFamilyTree (0xa4 bytes; class 0xcc337864; RVAs 1.18.0.187): the window that shows a family as a tree of
// portraits joined by lines, where dragging one portrait onto another changes how the two are related. It works on
// copies of the Sims' ties and hands them to the neighbourhood when the player accepts.
//   +0x00 cRZWinProc4 (vtable 0xddaad8, 27 slots)
//   +0x08 cITSWinProcFamilyTree (0xddab48, 11 slots)
//
// The caller's part of the bargain: whoever a shown Sim is tied to (spouse, siblings, parents, children) is shown too
// and has the Sim in their own ties, and no Sim is their own ancestor, also not through a child's spouse. The layout
// follows ties without asking.
//
// Standalone shape: the constructor, the destructor, the factory, every slot body of the class's own and its helpers are
// hooked to ours. Bodies the linker folded with other classes' are written here and not hooked
// (docs/subsystems/ui-game.md).
class cTSWinProcFamilyTree : public cRZWinProc4, public cITSWinProcFamilyTree {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xddaad8;
    static constexpr uint32_t kOriginalFaceVTable = 0xddab48;

    static constexpr uint32_t kPersonScript = 0xcb980e67;
    static constexpr uint32_t kRelationScript = 0x2c054ef3;
    static constexpr uint32_t kPersonIdProperty = 0x0db661d9; // on a portrait's button
    static constexpr int32_t kKeyEscape = 0x1b;
    static constexpr int32_t kGenerationGap = 0x25; // between two rows of portraits
    static constexpr int32_t kBandStep = 7;         // between two horizontal lines that would touch
    static constexpr uint32_t kNobody = 0xffffffff;

    // The commands (WindowMessage::kCommand, param1).
    enum Command : uint32_t {
        kButtonClicked = 0x287259f6,
        kRebuildTree = 0x8e1e4027,
        kSimSelected = 0x8c33a412, // to the owner: param2 the Sim
        kTiesAccepted = 0xcc33e021, // to the owner: param2 the tree's face
    };

    enum Control : uint32_t {
        kPersonFrame = 1,
        kPersonPortrait = 2,
        kPersonButton = 3,
        kBackground = 0x0bf9cb8a, // stretched over the whole screen
        kAcceptButton = 0xcc33de0b,
        kCancelButton = 0xcc33de1f,
    };

    using IdList = std::list<uint32_t>;
    // A button's handler, called with the window and the button's id. The base's member pointer: 4 bytes, as the
    // original's.
    using ButtonHandler = void (cRZWinProc4::*)(ifaces::cIGZWin *window, uint32_t buttonId);

    // One Sim of the tree (0x5c bytes).
    struct Person {
        Person() {}                             // 0x5cdca7
        ~Person() {}                            // 0x5cde4e
        Person(const Person &) = delete;
        Person &operator=(const Person &other); // 0x5cdec0

        uint32_t mId = kNobody;
        int32_t mAge = 0;
        int32_t mGender = 0;
        uint32_t mSpecies = 0;                         // cITSNeighbor::GetSpeciesMask
        cRZString mName;                               // +0x10
        cRZAutoRefCount<cIGZBuffer> mPortrait;         // +0x30
        cRZAutoRefCount<cITSFamilyRelationship> mTies; // +0x34: this window's copy
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;      // +0x38: null until the Sim has a place
        cGZRect mSiblingsArea{};                       // +0x3c: around the Sim and siblings, with their line
        cGZRect mCoupleArea{};                         // +0x4c: around the Sim and spouse, with their line
    };
    using PersonMap = std::unordered_map<uint32_t, Person>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcFamilyTree();                    // 0x5cdba9
    ~cTSWinProcFamilyTree() noexcept override; // 0x5cdd7e (deleting: 0x5cdf3d)
    cTSWinProcFamilyTree(const cTSWinProcFamilyTree &) = delete;
    cTSWinProcFamilyTree &operator=(const cTSWinProcFamilyTree &) = delete;

    static cITSWinProcFamilyTree *__cdecl Create(); // 0x5d0f28: a new window procedure's +8 face

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5d1312
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5cfc0d
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x5d2a76: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x5d330d: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x5d327b

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5d3157
    virtual bool IsEditing() { return mEditing; }                                // slot 26, 0x5d0f6e (4 bytes: no hook)

    // cITSWinProcFamilyTree
    cIGZWinProc *AsWinProc() override { return this; } // folded 0x5bde30
    bool Select(uint32_t id) override;                 // 0x5d1f1a (the slot is a thunk to it, 0x5d1f8f)
    void Init(ifaces::cIGZWin *owner, ifaces::cIGZWin *treeWindow, const IdList &ids, bool center,
              bool draggable) override;                                 // 0x5d10f9
    void Rebuild() override;                                            // 0x5d2023
    void Clear() override;                                              // 0x5d1f0e
    void SetEditing(bool editing, ifaces::cIGZWin *source) override;    // 0x5d2001
    void EditRelationship(uint32_t first, uint32_t second) override;    // 0x5d15f2
    bool CanRelate(uint32_t first, uint32_t second) override;           // 0x5ce328

    // ---- the buttons ----
    void RegisterButton(uint32_t buttonId, ButtonHandler handler); // 0x5d1ea7
    void OnAccept(ifaces::cIGZWin *window, uint32_t buttonId);     // 0x5d101d
    // 0x5d100e: not hooked, cTSWinProcPOVFamilyTree has the same body.
    void OnCancel(ifaces::cIGZWin *window, uint32_t buttonId);

    // ---- the ties (cTSWinProcFamilyTreeTies.cpp) ----
    Person *FindPerson(uint32_t id);                    // 0x5d0fb3: null when the tree does not have the Sim
    Person *FindTied(uint32_t id, FamilyTieType type);  // 0x5d0f72: the first Sim tied to `id` like that
    uint32_t GetSpouseId(uint32_t id);                  // 0x5d0fe0: kNobody without one
    int32_t CountChildren(uint32_t id);                 // 0x5d1086
    void RemoveAllTies(uint32_t id);                    // 0x5d1ec8
    // 0x5ce0d5: how `second` has `first` in their ties. False unless each has the other.
    bool GetTieBetween(uint32_t first, uint32_t second, uint16_t *type);

    // ---- the layout (cTSWinProcFamilyTreeLayout.cpp) ----
    // 0x5cf62b: a new portrait window in the tree window, at (x, y) unless either is -1.
    ifaces::cIGZWin *CreatePersonWindow(const Person &person, int32_t x, int32_t y);
    // 0x5d0d4a: the Sim of the list to place next: with `rootsFirst`, one with no parents in the tree.
    uint32_t PickNext(const IdList &ids, bool rootsFirst);
    bool HasPlacedRelative(uint32_t id); // 0x5d0be7: no parents here, but a spouse, sibling or child with a window
    // These place Sims that have no window yet and answer the area taken up, at least the point (x, y).
    cGZRect PlacePerson(uint32_t id, int32_t x, int32_t y);                  // 0x5d1357: with spouse and descendants
    cGZRect PlaceSpouse(uint32_t id, int32_t x, int32_t y);                  // 0x5cdf81: the spouse of `id`
    cGZRect PlaceRow(int32_t x, int32_t y, const SimIdVector &ids);          // 0x5d1492: side by side
    void CollectDescendants(uint32_t id, IdList &out, bool withSpouse);      // 0x5ce1a2
    cGZRect GetSubtreeArea(uint32_t id, bool withSpouse);                    // 0x5cfae0
    // 0x5ce6cf: moves a Sim (and descendants) left over free space, no further than `minX`; whether anyone moved.
    bool CompactLeft(int32_t minX, uint32_t id, bool withDescendants);
    bool CompactFamilyLeft(uint32_t id); // 0x5ce410: the same for a whole family, siblings included

    // ---- the lines (cTSWinProcFamilyTreeConnectors.cpp); each answers the area drawn over ----
    cGZRect ConnectSiblings(); // 0x5d08f2
    cGZRect ConnectCouples();  // 0x5d074d (answers an empty area)
    cGZRect ConnectParents();  // 0x5d04d7
    // 0x5ce9f0: joins two areas: from under the upper one to above the lower one, or with a line over (`above`) or under
    // two of the same height. The line leaves each area at its middle, or off centre without `centerA` / `centerB`.
    cGZRect ConnectAreas(const cGZRect &a, const cGZRect &b, bool above, bool centerA, bool centerB);
    // 0x5cf135: a line between two areas, along their top or bottom edges; `measureOnly` leaves it out of the window.
    cGZRect ConnectHorizontally(const cGZRect &a, const cGZRect &b, bool above, bool measureOnly);
    cGZRect ConnectVertically(const cGZRect &a, const cGZRect &b); // 0x5cf2b0
    // 0x5cf513: a new bitmap window (cIGZWinBitmap) as big as the picture `imageId` (family_tree::ConnectorImage), that
    // lets clicks through; asked for `iid`. False without the class or the picture.
    bool CreateCornerImage(uint32_t iid, void **out, uint32_t imageId);
    // 0x5cf986: the same for a line, whose picture is stretched when the window is resized.
    bool CreateLineImage(uint32_t iid, void **out, uint32_t imageId);

    // ---- the drag and drop messages of the portraits (cTSWinDragAndDropMessageFilter handlers; context: the tree) ---
    using DragMessage = cTSWinDragAndDropMessageFilter::Message;
    static bool __cdecl OnDragStarted(void *window, DragMessage *message, void *context);  // 0x5d0235
    static bool __cdecl OnDragDropped(void *window, DragMessage *message, void *context);  // 0x5cff7f
    static bool __cdecl OnDragCanceled(void *window, DragMessage *message, void *context); // 0x5cff60
    static bool __cdecl OnDragMoved(void *window, DragMessage *message, void *context);    // folded: true
    static bool __cdecl OnDragEntered(void *window, DragMessage *message, void *context);  // 0x5d001b
    static bool __cdecl OnDragExited(void *window, DragMessage *message, void *context);   // 0x5d00ed
    static bool __cdecl OnMouseOver(void *window, DragMessage *message, void *context);    // 0x5d017f

    // The original's constructor leaves mTreeArea and the portrait size unset; both are set before they are read.
    cGZRect mTreeArea{};                                           // +0x0c
    ifaces::cIGZWin *mWindow = nullptr;                            // +0x1c: the dialog's
    ifaces::cIGZWin *mTreeWindow = nullptr;                        // +0x20
    ifaces::cIGZWin *mOwner = nullptr;                             // +0x24
    // Unused: built and destroyed (0x5cdba9, 0x5cdd7e), and nothing in the class reads or writes it.
    cRZString mUnidentifiedText;                                   // +0x28
    std::unordered_map<uint32_t, ButtonHandler> mButtonHandlers;   // +0x48
    bool mCenter = true;                                           // +0x68: the tree in the middle of its window
    bool mDraggable = true;                                        // +0x69
    bool mFitWindow = false;                                       // +0x6a: the windows grow with the tree
    bool mEditing = false;                                         // +0x6b
    uint32_t mSelected = kNobody;                                  // +0x6c
    PersonMap mPeople;                                             // +0x70
    std::list<cGZRect> mBands;                                     // +0x90: the horizontal lines drawn so far
    int32_t mPersonHeight = 0;                                     // +0x98
    int32_t mPersonWidth = 0;                                      // +0x9c
    cRZAutoRefCount<cTSWinDragAndDropMessageFilter> mDragFilter;   // +0xa0

private:
    void CenterOnScreen();
    void GrowWithTree(const cGZRect &area);
    void PlaceFamilies(IdList &unplaced);
    void FinishWindow();
    void ShowPortrait(ifaces::cIGZWin *window, cIGZBuffer *portrait);
    bool GoesBefore(const Person &candidate, const Person &best, bool rootsFirst);
    bool HasParent(uint32_t id);
    bool JoinsFamilyOf(const Person &spouse, const Person &person);
    int32_t GetParentLeft(const Person &descendant, const Person &ancestor);
    cGZRect GetFamilyArea(const Person &person);
    void MoveLeft(const Person &person, const IdList &others, int32_t distance);
    cGZRect ConnectUpperToLower(const cGZRect &upper, const cGZRect &lower, bool centerUpper, bool centerLower);
    cGZRect ConnectSideBySide(const cGZRect &left, const cGZRect &right, bool above, bool centerLeft, bool centerRight);
    bool CrossesBand(const cGZRect &line) const;
    uint32_t RunRelationDialog(cIGZWinProc *dialog, ifaces::cIGZWin *window);
    void ApplyRelation(uint32_t relation, Person &first, Person &second);
    bool JoinParentsOf(uint32_t sibling, Person &child);
    void MakeSibling(Person &first, Person &second);
    void MakeSpouse(Person &first, Person &second);
    void MakeChild(Person &first, Person &second);
    void MakeParent(Person &first, Person &second);
};

static_assert(sizeof(cTSWinProcFamilyTree::Person) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcFamilyTree::Person, mName) == 0x10, "layout");
static_assert(offsetof(cTSWinProcFamilyTree::Person, mPortrait) == 0x30, "layout");
static_assert(offsetof(cTSWinProcFamilyTree::Person, mWindow) == 0x38, "layout");
static_assert(offsetof(cTSWinProcFamilyTree::Person, mCoupleArea) == 0x4c, "layout");
static_assert(sizeof(cTSWinProcFamilyTree::ButtonHandler) == 4, "layout");
static_assert(sizeof(cTSWinProcFamilyTree) == cTSWinProcFamilyTree::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyTree, mTreeArea) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mWindow) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mUnidentifiedText) == 0x28, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mButtonHandlers) == 0x48, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mCenter) == 0x68, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mSelected) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mPeople) == 0x70, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mBands) == 0x90, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mPersonHeight) == 0x98, "layout");
static_assert(offsetof(cTSWinProcFamilyTree, mDragFilter) == 0xa0, "layout");

extern "C" const uint8_t cTSWinProcFamilyTree_Constructor;        // 0x5cdba9
extern "C" const uint8_t cTSWinProcFamilyTree_Destructor;         // 0x5cdd7e

extern "C" const OwnedVTable ts2_cTSWinProcFamilyTree_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyTree_face_vftable;
inline const void *cTSWinProcFamilyTree::OwnVTable() { return &ts2_cTSWinProcFamilyTree_vftable; }
inline const void *cTSWinProcFamilyTree::OwnFaceVTable() { return &ts2_cTSWinProcFamilyTree_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcFamilyTree.cpp): `this`, or for the face's slots that face, in ecx. An area
// the original answers through a hidden pointer is `out`.
struct cTSWinProcFamilyTreeAdapters {
    using Self = cTSWinProcFamilyTree;
    using Face = cITSWinProcFamilyTree;
    using Person = Self::Person;
    using IdList = Self::IdList;

    static Person *__fastcall ConstructPerson(void *memory);
    static void __fastcall DestructPerson(Person *person);
    static Person *__fastcall AssignPerson(Person *person, void *, const Person *other);

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);

    static void __fastcall Init(Face *face, void *, ifaces::cIGZWin *owner, ifaces::cIGZWin *treeWindow,
                                const IdList *ids, bool center, bool draggable);
    static void __fastcall Rebuild(Face *face);
    static void __fastcall Clear(Face *face);
    static void __fastcall SetEditing(Face *face, void *, bool editing, ifaces::cIGZWin *source);
    static void __fastcall EditRelationship(Face *face, void *, uint32_t first, uint32_t second);
    static bool __fastcall CanRelate(Face *face, void *, uint32_t first, uint32_t second);

    static bool __fastcall Select(Self *self, void *, uint32_t id);
    static void __fastcall RegisterButton(Self *self, void *, uint32_t buttonId, Self::ButtonHandler handler);
    static void __fastcall OnAccept(Self *self, void *, ifaces::cIGZWin *window, uint32_t buttonId);

    static Person *__fastcall FindPerson(Self *self, void *, uint32_t id);
    static Person *__fastcall FindTied(Self *self, void *, uint32_t id, FamilyTieType type);
    static uint32_t __fastcall GetSpouseId(Self *self, void *, uint32_t id);
    static int32_t __fastcall CountChildren(Self *self, void *, uint32_t id);
    static void __fastcall RemoveAllTies(Self *self, void *, uint32_t id);
    static bool __fastcall GetTieBetween(Self *self, void *, uint32_t first, uint32_t second, uint16_t *type);

    static ifaces::cIGZWin *__fastcall CreatePersonWindow(Self *self, void *, const Person *person, int32_t x,
                                                          int32_t y);
    static uint32_t __fastcall PickNext(Self *self, void *, const IdList *ids, bool rootsFirst);
    static bool __fastcall HasPlacedRelative(Self *self, void *, uint32_t id);
    static cGZRect *__fastcall PlacePerson(Self *self, void *, cGZRect *out, uint32_t id, int32_t x, int32_t y);
    static cGZRect *__fastcall PlaceSpouse(Self *self, void *, cGZRect *out, uint32_t id, int32_t x, int32_t y);
    static cGZRect *__fastcall PlaceRow(Self *self, void *, cGZRect *out, int32_t x, int32_t y, const SimIdVector *ids);
    static void __fastcall CollectDescendants(Self *self, void *, uint32_t id, IdList *out, bool withSpouse);
    static cGZRect *__fastcall GetSubtreeArea(Self *self, void *, cGZRect *out, uint32_t id, bool withSpouse);
    static bool __fastcall CompactLeft(Self *self, void *, int32_t minX, uint32_t id, bool withDescendants);
    static bool __fastcall CompactFamilyLeft(Self *self, void *, uint32_t id);

    static cGZRect *__fastcall ConnectSiblings(Self *self, void *, cGZRect *out);
    static cGZRect *__fastcall ConnectCouples(Self *self, void *, cGZRect *out);
    static cGZRect *__fastcall ConnectParents(Self *self, void *, cGZRect *out);
    static cGZRect *__fastcall ConnectAreas(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                            bool above, bool centerA, bool centerB);
    static cGZRect *__fastcall ConnectHorizontally(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b,
                                                   bool above, bool measureOnly);
    static cGZRect *__fastcall ConnectVertically(Self *self, void *, cGZRect *out, const cGZRect *a, const cGZRect *b);
    static bool __fastcall CreateCornerImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId);
    static bool __fastcall CreateLineImage(Self *self, void *, uint32_t iid, void **out, uint32_t imageId);
};
