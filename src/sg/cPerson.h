#pragma once
// nTSSG::cPerson (lane 261223zzf): a sim's or a pet's body, the cLocomotable with clothes on (class 0xfa34f3eb of the
// TSSG COM director). It adds to walking what makes the node a person: the outfit worn and the one being prepared for
// the next age, the skeleton model the skins hang on, the physics of the loose parts, the boxes that blur what the
// player is not to see, and the player's view of the lot while the person is the selected one. Its fifth interface is
// cIPerson (sg/cIPerson.h).
//
//   class cPerson : public cLocomotable,                                     +0 (cLocomotable's faces, data to +0x34f)
//                   public virtual cIPerson,
//                   cPerson's data                                           +0x350..+0x383
//   then the virtual bases, each after a vtordisp: the aggregate +0x388, cIObject +0x390 (its vbptr +0x394),
//   cIAnimatable +0x39c (+0x3a0), cILocomotable +0x3a8 (+0x3ac), cIPerson +0x3b4 (+0x3b8); 0x3bc.
//
// Our compiler gives the game's layout from this declaration (static_asserts in the .cpp; tests/sg_person_class.cpp
// checks the faces, the vbtables and every slot against the image's). RVAs are 1.18.0.187.
//
// The members are in cPerson.cpp (construction, streams, the small slots), cPersonOutfit.cpp (what it wears and how it
// ages), cPersonAnimation.cpp (the skeleton, the poses, the physics) and cPersonScene.cpp (the per-frame update, the
// censor boxes, the levels shown).
#include "gz/cRZAutoRefCount.h"
#include "sg/cIPerson.h"
#include "sg/cLocomotable.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneDBAnim {
class cIChoreoQueue;       // sg/cIChoreoQueue.h
class cIChoreoRequest;     // sg/cIChoreoRequest.h
class cIChoreoRequestAnim; // sg/cIChoreoRequestAnim.h
} // namespace nGZSceneDBAnim

namespace nTSSG {

#pragma warning(push)
#pragma warning(disable : 4250) // the bases' overrides reach the virtual bases' tables by dominance, as in the game's
class cPerson : public cLocomotable, public virtual cIPerson {
public:
    static constexpr uint32_t kClassId = 0xfa34f3eb; // the director's class id; QueryInterface answers it with +0
    static constexpr size_t kSize = 0x3bc;
    static constexpr uint32_t kVersion = 3;
    static constexpr uint32_t kAggregateFace = 0x388;   // the aggregate (the vbtable's second entry)
    static constexpr uint32_t kObjectFace = 0x390;      // cIObject (the third)
    static constexpr uint32_t kAnimatableFace = 0x39c;  // cIAnimatable (the fourth)
    static constexpr uint32_t kLocomotableFace = 0x3a8; // cILocomotable (the fifth)
    static constexpr uint32_t kPersonFace = 0x3b4;      // cIPerson (the sixth)
    static constexpr uint16_t kChangeAgePrimitive = 0x75; // RunPrimitive's opcode for ChangeAge

    // The walls of the level shown (mWallView; 0 is down).
    enum WallView : int32_t { kWallsDown = 0, kWallsCutaway = 1, kWallsUp = 2 };

    // 0x28a660 / 0x28a960. Not inlined: the factory and the deleting destructor reach the hooked body, as the game's do.
    __declspec(noinline) cPerson();
    __declspec(noinline) ~cPerson() noexcept override;

    // 0x28c6f0 (cdecl, the director's factory): a new person, uncounted, as its cIObject face.
    static cIObject *__cdecl Create();

    // ---- primary table (+0) ----
    uint8_t ReadFromStream(ifaces::cIGZIStream *stream) override; // 3 0x28d010
    uint8_t WriteToStream(ifaces::cIGZOStream *stream) override;  // 4 0x28e590
    void SetupShadowAndLayers(uint8_t wasUnloaded) override;      // 5 0x28d9a0: the body built from the stored outfit
    virtual void PlayIdlePose();        // 70 0x28c300: the standing (a toddler's: sitting) pose of the person's age
    virtual void PlayNeutralFacePose(); // 71 0x28c020

    // ---- cIGZUnknown ----
    // 0x28df70 (`this` = the persist face): cIPerson and the object answered (counted through the aggregate), else
    // cLocomotable's.
    bool QueryInterface(uint32_t iid, void **out) override;
    // AddRef and Release stay cObject's: every counted face's slots 1 and 2 end in the folded jumps 0x2582b0 and 0x264260,
    // which only move `this` on to the bodies cLocomotable's slots reach (0x258280, 0x2641e0).

