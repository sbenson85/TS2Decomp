// The game's entry points to cHitTrackPlayer: see cHitTrackPlayerAdapters.h.
#include "gz/cHitTrackPlayerAdapters.h"

#include <new>

using Adapters = cHitTrackPlayerAdapters;

namespace {

template <class Face> cHitTrackPlayer *Self(Face *face)
{
    return static_cast<cHitTrackPlayer *>(face);
}

} // namespace

cHitTrackPlayer *__fastcall Adapters::Construct(void *memory, void *)
{
    return new (memory) cHitTrackPlayer;
}

void __fastcall Adapters::Destruct(cHitTrackPlayer *player, void *)
{
    player->cHitTrackPlayer::~cHitTrackPlayer();
}

cHitTrackPlayer *__fastcall Adapters::DeletingDestructor(cHitTrackPlayer *player, void *, uint32_t flags)
{
    player->cHitTrackPlayer::~cHitTrackPlayer();
    if (flags & 1) ::operator delete(player, sizeof(cHitTrackPlayer));
    return player;
}

bool __fastcall Adapters::CreateTrackPlayer(cIHitMan *, void *, uint32_t riid, void **out)
{
    return cHitTrackPlayer::CreateTrackPlayer(riid, out);
}

double __cdecl Adapters::Power(double base, int exponent)
{
    return cHitTrackPlayer::Power(base, exponent);
}

bool __fastcall Adapters::QueryInterface(cHitTrackPlayer *face, void *, uint32_t riid, void **out)
{
    return Self(face)->cHitTrackPlayer::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::AddRef(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::AddRef();
}

uint32_t __fastcall Adapters::Release(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::Release();
}

cIGZSndMultipleSources *__fastcall Adapters::GetMultipleSourcesInterface(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::GetMultipleSourcesInterface();
}

bool __fastcall Adapters::SetPropertySet(cHitTrackPlayer *face, void *, cIGZUnknown *definition)
{
    return Self(face)->cHitTrackPlayer::SetPropertySet(definition);
}

bool __fastcall Adapters::QueryPropertySet(cHitTrackPlayer *face, void *, uint32_t riid, void **out)
{
    return Self(face)->cHitTrackPlayer::QueryPropertySet(riid, out);
}

bool __fastcall Adapters::SetHitList(cHitTrackPlayer *face, void *, cIHitList *list)
{
    return Self(face)->cHitTrackPlayer::SetHitList(list);
}

bool __fastcall Adapters::QueryHitList(cHitTrackPlayer *face, void *, uint32_t riid, void **out)
{
    return Self(face)->cHitTrackPlayer::QueryHitList(riid, out);
}

float __fastcall Adapters::GetLength(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::GetLength();
}

bool __fastcall Adapters::ClearRuntimeRegisters(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::ClearRuntimeRegisters();
}

void __fastcall Adapters::Update(cHitTrackPlayer *face, void *, uint32_t ticks)
{
    Self(face)->cHitTrackPlayer::Update(ticks);
}

bool __fastcall Adapters::Start(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::Start();
}

void __fastcall Adapters::SetFailed(cHitTrackPlayer *face, void *)
{
    Self(face)->cHitTrackPlayer::SetFailed();
}

bool __fastcall Adapters::SingleStep(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::SingleStep();
}

bool __fastcall Adapters::GetProgramCounter(cHitTrackPlayer *face, void *, const uint8_t **out)
{
    return Self(face)->cHitTrackPlayer::GetProgramCounter(out);
}

void __fastcall Adapters::Advance(cHitTrackPlayer *face, void *, uint32_t ticks)
{
    Self(face)->cHitTrackPlayer::Advance(ticks);
}

bool __fastcall Adapters::UnidentifiedSlot25(cHitTrackPlayer *face, void *, uint32_t a, uint32_t b)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot25(a, b);
}

bool __fastcall Adapters::SetTrack(cHitTrackPlayer *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::SetTrack(id);
}

