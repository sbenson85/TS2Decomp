#pragma once
// fakes: DirectShow as a cGZVideoDecoderDshow sees it (tests/gz_video_decoder_dshow.cpp): the COM library's functions, a
// filter graph, its filters and their pins, sample grabbers and the media detector, none of which plays anything. The rest
// (the log, sounds, buffers, clock, services) is tests/gz_madcow_world.h's. Both sides get the same stand-ins: the original
// through its import table, ours through this program's (OwnImports). Every call is a line of the log, with the player's
// locks that are held then; so what the player asks of DirectShow, and in which order, is compared. Not logged: AddRef and
// Release. Every object's count, and what is left of the memory handed out, is compared at the end.
//
//   - A call that can fail (`Refuse`) fails when it is the `failAt`th such call.
//   - With `whims` set the graph and its filters answer now and then that they fail, are not ready or are in another state.
//   - A sample is delivered by calling what the player gave to SetCallback.
//   - Any slot the player does not use stops the test.
#include "app_fixture.h" // IatPatch
#include "gz_madcow_world.h"

#include "gz/GZConvertPixels.h"
#include "gz/cGZVideoDecoderDshow.h"
#include "gz/cGZVideoDecoderDshowGraph.h"
#include "gz/cIGZDrawContextEngine.h"
#include "rz/cRZString.h"

#include <bit>
#include <list>
#include <optional>

namespace dshowworld {

using madworld::At;
using madworld::Below;
using madworld::Hash;
using madworld::Rng;
using madworld::Service;
using madworld::ServiceTable;

struct FakeObject;
struct Face { // what a COM pointer of the player's points at
    void *const *table;
    FakeObject *object;
};

// What the files are said to hold.
struct Stream {
    GUID kind;
    GUID format;
    uint32_t width, height;
};
struct Movie {
    uint32_t width = 32, height = 24;
    uint16_t bits = 16;
    bool sound = false;
    std::vector<uint8_t> soundFormat; // a WAVEFORMATEX
    std::vector<Stream> streams;      // as the detector finds them
    bool strangePins = false;         // filters with pins the player must pass over
};

struct FakeObject {
    explicit FakeObject(std::string text) : name(std::move(text)) {}
    virtual ~FakeObject() = default;
    virtual Face *Find(REFIID) { return nullptr; }

    std::string name;
    int32_t refs = 0;
};

struct Buffer : madworld::FrameBuffer {
    using FrameBuffer::FrameBuffer;
    bool ready = false;
    bool IsReady() override { return madworld::gWorld->Log("%s: IsReady", name.c_str()), ready; }
};

struct Sound : madworld::FakeSound {
    struct SourceHolder : cIGZSndDataSourceHolder {
        Sound *sound;
        bool QueryInterface(uint32_t, void **) override { return sound->Unexpected("holder QueryInterface") != 0; }
        uint32_t AddRef() override { return sound->AddRef(); }
        uint32_t Release() override { return sound->Release(); }
        bool SetDataSource(cIGZUnknown *source, uint32_t unused) override;
        cIGZUnknown *GetDataSource() override { return sound->Unexpected("GetDataSource"), nullptr; }
    };
    explicit Sound(std::string text) : FakeSound(std::move(text)) { sourceHolder.sound = this; }
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != cIGZSndDataSourceHolder::kIid || !hasHolder) return FakeSound::QueryInterface(riid, out);
        madworld::gWorld->Log("%s: QueryInterface %08x", name.c_str(), riid);
        *out = static_cast<cIGZSndDataSourceHolder *>(&sourceHolder);
        AddRef();
        return true;
    }
    SourceHolder sourceHolder;
};

struct AviFile : madworld::MovieFile {
    cRZString path;
    explicit AviFile(const char *text) : path(text) { name = text; }
    using MovieFile::GetPath;
    const cIGZString *GetPath() const override { return &path; }
    bool Close() override { return madworld::gWorld->Log("%s: Close", name.c_str()), open = false, true; }
};

struct World : madworld::World {
    const uint8_t *decoder = nullptr;
    Movie movie;
    Rng chance;
    bool whims = false;
    int32_t failAt = -1;
    bool ended = false; // the graph has played the movie to its end
    bool drawService = true;
    std::optional<CLSID> missing; // a class nobody has registered
    int32_t blocks = 0, strings = 0; // handed out and not freed
    bool bufferReady = false;
    std::vector<std::unique_ptr<FakeObject>> objects;
    std::vector<std::unique_ptr<Buffer>> frames;
    std::vector<std::unique_ptr<Sound>> madeSounds;

