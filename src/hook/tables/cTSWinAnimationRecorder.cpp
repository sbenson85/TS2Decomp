#include "hook/hooks.h"
#include "ui/cTSWinAnimationRecorder.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinAnimationRecorder_cTSWinAnimationRecorder", 0x775645, 32, 0x2ad4c5a8, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Construct)},
    {"FUN_a077589b", 0x77589b, 32, 0x15828238, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Destruct)},
    {"cTSWinAnimationRecorder_vf170", 0x7759bc, 32, 0xc1f86efa, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::DeletingDestructor)},
    {"FUN_a07759de", 0x7759de, 32, 0x9271a0f4, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::CloseWindow)},
    {"cTSWinAnimationRecorder_DoMessage", 0x775a3c, 32, 0xed7ef05e, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::DoMessage)},
    {"FUN_a0775bf5", 0x775bf5, 32, 0x25bcc880, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::ShowError)},
    {"FUN_a0775d72", 0x775d72, 32, 0xd9d33639, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::SanitizeFileName)},
    {"cTSWinAnimationRecorder_vf165", 0x775e4a, 32, 0x0a8365ec, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::OnCommand)},
    {"cTSWinAnimationRecorder_vf155", 0x775f38, 32, 0xc81cd386, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::OnMouseDown)},
    {"cTSWinAnimationRecorder_vf159", 0x775f5e, 32, 0x00d93947, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::OnMouseMove)},
    {"cTSWinAnimationRecorder_vf157", 0x775fa7, 25, 0xf815ba72, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::OnMouseUp)},
    {"cTSWinAnimationRecorder_vf164", 0x775fc0, 32, 0x79bc5246, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::OnTick)},
    {"cTSWinAnimationRecorder_vf248_3", 0x776028, 7, 0xb7daca2a, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::GetLastMovieFileName)},
    {"cTSWinAnimationRecorder_vf85", 0x77602f, 19, 0x3abf31a3, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Hide)},
    {"cTSWinAnimationRecorder_vf4", 0x776042, 32, 0xa98ba30f, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Activate)},
    {"FUN_a0776277", 0x776277, 32, 0x115b1775, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::PauseRecording)},
    {"cTSWinAnimationRecorder_QueryInterface", 0x7762b5, 32, 0x2357abbe, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::QueryInterface)},
    {"FUN_a07762f9", 0x7762f9, 32, 0xd5a20d50, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::CaptureAndUpdate)},
    {"FUN_a0776343", 0x776343, 32, 0xb4552186, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::ResumeRecording)},
    {"cTSWinAnimationRecorder_vf173", 0x776378, 32, 0xed992351, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Show)},
    {"cTSWinAnimationRecorder_vf5", 0x7763a2, 32, 0xc4211209, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Teardown)},
    {"FUN_a07764a1", 0x7764a1, 24, 0xffcd5f69, reinterpret_cast<void *>(&cTSWinAnimationRecorder::AudioCallback)},
    {"cTSWinAnimationRecorder_StartRecording", 0x7764b9, 32, 0x7aa735dc, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::StartRecording)},
    {"cTSWinAnimationRecorder_StopRecording", 0x77674b, 32, 0xfa840973, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::StopRecording)},
    {"FUN_a0776996", 0x776996, 32, 0x8ed89879, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::UpdateReadout)},
    {"cTSWinAnimationRecorder_Relayout", 0x776a81, 32, 0x1b8df082, reinterpret_cast<void *>(&cTSWinAnimationRecorderAdapters::Relayout)},
};
REGISTER_HOOKS(kHooks);

} // namespace