    // ---- persist face (+0xc) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // 3 0x28dff0: the type record read past
    cPersistTypeInfo GetTypeInfo() override;                // 4 0x290360: the transform node's
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 0x290fd0: the transform node's part

    // ---- cISpatialDataSource (+0x74) ----
    // 8 (0x28fb00): where the hand of somebody holding this person's head goes; false without a "head_grip" node.
    uint8_t GetHeadGrip(float *position) override;

    // ---- cIEdithObjectAggregate (+0x388) ----
    void Detach() override;                                                 // 6 0x28d350
    uint8_t ObjectRemoved(uint32_t object) override;                        // 7 0x28d180
    uint8_t PlaceAndApply(uint32_t unused) override;                        // 8 0x28d310
    void Activate(uint32_t unused) override;                                // 12 0x28d290
    uint8_t RunPrimitive(void *elem, void *node, int32_t *result) override; // 15 0x28d380

    // ---- cIObject (+0x390) ----
    // 3 (0x28caf0): a model connected under the person takes flag kPersonModelFlag, and loses it when it leaves.
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *sender) override;
    uint32_t Accept(nGZSceneGraph::cICompositionTreeTraversal *traversal) override;         // 30 0x28fb80
    uint32_t AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *traversal) override; // 50 0x28fc50
    uint8_t LoadModel(const char *name, uint8_t reload) override;                           // 78 0x28aea0
    void Update() override;                                                                 // 89 0x28d3e0

    // ---- cIPerson (+0x3b4; what each does: sg/cIPerson.h) ----
    void WearOverrideHair(const cGZPersistResourceKey *family) override; // 0 0x28ee10
    void ClearOverrideHair() override;                                   // 1 0x28e230
    void UpdateFitness() override;                                       // 2 0x290cb0
    void ToggleFaceOverlay(const cGZPersistResourceKey *guid, bool on) override; // 3 0x28e720
    void SaveOutfit() override;                                          // 4 0x28b9a0
    void DropKeptSkins() override;                                       // 5 0x28b950
    void PrepareForAge(int32_t age) override;                            // 6 0x28bb20
    void PreloadOutfit(uint32_t index) override;                         // 7 0x28dee0
    void ChangeOutfit(uint32_t index, bool useSpecial, uint32_t specialId, int16_t parts, bool reset) override; // 8
    void ApplyMorphs() override;                                         // 9 0x28bf50
    void RestartQueue() override;                                        // 10 0x28be70
    void StartDynamics() override;                                       // 11 0x28e060
    void StopDynamics() override;                                        // 12 0x28f890
    void SetSelected(bool selected) override;                            // 13 0x28f720
    void SetLevelView(bool follow, bool wallsUp, bool wallsCutaway) override; // 14 0x28e450
    void SetInsideObjectOnlyOnSelectedSimLevel(bool on) override;        // 15 0x28e410
    nTSCASCore::cITSSimOutfitData *GetOutfit() override;                 // 16 (folded)
    int32_t GetOutfitIndex() override;                                   // 17 (folded)
    int32_t GetSpecialOutfitId() override;                               // 18 (folded)
    ifaces::cITSPerson *GetSimPerson() override;                         // 19 0x28fa60
    bool IsRendered() override;                                          // 20 0x28cdf0

    // ---- looks (cPersonOutfit.cpp) ----
    void ReapplyOutfit(); // 0x28e4a0: the outfit the person data names (8; the special one 0x77 / 0x78, or 0x69) put on
    // 0x28fd40: the person becomes `code` (the simulator's age codes), wearing the outfit prepared for it. False when
    // there is no person, character file or stored outfit; true otherwise (an unknown code changes nothing).
    bool ChangeAge(uint32_t code);
    // 0x28fd10 (ret 8), primitive 0x75: ChangeAge with the operand's fifth byte. The primitive always succeeds.
    int32_t RunChangeAge(void *elem, const uint8_t *operands);
    // 0x290ab0: the stored outfit's face made again by the CAS system from the character's genetics, and put on.
    bool RegenerateOutfit();

    // ---- the skeleton (cPersonAnimation.cpp) ----
    // 0x28ace0 (ret 8): the queue made ready for a skeleton just hung under the person: its scale and IK targets, the walk
    // styles, the person's stretch, the idle pose. The first argument (SetupShadowAndLayers' own) is not read.
    void SetUpSkeleton(uint8_t wasUnloaded, float stretch);
    // 0x28cd90 (ret 4): the skeleton's root ("root_trans") turned on as an IK target, on a queue there is.
    __declspec(noinline) void EnableRootIKTarget(nGZSceneDBAnim::cIChoreoQueue *queue);

    // ---- the scene (cPersonScene.cpp) ----
    void AddCensorBoxes();       // 0x290380: this frame's boxes over the body parts to blur (person data 0x1e)
    void FollowGroundLevel();    // 0x290f20: the views below kept on the level the selected person is on
    void ShowOnlyCurrentLevel(); // 0x28f5b0: the scene manager's levels off but the person's
    void PostLevelViewed();      // 0x28f7b0: the managers of walls, fences and shadows told the level and its walls
    // 0x28f290 (ret 4): the objects indoors hidden on every other level than the person's (`all`: shown on every one).
    void ShowInsideObjects(bool all);

    // ---- data ----
    static constexpr int32_t kNoLevel = -10000;

    int32_t mOutfitIndex = -1;                                    // +0x350: person data 8
    int32_t mSpecialOutfitId = -1;                                // +0x354: person data 0x77 (low half), 0x78 (high)
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit;       // +0x358: worn; a copy of the stored one
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mNextAgeOutfit; // +0x35c: PrepareForAge's, until ChangeAge
    cRZAutoRefCount<cIGZUnknown> mShapeRef;                       // +0x360: the body's shape node (found by IsRendered)
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mSkeletonModel; // +0x364: what the skins hang on
    bool mNextAgePicturePending = false; // +0x368: the thumbnail at the prepared age is still to be made
    cRZAutoRefCount<nGZSceneDBAnim::cIChoreoRequestAnim> mDynamics; // +0x36c: the running physics animation
    bool mShownInReflections = true;     // +0x370: the state the "InvisInReflections" layer bit was last given
    bool mSimShadows = true;             // +0x371: the setting "simShadows"
    bool mSelected = false;              // +0x372: the player's selected sim
    bool mFollowLevel = false;           // +0x373: the level shown is the one this person is on (SetLevelView)
    bool mInsideObjectsOnLevelOnly = false; // +0x374
    int32_t mLastLevel = kNoLevel;       // +0x378: the level FollowGroundLevel last set the views to
    int32_t mWallView = kWallsUp;        // +0x37c
    // UNKNOWN: +0x380: a word no body of the class reads or writes, the constructor included; only the size shows it.
    uint32_t mUnidentified380;