    // A line about DirectShow, with whether the player holds the graph's lock.
    void Say(const std::string &text)
    {
        const cRZCriticalSection::Block *lock = decoder ? At<cRZCriticalSection::Block *>(decoder, 0x84) : nullptr;
        Log("%s%s", text.c_str(), lock && lock->lockCount > 0 ? " [graph locked]" : "");
    }
    bool Refuse(const std::string &what)
    {
        if (failAt < 0 || failAt-- != 0) return false;
        Say(what + " refused");
        return true;
    }
    bool Whim(uint32_t oneIn) { return whims && Below(chance, oneIn) == 0; }
    template <class T> T *Make(std::string name)
    {
        auto object = std::make_unique<T>(name + " " + std::to_string(objects.size()));
        T *const made = object.get();
        objects.push_back(std::move(object));
        return made;
    }
    void *Allocate(size_t size) { return ++blocks, std::calloc(1, size); }
};
inline World *gShow;

inline bool Sound::SourceHolder::SetDataSource(cIGZUnknown *source, uint32_t unused)
{
    gShow->Log("%s: data source %s, %u", sound->name.c_str(),
               !source ? "none" : reinterpret_cast<const uint8_t *>(source) == gShow->decoder + 4 ? "the player" : "strange", unused);
    sound->source = source;
    return true;
}

inline std::string NameOf(const Face *face) { return face ? face->object->name : "none"; }

// ---- COM ----

inline HRESULT __stdcall FaceQueryInterface(Face *self, REFIID iid, void **out)
{
    Face *const face = self->object->Find(iid);
    char text[40];
    std::snprintf(text, sizeof text, ": QueryInterface %08lx%s", iid.Data1, face ? "" : " no");
    gShow->Say(self->object->name + text);
    *out = face;
    if (!face) return E_NOINTERFACE;
    ++face->object->refs;
    return S_OK;
}
inline ULONG __stdcall FaceAddRef(Face *self) { return ++self->object->refs; }
inline ULONG __stdcall FaceRelease(Face *self) { return --self->object->refs; }

template <class F> const void *Code(F *function) { return reinterpret_cast<const void *>(function); }
template <unsigned N> struct ComTable : ServiceTable<N> {
    ComTable(std::initializer_list<std::pair<unsigned, const void *>> given) : ServiceTable<N>(given)
    {
        this->slots[0] = const_cast<void *>(Code(&FaceQueryInterface));
        this->slots[1] = const_cast<void *>(Code(&FaceAddRef));
        this->slots[2] = const_cast<void *>(Code(&FaceRelease));
    }
};

struct Plain : FakeObject { // an object with IUnknown only
    using FakeObject::FakeObject;
    static inline ComTable<3> table{std::initializer_list<std::pair<unsigned, const void *>>{}};
    Face face{table.slots, this};
};

// Something a media type holds, for its receiver to let go.
inline IUnknown *HeldByType()
{
    auto *const held = gShow->Make<Plain>("held by a type");
    held->refs = 1;
    return reinterpret_cast<IUnknown *>(&held->face);
}

// ---- Pins ----

struct Pin : FakeObject {
    using FakeObject::FakeObject;
    static Pin *Of(Face *face) { return static_cast<Pin *>(face->object); }
    static HRESULT __stdcall QueryDirection(Face *self, PIN_DIRECTION *out)
    {
        gShow->Say(self->object->name + ": QueryDirection");
        if (Of(self)->direction) *out = *Of(self)->direction;
        return Of(self)->direction ? S_OK : E_FAIL;
    }
    static HRESULT __stdcall EnumMediaTypes(Face *self, Face **out);
    static inline ComTable<18> table{{9, Code(&QueryDirection)}, {12, Code(&EnumMediaTypes)}};
    Face face{table.slots, this};
    std::optional<PIN_DIRECTION> direction; // none: it does not say
    std::vector<GUID> types;
    bool saysTypes = true;
};

struct MediaTypes : FakeObject {
    using FakeObject::FakeObject;
    static HRESULT __stdcall Next(Face *self, ULONG count, AM_MEDIA_TYPE **out, ULONG *fetched)
    {
        auto *const types = static_cast<MediaTypes *>(self->object);
        const bool any = types->next < types->pin->types.size();
        gShow->Say(types->name + ": Next " + std::to_string(count) + (any ? "" : " no more"));
        if (fetched) *fetched = any;
        if (!any) return types->failsAtEnd ? E_FAIL : S_FALSE;
        auto *const type = static_cast<AM_MEDIA_TYPE *>(gShow->Allocate(sizeof(AM_MEDIA_TYPE)));
        type->majortype = types->pin->types[types->next];
        if (types->next++ % 2 == 0) { // the others hold nothing
            type->cbFormat = 8;
            type->pbFormat = static_cast<BYTE *>(gShow->Allocate(8));
            type->pUnk = HeldByType();
        }
        *out = type;
        return S_OK;
    }
    static inline ComTable<7> table{{3, Code(&Next)}};
    Face face{table.slots, this};
    Pin *pin = nullptr;
    size_t next = 0;
    bool failsAtEnd = false;
};

inline HRESULT __stdcall Pin::EnumMediaTypes(Face *self, Face **out)
{
    gShow->Say(self->object->name + ": EnumMediaTypes");
    if (!Of(self)->saysTypes) return E_FAIL;
    auto *const types = gShow->Make<MediaTypes>("types");
    types->pin = Of(self);
    types->failsAtEnd = Of(self)->types.size() % 2 != 0;
    types->refs = 1;
    *out = &types->face;
    return S_OK;
}