bool __fastcall Adapters::FinishChannel(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::FinishChannel();
}

bool __fastcall Adapters::SetFxType(cHitTrackPlayer *face, void *, uint32_t type)
{
    return Self(face)->cHitTrackPlayer::SetFxType(type);
}

bool __fastcall Adapters::SetFxLevel(cHitTrackPlayer *face, void *, uint32_t level)
{
    return Self(face)->cHitTrackPlayer::SetFxLevel(level);
}

bool __fastcall Adapters::SetPitchRegister(cHitTrackPlayer *face, void *, uint32_t pitch)
{
    return Self(face)->cHitTrackPlayer::SetPitchRegister(pitch);
}

bool __fastcall Adapters::OnRegisterChanged(cHitTrackPlayer *face, void *, uint32_t property)
{
    return Self(face)->cHitTrackPlayer::OnRegisterChanged(property);
}

bool __fastcall Adapters::SetRegister(cIGZSndRegisterSet *face, void *, uint32_t id, uint32_t value, bool quiet)
{
    return Self(face)->cHitTrackPlayer::SetRegister(id, value, quiet);
}

uint32_t __fastcall Adapters::GetRegister(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::GetRegister(id);
}

void __fastcall Adapters::NotifyRegisterChanged(cIGZSndRegisterSet *face, void *, uint32_t id, bool quiet)
{
    Self(face)->cHitTrackPlayer::NotifyRegisterChanged(id, quiet);
}

bool __fastcall Adapters::HasRegister(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::HasRegister(id);
}

bool __fastcall Adapters::SetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id, float value, bool quiet)
{
    return Self(face)->cHitTrackPlayer::SetRegisterFloat(id, value, quiet);
}

float __fastcall Adapters::GetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::GetRegisterFloat(id);
}

void __fastcall Adapters::GetPosition(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z)
{
    Self(face)->cHitTrackPlayer::GetPosition(x, y, z);
}

bool __fastcall Adapters::SetPosition(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z)
{
    return Self(face)->cHitTrackPlayer::SetPosition(x, y, z);
}

bool __fastcall Adapters::Shutdown(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Shutdown();
}

bool __fastcall Adapters::UnidentifiedSlot5(cIGZSnd *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot5(a, b, c, d);
}

bool __fastcall Adapters::Play(cIGZSnd *face, void *, uint32_t volume, uint32_t mode, uint32_t c)
{
    return Self(face)->cHitTrackPlayer::Play(volume, mode, c);
}

bool __fastcall Adapters::IsPlaying(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::IsPlaying();
}

bool __fastcall Adapters::Stop(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Stop();
}

bool __fastcall Adapters::Finish(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Finish();
}

bool __fastcall Adapters::Load(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Load();
}

bool __fastcall Adapters::Unload(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Unload();
}

bool __fastcall Adapters::IsLoaded(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::IsLoaded();
}

bool __fastcall Adapters::Pause(cIGZSnd *face, void *, uint32_t pauseChannel)
{
    return Self(face)->cHitTrackPlayer::Pause(pauseChannel);
}

bool __fastcall Adapters::Resume(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::Resume();
}

bool __fastcall Adapters::IsPaused(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::IsPaused();
}

uint32_t __fastcall Adapters::GetVolume(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::GetVolume();
}

bool __fastcall Adapters::SetVolume(cIGZSnd *face, void *, uint32_t volume)
{
    return Self(face)->cHitTrackPlayer::SetVolume(volume);
}

bool __fastcall Adapters::IsFading(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::IsFading();
}

uint32_t __fastcall Adapters::GetPan(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::GetPan();
}

bool __fastcall Adapters::SetPan(cIGZSnd *face, void *, uint32_t pan)
{
    return Self(face)->cHitTrackPlayer::SetPan(pan);
}

uint32_t __fastcall Adapters::UnidentifiedSlot26(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot26();
}

bool __fastcall Adapters::SetPitch(cIGZSnd *face, void *, uint32_t pitch)
{
    return Self(face)->cHitTrackPlayer::SetPitch(pitch);
}

