#pragma once
// cTSUIThumbnailFactoryFamily: the family pictures of the neighbourhood and the family bin. The scene is the
// "casNeighborhoodPose" backdrop with a copy of every member in it. Ten "simMark" nodes of the backdrop are the spots;
// who stands where, and in which pose, follows from the family tree: couples stand together, babies and toddlers are
// held, the rest take what is left. RVAs are 1.18.0.187.
//
// It also listens for messages: the picture is made anew when the lot is saved, and forgotten when a family is made or
// deleted. The COM director's factory (class 0x2c3ce109) is hooked and is the only creator, so nothing reaches the
// game's own tables.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/MessageIdSet.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <set>
#include <span>
#include <unordered_map>
#include <utility>

class cITSNeighbor;
namespace nGZSceneGraph {
class cILightRefNode;
class cIShapeRefNode;
}

class cTSUIThumbnailFactoryFamily : public cTSUIThumbnailFactorySceneBased, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1b0;
    static constexpr uint32_t kFaceOffset = 0x10; // cITSUIThumbnailFactory
    static constexpr uint32_t kOriginalVTable = 0xdf4128;
    static constexpr uint32_t kOriginalFactoryVTable = 0xdf41b8;
    static constexpr uint32_t kOriginalMessageVTable = 0xdf41e4;
    static constexpr uint32_t kClassId = 0x2c3ce109;

    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static const void *OwnMessageVTable();

    static cITSUIThumbnailFactory *__cdecl Create(); // 0x730850: the COM director's factory

    // cITSNeighbor::GetLifeStage.
    enum LifeStage : int32_t {
        kAdult = 0,
        kChild = 1,
        kToddler = 2,
        kTeen = 3,
        kElder = 4,
        kLargeDog = 5, // the first of the pets
        kLargeDogElder = 6,
        kSmallDog = 7,
        kSmallDogElder = 8,
        kCat = 9,
        kCatElder = 10,
        kPuppy = 11,
        kKitten = 12, // the last of the pets
        kBaby = 13,
        kLifeStageCount = 14,
        kYoungAdult = 14, // counts as an adult here
    };

    // A member of the family in the scene: the model, copied from the sim's outfit, and the queue that animates it.
    struct cPerson {
        cPerson() = default;
        cPerson(cITSNeighbor *neighbor, nGZSceneGraph::cITransformNode *transform,
                nGZSceneGraph::cICompositionTreeNode *model, nGZSceneDBAnim::cIChoreoQueue *queue); // 0x72ef4e
        cPerson(const cPerson &) = default;
        cPerson &operator=(const cPerson &other); // 0x72f39c
        ~cPerson();                               // 0x72f1fa

        int32_t GetAge() const; // 0x730b01: the LifeStage, a young adult's as an adult's
        bool HasPose() const { return !mPose.IsEmpty(); }

        cRZAutoRefCount<nGZSceneGraph::cITransformNode> mTransform;   // +0x00: the model's parent, moved to the spot
        cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mModel; // +0x04
        cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> mQueue;        // +0x08
        cRZAutoRefCount<cITSNeighbor> mNeighbor;                      // +0x0c
        bool mInUnit = false;                                         // +0x10
        uint32_t mSpot = 0;                                           // +0x14: 1 to 10; 0 while there is none
        cRZString mPose;                                              // +0x18: the animation; empty while not chosen
        bool mDisgruntled = false;                                    // +0x38: unhappy with who is next to them
    };

    // Relatives, by the family tree: the parents and everybody else, sorted by life stage. The sets hold the parents too.
    struct cFamilyUnit {
        cPerson *mParents[2] = {};
        std::set<cPerson *> mByAge[kLifeStageCount]; // +0x08
    };

    cTSUIThumbnailFactoryFamily();                    // 0x72f046
    ~cTSUIThumbnailFactoryFamily() noexcept override; // 0x72f2c9; slot 7 the deleting destructor 0x72f487

    // ---- cIGZUnknown (all three faces) ----
    bool QueryInterface(uint32_t riid, void **out) override
    {
        return cTSUIThumbnailFactorySceneBased::QueryInterface(riid, out); // does not answer the message target's id
    }
    uint32_t AddRef() override { return cTSUIThumbnailFactorySceneBased::AddRef(); }
    uint32_t Release() override { return cTSUIThumbnailFactorySceneBased::Release(); }

    // ---- cTSUIThumbnailFactorySceneBased ----
    // Slot 12 (0x73199b): the scene with the members of the family. The second argument is not used.
    bool AddSubject(uint32_t familyId, uint32_t resource) override;
    bool UpdateAnimation() override;                    // slot 28 (0x72f95b): with the eyes looking straight ahead
    uint32_t GetRenderType() override { return 0xd; }   // slot 34 (0x731e63)

    // ---- cITSUIThumbnailFactory (+0x10) ----
    bool Init() override;     // slot 4 (0x730bf8)
    bool Shutdown() override; // slot 5 (0x731e2d)

    // ---- cIGZMessageTarget2 (+0x70) ----
    bool DoMessage(void *message) override; // slot 3 (0x72fcff)