// ---- Filters ----

struct Filter : FakeObject {
    explicit Filter(std::string text) : FakeObject(std::move(text)) {}
    static Filter *Of(Face *face) { return static_cast<Filter *>(face->object); }

    static HRESULT __stdcall Pause(Face *self);
    static HRESULT __stdcall Run(Face *self, REFERENCE_TIME start);
    static HRESULT __stdcall GetState(Face *self, DWORD timeout, FILTER_STATE *out);
    static HRESULT __stdcall EnumPins(Face *self, Face **out);
    static HRESULT __stdcall Load(Face *self, const wchar_t *path, const AM_MEDIA_TYPE *type);
    static HRESULT __stdcall SetOneShot(Face *self, BOOL value);
    static HRESULT __stdcall SetMediaType(Face *self, const AM_MEDIA_TYPE *type);
    static HRESULT __stdcall GetConnectedMediaType(Face *self, AM_MEDIA_TYPE *out);
    static HRESULT __stdcall SetBufferSamples(Face *self, BOOL value);
    static HRESULT __stdcall SetCallback(Face *self, ISampleGrabberCB *callback, long which);

    static inline ComTable<15> baseTable{{5, Code(&Pause)}, {6, Code(&Run)}, {7, Code(&GetState)}, {10, Code(&EnumPins)}};
    static inline ComTable<5> sourceTable{{3, Code(&Load)}};
    static inline ComTable<10> grabberTable{{3, Code(&SetOneShot)},
                                            {4, Code(&SetMediaType)},
                                            {5, Code(&GetConnectedMediaType)},
                                            {6, Code(&SetBufferSamples)},
                                            {9, Code(&SetCallback)}};
    Face base{baseTable.slots, this};
    Face source{sourceTable.slots, this};
    Face grabber{grabberTable.slots, this};

    Face *Find(REFIID iid) override
    {
        if (iid == IID_IBaseFilter || iid == IID_IUnknown) return &base;
        if (iid == IID_IFileSourceFilter && reads) return &source;
        if (iid == __uuidof(ISampleGrabber) && grabs) return &grabber;
        return nullptr;
    }
    Pin *AddPin(std::optional<PIN_DIRECTION> direction, std::vector<GUID> types = {})
    {
        Pin *const pin = gShow->Make<Pin>("pin");
        pin->direction = direction;
        pin->types = std::move(types);
        pins.push_back(pin);
        return pin;
    }

    bool reads = false, grabs = false, saysPins = true;
    bool wantsSound = false; // a grabber: the type it was given
    FILTER_STATE state = State_Running;
    ISampleGrabberCB *callback = nullptr;
    std::vector<Pin *> pins;
};

struct Pins : FakeObject {
    using FakeObject::FakeObject;
    static HRESULT __stdcall Next(Face *self, ULONG count, Face **out, ULONG *fetched)
    {
        auto *const pins = static_cast<Pins *>(self->object);
        const bool any = pins->next < pins->filter->pins.size();
        gShow->Say(pins->name + ": Next " + std::to_string(count) + (any ? "" : " no more"));
        if (fetched) *fetched = any;
        if (!any) return pins->failsAtEnd ? E_FAIL : S_FALSE;
        Pin *const pin = pins->filter->pins[pins->next++];
        ++pin->refs;
        *out = &pin->face;
        return S_OK;
    }
    static inline ComTable<7> table{{3, Code(&Next)}};
    Face face{table.slots, this};
    Filter *filter = nullptr;
    size_t next = 0;
    bool failsAtEnd = false;
};

inline HRESULT __stdcall Filter::EnumPins(Face *self, Face **out)
{
    gShow->Say(self->object->name + ": EnumPins");
    *out = nullptr;
    if (!Of(self)->saysPins) return E_OUTOFMEMORY;
    auto *const pins = gShow->Make<Pins>("pins");
    pins->filter = Of(self);
    pins->failsAtEnd = pins->filter->pins.size() % 2 != 0;
    pins->refs = 1;
    *out = &pins->face;
    return S_OK;
}
inline HRESULT __stdcall Filter::Pause(Face *self)
{
    gShow->Say(self->object->name + ": Pause");
    if (gShow->Whim(6)) return E_FAIL;
    Of(self)->state = State_Paused;
    return gShow->Whim(3) ? S_FALSE : S_OK;
}
inline HRESULT __stdcall Filter::Run(Face *self, REFERENCE_TIME start)
{
    gShow->Say(self->object->name + ": Run " + std::to_string(start));
    if (gShow->Whim(6)) return E_FAIL;
    Of(self)->state = State_Running;
    return S_OK;
}
inline HRESULT __stdcall Filter::GetState(Face *self, DWORD timeout, FILTER_STATE *out)
{
    gShow->Say(self->object->name + ": GetState " + std::to_string(timeout));
    *out = gShow->Whim(8) ? static_cast<FILTER_STATE>(Below(gShow->chance, 3)) : Of(self)->state;
    if (gShow->Whim(6)) return VFW_S_STATE_INTERMEDIATE;
    return gShow->Whim(8) ? E_FAIL : S_OK;
}