uint32_t __fastcall Adapters::UnidentifiedSlot28(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot28();
}

uint32_t __fastcall Adapters::UnidentifiedSlot31(cIGZSnd *face, void *)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot31();
}

void __fastcall Adapters::UnidentifiedSlot32(cIGZSnd *face, void *, uint32_t priority)
{
    Self(face)->cHitTrackPlayer::UnidentifiedSlot32(priority);
}

bool __fastcall Adapters::UnidentifiedSlot33(cIGZSnd *face, void *, uint32_t name)
{
    return Self(face)->cHitTrackPlayer::UnidentifiedSlot33(name);
}

bool __fastcall Adapters::UpdateForView(cIGZSndViewUpdateTarget *face, void *)
{
    return Self(face)->cHitTrackPlayer::UpdateForView();
}

Adapters::SourceIdSet *__fastcall Adapters::GetSources(cIGZSndMultipleSources *face, void *, SourceIdSet *result)
{
    return new (result) SourceIdSet(Self(face)->cHitTrackPlayer::GetSources());
}

bool __fastcall Adapters::AddSource(cIGZSndMultipleSources *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::AddSource(id);
}

bool __fastcall Adapters::RemoveSource(cIGZSndMultipleSources *face, void *, uint32_t id)
{
    return Self(face)->cHitTrackPlayer::RemoveSource(id);
}

bool __fastcall Adapters::ClearSources(cIGZSndMultipleSources *face, void *)
{
    return Self(face)->cHitTrackPlayer::ClearSources();
}

bool __fastcall Adapters::UpdateSources(cIGZSndMultipleSources *face, void *)
{
    return Self(face)->cHitTrackPlayer::UpdateSources();
}

bool __fastcall Adapters::SetCompletionFunction(gzsnd::cIGZSndCompletionNotification *face, void *, cIGZSndCompletionFunctionObject *function)
{
    return Self(face)->cHitTrackPlayer::SetCompletionFunction(function);
}

bool __fastcall Adapters::ClearCompletionFunction(gzsnd::cIGZSndCompletionNotification *face, void *)
{
    return Self(face)->cHitTrackPlayer::ClearCompletionFunction();
}

bool __fastcall Adapters::ExecuteInstruction(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::ExecuteInstruction();
}

uint32_t __fastcall Adapters::ValidRegister(cHitTrackPlayer *face, void *, int32_t number)
{
    return Self(face)->cHitTrackPlayer::ValidRegister(number);
}

int32_t __fastcall Adapters::HighWordRegister(cHitTrackPlayer *face, void *, int32_t number)
{
    return Self(face)->cHitTrackPlayer::HighWordRegister(number);
}

void __fastcall Adapters::CompareValues(cHitTrackPlayer *face, void *, int32_t a, int32_t b)
{
    Self(face)->cHitTrackPlayer::CompareValues(a, b);
}

void __fastcall Adapters::CompareFloats(cHitTrackPlayer *face, void *, float a, float b)
{
    Self(face)->cHitTrackPlayer::CompareFloats(a, b);
}

bool __fastcall Adapters::PlayNote(cHitTrackPlayer *face, void *, uint32_t note)
{
    return Self(face)->cHitTrackPlayer::PlayNote(note);
}

bool __fastcall Adapters::StopChannel(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::StopChannel();
}

bool __fastcall Adapters::LoadPatch(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::LoadPatch();
}

bool __fastcall Adapters::ApplyPitch(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::ApplyPitch();
}

bool __fastcall Adapters::UpdateChannel(cHitTrackPlayer *face, void *)
{
    return Self(face)->cHitTrackPlayer::UpdateChannel();
}

bool __fastcall Adapters::PlayTrack(cHitTrackPlayer *face, void *, uint32_t idLow, uint32_t idHigh)
{
    return Self(face)->cHitTrackPlayer::PlayTrack(idLow, idHigh);
}