private:
    void ShowInReflections(bool shown); // the "InvisInReflections" layer bit taken off or put on
    void FollowVisibility();            // the animations' outputs on only while somebody sees the body
    // The thumbnail of the character in the outfit of the next age, once that outfit is finished.
    void TakeNextAgePicture();

    // The worn outfit's `parts` (0: all) for `category` put on the skeleton in place of the skins there.
    void ShowOutfitParts(uint32_t category, uint32_t parts);
    // The worn outfit made a copy of the stored one: when there is none yet, or `again`. A special outfit is forgotten.
    void CopyStoredOutfit(ifaces::cITSPerson *person, nTSCASCore::cITSSimOutfitData *stored, bool again);
    // The clothes of the special outfit `specialId` over the worn ones, when there are any for this person.
    void AddSpecialOutfit(ifaces::cITSPerson *person, nTSCASCore::cITSSimOutfitData *stored, uint32_t specialId,
                          uint32_t category);
    // The skeleton model of an outfit prepared in the background, with its skins kept ready, when it is still of the
    // stored outfit's age and species.
    void TakePreparedModel(nTSCASCore::cITSSimOutfitData *prepared, nTSCASCore::cITSSimOutfitData *stored);
    void ReloadWalkStyles(); // the walk of the person's new age

    cIObject *Node() { return this; } // the scene node (cIObject), for the functions of the scene graph

    // The animation `name` as a request on the person's queue, held at its first frame; null when there is no such
    // animation (`report`: which is then logged).
    nGZSceneDBAnim::cIChoreoRequest *MakePoseRequest(nGZSceneDBAnim::cIChoreoQueue *queue, const char *name, bool report);
    // The queue brought to `ticks` with the pose's request on it, and the request taken off again: the pose stays.
    void StrikePose(nGZSceneDBAnim::cIChoreoQueue *queue, int32_t ticks, nGZSceneDBAnim::cIChoreoRequest *pose);
};
#pragma warning(pop)

} // namespace nTSSG

// The constructor and destructor as our compiler emits them (thiscall; the constructor takes the most-derived flag and
// returns `this`, ret 4, as the game's does). The /alternatename names are in cPerson.cpp.
extern "C" const uint8_t cPerson_Constructor;
extern "C" const uint8_t cPerson_Destructor;
extern "C" const int cPerson_Anchor;
#pragma comment(linker, "/include:_cPerson_Anchor")