inline std::string Narrow(const wchar_t *text)
{
    std::string out;
    for (; text && *text; ++text) out += *text < 128 ? std::string(1, static_cast<char>(*text)) : "\\u" + std::to_string(*text);
    return out;
}
inline std::string Describe(const AM_MEDIA_TYPE &type)
{
    char text[200];
    std::snprintf(text, sizeof text, "%08lx %08lx %08lx, %u bytes %08x, fixed %d temporal %d sample %lu%s", type.majortype.Data1,
                  type.subtype.Data1, type.formattype.Data1, static_cast<uint32_t>(type.cbFormat), Hash(&type, 0x20), type.bFixedSizeSamples,
                  type.bTemporalCompression, type.lSampleSize, type.pbFormat || type.pUnk ? " holds something" : "");
    return text;
}
template <class Header> void FillHeader(AM_MEDIA_TYPE *out, uint32_t width, uint32_t height, uint16_t bits)
{
    auto *const header = static_cast<Header *>(gShow->Allocate(sizeof(Header)));
    header->bmiHeader.biWidth = static_cast<LONG>(width);
    header->bmiHeader.biHeight = static_cast<LONG>(height);
    header->bmiHeader.biPlanes = 77;
    header->bmiHeader.biBitCount = bits;
    out->cbFormat = sizeof(Header);
    out->pbFormat = reinterpret_cast<BYTE *>(header);
}

inline HRESULT __stdcall Filter::Load(Face *self, const wchar_t *path, const AM_MEDIA_TYPE *type)
{
    gShow->Say(self->object->name + ": Load " + Narrow(path) + (type ? " with a type" : ""));
    return gShow->Refuse("Load") ? E_FAIL : S_OK;
}
inline HRESULT __stdcall Filter::SetOneShot(Face *self, BOOL value)
{
    return gShow->Say(self->object->name + ": SetOneShot " + std::to_string(value)), S_OK;
}
inline HRESULT __stdcall Filter::SetBufferSamples(Face *self, BOOL value)
{
    return gShow->Say(self->object->name + ": SetBufferSamples " + std::to_string(value)), S_OK;
}
inline HRESULT __stdcall Filter::SetMediaType(Face *self, const AM_MEDIA_TYPE *type)
{
    gShow->Say(self->object->name + ": SetMediaType " + Describe(*type));
    Of(self)->wantsSound = type->majortype == MEDIATYPE_Audio;
    return Of(self)->wantsSound && gShow->Refuse("SetMediaType") ? E_FAIL : S_OK;
}
inline HRESULT __stdcall Filter::GetConnectedMediaType(Face *self, AM_MEDIA_TYPE *out)
{
    gShow->Say(self->object->name + ": GetConnectedMediaType");
    const Movie &movie = gShow->movie;
    if (!Of(self)->wantsSound && gShow->Refuse("GetConnectedMediaType")) return E_FAIL;
    *out = {};
    if (Of(self)->wantsSound) {
        const size_t size = movie.soundFormat.size();
        out->pbFormat = static_cast<BYTE *>(gShow->Allocate(size + 2)); // the original reads two bytes past a WAVEFORMATEX
        out->cbFormat = static_cast<ULONG>(size);
        std::memcpy(out->pbFormat, movie.soundFormat.data(), size);
    } else {
        FillHeader<VIDEOINFOHEADER>(out, movie.width, movie.height, movie.bits);
    }
    out->pUnk = HeldByType();
    return S_OK;
}
inline HRESULT __stdcall Filter::SetCallback(Face *self, ISampleGrabberCB *callback, long which)
{
    const auto isIn = [callback](size_t offset) { return At<const void *>(gShow->decoder, offset) == callback; };
    gShow->Say(self->object->name + ": SetCallback " +
               (!callback ? "none" : isIn(0x2c) ? "the picture's" : isIn(0x30) ? "the sound's" : "strange") + " " + std::to_string(which));
    Of(self)->callback = callback;
    return S_OK;
}

// ---- The graph ----