private:
    using PersonMap = std::unordered_map<uint16_t, cPerson>; // by neighbour id
    using Couple = std::pair<cPerson *, cPerson *>;
    using Babies = std::set<cPerson *>;

    // Who the backdrop's free spots are kept for.
    enum SpotKind : uint32_t { kCoupleSpots, kAdultSpots, kChildSpots, kPetSpots, kSpotKindCount };

    void Clear(); // 0x72f975: forgets the people and everything about them

    // ---- the scene ----
    void LoadBackdrop();
    bool AddPerson(cITSNeighbor *neighbor); // 0x72f4cf: false when there is no model for the sim
    // The ground the people's shadow falls on, and (when `posed`) the shadow.
    void AddShadow(nGZSceneGraph::cIShapeRefNode &holder, bool posed);
    void AddGround(nGZSceneGraph::cIShapeRefNode &holder, nGZSceneGraph::cILightRefNode *shadow);

    // ---- who belongs together ----
    cPerson *FindPerson(uint16_t id);
    cFamilyUnit *FindUnit(uint16_t id);
    void BuildUnits();                  // 0x7313c9
    void AddUnits(int32_t age);         // 0x731708: one for each person of the age who is in none yet
    // 0x7314f3: the unit of the sim, made when there is none, with all relatives of the sim that are in the scene.
    void AddUnit(uint16_t id);
    void AddRelative(uint16_t id, cFamilyUnit *unit);          // and that one's relatives
    cFamilyUnit *NewUnit();                                    // 0x72f9da
    bool AddToUnit(cPerson *person, cFamilyUnit *unit);        // 0x72f8ee: false when the person is in one
    void FindCouples();                                        // 0x73067a
    void AddCouple(cPerson *first, cPerson *second);           // 0x72f4a9

    // ---- who stands where ----
    uint32_t CountAdults() const;                              // 0x730896: teens and elders too
    uint32_t CountChildren() const;                            // 0x7309c0: toddlers too, not babies
    uint32_t CountPets() const;                                // 0x730aeb
    void ReserveSpots();                                       // 0x730c22: shares out the spots
    // The first free ones of `order`, up to `count`; how many there were.
    uint32_t ReserveFreeSpots(SpotKind kind, uint32_t count, std::span<const uint32_t> order);
    bool IsSpotFree(uint32_t spot) const;                      // 0x730e77
    uint32_t TakePetSpot();                                    // 0x730f5f: a pet moves to the back for a child; or 0
    uint32_t TakeSpot(SpotKind kind);                          // 0x730a92: 0 when none is left
    void AssignSpot(cPerson *person);                          // 0x730422
    void AssignCoupleSpots(cPerson *first, cPerson *second);   // 0x7303eb
    bool IsAnyoneAt(uint32_t spot) const;                      // 0x730ee3

    // ---- the poses ----
    void PoseEveryone();                                       // 0x730f07
    void AssignSpots();                                        // 0x73046e: with the poses of those who touch each other
    void AssignHolders(cFamilyUnit &unit);
    void HoldToddler(cFamilyUnit &unit, cPerson *toddler);
    // 0x730fed: shares the babies out to be held by one or two people.
    void HoldBabies(cPerson *first, cPerson *second, const Babies &babies);
    // 0x730b1b: one or two little ones, held where `holder` stands; one is on the right arm when `rightArm`.
    void HoldChildren(cPerson *holder, cPerson *first, cPerson *second, bool rightArm);
    void PoseCouple(cPerson *first, cPerson *second);          // 0x72febb
    // What the pose of a couple is called, for the one on `side` (0 the first): 0x7308a9 one of two for people who stand
    // close, 0x7309cd the one for the first one's spot.
    static cRZString ClosePose(uint32_t which, uint32_t side);
    static cRZString SidePose(uint32_t firstSpot, uint32_t side, bool disgruntled);
    void CheckCouple(cPerson *first, cPerson *second);         // 0x72fa59: whether each is in love with the other
    void CheckParents(cPerson *person);                        // 0x72fb47: whether the person gets on with them
    void ChoosePose(cPerson *person);                          // 0x7300d0: for one who has none yet
    void PlacePerson(cPerson *person);                         // 0x73116e
    const char *ChooseCamera() const;                          // 0x730948

    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mBackdrop; // +0x74: kept from picture to picture
    MessageIdSet mMessageIds;                                        // +0x78
    PersonMap mPeople;                                               // +0x80
    std::list<cPerson *> mByAge[kLifeStageCount];                    // +0xa0
    std::list<Couple> mCouples;                                      // +0x110
    std::list<cFamilyUnit> mUnits;                                   // +0x118
    std::unordered_map<uint16_t, cFamilyUnit *> mUnitOf;             // +0x120: by neighbour id
    std::deque<uint32_t> mFreeSpots[kSpotKindCount];                 // +0x140
    // unused: only the constructor (0x72f046) and the destructor (0x72f2c9) touch it
    cRZString mUnidentified190;

    friend struct cTSUIThumbnailFactoryFamilyLayout;
    friend struct cTSUIThumbnailFactoryFamilyTestAccess; // the differential tests read the members
};
static_assert(sizeof(cTSUIThumbnailFactoryFamily::cPerson) == 0x3c, "cPerson: 0x3c bytes");
static_assert(sizeof(cTSUIThumbnailFactoryFamily::cFamilyUnit) == 0x78, "cFamilyUnit: 0x78 bytes");
static_assert(sizeof(cTSUIThumbnailFactoryFamily) == cTSUIThumbnailFactoryFamily::kSize, "size");
struct cTSUIThumbnailFactoryFamilyLayout {
    using Person = cTSUIThumbnailFactoryFamily::cPerson;
    static_assert(offsetof(Person, mNeighbor) == 0x0c && offsetof(Person, mInUnit) == 0x10, "layout");
    static_assert(offsetof(Person, mSpot) == 0x14 && offsetof(Person, mPose) == 0x18, "layout");
    static_assert(offsetof(Person, mDisgruntled) == 0x38, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mBackdrop) == 0x74, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mMessageIds) == 0x78, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mPeople) == 0x80, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mByAge) == 0xa0, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mCouples) == 0x110, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mUnits) == 0x118, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mUnitOf) == 0x120, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mFreeSpots) == 0x140, "layout");
    static_assert(offsetof(cTSUIThumbnailFactoryFamily, mUnidentified190) == 0x190, "layout");
};

// 0x73174f: every pair of eyes in the tree under `root` looks straight ahead, unstretched. Nothing for a null root.
void __stdcall ResetEyes(nGZSceneGraph::cICompositionTreeNode *root);

// 0xb421b0: the three numbers that `text`, an expression of the command parser, stands for. False, and `out` as it was,
// when it is anything else.
bool __cdecl ParseVector3(const char *text, float *out);

extern "C" const uint8_t cTSUIThumbnailFactoryFamily_Constructor; // 0x72f046
extern "C" const uint8_t cTSUIThumbnailFactoryFamily_Destructor;  // 0x72f2c9

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryFamily_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryFamily_factory_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryFamily_message_vftable;
inline const void *cTSUIThumbnailFactoryFamily::OwnVTable() { return &ts2_cTSUIThumbnailFactoryFamily_vftable; }
inline const void *cTSUIThumbnailFactoryFamily::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactoryFamily_factory_vftable;
}
inline const void *cTSUIThumbnailFactoryFamily::OwnMessageVTable()
{
    return &ts2_cTSUIThumbnailFactoryFamily_message_vftable;
}
