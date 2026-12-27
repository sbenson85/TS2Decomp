#pragma once
#include "game/owned.h"
#include "gz/cGZMessageServer.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/cITSInteractionContainer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZMessage2Standard;
class cIGZString;
class cIGZUnknownList;
class cITSInteraction;
class cITSNeighbor;
class cITSObject;
class cITSPerson;

// cITSUIBridge (iid 0x1ab66099, slots 3 to 20): what the user interface asks of the running game, and how it tells the
// game's windows of a change. TSGlobals()->GetUIBridge() holds the only one.
class cITSUIBridge : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1ab66099;

    // The changes the windows are told of. Each goes out as a message with an id of its own (kCommandMessages in the
    // .cpp file); the names say what in the game sends it.
    enum Command : uint32_t {
        kGameSpeedChanged = 0x08cea748,
        kPersonSelected = 0x4d1bd97b,
        kPersonInfoChanged = 0x6c4f28a2,        // the selected Sim's person data
        kMoodChanged = 0x0ddeafa2,              // the selected Sim's
        kAspirationScoreChanged = 0xeda61371,   // the selected Sim's, as the next four
        kRewardPointsChanged = 0xadac8d22,
        kInfluenceChanged = 0xce938ff8,
        // the career rewards: posted when a career reward's token moves (0x7782e6)
        kCareerRewardsChanged = 0x0db8735e,
        kInventoryLayoutChanged = 0x2f5d1e51,   // the inventory panels lay themselves out anew
        kWantSlotCountChanged = 0xcea98f8d,     // argument 1: the Sim's neighbour id, as in the next four
        kValue48Changed = 0xcea98f92,
        kWantChanged = 0x0d950c88,              // argument 2: the slot
        kFearChanged = 0x0d950c8c,              // argument 2: the slot
        kWantsAndFearsChanged = 0x2d926b24,
        kSelectedPersonChanged = 0xe8cea74c,    // argument 1: the neighbour id of the Sim now selected
        kSelectableSimsChanged = 0xed7fa1df,    // the family's selectable Sims: the Sim chooser lists them again
        kAgeChanged = 0x326eea86,               // the live mode panels show the Sim's age anew
        kLifetimeScoreChanged = 0x1416002d,     // the lifetime aspiration score
        // Ten that 0x616cb4 sends together when another Sim is selected. Each is named for the windows that act on it.
        kRefreshMood = 0x08cea72f,
        kRefreshSkills = 0x08cea744,
        kRefreshCareer = 0x68cea755,
        kRefreshTraits = 0xc8cea757,
        kRefreshRelationships = 0xc8cea759,
        kRefreshReputation = 0x1566035a,
        kRefreshInterests = 0x2c4489c8,
        kRefreshEnthusiasm = 0xd3de9b29,
        kRefreshBodyShape = 0x6e1797f8,
        kRefreshSatisfaction = 0x7533fd56,
    };
    // GetSimSpeed's answers.
    enum SimSpeed : int32_t { kPaused = 0, kNormalSpeed = 1, kFastSpeed = 2, kFastestSpeed = 3 };

    virtual bool Init() = 0;                                             // slot 3
    virtual void Shutdown() = 0;                                         // slot 4
    // Slot 5: tells the windows of `command`, now or with the queue's next turn. Nothing for a command it does not know.
    virtual void SendCommand(uint32_t command, uint32_t argument1, uint32_t argument2, bool post) = 0;
    // Slot 6: the interaction's actor (the selected Sim for one without its own) queues it, and the queue shows it.
    virtual void DoInteraction(cITSInteraction *interaction) = 0;
    virtual int32_t GetSimSpeed() = 0;                                   // slot 7
    virtual bool SelectPerson(uint32_t objectId) = 0;                    // slot 8: false for a Sim the player cannot control
    virtual cITSPerson *GetSelectedPerson() = 0;                         // slot 9
    virtual bool ListPersonsOnLot(cIGZUnknownList *out) = 0;             // slot 10: false for none
    virtual cITSPerson *FindPerson(uint32_t objectId) = 0;               // slot 11
    // Slot 12: a cITSUIBridgeRelationshipInfo for each Sim the person knows. False without a list or a neighbour.
    virtual bool ListRelationships(cITSPerson *person, cIGZUnknownList *out) = 0;
    // Slot 13: what `neighbor` thinks of `other`.
    virtual bool GetRelationshipInfo(cITSNeighbor *neighbor, cITSNeighbor *other, uint32_t iid, void **out) = 0;
    // Slot 14: the Sims the person has met who are no friends yet.
    virtual int32_t CountAcquaintances(cITSPerson *person) = 0;
    virtual int32_t ListFamilyOnLot(cIGZUnknownList *out) = 0;           // slot 15: adds the members, answers how many
    // Slot 16: a new container with what the person can do with the object, the cheats' interactions too.
    virtual bool CreateInteractions(cITSPerson *person, cITSObject *stackObject, uint32_t iid, void **out) = 0;
    // Slot 17: the same into a container of the caller's, without the cheats.
    virtual bool ListInteractions(cITSPerson *person, cITSObject *stackObject, cITSInteractionContainer *out) = 0;
    virtual bool HasInteractions(cITSPerson *person, cITSObject *stackObject) = 0; // slot 18
    virtual ~cITSUIBridge() = default;                                   // slot 19
    virtual bool GetZodiacSignName(cITSNeighbor *neighbor, cIGZString *out) = 0; // slot 20
};