struct Graph : FakeObject {
    using FakeObject::FakeObject;
    static HRESULT __stdcall AddFilter(Face *self, Face *filter, const wchar_t *name)
    {
        gShow->Say(self->object->name + ": AddFilter " + NameOf(filter) + " " + Narrow(name));
        const bool looks = std::wcscmp(name, L"AudioGrabber") == 0 || std::wcscmp(name, L"NullRendererAudio") == 0;
        return looks && gShow->Refuse("AddFilter") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall RemoveFilter(Face *self, Face *filter)
    {
        return gShow->Say(self->object->name + ": RemoveFilter " + NameOf(filter)), S_OK;
    }
    static HRESULT __stdcall Connect(Face *self, Face *out, Face *in)
    {
        gShow->Say(self->object->name + ": Connect " + NameOf(out) + " to " + NameOf(in));
        if (!out || !in) return E_POINTER;
        return gShow->Refuse("Connect") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall Run(Face *self)
    {
        gShow->Say(self->object->name + ": Run");
        return gShow->Refuse("Run") || gShow->Whim(8) ? E_FAIL : S_FALSE; // S_FALSE: on its way
    }
    static HRESULT __stdcall Stop(Face *self) { return gShow->Say(self->object->name + ": Stop"), S_OK; }
    static HRESULT __stdcall GetState(Face *self, long timeout, long *out)
    {
        gShow->Say(self->object->name + ": GetState " + std::to_string(timeout));
        *out = gShow->Whim(5) ? static_cast<long>(Below(gShow->chance, 3)) : State_Running;
        return gShow->Whim(8) ? E_FAIL : gShow->Whim(6) ? VFW_S_STATE_INTERMEDIATE : S_OK;
    }
    static HRESULT __stdcall WaitForCompletion(Face *self, long timeout, long *event)
    {
        gShow->Say(self->object->name + ": WaitForCompletion " + std::to_string(timeout));
        *event = gShow->ended ? EC_COMPLETE : 0;
        return gShow->ended ? S_OK : E_ABORT;
    }
    static HRESULT __stdcall SetSyncSource(Face *self, void *clock)
    {
        return gShow->Say(self->object->name + ": SetSyncSource" + (clock ? " some" : " none")), S_OK;
    }
    static inline ComTable<18> graphTable{{3, Code(&AddFilter)}, {4, Code(&RemoveFilter)}, {11, Code(&Connect)}};
    static inline ComTable<16> controlTable{{7, Code(&Run)}, {9, Code(&Stop)}, {10, Code(&GetState)}};
    static inline ComTable<13> eventTable{{9, Code(&WaitForCompletion)}};
    static inline ComTable<10> filterTable{{8, Code(&SetSyncSource)}};
    static inline ComTable<20> seekingTable{std::initializer_list<std::pair<unsigned, const void *>>{}};
    Face graph{graphTable.slots, this};
    Face control{controlTable.slots, this};
    Face event{eventTable.slots, this};
    Face filter{filterTable.slots, this};
    Face seeking{seekingTable.slots, this};

    Face *Find(REFIID iid) override
    {
        if (iid == IID_IGraphBuilder || iid == IID_IUnknown) return &graph;
        if (iid == IID_IMediaFilter) return &filter;
        if (iid == IID_IMediaSeeking) return &seeking;
        if (iid == IID_IMediaEvent) return &event;
        if (iid == IID_IMediaControl) return gShow->Refuse("control") ? nullptr : &control;
        return nullptr;
    }
};

struct Detector : FakeObject {
    using FakeObject::FakeObject;
    static const Stream &Current(Face *self) { return gShow->movie.streams[static_cast<Detector *>(self->object)->stream]; }
    static HRESULT __stdcall PutFilename(Face *self, const wchar_t *path)
    {
        gShow->Say(self->object->name + ": put_Filename " + Narrow(path));
        return gShow->Refuse("put_Filename") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall GetOutputStreams(Face *self, long *out)
    {
        gShow->Say(self->object->name + ": get_OutputStreams");
        *out = static_cast<long>(gShow->movie.streams.size());
        return gShow->Refuse("get_OutputStreams") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall PutCurrentStream(Face *self, long stream)
    {
        gShow->Say(self->object->name + ": put_CurrentStream " + std::to_string(stream));
        static_cast<Detector *>(self->object)->stream = static_cast<size_t>(stream);
        return gShow->Refuse("put_CurrentStream") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall GetStreamType(Face *self, GUID *out)
    {
        gShow->Say(self->object->name + ": get_StreamType");
        *out = Current(self).kind;
        return gShow->Refuse("get_StreamType") ? E_FAIL : S_OK;
    }
    static HRESULT __stdcall GetStreamMediaType(Face *self, AM_MEDIA_TYPE *out)
    {
        gShow->Say(self->object->name + ": get_StreamMediaType into " + Describe(*out));
        if (gShow->Refuse("get_StreamMediaType")) return E_FAIL;
        const Stream &stream = Current(self);
        out->majortype = stream.kind;
        out->formattype = stream.format;
        if (stream.format == FORMAT_VideoInfo2)
            FillHeader<VIDEOINFOHEADER2>(out, stream.width, stream.height, 24);
        else
            FillHeader<VIDEOINFOHEADER>(out, stream.width, stream.height, 24);
        return S_OK;
    }
    static inline ComTable<19> table{{5, Code(&GetOutputStreams)},
                                     {7, Code(&PutCurrentStream)},
                                     {8, Code(&GetStreamType)},
                                     {12, Code(&PutFilename)},
                                     {15, Code(&GetStreamMediaType)}};
    Face face{table.slots, this};
    Face *Find(REFIID iid) override { return iid == __uuidof(IMediaDet) ? &face : nullptr; }
    size_t stream = 0;
};

// ---- The COM library ----

inline FakeObject *MakeObject(REFCLSID id)
{
    const bool strange = gShow->movie.strangePins;
    if (id == CLSID_FilterGraph) return gShow->Make<Graph>("graph");
    if (id == __uuidof(MediaDet)) return gShow->Make<Detector>("detector");
    if (id == CLSID_AsyncReader) {
        auto *const filter = gShow->Make<Filter>("source");
        filter->reads = true;
        if (strange) {
            filter->AddPin(std::nullopt);
            filter->AddPin(PINDIR_INPUT);
        }
        filter->AddPin(PINDIR_OUTPUT);
        return filter;
    }
    if (id == __uuidof(SampleGrabber)) {
        auto *const filter = gShow->Make<Filter>("grabber");
        filter->grabs = true;
        if (strange) filter->AddPin(PINDIR_OUTPUT);
        filter->AddPin(PINDIR_INPUT);
        filter->AddPin(PINDIR_OUTPUT);
        return filter;
    }
    if (id == CLSID_AviSplitter) {
        auto *const filter = gShow->Make<Filter>("splitter");
        if (strange) filter->AddPin(PINDIR_OUTPUT)->saysTypes = false;
        filter->AddPin(PINDIR_INPUT, {MEDIATYPE_Stream});
        if (strange) {
            filter->AddPin(PINDIR_OUTPUT, {MEDIATYPE_Text, MEDIATYPE_Text});
            filter->AddPin(PINDIR_OUTPUT, {MEDIATYPE_Text, MEDIATYPE_Video, MEDIATYPE_Video});
        } else {
            filter->AddPin(PINDIR_OUTPUT, {MEDIATYPE_Video});
        }
        if (gShow->movie.sound) filter->AddPin(PINDIR_OUTPUT, {MEDIATYPE_Audio});
        return filter;
    }
    if (id == __uuidof(NullRenderer)) {
        auto *const filter = gShow->Make<Filter>("renderer");
        if (strange) filter->AddPin(PINDIR_OUTPUT);
        filter->AddPin(PINDIR_INPUT);
        return filter;
    }
    return nullptr;
}

inline HRESULT __stdcall StandCoInitialize(void *reserved)
{
    return gShow->Say(reserved ? "CoInitialize something" : "CoInitialize"), S_FALSE;
}
inline HRESULT __stdcall StandCoCreateInstance(REFCLSID id, void *outer, DWORD context, REFIID iid, void **out)
{
    char text[120];
    std::snprintf(text, sizeof text, "create %08lx-%04x as %08lx, context %lx%s", id.Data1, id.Data2, iid.Data1, context, outer ? ", outer" : "");
    gShow->Say(text);
    *out = nullptr;
    // Without these two the original goes on with a null pointer.
    const bool needed = id == __uuidof(MediaDet) || id == CLSID_AviSplitter;
    if (gShow->missing == id || (!needed && gShow->Refuse("create"))) return REGDB_E_CLASSNOTREG;
    FakeObject *const object = MakeObject(id);
    Face *const face = object ? object->Find(iid) : nullptr;
    if (!face) return E_NOINTERFACE;
    ++object->refs;
    *out = face;
    return S_OK;
}
inline void __stdcall StandCoTaskMemFree(void *block)
{
    if (!block) return;
    --gShow->blocks;
    std::free(block);
}
inline wchar_t *__stdcall StandSysAllocString(const wchar_t *text)
{
    ++gShow->strings;
    return _wcsdup(text);
}
inline void __stdcall StandSysFreeString(wchar_t *text)
{
    if (!text) return;
    --gShow->strings;
    std::free(text);
}

// This program's imports of the same functions, which is what our side calls.
class OwnImports {
public:
    OwnImports()
    {
        Patch("CoInitialize", Code(&StandCoInitialize));
        Patch("CoCreateInstance", Code(&StandCoCreateInstance));
        Patch("CoTaskMemFree", Code(&StandCoTaskMemFree));
        Patch("SysAllocString", Code(&StandSysAllocString), 2);
        Patch("SysFreeString", Code(&StandSysFreeString), 6);
    }
    ~OwnImports()
    {
        for (const auto &[slot, old] : mPatched) Write(slot, old);
    }
    OwnImports(const OwnImports &) = delete;
    OwnImports &operator=(const OwnImports &) = delete;

private:
    // `ordinal`: oleaut32's functions are imported by number.
    void Patch(const char *name, const void *stand, uint16_t ordinal = 0)
    {
        auto *const base = reinterpret_cast<uint8_t *>(::GetModuleHandleW(nullptr));
        const auto *const headers =
            reinterpret_cast<const IMAGE_NT_HEADERS *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const auto &directory = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        const size_t before = mPatched.size();
        for (const auto *library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + directory.VirtualAddress); library->Name != 0;
             ++library) {
            const bool numbered = _stricmp(reinterpret_cast<const char *>(base + library->Name), "oleaut32.dll") == 0;
            const auto *names = reinterpret_cast<const IMAGE_THUNK_DATA *>(base + library->OriginalFirstThunk);
            auto *slot = static_cast<const void **>(static_cast<void *>(base + library->FirstThunk));
            for (; names->u1.AddressOfData != 0; ++names, ++slot) {
                const bool same =
                    IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)
                        ? numbered && ordinal != 0 && IMAGE_ORDINAL(names->u1.Ordinal) == ordinal
                        : std::strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData)->Name, name) == 0;
                if (!same) continue;
                mPatched.emplace_back(slot, *slot);
                Write(slot, stand);
            }
        }
        if (mPatched.size() == before) {
            std::fprintf(stderr, "gz_video_decoder_dshow_world: this program does not import %s\n", name);
            std::abort();
        }
    }
    static void Write(const void **slot, const void *value)
    {
        DWORD old = 0;
        ::VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old);
        *slot = value;
        ::VirtualProtect(slot, sizeof *slot, old, &old);
    }

