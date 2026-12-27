// The game's entry points to cHitChannel: see cHitChannelAdapters.h.
#include "gz/cHitChannelAdapters.h"

#include <new>

using Adapters = cHitChannelAdapters;

namespace {

template <class Face> cHitChannel *Self(Face *face)
{
    return static_cast<cHitChannel *>(face);
}

} // namespace

cHitChannel *__fastcall Adapters::Construct(void *memory, void *)
{
    return new (memory) cHitChannel;
}

void __fastcall Adapters::Destruct(cHitChannel *channel, void *)
{
    channel->cHitChannel::~cHitChannel();
}

cHitChannel *__fastcall Adapters::DeletingDestructor(cHitChannel *channel, void *, uint32_t flags)
{
    channel->cHitChannel::~cHitChannel();
    if (flags & 1) ::operator delete(channel, sizeof(cHitChannel));
    return channel;
}

bool __fastcall Adapters::QueryInterface(cHitChannel *face, void *, uint32_t riid, void **out)
{
    return face->cHitChannel::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::Release(cHitChannel *face, void *)
{
    return face->cHitChannel::Release();
}

bool __fastcall Adapters::Shutdown(cHitChannel *face, void *)
{
    return face->cHitChannel::Shutdown();
}

bool __fastcall Adapters::UnidentifiedSlot5(cHitChannel *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return face->cHitChannel::UnidentifiedSlot5(a, b, c, d);
}

bool __fastcall Adapters::Play(cHitChannel *face, void *, uint32_t volume, uint32_t mode, uint32_t c)
{
    return face->cHitChannel::Play(volume, mode, c);
}

bool __fastcall Adapters::IsPlaying(cHitChannel *face, void *)
{
    return face->cHitChannel::IsPlaying();
}

bool __fastcall Adapters::Stop(cHitChannel *face, void *)
{
    return face->cHitChannel::Stop();
}

bool __fastcall Adapters::Finish(cHitChannel *face, void *)
{
    return face->cHitChannel::Finish();
}

uint32_t __fastcall Adapters::GetId(cHitChannel *face, void *)
{
    return face->cHitChannel::GetId();
}

void __fastcall Adapters::SetId(cHitChannel *face, void *, uint32_t id)
{
    face->cHitChannel::SetId(id);
}

bool __fastcall Adapters::Load(cHitChannel *face, void *)
{
    return face->cHitChannel::Load();
}

bool __fastcall Adapters::Unload(cHitChannel *face, void *)
{
    return face->cHitChannel::Unload();
}

bool __fastcall Adapters::IsLoaded(cHitChannel *face, void *)
{
    return face->cHitChannel::IsLoaded();
}

bool __fastcall Adapters::Pause(cHitChannel *face, void *, uint32_t a)
{
    return face->cHitChannel::Pause(a);
}

bool __fastcall Adapters::Resume(cHitChannel *face, void *)
{
    return face->cHitChannel::Resume();
}

bool __fastcall Adapters::IsPaused(cHitChannel *face, void *)
{
    return face->cHitChannel::IsPaused();
}

uint32_t __fastcall Adapters::GetVolume(cHitChannel *face, void *)
{
    return face->cHitChannel::GetVolume();
}

bool __fastcall Adapters::SetVolume(cHitChannel *face, void *, uint32_t volume)
{
    return face->cHitChannel::SetVolume(volume);
}

uint32_t __fastcall Adapters::GetPan(cHitChannel *face, void *)
{
    return face->cHitChannel::GetPan();
}

bool __fastcall Adapters::SetPan(cHitChannel *face, void *, uint32_t pan)
{
    return face->cHitChannel::SetPan(pan);
}

uint32_t __fastcall Adapters::UnidentifiedSlot26(cHitChannel *face, void *)
{
    return face->cHitChannel::UnidentifiedSlot26();
}

bool __fastcall Adapters::SetPitch(cHitChannel *face, void *, uint32_t pitch)
{
    return face->cHitChannel::SetPitch(pitch);
}

uint32_t __fastcall Adapters::UnidentifiedSlot28(cHitChannel *face, void *)
{
    return face->cHitChannel::UnidentifiedSlot28();
}

bool __fastcall Adapters::Start(cHitChannel *face, void *)
{
    return face->cHitChannel::Start();
}

bool __fastcall Adapters::FinishSound(cHitChannel *face, void *)
{
    return face->cHitChannel::FinishSound();
}

bool __fastcall Adapters::IsSoundPlaying(cHitChannel *face, void *)
{
    return face->cHitChannel::IsSoundPlaying();
}

bool __fastcall Adapters::ApplyPitch(cHitChannel *face, void *)
{
    return face->cHitChannel::ApplyPitch();
}

bool __fastcall Adapters::UpdateSound(cHitChannel *face, void *)
{
    return face->cHitChannel::UpdateSound();
}

void __fastcall Adapters::SetExtent(cHitChannel *face, void *, float extent)
{
    face->cHitChannel::SetExtent(extent);
}

void __fastcall Adapters::GetExtentLength(cHitChannel *face, void *, float *length)
{
    face->cHitChannel::GetExtentLength(length);
}

bool __fastcall Adapters::SetDryLevel(cHitChannel *face, void *, float level)
{
    return face->cHitChannel::SetDryLevel(level);
}

bool __fastcall Adapters::SetWetLevel(cHitChannel *face, void *, float level)
{
    return face->cHitChannel::SetWetLevel(level);
}

bool __fastcall Adapters::SetLowPass(cHitChannel *face, void *, uint32_t cutoff)
{
    return face->cHitChannel::SetLowPass(cutoff);
}

bool __fastcall Adapters::SetHighPass(cHitChannel *face, void *, uint32_t cutoff)
{
    return face->cHitChannel::SetHighPass(cutoff);
}

bool __fastcall Adapters::SetUnidentifiedEffect(cHitChannel *face, void *, float value)
{
    return face->cHitChannel::SetUnidentifiedEffect(value);
}

void __fastcall Adapters::GetPosition(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z)
{
    Self(face)->cHitChannel::GetPosition(x, y, z);
}

bool __fastcall Adapters::SetPosition(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z)
{
    return Self(face)->cHitChannel::SetPosition(x, y, z);
}

void __fastcall Adapters::UnidentifiedSlot6(gzsnd::cIGZSnd3D *face, void *, float *a, float *b, float *c)
{
    Self(face)->cHitChannel::UnidentifiedSlot6(a, b, c);
}

bool __fastcall Adapters::UnidentifiedSlot7(gzsnd::cIGZSnd3D *face, void *, float a, float b, float c)
{
    return Self(face)->cHitChannel::UnidentifiedSlot7(a, b, c);
}

void __fastcall Adapters::UnidentifiedSlot8(gzsnd::cIGZSnd3D *face, void *, float *x, float *y, float *z, float *a, float *b, float *c)
{
    Self(face)->cHitChannel::UnidentifiedSlot8(x, y, z, a, b, c);
}

bool __fastcall Adapters::UnidentifiedSlot9(gzsnd::cIGZSnd3D *face, void *, float x, float y, float z, float a, float b, float c)
{
    return Self(face)->cHitChannel::UnidentifiedSlot9(x, y, z, a, b, c);
}

void __fastcall Adapters::GetMinDistance(gzsnd::cIGZSnd3D *face, void *, float *distance)
{
    Self(face)->cHitChannel::GetMinDistance(distance);
}

bool __fastcall Adapters::SetMinDistance(gzsnd::cIGZSnd3D *face, void *, float distance)
{
    return Self(face)->cHitChannel::SetMinDistance(distance);
}

void __fastcall Adapters::GetMaxDistance(gzsnd::cIGZSnd3D *face, void *, float *distance)
{
    Self(face)->cHitChannel::GetMaxDistance(distance);
}

bool __fastcall Adapters::SetMaxDistance(gzsnd::cIGZSnd3D *face, void *, float distance)
{
    return Self(face)->cHitChannel::SetMaxDistance(distance);
}

bool __fastcall Adapters::UnidentifiedSlot15(gzsnd::cIGZSnd3D *face, void *, uint32_t flag)
{
    return Self(face)->cHitChannel::UnidentifiedSlot15(flag);
}

bool __fastcall Adapters::UnidentifiedSlot16(gzsnd::cIGZSnd3D *face, void *)
{
    return Self(face)->cHitChannel::UnidentifiedSlot16();
}

bool __fastcall Adapters::SetRegister(cIGZSndRegisterSet *face, void *, uint32_t id, uint32_t value, bool quiet)
{
    return Self(face)->cHitChannel::SetRegister(id, value, quiet);
}

uint32_t __fastcall Adapters::GetRegister(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitChannel::GetRegister(id);
}

void __fastcall Adapters::NotifyRegisterChanged(cIGZSndRegisterSet *face, void *, uint32_t id, bool quiet)
{
    Self(face)->cHitChannel::NotifyRegisterChanged(id, quiet);
}

bool __fastcall Adapters::HasRegister(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitChannel::HasRegister(id);
}

bool __fastcall Adapters::SetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id, float value, bool quiet)
{
    return Self(face)->cHitChannel::SetRegisterFloat(id, value, quiet);
}

