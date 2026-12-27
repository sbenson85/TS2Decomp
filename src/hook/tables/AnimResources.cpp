#include "hook/hooks.h"
#include "sg/cAnimScene.h"
#include "sg/cCinematicScene.h"
#include "ts/cTSAnimTable.h"

namespace {

using Scene = nGZSceneDBAnim::cAnimScene;
using SceneA = nGZSceneDBAnim::cAnimSceneAdapters;
using Cinematic = nGZSceneDBAnim::cCinematicScene;
using CinematicA = nGZSceneDBAnim::cCinematicSceneAdapters;

const HookSpec kHooks[] = {
    // cAnimScene (row AN-5c): the virtual base's and the face's bodies run after their vtordisp thunks (the image's)
    {"FUN_a0a1b460", 0xa1b460, 32, 0xf47b817f, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimScene_Constructor)},
    {"FUN_a0a1b790", 0xa1b790, 32, 0x23b77b7e, reinterpret_cast<void *>(&SceneA::Destruct)},
    {"nGZSceneDBAnim_cAnimScene_vf12", 0xa1b8c0, 32, 0x6a0d6a05, reinterpret_cast<void *>(&SceneA::DeletingDestructor)},
    {"FUN_a0a1bc10", 0xa1bc10, 32, 0x06776c70, reinterpret_cast<void *>(&Scene::Create)},
    {"nGZSceneDBAnim_cAnimScene_QueryInterface", 0xa1bd90, 32, 0xed460794, reinterpret_cast<void *>(&SceneA::QueryInterface)},
    {"FUN_a0a1be00", 0xa1be00, 32, 0x5bd98e35, reinterpret_cast<void *>(&SceneA::Read)},
    {"FUN_a0a1c5e0", 0xa1c5e0, 32, 0xa8f2dea5, reinterpret_cast<void *>(&SceneA::GetTypeInfo)},
    {"FUN_a0a1c690", 0xa1c690, 32, 0x54a18d5c, reinterpret_cast<void *>(&SceneA::Write)},
    {"FUN_a0a1b8f0", 0xa1b8f0, 32, 0xe7aee1f1, reinterpret_cast<void *>(&SceneA::AddEvent)},
    {"FUN_a0a1c490", 0xa1c490, 32, 0x949dca0f, reinterpret_cast<void *>(&SceneA::Erase)},
    {"FUN_a0a1bab0", 0xa1bab0, 32, 0x94755f3d, reinterpret_cast<void *>(&SceneA::Rebase)},
    {"FUN_a0a1c5c0", 0xa1c5c0, 17, 0x6d565f94, reinterpret_cast<void *>(&SceneA::GetTime)},
    {"FUN_a0a1bbb0", 0xa1bbb0, 24, 0x14e9043d, reinterpret_cast<void *>(&SceneA::GetAnimName)},
    {"FUN_a0a1bd10", 0xa1bd10, 24, 0x92758bea, reinterpret_cast<void *>(&SceneA::GetObjectName)},
    {"FUN_a0a1bd60", 0xa1bd60, 24, 0xc2a11dd2, reinterpret_cast<void *>(&SceneA::GetParentName)},
    {"FUN_a0a1bbe0", 0xa1bbe0, 24, 0x443d9205, reinterpret_cast<void *>(&SceneA::GetBoneName)},
    {"FUN_a0a1bd30", 0xa1bd30, 27, 0x6b8ba2e1, reinterpret_cast<void *>(&SceneA::GetOtherName)},
    {"FUN_a0a1bcf0", 0xa1bcf0, 24, 0xff53c1de, reinterpret_cast<void *>(&SceneA::Count)},
    {"FUN_a0a1bc00", 0xa1bc00, 9, 0x9c6a6dfd, reinterpret_cast<void *>(&SceneA::GetName)},