    std::vector<std::pair<const void **, const void *>> mPatched;
};

// ---- The services ----

inline uint32_t __fastcall ReleaseDrawSystem(Service *) { return 1; }
inline bool __fastcall ConvertPixels(Service *, void *, uint8_t *to, uint32_t toStride, uint32_t toFormat, const uint8_t *from,
                                     uint32_t fromStride, uint32_t fromFormat, int32_t width, int32_t height, const uint32_t *key)
{
    gShow->Log("draw system: ConvertPixels stride %u format %u, from %d stride %d format %u, %dx%d%s", toStride, toFormat,
               static_cast<int>(from - At<const uint8_t *>(gShow->decoder, 0x7c)), static_cast<int>(fromStride), fromFormat, width, height,
               key ? " keyed" : "");
    if (width <= 0 || height <= 0) return true;
    return GZConvertPixels(to, static_cast<int32_t>(toStride), toFormat, from, static_cast<int32_t>(fromStride), fromFormat, width, height, key);
}
inline ServiceTable<21> gDrawSystemTable{{2, shape::CodeOf(&ReleaseDrawSystem)}, {6, shape::CodeOf(&ConvertPixels)}};
inline Service gDrawSystem{gDrawSystemTable.slots};

inline bool __fastcall GetSystemService(Service *framework, void *, uint32_t id, uint32_t iid, void **out)
{
    if (id != cIGZDrawSystem::kServiceId) return madworld::GetSystemService(framework, nullptr, id, iid, out);
    gShow->Log("framework: draw system %08x", iid);
    if (iid != cIGZDrawSystem::kIid || !gShow->drawService) return false;
    *out = &gDrawSystem;
    return true;
}
inline ServiceTable<64> gFrameworkTable{{5, shape::CodeOf(&GetSystemService)}};
inline Service gFramework{gFrameworkTable.slots};

