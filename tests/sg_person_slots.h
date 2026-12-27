#pragma once
// The interfaces nTSSG::cPerson's bodies call, as slot tables for the fakes of tests/sg_person_fx.h (lane 261223zzf): the
// slot numbers and argument kinds are those of the interfaces' declarations (cas/cTSSimOutfitData.h, cas/cTSBinCatalog.h,
// cas/cTSSkinCatalog.h, cas/cITSCASBodyPartSystem.h, cas/cTSCASSystem.h, sg/cObject.h, sg/cIPerson.h, sg/cIChoreoQueue.h
// and so on), only the slots the bodies reach. A name that starts with '?' is a question: its answer depends on nothing but
// its arguments and what was set before, and asking changes nothing (AddRef and Release balance; the counts left are
// compared). The questions are left out of the comparison (sg_person_fx.h, narrowings).
#include "drawfx_core.h"

#include <array>
#include <initializer_list>

namespace personfx {

using drawfx::Ret;
using drawfx::Slot;

struct SlotRow {
    unsigned slot;
    const char *name;
    const char *kinds; // one letter (tests/drawfx_core.h) and its count for each argument
    Ret ret = Ret::Int;
};
template <unsigned N> constexpr std::array<Slot, N> Slots(std::initializer_list<SlotRow> rows)
{
    std::array<Slot, N> table{};
    for (Slot &slot : table) slot = {0, Ret::Int, false, "", ""};
    for (const SlotRow &row : rows) {
        uint8_t words = 0;
        for (const char *kind = row.kinds; *kind; ++kind) if (*kind < '0' || *kind > '9') ++words;
        table[row.slot] = {words, row.ret, true, row.name, row.kinds};
    }
    return table;
}
#define PERSONFX_IFACE(var, name, count, ...)                                                                           \
    inline constexpr auto var##Slots = Slots<count>({__VA_ARGS__});                                                    \
    inline constexpr drawfx::Iface var{name, count, var##Slots.data(), false, drawfx::kTestTable}

PERSONFX_IFACE(kPrimary, "cPerson", 72,
               {3, "ReadFromStream", "a"}, {4, "WriteToStream", "a"}, {5, "SetupShadowAndLayers", "b"},
               {20, "CancelAttachedRequest", "a"}, {25, "AnimNameParts", "aaa"}, {56, "LoadWalkStyles", "b"},
               {70, "PlayIdlePose", ""}, {71, "PlayNeutralFacePose", ""});
PERSONFX_IFACE(kAggregate, "cIEdithObjectAggregate", 7,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {4, "?QueryEdithObject", "ua"},
               {6, "Detach", ""});
PERSONFX_IFACE(kNode, "cIObject", 132,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {24, "?FindExtension", "uaa"},
               {26, "?GetTag", ""}, {27, "?GetTagHandle", ""}, {29, "SetFlag", "ub"}, {33, "?GetParentConst", ""},
               {34, "?GetParent", ""}, {39, "?GetFirstChildConst", ""}, {40, "?GetFirstChild", ""},
               {42, "?GetChildren", "a"}, {44, "MakeIterator44", "aua"}, {46, "RemoveChild", "a"},
               {52, "?HasChildren", ""}, {54, "?GetWorldTransform", "a"}, {55, "?GetLimit55", ""},
               {78, "LoadModel", "sb"}, {83, "UpdateLayerTags", ""}, {91, "?FindNamedNode", "s"},
               {96, "SetOption", "ub"}, {120, "?GetOwner", ""}, {128, "?TestOption", "u"}, {129, "?GetShadow", ""},
               {131, "?GetAllOptionsShown", ""});
PERSONFX_IFACE(kAnimatable, "cIAnimatable", 1,
               {0, "MakeRequest", "uaaaasauuuufuufafuuuuuaabb"});
PERSONFX_IFACE(kPersonFace, "cIPerson", 21,
               {0, "WearOverrideHair", "W4"}, {1, "ClearOverrideHair", ""}, {2, "UpdateFitness", ""},
               {3, "ToggleFaceOverlay", "W4b"}, {4, "SaveOutfit", ""}, {5, "DropKeptSkins", ""},
               {6, "PrepareForAge", "u"}, {7, "PreloadOutfit", "u"}, {8, "ChangeOutfit", "ubuub"},
               {9, "ApplyMorphs", ""}, {10, "RestartQueue", ""}, {11, "StartDynamics", ""}, {12, "StopDynamics", ""},
               {13, "SetSelected", "b"}, {14, "SetLevelView", "bbb"},
               {15, "SetInsideObjectOnlyOnSelectedSimLevel", "b"}, {16, "?GetOutfit", ""},
               {17, "?GetOutfitIndex", ""}, {18, "?GetSpecialOutfitId", ""}, {19, "?GetSimPerson", ""},
               {20, "?IsRendered", ""});
PERSONFX_IFACE(kSim, "cITSPerson", 167,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {8, "?GetSimObject", ""},
               {10, "?GetPersonData", "uu"}, {11, "SetPersonData", "uuu"}, {21, "?BodyKind", ""}, {36, "?IsMale", ""},
               {37, "?IsFemale", ""}, {38, "?IsHuman", ""}, {166, "ApplyPetScale", ""});
PERSONFX_IFACE(kOwner, "cTSObject", 176,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {13, "?GetAttribute", "u"},
               {14, "SetAttribute", "uu"}, {61, "?GetObjectInfo", ""}, {66, "?GetSlotCount", ""},
               {69, "?GetSlotObject", "u"}, {92, "?GetName", ""}, {174, "PutInContainerSlot", "auu"},
               {175, "RemoveFromContainerSlot", "uu"});
PERSONFX_IFACE(kCharacter, "TokenObjectInfo", 68,
               {28, "?GetDataId", ""}, {67, "?GetFileRef", ""});
PERSONFX_IFACE(kFileRef, "cITSObjectFileRef", 12,
               {11, "?GetGroup", ""});
PERSONFX_IFACE(kPersist, "cITSPersistSystem", 35,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetResourceManager", ""},
               {5, "?GetResource", "W4uauu"}, {16, "SaveResource", "aa"}, {17, "DeleteResource", "W4"},
               {28, "?IsSegmentWritable", "a"}, {34, "?FindSegment", "W4ua"});
PERSONFX_IFACE(kManager, "PersistResourceManager", 35,
               {34, "?FindSegmentWithKey", "W4a"});
PERSONFX_IFACE(kSegment, "cIGZPersistDBSegment", 20,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""},
               {19, "?GetResourceKeyList", "aa"});
PERSONFX_IFACE(kPackage, "cITSPersistDBSegment", 7,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {6, "?GetKind", ""});
PERSONFX_IFACE(kOutfit, "cITSSimOutfitData", 113,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetKey", "a"},
               {4, "SetKey", "W4"}, {9, "SetGroup", "u"}, {22, "?GetAges", ""}, {23, "?GetGenders", ""},
               {24, "?GetSpecies", ""}, {27, "?GetStretch", "", Ret::Float}, {28, "?GetSkinTone", ""},
               {29, "?GetHairTone", ""}, {40, "?GetFitness", ""}, {42, "?FindPartKeys", "uu"},
               {44, "?HasPartKeys", "uub"}, {45, "?GetKeptSkinsModel", ""}, {50, "SetAges", "u"},
               {52, "SetSpecies", "u"}, {67, "SetFitness", "u"}, {68, "SetValidParts", "u"},
               {71, "AddOverridePartKey", "uuW4"}, {73, "SetPartKey", "uuW4"}, {78, "CopyCategoriesFrom", "auub"},
               {82, "ClearPartKeys", "uu"}, {83, "ClearOverridePartKeys", "uu"}, {88, "?LoadSkeletonModel", "a"},
               {90, "ApplyParts", "auubb"}, {95, "MergeFrom", "a"}, {96, "SelectSkinToneParts", ""},
               {100, "MakeForAge", "uab"}, {102, "SetKeepSkins", "b"}, {103, "SetKeptSkinsModel", "a"},
               {104, "PreloadParts", "uu"}, {105, "CopyKeptSkinsFrom", "a"}, {107, "UndoSkins", "au"},
               {109, "SetContentGroup", "u"}, {112, "ClearVariantCache", ""});
PERSONFX_IFACE(kCatalog, "cITSBinCatalog", 46,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {42, "TakePending", "uab"},
               {43, "TakeFinished", "uab"}, {45, "QueuePending", "uau"});
PERSONFX_IFACE(kSkinCatalog, "cITSSkinCatalog", 12,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {11, "?FindType1", "abbaabuua"});
PERSONFX_IFACE(kBodyParts, "cITSCASBodyPartSystem", 72,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {12, "SaveSnapshot", "u"},
               {25, "RebuildPartMaterials", "uuub"}, {26, "CreateSkinMaterial", "sasub"},
               {28, "ApplyOutfitProperties", "sb"}, {38, "ApplyGuidText", "sbu"}, {40, "?IsGuidApplied", "uus"},
               {52, "?GetPart", "uuu"}, {71, "SetAge", "u"});
PERSONFX_IFACE(kCas, "cITSCASSystem", 40,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {8, "RunOutfitJob", "uuaau"},
               {36, "ShowFace", "au"}, {39, "PickRandomOutfit", "uuuu"});
PERSONFX_IFACE(kQueue, "cIChoreoQueue", 60,
               {1, "Update", "uubbu"}, {13, "CancelDone", ""}, {31, "SetScale", "f"}, {35, "RefreshNodes", ""},
               {40, "CollectIKTargets", "b"}, {42, "SetIKTargetWord", "uu"}, {43, "SetOutletMask", "u"},
               {44, "?OutletMask", ""}, {52, "?IKTargetNode", "u"}, {54, "?GetManager", ""},
               {59, "?FindHandler", "uau"});
PERSONFX_IFACE(kLocoHandler, "cIChoreoHandlerLoco", 8,
               {0, "SetLocoSet", "a"}, {2, "RemoveEntryAt", "u"}, {7, "?EntryCount", ""});
PERSONFX_IFACE(kRequest, "cIChoreoRequest", 7,
               {6, "Cancel", ""});
PERSONFX_IFACE(kAnimManager, "cIAnimManager", 15,
               {14, "?Timer", ""});
PERSONFX_IFACE(kTimer, "cIAnimTimer", 12,
               {11, "?GetTicks", ""});
PERSONFX_IFACE(kSimulator, "cITSSimulator", 27,
               {15, "?GetGlobal", "u"}, {26, "?IsPaused", ""});
PERSONFX_IFACE(kGraph, "cISceneGraphSystem", 4,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetSceneNodes", "a"});
PERSONFX_IFACE(kSceneManager, "cISceneManager", 13,
               {11, "AddChildNode", "aa"}, {12, "SetFrameFlag", "uu"});
PERSONFX_IFACE(kSgSystem, "cITSSGSystem", 68,
               {67, "?CensorStrategy", ""});
PERSONFX_IFACE(kPartitions, "cIPartitionManager", 81,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""},
               {80, "?GetRoomAtPosition", "aub"});
PERSONFX_IFACE(kShape, "cIShape", 54,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {33, "?GetResource", ""},
               {34, "BindMaterial", "ss"}, {52, "?GetRenderInfo", "a"}, {53, "?MaterialNameOf", "s"});
PERSONFX_IFACE(kShapeRef, "cIShapeRefNode", 94,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {89, "?GetDrawFrame", ""},
               {93, "?GetShapes", "a"});
PERSONFX_IFACE(kSkin, "cISkinExtension", 16,
               {2, "?GetPairFirstConst", "u"}, {3, "?GetPairFirst", "u"}, {4, "?GetPairSecondConst", "u"},
               {5, "?GetPairSecond", "u"}, {15, "?GetPairCount", ""});
PERSONFX_IFACE(kWorldDb, "cIWorldDB", 90,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {39, "?GetPartitions", ""},
               {88, "?GetMinLevel", ""}, {89, "?GetMaxLevel", ""});
PERSONFX_IFACE(kController, "cITSGameStateController", 12,
               {11, "?GetCurrentLotGroupId", ""});
PERSONFX_IFACE(kFamilyManager, "cITSFamilyManager", 12,
               {11, "?GetFamily", "u"});
PERSONFX_IFACE(kFamily, "cITSFamily", 12,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""},
               {11, "InsertObjectIntoGroup1", "a"});