float __fastcall Adapters::GetRegisterFloat(cIGZSndRegisterSet *face, void *, uint32_t id)
{
    return Self(face)->cHitChannel::GetRegisterFloat(id);
}

bool __fastcall Adapters::SetDataSource(cIGZSndDataSourceHolder *face, void *, cIGZUnknown *source, uint32_t unused)
{
    return Self(face)->cHitChannel::SetDataSource(source, unused);
}

cIGZUnknown *__fastcall Adapters::GetDataSource(cIGZSndDataSourceHolder *face, void *)
{
    return Self(face)->cHitChannel::GetDataSource();
}

bool __fastcall Adapters::GetElapsedTime(cIGZSndGetElapsedTime *face, void *, uint32_t *elapsed)
{
    return Self(face)->cHitChannel::GetElapsedTime(elapsed);
}

void __fastcall Adapters::UnidentifiedSlot3(cIGZSndStreamed *face, void *, uint32_t value)
{
    Self(face)->cHitChannel::UnidentifiedSlot3(value);
}

void __fastcall Adapters::UnidentifiedSlot4(cIGZSndStreamed *face, void *, float value)
{
    Self(face)->cHitChannel::UnidentifiedSlot4(value);
}

bool __fastcall Adapters::CreateSound(cHitChannel *face, void *)
{
    return face->cHitChannel::CreateSound();
}

bool __fastcall Adapters::PrepareSound(cHitChannel *face, void *)
{
    return face->cHitChannel::PrepareSound();
}

bool __fastcall Adapters::OnRegisterChanged(cHitChannel *face, void *, uint32_t property)
{
    return face->cHitChannel::OnRegisterChanged(property);
}