inline bool __fastcall CreateBuffer(Service *, void *, cIGZBuffer **out)
{
    gShow->Log("graphics: CreateBuffer");
    if (gShow->buffersLeft <= 0) return false;
    --gShow->buffersLeft;
    Buffer *const buffer =
        gShow->frames.emplace_back(std::make_unique<Buffer>("frame " + std::to_string(gShow->frames.size()))).get();
    buffer->ready = gShow->bufferReady;
    *out = buffer;
    return true;
}
inline ServiceTable<69> gGraphicsTable{{3, shape::CodeOf(&CreateBuffer)}, {9, shape::CodeOf(&madworld::GetScreenColorType)}};
inline Service gGraphics{gGraphicsTable.slots};

inline uint32_t __fastcall GetClassObject(Service *, void *, uint32_t classId, uint32_t iid, void **out)
{
    gShow->Log("registry: %08x %08x", classId, iid);
    if (classId != 0xa99b181a || iid != cIGZSnd::kIid || gShow->soundsLeft <= 0) return false;
    --gShow->soundsLeft;
    *out = static_cast<cIGZSnd *>(
        gShow->madeSounds.emplace_back(std::make_unique<Sound>("made sound " + std::to_string(gShow->madeSounds.size()))).get());
    return true;
}
inline ServiceTable<16> gRegistryTable{{3, shape::CodeOf(&GetClassObject)}};
inline Service gRegistry{gRegistryTable.slots};
inline Service *__cdecl StandGZCOM() { return &gRegistry; }