PERSONFX_IFACE(kThumbnails, "cITSUIThumbnailService", 16,
               {12, "GetSimThumbnailWithProperties", "uuaa"}, {15, "GetSimThumbnail", "uua"});
PERSONFX_IFACE(kUiManager, "cITSUIServiceManager", 5,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {4, "?GetService3", ""});
PERSONFX_IFACE(kSettings, "cIGZPropertySetString", 10,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {9, "?GetPropertyValue", "aa"});
PERSONFX_IFACE(kMessages, "cIGZMessageServer2", 4,
               {3, "MessageSend", "a"});
PERSONFX_IFACE(kShadow, "cIShadow", 19,
               {10, "Show", ""}, {18, "?IsShown", ""});
PERSONFX_IFACE(kEffects, "cITSEffectsExtension", 16,
               {14, "Unbind", ""}, {15, "Bind", ""});
PERSONFX_IFACE(kClassObjects, "cIGZCOM", 4,
               {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetClassObject", "uua"});
PERSONFX_IFACE(kGlobals, "cITSGlobals", 25,
               {9, "?GetFamilyManager", ""}, {24, "?GetObjectDefTable", ""});
PERSONFX_IFACE(kSkinEntry, "cITSSkinEntry", 11,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetSkinEntryBase", ""},
               {4, "?GetFamily", ""}, {7, "?GetCategory", ""}, {10, "?GetResourceKey", "a"});
PERSONFX_IFACE(kSkinBase, "cITSSkinEntryBase", 20,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "?GetKey", "a"},
               {19, "?GetAge", ""});
PERSONFX_IFACE(kNodeIterator, "cISceneNodeIterator", 7,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {3, "Clone", ""},
               {4, "?IsEqual", "a"}, {5, "?Get", ""}, {6, "Next", ""});
PERSONFX_IFACE(kDisplayList, "cIDisplayList", 44,
               {43, "?GetFrame", ""});
PERSONFX_IFACE(kBlur, "cITSDisplayListRenderStrategy", 8,
               {7, "AddBox", "F6"});
PERSONFX_IFACE(kSgResource, "cISGResource", 17,
               {10, "SubmitKeyToService", ""}, {16, "SetFlag", "b"});
PERSONFX_IFACE(kBound, "cIBound", 40,
               {39, "?GetBoundBox", "a"});
PERSONFX_IFACE(kRenderGroups, "cIRenderGroupRegistry", 4,
               {3, "?BitOfName", "s"});
PERSONFX_IFACE(kTraversal, "cICompositionTreeTraversal", 7,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {6, "VisitOther", "a"});
PERSONFX_IFACE(kVisitor, "cIPersonVisitor", 18,
               {0, "?QueryInterface", "ua"}, {1, "?AddRef", ""}, {2, "?Release", ""}, {17, "VisitPerson", "a"});
PERSONFX_IFACE(kIStream, "cIGZIStream", 16,
               {9, "?GetUint32", "a"}, {15, "?GetGZStr", "a"});
PERSONFX_IFACE(kOStream, "cIGZOStream", 16,
               {9, "SetUint32", "u"}, {15, "SetGZStr", "S"});
PERSONFX_IFACE(kReader, "cIGZPersistReader", 27,
               {26, "?ReadTypeInfo", "a"});
PERSONFX_IFACE(kBehavior, "cTSBehaviorNode", 17,
               {3, "?GetOpcode", ""}, {16, "?GetParam", ""});
#undef PERSONFX_IFACE

} // namespace personfx