    // cTSAnimTable (row AN-5c; slots 1, 2, 13 and 14 are other classes' bodies, the face's QI 0x1efc49 an adjustor)
    {"FUN_a01ef6e0", 0x1ef6e0, 32, 0xd5b32e04, reinterpret_cast<void *>(&cTSAnimTableAdapters::Construct)},
    {"FUN_a01ef880", 0x1ef880, 32, 0x5b17be60, reinterpret_cast<void *>(&cTSAnimTable::Create)},
    {"cTSAnimTable_QueryInterface", 0x1efc00, 32, 0x02340aab, reinterpret_cast<void *>(&cTSAnimTableAdapters::QueryInterface)},
    {"cTSAnimTable_vf3", 0x1ef7e0, 32, 0x0e51e1b9, reinterpret_cast<void *>(&cTSAnimTableAdapters::Clone)},
    {"cTSAnimTable_vf4", 0x1efa00, 32, 0x7d91a39e, reinterpret_cast<void *>(&cTSAnimTableAdapters::Load)},
    {"cTSAnimTable_vf5", 0x1efab0, 21, 0x15da1fa3, reinterpret_cast<void *>(&cTSAnimTableAdapters::LoadFromFile)},
    {"cTSAnimTable_vf6", 0x1ef990, 15, 0x13933d99, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetGroup)},
    {"cTSAnimTable_vf7", 0x1ef9a0, 8, 0x5fb02412, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetInstance)},
    {"cTSAnimTable_vf8", 0x1ef8f0, 32, 0xfd8805a4, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetString)},
    {"cTSAnimTable_vf9", 0x1ef920, 32, 0xf4fd33f6, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetStringInto)},
    {"cTSAnimTable_vf10", 0x1ef960, 26, 0x093719c2, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetComment)},
    {"cTSAnimTable_vf11", 0x1ef860, 24, 0x623710ea, reinterpret_cast<void *>(&cTSAnimTableAdapters::GetCount)},
    {"cTSAnimTable_vf12", 0x1efad0, 32, 0x1d52c675, reinterpret_cast<void *>(&cTSAnimTableAdapters::LowerCaseAll)},
    {"cTSAnimTable_vf15", 0x1ef770, 32, 0x9581a130, reinterpret_cast<void *>(&cTSAnimTableAdapters::DeletingDestructor)},
    {"cTSAnimTable_vf16", 0x1ef9f0, 8, 0xe564b4cb, reinterpret_cast<void *>(&cTSAnimTableAdapters::UsesAnyLanguage)},
    {"cTSAnimTable_GetKey", 0x1ef9c0, 32, 0xf6239e35, reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetKey)},
    {"cTSAnimTable_GetType", 0x1ef8e0, 6, 0x8900becd, reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetType)},
    {"cTSAnimTable_GetGroup", 0x1ef980, 15, 0x3d2e22b8, reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetGroup)},
    {"cTSAnimTable_GetInstance", 0x1ef9b0, 10, 0x65e49690, reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetInstance)},

    // cCinematicScene (row AN-5d): the virtual base's and the face's bodies run after their vtordisp thunks (the image's).
    // Face slots 0, 1, 5, 6, 7 and 17 (folded with other classes' or an adjustor) and the virtual base's 18 and 19 have
    // no row: ours are reached through our vtables alone
    {"FUN_a0a1cf90", 0xa1cf90, 32, 0x5d06e6d9, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cCinematicScene_Constructor)},
    {"FUN_a0a1d260", 0xa1d260, 32, 0xf9fe0f01, reinterpret_cast<void *>(&CinematicA::Destruct)},
    {"nGZSceneDBAnim_cCinematicScene_vf12", 0xa1d330, 32, 0x32ff485d, reinterpret_cast<void *>(&CinematicA::DeletingDestructor)},
    {"FUN_a0a1d4a0", 0xa1d4a0, 32, 0x6c2c3994, reinterpret_cast<void *>(&Cinematic::Create)},
    {"nGZSceneDBAnim_cCinematicScene_QueryInterface", 0xa1d5e0, 32, 0x2306358e, reinterpret_cast<void *>(&CinematicA::QueryInterface)},
    {"FUN_a0a1d650", 0xa1d650, 32, 0x7bb55b90, reinterpret_cast<void *>(&CinematicA::Read)},
    {"FUN_a0a1de00", 0xa1de00, 32, 0x93a7904d, reinterpret_cast<void *>(&CinematicA::GetTypeInfo)},
    {"FUN_a0a1dec0", 0xa1dec0, 32, 0x8bc58cd1, reinterpret_cast<void *>(&CinematicA::Write)},
    {"FUN_a0a1d400", 0xa1d400, 32, 0x4b4cbf37, reinterpret_cast<void *>(&CinematicA::AddActor)},
    {"FUN_a0a1dd10", 0xa1dd10, 32, 0x6f29da09, reinterpret_cast<void *>(&CinematicA::Erase)},
    {"FUN_a0a1ddc0", 0xa1ddc0, 28, 0x1112b27c, reinterpret_cast<void *>(&CinematicA::SetAutoAnimList)},
    {"FUN_a0a1d3e0", 0xa1d3e0, 21, 0x7d98ab5e, reinterpret_cast<void *>(&CinematicA::GetSGObjectName)},
    {"FUN_a0a1d3c0", 0xa1d3c0, 24, 0x0cf77c7d, reinterpret_cast<void *>(&CinematicA::GetActorName)},
    {"FUN_a0a1d3a0", 0xa1d3a0, 18, 0x6149d3d7, reinterpret_cast<void *>(&CinematicA::GetRenderGroups)},
    {"FUN_a0a1d570", 0xa1d570, 18, 0x485c4f34, reinterpret_cast<void *>(&CinematicA::IsRequired)},
    {"FUN_a0a1d530", 0xa1d530, 18, 0xf0e02851, reinterpret_cast<void *>(&CinematicA::IsAutoCreate)},
    {"FUN_a0a1d550", 0xa1d550, 18, 0xe25587bf, reinterpret_cast<void *>(&CinematicA::IsAutoOrigin)},
    {"FUN_a0a1d380", 0xa1d380, 24, 0xe6e00b00, reinterpret_cast<void *>(&CinematicA::GetAutoModel)},
    {"FUN_a0a1d360", 0xa1d360, 24, 0x607c84d7, reinterpret_cast<void *>(&CinematicA::GetAutoAnimList)},
    {"FUN_a0a1d5b0", 0xa1d5b0, 24, 0x45f8301d, reinterpret_cast<void *>(&CinematicA::Count)},
    {"SceneEvent_Copy", 0xa1b100, 32, 0x77bc37c2, reinterpret_cast<void *>(&nGZSceneDBAnim::cAnimSceneAdapters::CopyEvent)},
    {"SceneEvent_Destruct", 0xa1b5f0, 32, 0xd78d550d, reinterpret_cast<void *>(&nGZSceneDBAnim::cAnimSceneAdapters::DestroyEvent)},
    {"SceneEvent_Assign", 0xa1b860, 32, 0xce40570d, reinterpret_cast<void *>(&nGZSceneDBAnim::cAnimSceneAdapters::AssignEvent)},
};
REGISTER_HOOKS(kHooks);

} // namespace