// The game's globals and imports set to these fakes for a scope.
struct Environment {
    explicit Environment(difftest::Context &ctx)
        : coInitialize(ctx, 0xd9a6d4, Code(&StandCoInitialize)), coCreateInstance(ctx, 0xd9a6ec, Code(&StandCoCreateInstance)),
          coTaskMemFree(ctx, 0xd9a6f0, Code(&StandCoTaskMemFree)), sysAllocString(ctx, 0xd9a46c, Code(&StandSysAllocString)),
          sysFreeString(ctx, 0xd9a470, Code(&StandSysFreeString))
    {
        cells.Set(0x10c9378, gShow->framework ? static_cast<const void *>(&gFramework) : nullptr);
        cells.Set(0x10f51a4, static_cast<const void *>(&gGraphics));
        cells.Set(cRZCriticalSection::kTryEnterCriticalSection, reinterpret_cast<const void *>(&::TryEnterCriticalSection));
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        // The counter is in microseconds; mode 4, the players', answers in milliseconds.
        for (uint32_t i = 0; i < 5; ++i) cells.Set(cRZStopwatch::kScalesRva + 4 * i, i == 2 ? 0x3a83126fu : 0x3f800000u);
        cRZStopwatch::sPerformanceCounterOverride = &madworld::StandCounterOurs;
    }
    ~Environment() { cRZStopwatch::sPerformanceCounterOverride = saved; }

    drawfx::Cells cells;
    IatPatch coInitialize, coCreateInstance, coTaskMemFree, sysAllocString, sysFreeString;
    OwnImports ownImports;
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&madworld::StandCounter)};
    cRZStopwatch::CounterFn saved = cRZStopwatch::sPerformanceCounterOverride;
};

// ---- The player ----

struct PictureRecord {
    float time;
    const uint8_t *bits;
};

// Its fields, pointers as what they point at. `pictures`: whether those in its list are still
// there (the test's Narrowings).
inline void DescribePlayer(const void *player, const std::vector<const AviFile *> &files, bool pictures)
{
    char text[600];
    const auto fileName = [&files](const void *at) -> std::string {
        if (!at) return "none";
        for (const AviFile *file : files)
            if (static_cast<const cIGZFile *>(file) == at) return file->name;
        return "strange";
    };
    const auto isThere = [player](size_t offset) { return At<void *>(player, offset) ? 1 : 0; };

    struct Queued {
        uint32_t mode;
        const void *file;
    };
    std::string queue;
    for (const Queued &queued : At<std::deque<Queued>>(player, 0x68)) queue += " " + fileName(queued.file) + "/" + std::to_string(queued.mode);
    std::snprintf(text, sizeof text, "  count %d init %u file %s stoppable %u queue%s", At<int32_t>(player, 8), At<uint8_t>(player, 0xc),
                  fileName(At<void *>(player, 0x44)).c_str(), At<uint8_t>(player, 0x48), queue.c_str());
    gShow->Note(text);
    std::snprintf(text, sizeof text, "  display %ux%u movie %ux%ux%u running %u %u interval %08x last %08x clock %llu %llu, %u %u",
                  At<uint32_t>(player, 0x10), At<uint32_t>(player, 0x14), At<uint32_t>(player, 0x18), At<uint32_t>(player, 0x1c),
                  At<uint32_t>(player, 0x20), At<uint8_t>(player, 0x38), At<uint8_t>(player, 0x39), At<uint32_t>(player, 0x3c),
                  At<uint32_t>(player, 0x40), At<uint64_t>(player, 0x58), At<uint64_t>(player, 0x60), At<uint32_t>(player, 0x28),
                  At<uint32_t>(player, 0x34));
    gShow->Note(text);
    if (pictures) {
        const uint32_t size = ((At<uint32_t>(player, 0x18) * 2 + 3) & ~3u) * At<uint32_t>(player, 0x1c);
        const auto *const shown = At<const uint8_t *>(player, 0x7c);
        std::string line = "  pictures";
        for (const PictureRecord &picture : At<std::list<PictureRecord>>(player, 0x90)) {
            std::snprintf(text, sizeof text, " %08x:%08x%s", std::bit_cast<uint32_t>(picture.time), Hash(picture.bits, size),
                          picture.bits == shown ? "*" : "");
            line += text;
        }
        gShow->Note(line + (shown ? " one shown" : " none shown"));
    }
    const auto &ring = At<std::vector<uint8_t>>(player, 0x98);
    std::snprintf(text, sizeof text, "  ring %u:%08x held %u taken %u write %u read %u sound %d clock %d enabled %u stopped %u drained %u",
                  static_cast<uint32_t>(ring.size()), Hash(ring.data(), ring.size()), At<uint32_t>(player, 0xa4), At<uint32_t>(player, 0xa8),
                  At<uint32_t>(player, 0xac), At<uint32_t>(player, 0xb0), isThere(0xb4), isThere(0xb8), At<uint8_t>(player, 0xbc),
                  At<uint8_t>(player, 0xd4), At<uint8_t>(player, 0xd5));
    gShow->Note(text);
    std::string rest = "  graph";
    for (size_t offset = 0xd8; offset <= 0xf8; offset += 4) rest += isThere(offset) ? " yes" : " no";
    for (size_t offset = 0xc0; offset < 0xd4; offset += 4) rest += " " + std::to_string(At<uint32_t>(player, offset));
    gShow->Note(rest);
}

} // namespace dshowworld