// cTSUIBridge (0x18 bytes; RVAs 1.18.0.187): cITSUIBridge (the game's vtable 0xde1954) and cIGZMessageTarget2 (0xde19ac
// at +4), which turns the game's messages into the windows' commands.
class cTSUIBridge : public cITSUIBridge, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xde1954;
    static constexpr uint32_t kOriginalTargetVTable = 0xde19ac;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    static const void *OwnVTable();
    static const void *OwnTargetVTable();

    cTSUIBridge();                    // 0x616633
    ~cTSUIBridge() noexcept override; // 0x6167a9 (deleting: 0x61681f)
    cTSUIBridge(const cTSUIBridge &) = delete;
    cTSUIBridge &operator=(const cTSUIBridge &) = delete;

    static cITSUIBridge *__cdecl Create(); // 0x61757c: the UI director's class factory

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6180d3
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;                             // 0x618149

    bool Init() override;                                                                           // 0x617902
    void Shutdown() override;                                                                       // 0x6181f6
    void SendCommand(uint32_t command, uint32_t argument1, uint32_t argument2, bool post) override; // 0x617bfa
    void DoInteraction(cITSInteraction *interaction) override;                                      // 0x618009
    int32_t GetSimSpeed() override;                                                                 // 0x61825c
    bool SelectPerson(uint32_t objectId) override;                                                  // 0x6181ad
    cITSPerson *GetSelectedPerson() override;                                                       // 0x6178b7
    bool ListPersonsOnLot(cIGZUnknownList *out) override;                                           // 0x617859
    cITSPerson *FindPerson(uint32_t objectId) override;                                             // 0x617755
    bool ListRelationships(cITSPerson *person, cIGZUnknownList *out) override;                      // 0x617772
    bool GetRelationshipInfo(cITSNeighbor *neighbor, cITSNeighbor *other, uint32_t iid, void **out) override; // 0x616c34
    int32_t CountAcquaintances(cITSPerson *person) override;                                        // 0x61764a
    int32_t ListFamilyOnLot(cIGZUnknownList *out) override;                                         // 0x616860
    bool CreateInteractions(cITSPerson *person, cITSObject *stackObject, uint32_t iid, void **out) override; // 0x616a2d
    bool ListInteractions(cITSPerson *person, cITSObject *stackObject, cITSInteractionContainer *out) override; // 0x616930
    bool HasInteractions(cITSPerson *person, cITSObject *stackObject) override;                     // 0x617e12
    bool GetZodiacSignName(cITSNeighbor *neighbor, cIGZString *out) override;                       // 0x6178d4

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x616cb4

    bool IsSelectedPerson(cITSPerson *person); // 0x617b75: by the person data
    // 0x6182a4: the neighbours this one has met, into `out` (cleared first); false without a neighbour.
    bool FindKnownNeighbors(cITSNeighbor *neighbor, std::vector<cITSNeighbor *> *out);

    uint32_t mRefCount = 0;                      // +0x08
    MessageIdSet mMessageIds;                    // +0x0c: the game's messages DoMessage is told of
    cRZAutoRefCount<cIGZMessageServer> mWindows; // +0x14: the server the commands go out through, between Init and Shutdown

private:
    bool HandleMessage(cIGZMessage2Standard &message);
    void SendWantsCommand(cIGZMessage2Standard &message);
};
static_assert(sizeof(cTSUIBridge) == cTSUIBridge::kSize, "size");
static_assert(offsetof(cTSUIBridge, mRefCount) == 0x8, "layout");
static_assert(offsetof(cTSUIBridge, mMessageIds) == 0xc, "layout");
static_assert(offsetof(cTSUIBridge, mWindows) == 0x14, "layout");

extern "C" const uint8_t cTSUIBridge_Constructor; // 0x616633
extern "C" const uint8_t cTSUIBridge_Destructor;  // 0x6167a9

extern "C" const OwnedVTable ts2_cTSUIBridge_vftable;
extern "C" const OwnedVTable ts2_cTSUIBridge_target_vftable;
inline const void *cTSUIBridge::OwnVTable() { return &ts2_cTSUIBridge_vftable; }
inline const void *cTSUIBridge::OwnTargetVTable() { return &ts2_cTSUIBridge_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSUIBridgeLivePanelBase.cpp).
struct cTSUIBridgeAdapters {
    using Self = cTSUIBridge;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall Init(Self *self);
    static void __fastcall Shutdown(Self *self);
    static void __fastcall SendCommand(Self *self, void *, uint32_t command, uint32_t argument1, uint32_t argument2,
                                       bool post);
    static void __fastcall DoInteraction(Self *self, void *, cITSInteraction *interaction);
    static int32_t __fastcall GetSimSpeed(Self *self);
    static bool __fastcall SelectPerson(Self *self, void *, uint32_t objectId);
    static cITSPerson *__fastcall GetSelectedPerson(Self *self);
    static bool __fastcall ListPersonsOnLot(Self *self, void *, cIGZUnknownList *out);
    static cITSPerson *__fastcall FindPerson(Self *self, void *, uint32_t objectId);
    static bool __fastcall ListRelationships(Self *self, void *, cITSPerson *person, cIGZUnknownList *out);
    static bool __fastcall GetRelationshipInfo(Self *self, void *, cITSNeighbor *neighbor, cITSNeighbor *other,
                                               uint32_t iid, void **out);
    static int32_t __fastcall CountAcquaintances(Self *self, void *, cITSPerson *person);
    static int32_t __fastcall ListFamilyOnLot(Self *self, void *, cIGZUnknownList *out);
    static bool __fastcall CreateInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject,
                                              uint32_t iid, void **out);
    static bool __fastcall ListInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject,
                                            cITSInteractionContainer *out);
    static bool __fastcall HasInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject);
    static bool __fastcall GetZodiacSignName(Self *self, void *, cITSNeighbor *neighbor, cIGZString *out);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
